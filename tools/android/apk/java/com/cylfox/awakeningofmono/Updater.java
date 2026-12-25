package com.cylfox.awakeningofmono;

import android.app.Activity;
import android.app.PendingIntent;
import android.content.BroadcastReceiver;
import android.content.Context;
import android.content.Intent;
import android.content.IntentSender;
import android.content.pm.PackageInstaller;
import android.net.Uri;
import android.os.Build;
import android.os.Handler;
import android.os.Looper;
import android.provider.Settings;
import android.util.Log;
import java.io.File;
import java.io.FileInputStream;
import java.io.IOException;
import java.io.InputStream;
import java.io.OutputStream;
import java.net.HttpURLConnection;
import java.net.URL;
import java.util.Arrays;
import java.util.concurrent.ArrayBlockingQueue;
import java.util.concurrent.TimeUnit;
import javax.net.ssl.SSLHandshakeException;
import javax.net.ssl.SSLPeerUnverifiedException;

// The Android half of the game's updater (update_backend.cpp, update_http_backend.cpp), called from its worker thread:
// one HTTPS request, the system's permission to install apps, and the system's installer.
public class Updater {
    private static final String TAG = "aom";
    // What the calls answer, as in update_backend.cpp.
    static final int WAITING = 0, DONE = 1, REFUSED = 2, NO_SPACE = 3, FAILED = 4;

    // Reads on a Java thread, so that a stop never has to wait for the network.
    public static class Transfer implements Runnable {
        private final ArrayBlockingQueue<byte[]> mPieces = new ArrayBlockingQueue<>(8);
        private final String mUrl, mAgent;
        private final int mConnectMs, mReadMs, mRedirects;
        private volatile HttpURLConnection mConnection;
        private volatile boolean mStopped, mEnded;
        private volatile int mResult = -1;

        Transfer(String url, String agent, int connectMs, int readMs, int redirects) {
            mUrl = url;
            mAgent = agent;
            mConnectMs = connectMs;
            mReadMs = readMs;
            mRedirects = redirects;
        }

        // The system follows a redirect itself only while the protocol stays the same, and so do we.
        private HttpURLConnection open() throws IOException {
            URL url = new URL(mUrl);
            for (int i = 0;; ++i) {
                HttpURLConnection c = (HttpURLConnection) url.openConnection();
                mConnection = c;
                c.setInstanceFollowRedirects(false);
                c.setConnectTimeout(mConnectMs);
                c.setReadTimeout(mReadMs);
                c.setUseCaches(false);
                c.setRequestProperty("User-Agent", mAgent);
                c.setRequestProperty("Accept-Encoding", "identity");
                int code = c.getResponseCode();
                String to = c.getHeaderField("Location");
                boolean redirect = code == 301 || code == 302 || code == 303 || code == 307 || code == 308;
                if (!redirect || to == null || i == mRedirects)
                    return c;
                URL next = new URL(url, to);
                c.disconnect();
                if (!next.getProtocol().equals(url.getProtocol()) || mStopped)
                    return c;
                url = next;
            }
        }

        @Override
        public void run() {
            try {
                HttpURLConnection c = open();
                int code = c.getResponseCode();
                if (code == 200) {
                    try (InputStream in = c.getInputStream()) {
                        byte[] buf = new byte[1 << 16];
                        for (int n; !mStopped && (n = in.read(buf)) >= 0;)
                            while (n > 0 && !mStopped && !mPieces.offer(Arrays.copyOf(buf, n), 50, TimeUnit.MILLISECONDS));
                    }
                }
                mResult = code;
            } catch (SSLHandshakeException | SSLPeerUnverifiedException e) {
                Log.e(TAG, "update: " + e);
                mResult = -2;
            } catch (Exception e) {
                if (!mStopped)
                    Log.e(TAG, "update: " + e);
                mResult = -1;
            } finally {
                HttpURLConnection c = mConnection;
                if (c != null)
                    c.disconnect();
                mEnded = true;
            }
        }

        // The next piece, an empty one when there is none within ms, null at the end.
        public byte[] next(int ms) throws InterruptedException {
            boolean ended = mEnded;
            byte[] piece = mPieces.poll(ended ? 0 : ms, TimeUnit.MILLISECONDS);
            return piece != null ? piece : ended ? null : new byte[0];
        }

        // After the end: the answer's status, -1 no connection, -2 a certificate that does not hold.
        public int result() {
            return mResult;
        }

        public void stop() {
            mStopped = true;
            HttpURLConnection c = mConnection;
            if (c != null)
                new Thread(c::disconnect).start();
        }
    }

    static Transfer open(String url, String agent, int connectMs, int readMs, int redirects) {
        Transfer t = new Transfer(url, agent, connectMs, readMs, redirects);
        new Thread(t, "update").start();
        return t;
    }

    static volatile int sPermission = WAITING;
    private static final int REQUEST = 0x4150;
    private static boolean sAsking;  // on the UI thread only
    private static volatile int sInstalled = WAITING;
    private static volatile int sSession = -1;

    static int allowed(Activity a) {
        return a.getPackageManager().canRequestPackageInstalls() ? DONE : REFUSED;
    }

    // DONE when the game may install apps already; else the system's page for it opens, and sPermission says what came
    // of it. Android may end the app when the player turns it on.
    static int askPermission(Activity a) {
        if (allowed(a) == DONE)
            return DONE;
        sPermission = WAITING;
        a.runOnUiThread(() -> {
            try {
                // For a result: the activity is singleInstance, so only that keeps the page in the game's own task, and
                // only from there may the game come back to the front.
                a.startActivityForResult(new Intent(Settings.ACTION_MANAGE_UNKNOWN_APP_SOURCES,
                        Uri.parse("package:" + a.getPackageName())), REQUEST);
                sAsking = true;
                returnWhenAllowed(a);
            } catch (RuntimeException e) {
                Log.e(TAG, "update: no page for the permission: " + e);
                sPermission = FAILED;
            }
        });
        return WAITING;
    }

    // A wide screen puts the front page of the settings under that page, and the way back would lead there.
    private static void returnWhenAllowed(Activity a) {
        new Handler(Looper.getMainLooper()).postDelayed(() -> {
            if (!sAsking || a.isDestroyed())
                return;
            if (allowed(a) == DONE)
                a.startActivity(new Intent(a, a.getClass())
                        .addFlags(Intent.FLAG_ACTIVITY_CLEAR_TOP | Intent.FLAG_ACTIVITY_SINGLE_TOP));
            else
                returnWhenAllowed(a);
        }, 500);
    }

    // The game is in front again, by the player's way back or by returnWhenAllowed.
    static void resumed(Activity a) {
        if (sAsking) {
            sAsking = false;
            sPermission = allowed(a);
        }
        // Left with Home, the installer's question stays open somewhere behind the game and gives no answer. A real
        // answer comes at about the same time as the game does.
        final int session = sSession;
        if (session >= 0 && sInstalled == WAITING)
            new Handler(Looper.getMainLooper()).postDelayed(() -> {
                if (session == sSession && sInstalled == WAITING)
                    sInstalled = REFUSED;
            }, 1500);
    }

    // Hands the APK to the system. WAITING: the player is being asked, and installed() says what came of it.
    static int install(Activity a, String path) {
        PackageInstaller installer = a.getPackageManager().getPackageInstaller();
        abandon(a);
        sInstalled = WAITING;
        try {
            File apk = new File(path);
            PackageInstaller.SessionParams p =
                    new PackageInstaller.SessionParams(PackageInstaller.SessionParams.MODE_FULL_INSTALL);
            // An APK of any other package is refused by the system.
            p.setAppPackageName(a.getPackageName());
            p.setSize(apk.length());
            sSession = installer.createSession(p);
            try (PackageInstaller.Session s = installer.openSession(sSession)) {
                try (InputStream in = new FileInputStream(apk); OutputStream out = s.openWrite("aom", 0, apk.length())) {
                    byte[] buf = new byte[1 << 20];
                    for (int n; (n = in.read(buf)) > 0;)
                        out.write(buf, 0, n);
                    s.fsync(out);
                }
                Intent back = new Intent(a, Receiver.class);
                // The system adds the result to the intent.
                int mutable = Build.VERSION.SDK_INT >= 31 ? PendingIntent.FLAG_MUTABLE : 0;
                IntentSender to = PendingIntent.getBroadcast(a, sSession, back,
                        PendingIntent.FLAG_UPDATE_CURRENT | mutable).getIntentSender();
                s.commit(to);
            }
            return WAITING;
        } catch (IOException | RuntimeException e) {
            Log.e(TAG, "update: " + e);
            abandon(a);
            return apkFits(a, path) ? FAILED : NO_SPACE;
        }
    }

    private static boolean apkFits(Activity a, String path) {
        return a.getFilesDir().getUsableSpace() > new File(path).length();
    }

    static int installed() {
        return sInstalled;
    }

    // Every session of the game, also one an earlier run left with its question open: the system keeps those for days,
    // each with its copy of the APK.
    static void abandon(Context c) {
        sSession = -1;
        PackageInstaller installer = c.getPackageManager().getPackageInstaller();
        for (PackageInstaller.SessionInfo s : installer.getMySessions()) {
            try {
                installer.abandonSession(s.getSessionId());
            } catch (RuntimeException e) {
                Log.i(TAG, "update: session " + s.getSessionId() + " is gone");
            }
        }
    }

    // Not exported: only the system, through the PendingIntent above, reaches it.
    public static class Receiver extends BroadcastReceiver {
        @Override
        public void onReceive(Context context, Intent intent) {
            int session = intent.getIntExtra(PackageInstaller.EXTRA_SESSION_ID, -1);
            if (session != sSession)
                return;
            int status = intent.getIntExtra(PackageInstaller.EXTRA_STATUS, PackageInstaller.STATUS_FAILURE);
            Log.i(TAG, "update: installer status " + status + " "
                    + intent.getStringExtra(PackageInstaller.EXTRA_STATUS_MESSAGE));
            switch (status) {
            case PackageInstaller.STATUS_PENDING_USER_ACTION:
                Intent ask = intent.getParcelableExtra(Intent.EXTRA_INTENT);
                Activity a = AomActivity.current();
                try {
                    // CLEAR_TASK: a question of an earlier session that is still open would come up in its place.
                    (a != null ? a : context).startActivity(ask.addFlags(
                            Intent.FLAG_ACTIVITY_NEW_TASK | Intent.FLAG_ACTIVITY_CLEAR_TASK));
                } catch (RuntimeException e) {
                    Log.e(TAG, "update: no installer: " + e);
                    sInstalled = FAILED;
                }
                break;
            case PackageInstaller.STATUS_SUCCESS:
                sInstalled = DONE;
                break;
            case PackageInstaller.STATUS_FAILURE_ABORTED:
                sInstalled = REFUSED;
                break;
            case PackageInstaller.STATUS_FAILURE_STORAGE:
                sInstalled = NO_SPACE;
                break;
            default:
                sInstalled = FAILED;
            }
        }
    }
}
