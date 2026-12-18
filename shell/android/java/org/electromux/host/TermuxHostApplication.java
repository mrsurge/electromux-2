// Copyright (c) 2026 Electromux contributors.
// Use of this source code is governed by the MIT license in Electron's root LICENSE file.
package org.electromux.host;

import android.content.Context;
import android.os.Process;
import android.system.ErrnoException;
import android.system.Os;

import java.io.File;
import java.util.Arrays;
import org.chromium.base.Log;

/** Supplies the Termux home to the shared-UID runtime before native startup. */
public final class TermuxHostApplication extends HostApplication {
    @Override
    protected void attachBaseContext(Context context) {
        if (!Process.isIsolated()) {
            File home = new File("/data/data/com.termux/files/home");
            File bin = new File("/data/data/com.termux/files/usr/bin");
            try {
                if (Os.getenv("HOME") == null && home.isDirectory() && home.canWrite()
                        && Os.stat(home.getPath()).st_uid == Process.myUid()) {
                    Os.setenv("HOME", home.getPath(), false);
                }
                if (bin.isDirectory() && bin.canExecute()
                        && Os.stat(bin.getPath()).st_uid == Process.myUid()) {
                    String path = Os.getenv("PATH");
                    if (path == null || path.isEmpty()) {
                        Os.setenv("PATH", bin.getPath(), true);
                    } else if (!Arrays.asList(path.split(":", -1)).contains(bin.getPath())) {
                        Os.setenv("PATH", bin.getPath() + ":" + path, true);
                    }
                }
            } catch (ErrnoException error) {
                Log.w("Electromux", "Cannot initialize Termux environment", error);
            }
        }
        super.attachBaseContext(context);
    }
}
