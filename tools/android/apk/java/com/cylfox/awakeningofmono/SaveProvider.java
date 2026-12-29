package com.cylfox.awakeningofmono;

import android.content.Context;
import android.content.pm.ProviderInfo;
import android.database.Cursor;
import android.database.MatrixCursor;
import android.net.Uri;
import android.os.Bundle;
import android.os.CancellationSignal;
import android.os.Handler;
import android.os.HandlerThread;
import android.os.ParcelFileDescriptor;
import android.provider.DocumentsContract;
import android.provider.DocumentsContract.Document;
import android.provider.DocumentsContract.Root;
import android.provider.DocumentsProvider;
import android.util.Log;
import android.webkit.MimeTypeMap;
import java.io.File;
import java.io.FileNotFoundException;
import java.io.IOException;
import java.io.RandomAccessFile;
import java.nio.channels.FileChannel;
import java.nio.channels.FileLock;
import java.nio.file.Files;
import java.nio.file.StandardCopyOption;
import java.text.SimpleDateFormat;
import java.util.Arrays;
import java.util.Date;
import java.util.HashMap;
import java.util.List;
import java.util.Locale;
import java.util.Map;

// The player's own files in the app's private storage, for the system's Files app and picker: saves, settings, records,
// photos, fonts, texture packs, mods, reports, and the files a copy replaced. Nothing else in that folder is ever listed
// or opened. It runs in a process of its own (:files), so it never touches the game's.
//
// The game writes its settings and records back whole from memory, so nothing can be changed while it runs
// (LOCK_FILE, android_shell_backend.h: byte 0 is locked while the game runs, byte 1 here while a write is under way,
// byte 2 once the game reads its files; at its start it waits a few seconds for byte 1 before that).
//
// A document id is the path under getFilesDir(), ROOT_ID for the folder itself. A file being created has PENDING before its path
// until it is written and closed: a copy that fails is deleted by that id, which must not reach the file it was to
// replace.
public class SaveProvider extends DocumentsProvider {
    private static final String TAG = "aom";
    private static final String ROOT_ID = "game";
    private static final String PENDING = "+";
    private static final String LOCK_FILE = ".files_lock";
    private static final String INCOMING = ".incoming";
    private static final String REPLACED = "replaced";
    private static final String REPORTS = "Reports";
    private static final List<String> FOLDERS =
            Arrays.asList("saves", "Screenshots", "fonts", "texture_packs", "mods", REPORTS, REPLACED);
    private static final List<String> FILES = Arrays.asList("aom_settings.ini", "aom_records.ini",
            "aom_records_modded.ini", "aom_achievements.ini", "aom_unlocks.ini", "aom_skins.dat", "mod_state.txt");
    private static final String[] ROOT_COLUMNS = {Root.COLUMN_ROOT_ID, Root.COLUMN_DOCUMENT_ID, Root.COLUMN_TITLE,
            Root.COLUMN_ICON, Root.COLUMN_FLAGS, Root.COLUMN_AVAILABLE_BYTES};
    private static final String[] DOCUMENT_COLUMNS = {Document.COLUMN_DOCUMENT_ID, Document.COLUMN_DISPLAY_NAME,
            Document.COLUMN_MIME_TYPE, Document.COLUMN_FLAGS, Document.COLUMN_SIZE, Document.COLUMN_LAST_MODIFIED};

    private enum New { CREATED, WRITTEN, DROPPED }

    private final Map<String, New> mNew = new HashMap<>();  // by PENDING id; empty again after a restart
    private String mAuthority;
    private File mBase;
    private Handler mHandler;
    private FileChannel mLockChannel;
    private FileLock mWriteLock;
    private int mWriters;

    @Override
    public void attachInfo(Context context, ProviderInfo info) {
        mAuthority = info.authority;
        super.attachInfo(context, info);
    }

    @Override
    public boolean onCreate() {
        HandlerThread t = new HandlerThread("files");
        t.start();
        mHandler = new Handler(t.getLooper());
        try {
            mBase = getContext().getFilesDir().getCanonicalFile();
            // Opened once and never closed: closing any descriptor of the file would drop this process's locks.
            mLockChannel = new RandomAccessFile(new File(mBase, LOCK_FILE), "rw").getChannel();
        } catch (IOException e) {
            Log.e(TAG, "files: " + e);
            return false;
        }
        deleteTree(new File(mBase, INCOMING));  // copies cut off with an earlier process
        return true;
    }

    // ---- the lock ----

    private synchronized boolean gameRuns() {
        try (FileLock l = mLockChannel.tryLock(0, 1, false)) {
            return l == null;
        } catch (IOException e) {
            return true;
        }
    }

    // Every change is made between beginWrite and endWrite. The game takes byte 0 before it looks at byte 1, and this
    // takes byte 1 before it looks at byte 0, so one of the two always sees the other.
    private synchronized void beginWrite() throws FileNotFoundException {
        try {
            if (mWriters == 0)
                mWriteLock = mLockChannel.tryLock(1, 1, false);
        } catch (IOException e) {
            mWriteLock = null;
        }
        if (mWriteLock == null)
            throw new FileNotFoundException(runningText());
        ++mWriters;
        if (gameRuns()) {
            endWrite();
            throw new FileNotFoundException(runningText());
        }
    }

    private synchronized void endWrite() {
        if (--mWriters > 0)
            return;
        try {
            mWriteLock.release();
        } catch (IOException e) {
            Log.e(TAG, "files: unlock: " + e);
        }
        mWriteLock = null;
    }

    // Byte 2, held while a written file takes its place; null when the game did not wait for it and reads its files.
    private synchronized FileLock lockUnread() throws IOException {
        return mLockChannel.tryLock(2, 1, false);
    }

    private static String runningText() {
        switch (Locale.getDefault().getLanguage()) {
        case "fr":
            return "Le jeu est en cours. Fermez-le pour copier des fichiers ici, les remplacer ou les supprimer.";
        case "de":
            return "Das Spiel läuft. Schließe es, um hier Dateien einzufügen, zu ersetzen oder zu löschen.";
        case "it":
            return "Il gioco è in esecuzione. Chiudilo per copiare, sostituire o eliminare file qui.";
        case "es":
            return "El juego está en marcha. Ciérralo para copiar, reemplazar o eliminar archivos aquí.";
        case "ja":
            return "ゲームが起動中です。ファイルのコピー、置き換え、削除をするには、ゲームを終了してください。";
        default:
            return "The game is running. Close it to copy files here, replace them or delete them.";
        }
    }

    // ---- ids ----

    private static String plain(String id) {
        return id.equals(ROOT_ID) ? "" : id.startsWith(PENDING) ? id.substring(PENDING.length()) : id;
    }

    private static String child(String parent, String name) {
        return parent.isEmpty() ? name : parent + "/" + name;
    }

    private static String top(String path) {
        int slash = path.indexOf('/');
        return slash < 0 ? path : path.substring(0, slash);
    }

    // The file of an id, or an error for every path that is not the player's.
    private File file(String id) throws FileNotFoundException {
        String path = plain(id);
        if (path.isEmpty())
            return mBase;
        File f = new File(mBase, path);
        boolean own = path.indexOf('/') < 0 ? FOLDERS.contains(path) || FILES.contains(path)
                                            : FOLDERS.contains(top(path));
        try {
            if (own && f.getCanonicalPath().equals(mBase.getPath() + "/" + path))
                return f;
        } catch (IOException e) {
            Log.e(TAG, "files: " + e);
        }
        throw new FileNotFoundException("no such document");
    }

    private static boolean readOnly(String path) {
        return top(path).equals(REPORTS) || top(path).equals(REPLACED);
    }

    private synchronized New stateOf(String id) {
        New state = mNew.get(id);
        return state != null || !id.startsWith(PENDING) ? state : New.CREATED;
    }

    private synchronized void setState(String id, New state) {
        if (id.startsWith(PENDING))
            mNew.put(id, state);
    }

    // The files whose earlier version is kept in replaced/ when a new one takes their place.
    private static boolean keepsOld(String path) {
        return path.indexOf('/') < 0 || top(path).equals("saves");
    }

    // ---- listing ----

    @Override
    public Cursor queryRoots(String[] projection) {
        MatrixCursor c = new MatrixCursor(projection != null ? projection : ROOT_COLUMNS);
        c.newRow()
                .add(Root.COLUMN_ROOT_ID, ROOT_ID)
                .add(Root.COLUMN_DOCUMENT_ID, ROOT_ID)
                .add(Root.COLUMN_TITLE, getContext().getApplicationInfo().loadLabel(getContext().getPackageManager()))
                .add(Root.COLUMN_ICON, getContext().getApplicationInfo().icon)
                .add(Root.COLUMN_FLAGS, Root.FLAG_LOCAL_ONLY | Root.FLAG_SUPPORTS_CREATE | Root.FLAG_SUPPORTS_IS_CHILD)
                .add(Root.COLUMN_AVAILABLE_BYTES, mBase.getUsableSpace());
        return c;
    }

    @Override
    public Cursor queryDocument(String id, String[] projection) throws FileNotFoundException {
        MatrixCursor c = new MatrixCursor(projection != null ? projection : DOCUMENT_COLUMNS);
        File f = file(id);
        boolean pending = stateOf(id) == New.CREATED;
        if (!pending && !f.exists() && !FOLDERS.contains(plain(id)))
            throw new FileNotFoundException("no such document");
        addRow(c, id, f, pending, !gameRuns());
        return c;
    }

    @Override
    public Cursor queryChildDocuments(String id, String[] projection, String sortOrder) throws FileNotFoundException {
        final boolean runs = gameRuns();
        MatrixCursor c = new MatrixCursor(projection != null ? projection : DOCUMENT_COLUMNS) {
            @Override
            public Bundle getExtras() {
                Bundle b = new Bundle();
                if (runs)
                    b.putString(DocumentsContract.EXTRA_INFO, runningText());
                return b;
            }
        };
        c.setNotificationUri(getContext().getContentResolver(),
                DocumentsContract.buildChildDocumentsUri(mAuthority, id));
        String path = plain(id);
        File dir = file(id);
        if (path.isEmpty()) {
            for (String name : FOLDERS)
                if (new File(dir, name).isDirectory() || !(name.equals(REPORTS) || name.equals(REPLACED)))
                    addRow(c, name, new File(dir, name), false, !runs);
            for (String name : FILES)
                if (new File(dir, name).isFile())
                    addRow(c, name, new File(dir, name), false, !runs);
            return c;
        }
        File[] files = dir.listFiles();
        if (files != null)
            for (File f : files)
                addRow(c, child(path, f.getName()), f, false, !runs);
        return c;
    }

    // A folder of the player's is listed before the game has made it, so there is always a place to copy to.
    private void addRow(MatrixCursor c, String id, File f, boolean pending, boolean writable) {
        String path = plain(id);
        boolean folder = !pending && (f.isDirectory() || FOLDERS.contains(path) || path.isEmpty());
        int flags = 0;
        if (writable) {
            if (!readOnly(path))
                flags |= folder ? Document.FLAG_DIR_SUPPORTS_CREATE : Document.FLAG_SUPPORTS_WRITE;
            if (!path.isEmpty() && !FOLDERS.contains(path))
                flags |= Document.FLAG_SUPPORTS_DELETE;
        }
        c.newRow()
                .add(Document.COLUMN_DOCUMENT_ID, id)
                .add(Document.COLUMN_DISPLAY_NAME, path.isEmpty()
                        ? getContext().getApplicationInfo().loadLabel(getContext().getPackageManager()) : f.getName())
                .add(Document.COLUMN_MIME_TYPE, folder ? Document.MIME_TYPE_DIR : mimeOf(f.getName()))
                .add(Document.COLUMN_FLAGS, flags)
                .add(Document.COLUMN_SIZE, folder ? null : (Object) (pending ? 0L : f.length()))
                .add(Document.COLUMN_LAST_MODIFIED, f.exists() ? (Object) f.lastModified() : null);
    }

    private static String mimeOf(String name) {
        String ext = name.substring(name.lastIndexOf('.') + 1).toLowerCase(Locale.ROOT);
        if (ext.equals("ini") || ext.equals("lua"))
            return "text/plain";
        String mime = MimeTypeMap.getSingleton().getMimeTypeFromExtension(ext);
        return mime != null ? mime : "application/octet-stream";
    }

    @Override
    public String getDocumentType(String id) throws FileNotFoundException {
        File f = file(id);
        return f.isDirectory() || FOLDERS.contains(plain(id)) ? Document.MIME_TYPE_DIR : mimeOf(f.getName());
    }

    @Override
    public boolean isChildDocument(String parent, String id) {
        String p = plain(parent), d = plain(id);
        return p.isEmpty() ? !d.isEmpty() : d.startsWith(p + "/");
    }

    // ---- changes ----

    // A save, a settings file or a records file takes the place of the one with its name, and a folder in saves/ joins
    // it; anything else gets a free name ("name (1).ext").
    @Override
    public String createDocument(String parent, String mime, String displayName) throws FileNotFoundException {
        String name = displayName.replace('/', '_').replace('\0', '_');
        if (name.isEmpty() || name.equals(".") || name.equals(".."))
            throw new FileNotFoundException("not a usable name");
        String path = child(plain(parent), name);
        if (readOnly(path))
            throw new FileNotFoundException("read-only folder");
        boolean folder = Document.MIME_TYPE_DIR.equals(mime);
        if (plain(parent).isEmpty() && !(folder ? FOLDERS : FILES).contains(name))
            throw new FileNotFoundException("not a file of the game: " + name);
        beginWrite();
        try {
            synchronized (this) {
                return createLocked(path, folder, plain(parent), name);
            }
        } finally {
            endWrite();
        }
    }

    private String createLocked(String path, boolean folder, String parent, String name) throws FileNotFoundException {
        File f = file(path);
        boolean joins = keepsOld(path) && (!f.exists() || f.isDirectory() == folder);
        if (!joins) {
            int dot = folder ? -1 : name.lastIndexOf('.');
            String stem = dot > 0 ? name.substring(0, dot) : name, ext = dot > 0 ? name.substring(dot) : "";
            for (int n = 1; f.exists() || mNew.get(PENDING + path) == New.CREATED; ++n) {
                path = child(parent, stem + " (" + n + ")" + ext);
                f = file(path);
            }
        }
        if (folder) {
            if (!f.isDirectory() && !f.mkdirs())
                throw new FileNotFoundException("cannot create " + name);
            changed(path);
            return path;
        }
        setState(PENDING + path, New.CREATED);
        return PENDING + path;
    }

    @Override
    public void deleteDocument(String id) throws FileNotFoundException {
        String path = plain(id);
        File f = file(id);
        if (id.startsWith(PENDING) && stateOf(id) != New.WRITTEN) {
            setState(id, New.DROPPED);
            revokeDocumentPermission(id);
            return;
        }
        if (path.isEmpty() || FOLDERS.contains(path))
            throw new FileNotFoundException("this cannot be deleted");
        beginWrite();
        try {
            deleteTree(f);
        } finally {
            endWrite();
        }
        if (f.exists())
            throw new FileNotFoundException("cannot delete " + f.getName());
        revokeDocumentPermission(id);
        changed(path);
    }

    @Override
    public ParcelFileDescriptor openDocument(String id, String mode, CancellationSignal signal)
            throws FileNotFoundException {
        final File f = file(id);
        if (mode.equals("r"))
            return ParcelFileDescriptor.open(f, ParcelFileDescriptor.MODE_READ_ONLY);
        final String path = plain(id);
        if (readOnly(path) || path.isEmpty() || f.isDirectory())
            throw new FileNotFoundException("read-only document");
        beginWrite();
        File temp = null;
        try {
            File dir = new File(mBase, INCOMING);
            dir.mkdirs();
            temp = File.createTempFile("file", null, dir);
            // "w" may keep the old bytes or not, by its contract; only "rw" and "wa" promise them.
            if (f.isFile() && mode.indexOf('t') < 0 && !mode.equals("w"))
                Files.copy(f.toPath(), temp.toPath(), StandardCopyOption.REPLACE_EXISTING);
            final File written = temp;
            return ParcelFileDescriptor.open(temp, ParcelFileDescriptor.parseMode(mode), mHandler,
                    e -> closed(id, path, f, written, e));
        } catch (IOException | RuntimeException e) {
            if (temp != null)
                temp.delete();
            endWrite();
            throw new FileNotFoundException("cannot write " + f.getName() + ": " + e.getMessage());
        }
    }

    // The writer has closed its descriptor. A detached one tells no more, but what it still writes lands in the same
    // file after the rename.
    private void closed(String id, String path, File f, File temp, IOException error) {
        try (FileLock unread = lockUnread()) {
            if (error != null && !(error instanceof ParcelFileDescriptor.FileDescriptorDetachedException))
                throw error;
            if (stateOf(id) == New.DROPPED)
                throw new IOException("deleted meanwhile");
            if (f.exists() && unread == null)
                throw new IOException("the game has started");
            File dir = f.getParentFile();
            if (!dir.isDirectory() && !dir.mkdirs())
                throw new IOException("no folder " + dir.getName());
            if (f.isFile() && keepsOld(path))
                keepOld(path, f);
            Files.move(temp.toPath(), f.toPath(), StandardCopyOption.REPLACE_EXISTING,
                    StandardCopyOption.ATOMIC_MOVE);
            setState(id, New.WRITTEN);
            Log.i(TAG, "files: " + path + " written, " + f.length() + " bytes");
        } catch (IOException e) {
            temp.delete();
            setState(id, New.DROPPED);
            Log.e(TAG, "files: " + path + " not written: " + e);
        } finally {
            endWrite();
            changed(path);
        }
    }

    // The old file, in the newest replaced/<time> folder unless that is over ten minutes old or has one of its name.
    private void keepOld(String path, File f) throws IOException {
        File base = new File(mBase, REPLACED);
        String[] names = base.list();
        File to = null;
        if (names != null && names.length > 0) {
            Arrays.sort(names);
            File last = new File(base, names[names.length - 1]);
            if (Math.abs(System.currentTimeMillis() - last.lastModified()) < 600000 && !new File(last, path).exists())
                to = last;
        }
        for (long t = System.currentTimeMillis(); to == null; t += 1000) {
            File next = new File(base, new SimpleDateFormat("yyyy-MM-dd HH.mm.ss", Locale.ROOT).format(new Date(t)));
            if (!new File(next, path).exists())
                to = next;
        }
        File kept = new File(to, path);
        kept.getParentFile().mkdirs();
        Files.copy(f.toPath(), kept.toPath(), StandardCopyOption.COPY_ATTRIBUTES);
        changed(REPLACED + "/" + to.getName());
    }

    private void changed(String path) {
        int slash = path.lastIndexOf('/');
        Uri list = DocumentsContract.buildChildDocumentsUri(mAuthority, slash < 0 ? ROOT_ID : path.substring(0, slash));
        getContext().getContentResolver().notifyChange(list, null, 0);
    }

    // File.delete does not follow a link, and only a real folder is entered.
    private static void deleteTree(File f) {
        if (Files.isDirectory(f.toPath(), java.nio.file.LinkOption.NOFOLLOW_LINKS)) {
            File[] children = f.listFiles();
            if (children != null)
                for (File c : children)
                    deleteTree(c);
        }
        f.delete();
    }
}
