package com.cylfox.awakeningofmono.memprobe;

import android.app.Activity;
import android.os.Bundle;
import android.util.Log;
import java.io.BufferedReader;
import java.io.File;
import java.io.InputStreamReader;

/* Mode B runs inside System.loadLibrary (JNI_OnLoad). With the extra "exec" = "1" the activity
 * also runs mode C: libmemprobe_exec.so exec'd from nativeLibraryDir, its stdout relayed to logcat. */
public class ProbeActivity extends Activity {
    private static final String TAG = "aom_memprobe";

    @Override
    protected void onCreate(Bundle b) {
        super.onCreate(b);
        System.loadLibrary("memprobe");
        if ("1".equals(getIntent().getStringExtra("exec"))) {
            runExecChild();
        }
        Log.i(TAG, "MP J DONE");
        finish();
    }

    private void runExecChild() {
        File exe = new File(getApplicationInfo().nativeLibraryDir, "libmemprobe_exec.so");
        Log.i(TAG, "MP J EXEC " + exe + " exists=" + exe.exists() + " canExecute=" + exe.canExecute());
        try {
            Process p = new ProcessBuilder(exe.getAbsolutePath(), "C").redirectErrorStream(true).start();
            BufferedReader r = new BufferedReader(new InputStreamReader(p.getInputStream()));
            String line;
            while ((line = r.readLine()) != null) {
                Log.i(TAG, line);
            }
            Log.i(TAG, "MP J EXEC_EXIT " + p.waitFor());
        } catch (Exception e) {
            Log.i(TAG, "MP J EXEC_ERROR " + e);
        }
    }
}
