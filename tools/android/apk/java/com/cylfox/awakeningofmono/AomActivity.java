package com.cylfox.awakeningofmono;

import android.app.Activity;
import android.content.ActivityNotFoundException;
import android.content.ContentValues;
import android.content.Intent;
import android.content.res.AssetManager;
import android.database.Cursor;
import android.media.AudioAttributes;
import android.net.Uri;
import android.os.Build;
import android.os.Bundle;
import android.os.Environment;
import android.os.ParcelFileDescriptor;
import android.os.VibrationEffect;
import android.os.Vibrator;
import android.provider.MediaStore;
import android.provider.OpenableColumns;
import android.system.ErrnoException;
import android.system.Os;
import android.util.Log;
import android.view.Display;
import android.view.DisplayCutout;
import android.view.View;
import android.view.WindowInsets;
import android.view.WindowInsetsController;
import android.view.WindowManager;
import java.io.File;
import java.io.FileOutputStream;
import java.io.IOException;
import java.io.InputStream;
import java.io.OutputStream;
import java.nio.charset.StandardCharsets;
import java.nio.file.Files;
import java.util.HashSet;
import java.util.Set;
import org.libsdl.app.SDLActivity;

// SDLActivity with the game (SDL linked statically) as libmain.so. Intent extras configure a run as the environment
// does for the desktop exe: `am start --es AOM_X value` is a setenv before SDL_main, and the extra "args" (split on
// spaces) is argv. The game's assets/ ship inside the APK and are copied once per install into the app's storage,
// its working directory. pickDocument is the system picker of the first-start import and of Add from File on the Mods
// page, for texture packs and for fonts (file_picker_backend.cpp).
public class AomActivity extends SDLActivity {
    private static final String TAG = "aom";
    private static final int PICK_REQUEST = 0x414f;
    private static final Object sPickLock = new Object();
    private static boolean sPickDone;
    private static int sPickFd = -1;
    private static String sPickInfo = "0/";

    private String[] mArgs = new String[0];

    @Override
    protected void onCreate(Bundle savedInstanceState) {
        Bundle extras = getIntent().getExtras();
        if (extras != null) {
            for (String key : extras.keySet()) {
                String value = extras.getString(key);
                if (value == null)
                    continue;
                if (key.equals("args")) {
                    String a = value.trim();
                    mArgs = a.isEmpty() ? new String[0] : a.split("\\s+");
                } else if (key.startsWith("AOM_") || key.startsWith("SDL_")) {
                    try {
                        Os.setenv(key, value, true);
                    } catch (ErrnoException e) {
                        Log.e(TAG, "setenv " + key + ": " + e);
                    }
                }
            }
        }
        // Test hook (the manifest has no data intent filter, so only `am start -d URI --grant-read-uri-permission`
        // sets it): the first-start import reads that document through the picker's descriptor route, untapped.
        if (getIntent().getData() != null) {
            try (ParcelFileDescriptor p = getContentResolver().openFileDescriptor(getIntent().getData(), "r")) {
                if (p != null)
                    Os.setenv("AOM_IMPORT_TEST_IMAGE", "/proc/self/fd/" + p.detachFd(), true);
            } catch (Exception e) {
                Log.e(TAG, "import test: cannot open " + getIntent().getData() + ": " + e);
            }
        }
        super.onCreate(savedInstanceState);
        if (Build.VERSION.SDK_INT >= 30)
            getWindow().setDecorFitsSystemWindows(false);
    }

    @Override
    public void onWindowFocusChanged(boolean hasFocus) {
        super.onWindowFocusChanged(hasFocus);
        if (hasFocus)
            hideSystemBars();
    }

    // The status and navigation bars, hidden until the player swipes them in for a moment. The game's SDL window is not
    // a fullscreen one (main.cpp), so SDL does not change them after its onCreate.
    private void hideSystemBars() {
        if (Build.VERSION.SDK_INT >= 30) {
            WindowInsetsController c = getWindow().getInsetsController();
            c.setSystemBarsBehavior(WindowInsetsController.BEHAVIOR_SHOW_TRANSIENT_BARS_BY_SWIPE);
            c.hide(WindowInsets.Type.systemBars());
        } else {
            getWindow().getDecorView().setSystemUiVisibility(View.SYSTEM_UI_FLAG_FULLSCREEN
                    | View.SYSTEM_UI_FLAG_HIDE_NAVIGATION | View.SYSTEM_UI_FLAG_IMMERSIVE_STICKY
                    | View.SYSTEM_UI_FLAG_LAYOUT_FULLSCREEN | View.SYSTEM_UI_FLAG_LAYOUT_HIDE_NAVIGATION
                    | View.SYSTEM_UI_FLAG_LAYOUT_STABLE);
        }
    }

    @Override
    protected String[] getLibraries() {
        return new String[] {"main"};
    }

    // SDL asks for the arguments on its main thread just before SDL_main, so the asset copy runs there and not on the
    // UI thread.
    @Override
    protected String[] getArguments() {
        installAssets();
        copyReports();
        return mArgs;
    }

    // A crashing app can only write to its own storage, so the reports of earlier runs (crash_report_writer.cpp) are
    // copied to Download/Awakening of Mono at the next start. copied.txt keeps the names already done, so a copy the
    // player deleted does not come back. A freeze the game came out of is not copied.
    private void copyReports() {
        File[] reports = new File(getFilesDir(), "Reports").listFiles(
                (dir, name) -> name.matches("(crash|freeze)_[0-9_-]+\\.txt"));
        if (reports == null || reports.length == 0)
            return;
        File list = new File(getFilesDir(), "crash_reports/copied.txt");
        try {
            Set<String> done = new HashSet<>();
            if (list.isFile())
                done.addAll(Files.readAllLines(list.toPath()));
            for (File report : reports) {
                if (done.contains(report.getName()))
                    continue;
                byte[] text = Files.readAllBytes(report.toPath());
                if (new String(text, StandardCharsets.UTF_8).contains("\nState: freeze, recovered"))
                    continue;
                ContentValues v = new ContentValues();
                v.put(MediaStore.MediaColumns.DISPLAY_NAME, report.getName());
                v.put(MediaStore.MediaColumns.MIME_TYPE, "text/plain");
                v.put(MediaStore.MediaColumns.RELATIVE_PATH, Environment.DIRECTORY_DOWNLOADS + "/Awakening of Mono");
                Uri to = getContentResolver().insert(MediaStore.Downloads.EXTERNAL_CONTENT_URI, v);
                if (to == null)
                    throw new IOException("no Download entry");
                try (OutputStream out = getContentResolver().openOutputStream(to)) {
                    out.write(text);
                }
                try (OutputStream out = new FileOutputStream(list, true)) {
                    out.write((report.getName() + "\n").getBytes(StandardCharsets.UTF_8));
                }
                Log.i(TAG, "reports: " + report.getName() + " copied to Download");
            }
        } catch (Exception e) {
            Log.e(TAG, "reports: copy failed: " + e);
        }
    }

    // assets/ in the app's storage, replaced when the stamp (the install's update time) differs.
    private void installAssets() {
        File dest = new File(getFilesDir(), "assets");
        File stampFile = new File(dest, ".apk_stamp");
        String stamp;
        try {
            stamp = Long.toString(getPackageManager().getPackageInfo(getPackageName(), 0).lastUpdateTime);
        } catch (Exception e) {
            Log.e(TAG, "assets: no package info: " + e);
            return;
        }
        if (stamp.equals(readText(stampFile)))
            return;
        deleteTree(dest);
        AssetManager am = getAssets();
        long t0 = System.currentTimeMillis();
        int[] count = {0};
        try {
            copyAssetTree(am, "assets", dest, count);
            try (OutputStream out = new FileOutputStream(stampFile)) {
                out.write(stamp.getBytes(StandardCharsets.UTF_8));
            }
        } catch (IOException e) {
            Log.e(TAG, "assets: copy failed: " + e);
            return;
        }
        Log.i(TAG, "assets: " + count[0] + " files in " + (System.currentTimeMillis() - t0) + " ms");
    }

    private static void copyAssetTree(AssetManager am, String path, File dest, int[] count) throws IOException {
        String[] names = am.list(path);
        if (names == null || names.length == 0) {
            // A file (the asset manager lists a file as an empty folder).
            try (InputStream in = am.open(path); OutputStream out = new FileOutputStream(dest)) {
                byte[] buf = new byte[1 << 16];
                for (int n; (n = in.read(buf)) > 0;)
                    out.write(buf, 0, n);
            }
            ++count[0];
            return;
        }
        if (!dest.isDirectory() && !dest.mkdirs())
            throw new IOException("cannot create " + dest);
        for (String name : names)
            copyAssetTree(am, path + "/" + name, new File(dest, name), count);
    }

    private static String readText(File f) {
        try (InputStream in = new java.io.FileInputStream(f)) {
            byte[] buf = new byte[64];
            int n = in.read(buf);
            return n > 0 ? new String(buf, 0, n, StandardCharsets.UTF_8) : "";
        } catch (IOException e) {
            return "";
        }
    }

    private static void deleteTree(File f) {
        File[] children = f.listFiles();
        if (children != null)
            for (File c : children)
                deleteTree(c);
        f.delete();
    }

    // From a native thread: the system document picker; -> a read-only descriptor the caller owns, -1 (cancelled) or
    // -2 (chosen, but it could not be opened).
    public static int pickDocument() {
        final Activity a = mSingleton;
        if (a == null)
            return -1;
        synchronized (sPickLock) {
            sPickDone = false;
            sPickFd = -1;
        }
        a.runOnUiThread(() -> {
            Intent i = new Intent(Intent.ACTION_OPEN_DOCUMENT);
            i.addCategory(Intent.CATEGORY_OPENABLE);
            i.setType("*/*");
            try {
                a.startActivityForResult(i, PICK_REQUEST);
            } catch (ActivityNotFoundException e) {
                Log.e(TAG, "pick: no document picker: " + e);
                finishPick(-1);
            }
        });
        synchronized (sPickLock) {
            while (!sPickDone) {
                try {
                    sPickLock.wait();
                } catch (InterruptedException e) {
                    return -1;
                }
            }
            return sPickFd;
        }
    }

    // The last picked document's "<size>/<name>" in UTF-8, size 0 where its provider tells none.
    public static byte[] pickedInfo() {
        synchronized (sPickLock) {
            return sPickInfo.getBytes(StandardCharsets.UTF_8);
        }
    }

    private void readPickedInfo(Uri uri) {
        String name = "";
        long size = 0;
        String[] columns = {OpenableColumns.DISPLAY_NAME, OpenableColumns.SIZE};
        try (Cursor c = getContentResolver().query(uri, columns, null, null, null)) {
            if (c != null && c.moveToFirst()) {
                int n = c.getColumnIndex(OpenableColumns.DISPLAY_NAME), s = c.getColumnIndex(OpenableColumns.SIZE);
                if (n >= 0 && !c.isNull(n))
                    name = c.getString(n);
                if (s >= 0 && !c.isNull(s))
                    size = c.getLong(s);
            }
        } catch (Exception e) {
            Log.e(TAG, "pick: no name for " + uri + ": " + e);
        }
        synchronized (sPickLock) {
            sPickInfo = size + "/" + name;
        }
    }

    // From a native thread (android_perf_backend.h): the window's preferred display mode, the one at its size with the
    // refresh closest to hz (hz 0: the highest).
    public static void requestRefreshRate(final float hz) {
        final Activity a = mSingleton;
        if (a == null)
            return;
        a.runOnUiThread(() -> {
            Display d = a.getWindowManager().getDefaultDisplay();
            Display.Mode cur = d.getMode();
            Display.Mode best = null;
            for (Display.Mode m : d.getSupportedModes()) {
                if (m.getPhysicalWidth() != cur.getPhysicalWidth() || m.getPhysicalHeight() != cur.getPhysicalHeight())
                    continue;
                if (best == null || (hz <= 0 ? m.getRefreshRate() > best.getRefreshRate()
                                             : Math.abs(m.getRefreshRate() - hz) < Math.abs(best.getRefreshRate() - hz)))
                    best = m;
            }
            if (best == null)
                return;
            WindowManager.LayoutParams lp = a.getWindow().getAttributes();
            if (lp.preferredDisplayModeId == best.getModeId())
                return;
            lp.preferredDisplayModeId = best.getModeId();
            a.getWindow().setAttributes(lp);
            Log.i(TAG, "display: mode " + best.getModeId() + " (" + best.getRefreshRate() + " Hz) preferred");
        });
    }

    public static float displayRefreshRate() {
        final Activity a = mSingleton;
        return a == null ? 0.0f : a.getWindowManager().getDefaultDisplay().getRefreshRate();
    }

    // The phone's own motor (kernel/pad/touch_android_backend.h): the game's rumble at level 1..255 for ms, 0 to stop,
    // or with ms 0 the light tick of a touch on the on-screen controls. Filed as a game's vibration, so it obeys the
    // system's media vibration setting and not the one for touch feedback.
    public static boolean vibrate(int level, int ms) {
        final Activity a = mSingleton;
        final Vibrator v = a == null ? null : a.getSystemService(Vibrator.class);
        if (v == null || !v.hasVibrator())
            return false;
        if (level <= 0) {
            v.cancel();
            return true;
        }
        final int amplitude = v.hasAmplitudeControl() ? Math.min(level, 255) : VibrationEffect.DEFAULT_AMPLITUDE;
        final VibrationEffect e = ms > 0 ? VibrationEffect.createOneShot(ms, amplitude)
                                         : VibrationEffect.createPredefined(VibrationEffect.EFFECT_TICK);
        v.vibrate(e, new AudioAttributes.Builder().setUsage(AudioAttributes.USAGE_GAME).build());
        return true;
    }

    // From the game's thread, its shutdown done and its process about to end (android_shell_backend.h): RestartActivity
    // starts the game again with this run's extras. False: it could not be started.
    public static boolean restartApp() {
        final Activity a = mSingleton;
        if (a == null)
            return false;
        final Intent i = new Intent(a, RestartActivity.class);
        if (a.getIntent().getExtras() != null)
            i.putExtras(a.getIntent().getExtras());
        i.putExtra(RestartActivity.OLD_PID, android.os.Process.myPid());
        try {
            a.startActivity(i);
            return true;
        } catch (RuntimeException e) {
            Log.e(TAG, "restart: " + e);
            return false;
        }
    }

    // The window's left, top, right and bottom that a display cutout takes, in pixels.
    public static int[] safeInsets() {
        final Activity a = mSingleton;
        final WindowInsets w = a == null ? null : a.getWindow().getDecorView().getRootWindowInsets();
        final DisplayCutout c = w == null ? null : w.getDisplayCutout();
        return c == null ? new int[4]
                         : new int[] {c.getSafeInsetLeft(), c.getSafeInsetTop(), c.getSafeInsetRight(),
                                      c.getSafeInsetBottom()};
    }

    static Activity current() {
        return mSingleton;
    }

    // From the updater's native thread (update_backend.cpp, update_http_backend.cpp): see Updater.
    public static Updater.Transfer updateOpen(String url, String agent, int connectMs, int readMs, int redirects) {
        return Updater.open(url, agent, connectMs, readMs, redirects);
    }

    public static int updateAllowed() {
        final Activity a = mSingleton;
        return a == null ? Updater.FAILED : Updater.allowed(a);
    }

    public static int updateAskPermission() {
        final Activity a = mSingleton;
        return a == null ? Updater.FAILED : Updater.askPermission(a);
    }

    public static int updatePermission() {
        return Updater.sPermission;
    }

    public static int updateInstall(String path) {
        final Activity a = mSingleton;
        return a == null ? Updater.FAILED : Updater.install(a, path);
    }

    public static int updateInstalled() {
        return Updater.installed();
    }

    public static int updateAbandon() {
        final Activity a = mSingleton;
        if (a != null)
            Updater.abandon(a);
        return Updater.DONE;
    }

    private static void finishPick(int fd) {
        synchronized (sPickLock) {
            sPickFd = fd;
            sPickDone = true;
            sPickLock.notifyAll();
        }
    }

    @Override
    protected void onResume() {
        super.onResume();
        Updater.resumed(this);
    }

    @Override
    protected void onActivityResult(int requestCode, int resultCode, Intent data) {
        if (requestCode != PICK_REQUEST) {
            super.onActivityResult(requestCode, resultCode, data);
            return;
        }
        final Uri uri = resultCode == RESULT_OK && data != null ? data.getData() : null;
        if (uri == null) {
            Log.i(TAG, "pick: nothing");
            finishPick(-1);
            return;
        }
        // Not on the UI thread: a cloud provider may download the document before it answers.
        new Thread(() -> {
            int fd = -2;
            readPickedInfo(uri);
            try (ParcelFileDescriptor p = getContentResolver().openFileDescriptor(uri, "r")) {
                if (p != null)
                    fd = p.detachFd();
            } catch (Exception e) {
                Log.e(TAG, "pick: cannot open " + uri + ": " + e);
            }
            Log.i(TAG, "pick: " + (fd >= 0 ? "descriptor " + fd : "unreadable"));
            finishPick(fd);
        }).start();
    }
}
