// Copyright (c) 2026 Electromux contributors.
// Adapted from Chromium nested dispatch: Copyright 2013, 2020 The Chromium Authors.
// Chromium portions use the BSD license in shell/android/assets/CHROMIUM_DISPATCH_LICENSE.
// Use of this source code is governed by the MIT license in Electron's root LICENSE file.
package org.electromux.host;

import android.os.Handler;
import android.os.Looper;
import android.os.Message;
import android.os.MessageQueue;
import java.lang.reflect.Field;
import java.lang.reflect.Method;
import org.chromium.base.Log;
import org.chromium.base.ThreadUtils;
import org.jni_zero.CalledByNative;
import org.jni_zero.JNINamespace;
import org.jni_zero.NativeMethods;

@JNINamespace("electromux")
final class NestedUiDispatcher {
    // Match native pump work, which is not blocked by Java sync barriers.
    private static final Handler sHandler = Handler.createAsync(Looper.getMainLooper());
    private static Method sNext;
    private static Field sFlags;
    private static boolean sChecked;

    static void install() { NestedUiDispatcherJni.get().install(); }

    @CalledByNative
    private static boolean available() {
        ThreadUtils.assertOnUiThread();
        if (!sChecked) {
            sChecked = true;
            try {
                Method next = MessageQueue.class.getDeclaredMethod("next");
                Field flags = Message.class.getDeclaredField("flags");
                next.setAccessible(true); flags.setAccessible(true);
                sNext = next; sFlags = flags;
            } catch (ReflectiveOperationException | SecurityException error) {
                Log.w("NestedUiDispatcher", "Synchronous UI dispatch unavailable", error);
            }
        }
        return sNext != null && sFlags != null;
    }

    @CalledByNative
    private static boolean dispatchOne() {
        ThreadUtils.assertOnUiThread();
        if (!available()) return false;
        try {
            Message message = (Message) sNext.invoke(Looper.myQueue());
            if (message == null) return false;
            try {
                if (message.getTarget() != null) message.getTarget().dispatchMessage(message);
            } finally {
                sFlags.setInt(message, sFlags.getInt(message) & ~1);
                message.recycle();
            }
            return true;
        } catch (ReflectiveOperationException error) {
            Log.e("NestedUiDispatcher", "Cannot dispatch Java UI message", error);
            return false;
        }
    }

    @CalledByNative
    private static void scheduleWork() {
        sHandler.post(() -> NestedUiDispatcherJni.get().runWork());
    }
    @CalledByNative
    private static void wake() { sHandler.post(() -> {}); }

    @NativeMethods
    interface Natives {
        void install();
        void runWork();
    }
}
