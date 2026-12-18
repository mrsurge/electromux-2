package org.electromux.consumer;

import android.content.Context;
import android.util.AtomicFile;
import java.io.File;
import java.io.FileOutputStream;
import java.io.IOException;
import java.io.InputStream;
import org.chromium.base.CommandLine;
import org.electromux.host.HostApplication;

/** Consumer-owned initialization for the small TE2 shell qualification app. */
public final class ShellApplication extends HostApplication {
    private boolean checkedSeed;

    @Override protected void attachBaseContext(Context context) {
        super.attachBaseContext(context);
        if (getProcessName().equals(getPackageName())) {
            CommandLine.getInstance().appendSwitchWithValue("electromux-desktop-scheme", "te2-desktop");
        }
    }

    @Override public void ensureBrowserStarted() {
        if (!checkedSeed) {
            seedArchiveIfMissing();
            checkedSeed = true;
        }
        super.ensureBrowserStarted();
    }

    private void seedArchiveIfMissing() {
        File directory = new File(getFilesDir(), "node-runtime/resources");
        File target = new File(directory, "app.asar");
        if (target.isFile()) return;
        AtomicFile archive = new AtomicFile(target);
        FileOutputStream output = null;
        try (InputStream input = getAssets().open("app.asar")) {
            output = archive.startWrite();
            byte[] buffer = new byte[32768];
            int count;
            while ((count = input.read(buffer)) != -1) output.write(buffer, 0, count);
            archive.finishWrite(output);
        } catch (IOException e) {
            if (output != null) archive.failWrite(output);
            throw new IllegalStateException("Cannot seed the TE2 shell archive", e);
        }
    }
}
