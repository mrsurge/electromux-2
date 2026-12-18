// Copyright (c) 2026 Electromux contributors.
// Use of this source code is governed by the MIT license in Electron's root LICENSE file.
package org.electromux.host;

import android.content.Context;

import java.io.File;
import java.io.FileOutputStream;
import java.io.IOException;
import java.nio.charset.StandardCharsets;

import org.chromium.content_public.browser.WebContents;
import org.chromium.base.Log;
import org.jni_zero.JNINamespace;
import org.jni_zero.JniType;
import org.jni_zero.NativeMethods;

/** Opt-in native context ownership seam; no Electron Session API is emulated. */
@JNINamespace("electromux")
final class BrowserContextBridge {
    private static boolean sEnabled;

    static void installFactory() {
        sEnabled = BrowserContextBridgeJni.get().installFactory();
    }

    static void recordOwnership(Context context, WebContents contents) {
        if (!sEnabled) return;
        String report = BrowserContextBridgeJni.get().describe(contents);
        File target = new File(context.getFilesDir(), "context-ownership.json");
        try (FileOutputStream stream = new FileOutputStream(target)) {
            stream.write(report.getBytes(StandardCharsets.UTF_8));
        } catch (IOException error) {
            Log.e("ElectromuxContext", "Cannot record context ownership", error);
        }
    }

    @NativeMethods
    interface Natives {
        boolean installFactory();
        @JniType("std::string")
        String describe(@JniType("content::WebContents*") WebContents contents);
    }
}
