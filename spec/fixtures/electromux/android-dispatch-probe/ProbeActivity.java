// Copyright (c) 2026 Electromux contributors.
// Use of this source code is governed by the MIT license in Electron's root LICENSE file.
// Dispatch/recycling adaptation: Copyright 2020 The Chromium Authors.
// Chromium portions are governed by CHROMIUM_LICENSE in this directory.
package org.electromux.dispatchprobe;

import android.app.Activity;
import android.app.AlertDialog;
import android.content.pm.ApplicationInfo;
import android.os.Bundle;
import android.os.Handler;
import android.os.Looper;
import android.os.Message;
import android.os.MessageQueue;
import android.os.SystemClock;
import android.util.Log;
import android.view.Choreographer;
import android.widget.Button;
import android.widget.LinearLayout;
import android.widget.TextView;
import java.lang.reflect.Field;
import java.lang.reflect.InvocationTargetException;
import java.lang.reflect.Method;
import org.json.JSONObject;

/** Isolated experiment: not a production dispatcher or Electron implementation. */
public final class ProbeActivity extends Activity {
    private final Handler handler = new Handler(Looper.getMainLooper());
    private TextView output;
    private Method next;
    private Field flags;
    private Field target;
    private boolean running;
    private boolean stopping;
    private int ticks;
    private int frames;
    private int dispatched;
    private AlertDialog dialog;
    private final Runnable heartbeat = new Runnable() {
        public void run() {
            if (!running) return;
            ticks++;
            handler.postDelayed(this, 10);
        }
    };
    private final Choreographer.FrameCallback frame = new Choreographer.FrameCallback() {
        public void doFrame(long time) {
            if (!running) return;
            frames++;
            Choreographer.getInstance().postFrameCallback(this);
        }
    };

    @Override public void onCreate(Bundle state) {
        super.onCreate(state);
        LinearLayout content = new LinearLayout(this);
        content.setOrientation(LinearLayout.VERTICAL);
        int padding = (int) (24 * getResources().getDisplayMetrics().density);
        content.setPadding(padding, padding * 2, padding, padding);
        Button run = new Button(this);
        run.setText("Run isolated dispatcher checks");
        run.setOnClickListener(view -> runChecks());
        output = new TextView(this);
        output.setText("Ready. Electromux is unaffected. No hidden-API exemptions.");
        content.addView(run); content.addView(output); setContentView(content);
        if (getIntent().getBooleanExtra("runTests", false)) handler.postDelayed(this::runChecks, 400);
    }

    private static void require(boolean value, String label) {
        if (!value) throw new IllegalStateException(label);
    }

    private void dispatchOne() throws Exception {
        Message message;
        try { message = (Message) next.invoke(Looper.myQueue()); }
        catch (InvocationTargetException error) {
            throw new IllegalStateException("MessageQueue.next failed", error.getCause());
        }
        require(message != null, "UI queue unexpectedly quit");
        try {
            // Exercise original Chromium reflection as well as public getTarget.
            require(target.get(message) == message.getTarget(), "target mismatch");
            if (message.getTarget() != null) message.getTarget().dispatchMessage(message);
            dispatched++;
        } finally {
            // Same in-use-bit operation as Chromium's test LooperUtils.
            flags.setInt(message, flags.getInt(message) & ~1);
            message.recycle();
        }
    }

    private void nestedUntil(boolean[] done) throws Exception {
        long deadline = SystemClock.uptimeMillis() + 2500;
        Runnable wake = () -> {};
        handler.postDelayed(wake, 2500);
        try {
            while (!done[0] && !stopping && SystemClock.uptimeMillis() < deadline) dispatchOne();
            require(done[0] && !stopping, "nested dispatch timed out or Activity stopped");
        } finally { handler.removeCallbacks(wake); }
    }

    private void runChecks() {
        if (running) return;
        running = true; stopping = false; ticks = 0; frames = 0; dispatched = 0;
        JSONObject report = new JSONObject();
        try {
            report.put("package", getPackageName());
            report.put("sdk", android.os.Build.VERSION.SDK_INT);
            report.put("targetSdk", getApplicationInfo().targetSdkVersion);
            report.put("debuggable", (getApplicationInfo().flags & ApplicationInfo.FLAG_DEBUGGABLE) != 0);
            next = MessageQueue.class.getDeclaredMethod("next"); next.setAccessible(true);
            target = Message.class.getDeclaredField("target"); target.setAccessible(true);
            flags = Message.class.getDeclaredField("flags"); flags.setAccessible(true);
            report.put("reflectionAccess", true);
            handler.post(heartbeat); Choreographer.getInstance().postFrameCallback(frame);
            for (int i = 0; i < 25; i++) {
                boolean[] done = {false};
                handler.postDelayed(() -> done[0] = true, 30);
                nestedUntil(done);
            }
            report.put("repeatedScopes", 25);
            boolean[] outer = {false}; boolean[] innerReturned = {false};
            handler.post(() -> {
                try {
                    boolean[] inner = {false};
                    handler.postDelayed(() -> inner[0] = true, 30);
                    nestedUntil(inner);
                    innerReturned[0] = true;
                    handler.postDelayed(() -> outer[0] = true, 30);
                } catch (Exception error) { throw new IllegalStateException(error); }
            });
            nestedUntil(outer);
            require(innerReturned[0], "nested scope did not return");
            report.put("nestedScopeExit", true);
            boolean[] selected = {false};
            dialog = new AlertDialog.Builder(this).setTitle("Dispatcher probe")
                    .setMessage("Automatic dismissal checks Java UI dispatch only.")
                    .setPositiveButton("OK", (d, which) -> selected[0] = true).create();
            dialog.show();
            handler.postDelayed(() -> {
                if (dialog != null) dialog.getButton(AlertDialog.BUTTON_POSITIVE).performClick();
            }, 250);
            nestedUntil(selected);
            report.put("programmaticDialogCompletion", true);
            require(ticks > 5 && frames > 2, "UI heartbeat/frame callbacks stalled");
            report.put("heartbeatTicks", ticks); report.put("frameCallbacks", frames);
            report.put("dispatchedMessages", dispatched);
            report.put("physicalInputTested", false);
            report.put("chromiumNativePumpTested", false);
            report.put("success", true);
        } catch (Throwable error) {
            try { report.put("success", false); report.put("error", Log.getStackTraceString(error)); }
            catch (Exception ignored) { /* JSONObject only contains ordinary values. */ }
        } finally {
            running = false; handler.removeCallbacks(heartbeat);
            Choreographer.getInstance().removeFrameCallback(frame);
            if (dialog != null) { dialog.dismiss(); dialog = null; }
        }
        // Verifies return to Android's original outer loop after scoped dispatch.
        handler.post(() -> {
            try { report.put("outerLoopResumed", true); } catch (Exception ignored) {}
            output.setText(report.toString());
            Log.i("ElectromuxDispatchProbe", "RESULT " + report);
        });
    }

    @Override public void onStop() {
        stopping = true;
        super.onStop();
    }
}
