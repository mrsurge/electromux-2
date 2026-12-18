// Copyright (c) 2026 Electromux contributors. MIT license.
package org.electromux.host;

import android.app.Activity;
import android.animation.ValueAnimator;
import android.graphics.drawable.GradientDrawable;
import android.os.Bundle;
import android.os.Handler;
import android.os.Looper;
import android.os.SystemClock;
import android.view.View;
import android.view.WindowManager;
import android.widget.Button;
import android.widget.LinearLayout;
import java.io.File;
import java.io.FileOutputStream;
import java.nio.charset.StandardCharsets;
import java.util.ArrayList;
import java.util.function.Consumer;
import org.json.JSONArray;
import org.json.JSONObject;

/** Disposable real-View timing harness; not compiled into the Electromux APK. */
public final class NativeTransitionTestActivity extends Activity {
    private final Handler handler = new Handler(Looper.getMainLooper());
    private final JSONArray cases = new JSONArray();
    private final ArrayList<Runnable> tests = new ArrayList<>();
    private LinearLayout root;
    private Button button;
    private GradientDrawable shape;
    private NativeTransition controller;
    private float scale;
    private int current;
    private int paints;
    private int text;
    private int border;
    private boolean done;
    private boolean started;
    private int index;
    private static final int BLACK = 0xff000000;
    private static final int WHITE = 0xffffffff;

    @Override public void onCreate(Bundle saved) {
        super.onCreate(saved);
        getWindow().addFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON);
        root = new LinearLayout(this);
        root.setPadding(30, 80, 30, 30);
        button = new Button(this);
        button.setText("Measuring native color transitions");
        shape = new GradientDrawable();
        shape.setColor(BLACK);
        button.setBackground(shape);
        root.addView(button, new LinearLayout.LayoutParams(-1, 200));
        setContentView(root);
        controller = new NativeTransition(button);
        new File(getFilesDir(), "result.json").delete();
    }
    @Override public void onPostResume() {
        super.onPostResume();
        if (!started) { started = true; later(300, this::start); }
    }
    private static JSONObject json() { return new JSONObject(); }
    private static JSONObject put(JSONObject object, String key, Object value) {
        try { object.put(key, value); return object; }
        catch (Exception error) { throw new IllegalArgumentException(error); }
    }
    private void require(boolean condition, String message) {
        if (!condition) throw new AssertionError(message);
    }
    private void later(long delay, Runnable action) {
        handler.postDelayed(() -> { if (!done) guarded(action); }, delay);
    }
    private void guarded(Runnable action) {
        try { action.run(); } catch (Throwable error) { finishReport(error); }
    }
    private void start() {
        scale = ValueAnimator.getDurationScale();
        float expected = getIntent().getFloatExtra("scale", -1);
        require(Math.abs(scale - expected) < .001, "Framework scale " + scale + " != requested " + expected);
        require(button.isAttachedToWindow() && button.isShown(), "Harness View must be visible/attached");
        for (String easing : new String[]{"linear", "ease", "ease-in", "ease-out", "ease-in-out"})
            tests.add(() -> timing(easing, 600, 0));
        tests.add(() -> timing("linear", 500, 150));
        tests.add(this::radius);
        tests.add(this::shadow);
        tests.add(this::independent);
        tests.add(this::retarget);
        tests.add(() -> lifecycle("finish"));
        tests.add(() -> lifecycle("hide"));
        tests.add(() -> lifecycle("detach"));
        tests.add(this::rapid);
        tests.add(this::alpha);
        tests.add(this::instant);
        next();
    }
    private void next() {
        if (index == tests.size()) { finishReport(null); return; }
        later(70, tests.get(index++));
    }
    private JSONObject style(int color, int duration, int delay, String easing) {
        JSONObject timings = json();
        for (String property : new String[]{"color", "background-color", "border-color"})
            put(timings, property, put(put(put(json(), "duration", duration), "delay", delay), "easing", easing));
        return put(put(put(put(put(put(json(), "background", color), "color", color),
                "borderColor", color), "borderSolid", true), "borderWidth", 1), "transitions", timings);
    }
    private void paint(JSONObject frame) {
        current = (int) frame.optLong("background");
        text = (int) frame.optLong("color");
        border = (int) frame.optLong("borderColor");
        ++paints;
        button.setTextColor((int) frame.optLong("color"));
        NativeTransition.colors(shape, frame, getResources().getDisplayMetrics().density);
    }
    private void seed(int color) {
        controller.finish();
        controller.move(style(color, 0, 0, "linear"), shape, color, this::paint);
        require(current == color && shape.getColor().getDefaultColor() == color, "Initial state not applied");
        paints = 0;
    }
    private void move(JSONObject target, Consumer<JSONObject> painter) {
        controller.move(target, shape, (int) target.optLong("color"), frame -> { paint(frame); painter.accept(frame); });
    }
    private void record(String name, JSONObject details) { cases.put(put(details, "name", name)); next(); }
    private void shadow() {
        seed(BLACK);
        JSONObject shadow = put(put(put(put(put(json(), "color", BLACK), "x", -4), "y", 8),
                "blur", 6), "spread", 2);
        JSONObject timing = put(put(json(), "duration", 300), "easing", "linear");
        JSONObject target = put(put(json(), "shadow", shadow), "transitions", put(json(), "box-shadow", timing));
        boolean[] intermediate = {false};
        move(target, frame -> {
            JSONObject current = frame.optJSONObject("shadow");
            double y = current.optDouble("y");
            if (y > 0 && y < 8) {
                int alpha = (int) current.optLong("color") >>> 24;
                require(Math.abs(current.optDouble("x") + y / 2) < .001
                        && Math.abs(current.optDouble("blur") - y * .75) < .001
                        && Math.abs(current.optDouble("spread") - y / 4) < .001
                        && Math.abs(alpha - 255 * y / 8) <= 1, "Shadow channels diverged");
                intermediate[0] = true;
            }
        });
        later(Math.round(300 * scale) + 250, () -> {
            require(intermediate[0] == (scale > 0), "Incorrect shadow animation scale");
            record("box-shadow", put(json(), "intermediate", intermediate[0]));
        });
    }
    private void radius() {
        float density = getResources().getDisplayMetrics().density;
        controller.move(put(json(), "radius", 1.5), shape, BLACK, this::paint);
        JSONObject timing = put(put(json(), "duration", 300), "easing", "linear");
        JSONObject target = put(put(json(), "radius", 13.5), "transitions", put(json(), "border-radius", timing));
        boolean[] intermediate = {false};
        move(target, frame -> {
            float painted = shape.getCornerRadius() / density;
            intermediate[0] |= painted > 1.51f && painted < 13.49f;
        });
        later(Math.round(300 * scale) + 250, () -> {
            require(Math.abs(shape.getCornerRadius() / density - 13.5f) < .01f, "Wrong final corner radius");
            require(intermediate[0] == (scale > 0), "Wrong intermediate corner radius");
            record("border-radius", put(json(), "intermediate", intermediate[0]));
        });
    }
    private void timing(String easing, int duration, int delay) {
        seed(BLACK);
        ArrayList<long[]> frames = new ArrayList<>();
        long start = SystemClock.uptimeMillis();
        move(style(WHITE, duration, delay, easing), frame -> {
            frames.add(new long[]{SystemClock.uptimeMillis() - start, current & 255, text & 255, border & 255});
        });
        long expected = Math.round((duration + delay) * scale);
        later(expected + 280, () -> {
            require(current == WHITE && text == WHITE && border == WHITE, "Transition did not reach target: " + easing);
            long end = frames.stream().filter(f -> f[1] == 255).mapToLong(f -> f[0]).findFirst().orElse(-1);
            JSONObject result = put(put(put(json(), "expectedMs", expected), "completedMs", end), "frameCallbacks", frames.size());
            if (scale == 0) {
                require(frames.size() == 1 && end <= 50, "Disabled animations did not snap");
            } else {
                require(frames.stream().anyMatch(f -> f[1] > 0 && f[1] < 255), "No intermediate colors");
                require(end >= expected - 70 && end <= expected + 230, "Duration out of tolerance: " + end + " expected " + expected);
                long middle = Math.round((delay + duration * .5) * scale);
                long[] near = frames.stream().min((a,b) -> Long.compare(Math.abs(a[0]-middle),Math.abs(b[0]-middle))).get();
                int midpoint = easing.equals("ease") ? 205 : easing.equals("ease-in") ? 80 : easing.equals("ease-out") ? 175 : 128;
                require(Math.abs(near[1] - midpoint) <= 30, "Wrong easing midpoint " + easing + ": " + near[1]);
                if (delay > 0) require(frames.stream().noneMatch(f -> f[0] < delay * scale - 25 && f[1] != 0), "Delay skipped");
                put(result, "midpointColorByte", near[1]);
                put(result, "midpointTimeMs", near[0]);
            }
            JSONObject channels = json();
            for (int channel = 1; channel <= 3; ++channel) {
                final int slot = channel;
                long completed = frames.stream().filter(f -> f[slot] == 255).mapToLong(f -> f[0]).findFirst().orElse(-1);
                if (scale > 0) {
                    require(frames.stream().anyMatch(f -> f[slot] > 0 && f[slot] < 255), "Missing intermediate channel " + channel);
                    require(completed >= expected - 70 && completed <= expected + 230, "Wrong channel duration " + channel);
                    long middle = Math.round((delay + duration * .5) * scale);
                    long[] near = frames.stream().min((a,b) -> Long.compare(Math.abs(a[0]-middle),Math.abs(b[0]-middle))).get();
                    int midpoint = easing.equals("ease") ? 205 : easing.equals("ease-in") ? 80 : easing.equals("ease-out") ? 175 : 128;
                    require(Math.abs(near[slot] - midpoint) <= 30, "Wrong channel easing " + channel);
                    if (delay > 0) require(frames.stream().noneMatch(f -> f[0] < delay * scale - 25 && f[slot] != 0), "Channel delay skipped " + channel);
                } else require(completed <= 50, "Disabled channel did not snap " + channel);
                put(channels, channel == 1 ? "background" : channel == 2 ? "color" : "borderColor", completed);
            }
            put(result, "channelCompletionMs", channels);
            JSONArray samples = new JSONArray();
            for (long[] frame : frames) samples.put(new JSONArray().put(frame[0]).put(frame[1]).put(frame[2]).put(frame[3]));
            put(result, "samples", samples);
            record("timing-" + easing + "-delay-" + delay, result);
        });
    }
    private void independent() {
        seed(BLACK);
        JSONObject value = style(WHITE, 500, 100, "linear");
        JSONObject timings = value.optJSONObject("transitions");
        put(timings, "color", put(put(put(json(), "duration", 200), "delay", 0), "easing", "linear"));
        put(timings, "border-color", put(put(put(json(), "duration", 350), "delay", 50), "easing", "linear"));
        ArrayList<long[]> frames = new ArrayList<>();
        long start = SystemClock.uptimeMillis();
        move(value, frame -> frames.add(new long[]{SystemClock.uptimeMillis()-start, current & 255, text & 255, border & 255}));
        later(Math.round(600 * scale) + 280, () -> {
            require(current == WHITE && text == WHITE && border == WHITE, "Independent properties did not finish");
            long[] durations = {0, 600, 200, 400};
            JSONObject result = json();
            for (int channel = 1; channel <= 3; ++channel) {
                final int slot = channel;
                long end = frames.stream().filter(f -> f[slot] == 255).mapToLong(f -> f[0]).findFirst().orElse(-1);
                long expected = Math.round(durations[channel] * scale);
                require(end >= expected - 70 && end <= expected + 180, "Independent duration wrong " + channel + ": " + end);
                put(result, channel == 1 ? "backgroundMs" : channel == 2 ? "textMs" : "borderMs", end);
            }
            record("independent-property-durations-delays", result);
        });
    }
    private void retarget() {
        seed(BLACK);
        final int[] retired = {0};
        move(style(WHITE, 600, 0, "linear"), frame -> retired[0]++);
        later(Math.round(200 * Math.max(scale, 1)), () -> {
            int before = current;
            if (scale > 0) require(before != BLACK && before != WHITE, "Retarget did not interrupt");
            int old = retired[0];
            move(style(BLACK, 400, 0, "linear"), frame -> {});
            require(current == (scale == 0 ? BLACK : before), "Retarget jumped away from displayed color");
            later(Math.round(400 * scale) + 250, () -> {
                require(current == BLACK && retired[0] == old, "Retired transition callback escaped");
                record("retarget-from-displayed", put(json(), "retargetColor", before));
            });
        });
    }
    private void lifecycle(String kind) {
        seed(BLACK);
        move(style(WHITE, 600, 0, "linear"), frame -> {});
        later(Math.round(120 * Math.max(scale, 1)), () -> {
            if (kind.equals("finish")) controller.finish();
            else if (kind.equals("hide")) button.setVisibility(View.GONE);
            else root.removeView(button);
            later(100, () -> {
                require(current == WHITE, kind + " did not finish at target");
                int count = paints;
                later(Math.round(600 * scale) + 120, () -> {
                    require(paints == count, kind + " left active callbacks");
                    // A hidden/unattached target must snap synchronously as well.
                    if (!kind.equals("finish")) {
                        move(style(BLACK, 600, 0, "linear"), frame -> {});
                        require(current == BLACK, kind + " move did not snap");
                    }
                    if (button.getParent() == null) root.addView(button);
                    button.setVisibility(View.VISIBLE);
                    record("lifecycle-" + kind, put(json(), "callbacksAfterSettling", count));
                });
            });
        });
    }
    private void rapid() { seed(BLACK); burst(0); }
    private void burst(int count) {
        int before = current;
        int target = count % 2 == 0 ? WHITE : BLACK;
        move(style(target, 300, 0, "linear"), frame -> {});
        require(current == (scale == 0 ? target : before), "Rapid retarget jumped");
        if (count < 9) later(Math.round(35 * Math.max(1, scale)), () -> burst(count + 1));
        else later(Math.round(300 * scale) + 200, () -> {
            require(current == BLACK, "Rapid transitions ended at stale target");
            record("rapid-ten-retargets", json());
        });
    }
    private void alpha() {
        seed(0);
        final int[] intermediate = {0};
        move(style(0xff00ff00, 400, 0, "linear"), frame -> {
            int a = current >>> 24;
            if (a > 0 && a < 255) {
                require((current & 0x00ffffff) == 0x0000ff00, "Transparent endpoint darkened green");
                ++intermediate[0];
            }
        });
        later(Math.round(400 * scale) + 200, () -> {
            require(current == 0xff00ff00 && (scale == 0 || intermediate[0] > 0), "Alpha interpolation incomplete");
            record("premultiplied-alpha", put(json(), "intermediateFrames", intermediate[0]));
        });
    }
    private void instant() {
        seed(BLACK);
        move(style(WHITE, 0, 0, "ease"), frame -> {});
        require(current == WHITE && paints == 1, "Zero duration did not snap");
        record("zero-duration", json());
    }
    private void finishReport(Throwable failure) {
        if (done) return;
        done = true;
        handler.removeCallbacksAndMessages(null);
        controller.finish();
        JSONObject result = put(put(put(json(), "success", failure == null), "frameworkScale", scale), "cases", cases);
        if (failure != null) {
            put(result, "error", failure.toString());
            put(result, "stack", android.util.Log.getStackTraceString(failure));
        }
        try (FileOutputStream file = new FileOutputStream(new File(getFilesDir(), "result.json"))) {
            file.write(result.toString(2).getBytes(StandardCharsets.UTF_8));
        } catch (Exception error) { android.util.Log.e("TransitionTests", "Cannot write results", error); }
        button.setText(failure == null ? "Transition tests passed" : "Transition test failed: " + failure);
        // Remain visible until the external runner captures the result and stops us.
    }
}
