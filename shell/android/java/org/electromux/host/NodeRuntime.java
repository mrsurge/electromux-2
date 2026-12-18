// Copyright (c) 2026 Electromux contributors.
// Use of this source code is governed by the MIT license in Electron's root LICENSE file.
package org.electromux.host;

import android.content.Context;
import org.chromium.base.Log;
import java.io.File;
import java.io.IOException;
import java.io.InputStream;
import java.lang.ref.WeakReference;
import java.nio.file.Files;
import java.nio.file.StandardCopyOption;
import org.json.JSONException;
import org.json.JSONObject;
import org.jni_zero.CalledByNative;
import org.jni_zero.JNINamespace;
import org.jni_zero.JniType;
import org.jni_zero.NativeMethods;

/** Browser-only runtime and fixed, bundled reference-demo connector. */
@JNINamespace("electromux")
final class NodeRuntime {
    private static WeakReference<ChromiumView> sDemoView = new WeakReference<>(null);
    static void bindDemoView(ChromiumView view) { sDemoView = new WeakReference<>(view); }
    static boolean hasDemo;
    static boolean start(Context context, String directory) {
        try {
            File demo = new File(directory, "host-demo");
            Files.createDirectories(demo.toPath());
            hasDemo = java.util.Arrays.asList(context.getAssets().list("")).contains("presentation_demo_main.cjs");
            String[] assets = hasDemo ? new String[]{"presentation_demo_main.cjs",
                    "eruda.js", "inspector-preload.cjs", "presentation_demo_preload.cjs", "presentation_demo_dialog.html",
                    "presentation_owner_preload.cjs", "window_shell_preload.cjs", "picker_demo.html",
                    "picker_demo_preload.cjs", "te2_file_picker.js"} : new String[]{"eruda.js", "inspector-preload.cjs"};
            for (String name : assets) {
                try (InputStream input = context.getAssets().open(name)) {
                    Files.copy(input, new File(demo, name).toPath(), StandardCopyOption.REPLACE_EXISTING);
                }
            }
        } catch (IOException error) {
            Log.e("NodeRuntime", "Cannot prepare bundled host demo", error);
            return false;
        }
        return NodeRuntimeJni.get().start(directory, hasDemo);
    }
    @CalledByNative
    private static boolean openNativePicker(int token) { return NativeFilePicker.open(token); }
    @CalledByNative
    private static void cancelNativePicker(int token) { NativeFilePicker.cancel(token); }
    static void nativePickerResult(int token, String json) {
        NodeRuntimeJni.get().nativePickerResult(token, json);
    }
    static boolean requestPresentationDemo(String name) {
        return NodeRuntimeJni.get().requestPresentationDemo(name);
    }
    @CalledByNative
    private static void presentationResult(@JniType("std::string") String json) {
        ChromiumView view = sDemoView.get();
        if (view == null || !view.isAttachedToWindow()
                || !"file:///android_asset/index.html".equals(view.getAwContents().getLastCommittedUrl())) return;
        try {
            String detail = new JSONObject(json).toString();
            view.getAwContents().evaluateJavaScript("window.dispatchEvent(new CustomEvent('electromux-presentation-result',{detail:"
                    + detail + "}))", null);
        } catch (JSONException error) { Log.w("NodeRuntime", "Invalid demo result", error); }
    }
    @NativeMethods
    interface Natives {
        void nativePickerResult(int token, @JniType("std::string") String json);
        boolean start(@JniType("std::string") String directory, boolean hasDemo);
        boolean requestPresentationDemo(@JniType("std::string") String name);
    }
}
