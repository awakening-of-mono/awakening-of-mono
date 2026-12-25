package com.cylfox.awakeningofmono;

import android.app.Activity;
import android.content.Intent;
import android.os.Bundle;
import android.os.Process;
import android.os.SystemClock;
import android.util.Log;
import java.io.File;

// Starts the game again for the Mods page's Restart Now (AomActivity.restartApp). It runs in a process of its own
// (AndroidManifest.xml): the game's process ends after its shutdown, and an activity it started itself would end with
// it. The game is started only once that process is gone, or Android would hand the start to the one still ending.
public class RestartActivity extends Activity {
    static final String OLD_PID = "old_pid";
    private static final long WAIT_MS = 10000;

    @Override
    protected void onCreate(Bundle savedInstanceState) {
        super.onCreate(savedInstanceState);
        final Bundle extras = new Bundle(getIntent().getExtras());
        final int pid = extras.getInt(OLD_PID);
        extras.remove(OLD_PID);
        new Thread(() -> {
            final File old = new File("/proc/" + pid);
            final long end = SystemClock.elapsedRealtime() + WAIT_MS;
            while (old.exists() && SystemClock.elapsedRealtime() < end)
                SystemClock.sleep(50);
            if (old.exists()) {
                Log.w("aom", "restart: the game's process is still there, ending it");
                Process.killProcess(pid);
                SystemClock.sleep(500);
            }
            runOnUiThread(() -> {
                Log.i("aom", "restart: starting the game");
                startActivity(new Intent(this, AomActivity.class).putExtras(extras)
                        .addFlags(Intent.FLAG_ACTIVITY_NEW_TASK | Intent.FLAG_ACTIVITY_CLEAR_TASK));
                finish();
            });
        }).start();
    }

    @Override
    protected void onDestroy() {
        super.onDestroy();
        Process.killProcess(Process.myPid());
    }
}
