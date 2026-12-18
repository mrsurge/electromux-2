// Copyright (c) 2026 Electromux contributors. MIT license.
package org.electromux.host;

import android.animation.ValueAnimator;
import android.graphics.drawable.Drawable;
import android.graphics.drawable.GradientDrawable;
import android.graphics.drawable.RippleDrawable;
import android.view.View;
import android.view.animation.LinearInterpolator;
import android.view.animation.PathInterpolator;
import java.util.ArrayList;
import java.util.function.Consumer;
import org.json.JSONException;
import org.json.JSONObject;

/** Per-view color transitions. No layout, input or Electron identity ownership. */
final class NativeTransition implements View.OnAttachStateChangeListener {
    private final View view;
    private final ArrayList<ValueAnimator> running = new ArrayList<>();
    private JSONObject displayed;
    private JSONObject target;
    private Consumer<JSONObject> paint;
    private int generation;

    NativeTransition(View view) { this.view = view; view.addOnAttachStateChangeListener(this); }

    private static JSONObject copy(JSONObject value) {
        try { return new JSONObject(value.toString()); }
        catch (JSONException invalid) { throw new IllegalArgumentException(invalid); }
    }
    private static void put(JSONObject value, String key, double number) {
        try { value.put(key, number); }
        catch (JSONException invalid) { throw new IllegalArgumentException(invalid); }
    }
    // Premultiplied sRGB prevents a transparent endpoint introducing a dark fringe.
    private static int mix(int start, int end, float fraction) {
        float a = (start >>> 24) / 255f;
        float b = (end >>> 24) / 255f;
        float alpha = a + (b - a) * fraction;
        int result = Math.round(alpha * 255) << 24;
        for (int shift = 0; shift <= 16; shift += 8) {
            float x = ((start >>> shift) & 255) * a;
            float y = ((end >>> shift) & 255) * b;
            result |= (alpha == 0 ? 0 : Math.round((x + (y - x) * fraction) / alpha)) << shift;
        }
        return result;
    }
    private static JSONObject shadowEndpoint(JSONObject style) {
        JSONObject shadow = style.optJSONObject("shadow");
        JSONObject result = shadow == null || shadow.optBoolean("none") ? new JSONObject() : copy(shadow);
        put(result, "color", result.length() == 0 ? 0 : (int) result.optLong("color", style.optLong("color")));
        return result;
    }
    private static JSONObject shadowFrame(JSONObject start, JSONObject end, float fraction) {
        JSONObject frame = new JSONObject();
        for (String component : new String[]{"x", "y", "blur", "spread"}) {
            double from = start.optDouble(component, 0);
            put(frame, component, from + (end.optDouble(component, 0) - from) * fraction);
        }
        put(frame, "color", mix((int) start.optLong("color"), (int) end.optLong("color"), fraction));
        return frame;
    }
    void move(JSONObject value, Drawable background, int textColor, Consumer<JSONObject> painter) {
        JSONObject previous = displayed;
        cancel();
        target = copy(value);
        put(target, "color", textColor);
        GradientDrawable shape = shape(background);
        if (shape != null) {
            if (!target.has("background") && shape.getColor() != null)
                put(target, "background", shape.getColor().getDefaultColor());
        }
        displayed = copy(target);
        paint = painter;
        JSONObject transitions = value.optJSONObject("transitions");
        if (previous != null && transitions != null && view.isAttachedToWindow()
                && view.isShown() && ValueAnimator.areAnimatorsEnabled()) {
            final int token = generation;
            JSONObject shadowTiming = transitions.optJSONObject("box-shadow");
            if (shadowTiming != null && (previous.has("shadow") || target.has("shadow"))) {
                JSONObject from = shadowEndpoint(previous);
                JSONObject to = shadowEndpoint(target);
                long duration = Math.round(shadowTiming.optDouble("duration"));
                if (duration > 0 && !from.toString().equals(to.toString())) {
                    setShadow(displayed, shadowFrame(from, to, 0));
                    ValueAnimator animator = animator(shadowTiming, duration);
                    animator.addUpdateListener(update -> {
                        if (token != generation) return;
                        if (!view.isShown()) { finish(); return; }
                        setShadow(displayed, shadowFrame(from, to, (float) update.getAnimatedValue()));
                        paint.accept(displayed);
                    });
                    running.add(animator);
                }
            }
            for (String property : new String[]{"color", "background-color", "border-color", "border-radius"}) {
                boolean radius = property.equals("border-radius");
                String key = radius ? "radius" : property.equals("background-color") ? "background"
                        : property.equals("border-color") ? "borderColor" : "color";
                JSONObject timing = transitions.optJSONObject(property);
                if (timing == null || !previous.has(key) || !target.has(key)) continue;
                final double start = previous.optDouble(key);
                final double end = target.optDouble(key);
                long duration = Math.round(timing.optDouble("duration"));
                if (start == end || duration <= 0) continue;
                put(displayed, key, start);
                ValueAnimator animator = animator(timing, duration);
                animator.addUpdateListener(update -> {
                    if (token != generation) return;
                    if (!view.isShown()) { finish(); return; }
                    float fraction = (float) update.getAnimatedValue();
                    put(displayed, key, radius ? start + (end - start) * fraction
                            : mix((int) (long) start, (int) (long) end, fraction));
                    paint.accept(displayed);
                });
                running.add(animator);
            }
        }
        painter.accept(displayed);
        final int token = generation;
        for (ValueAnimator animator : new ArrayList<>(running)) {
            if (token != generation) break;
            animator.start();
        }
    }
    private static void setShadow(JSONObject style, JSONObject shadow) {
        try { style.put("shadow", shadow); }
        catch (JSONException invalid) { throw new IllegalArgumentException(invalid); }
    }
    private static ValueAnimator animator(JSONObject timing, long duration) {
        ValueAnimator animator = ValueAnimator.ofFloat(0, 1);
        animator.setDuration(duration); // Framework applies its duration scale exactly once.
        animator.setStartDelay(Math.round(timing.optDouble("delay")));
        switch (timing.optString("easing", "ease")) {
            case "linear": animator.setInterpolator(new LinearInterpolator()); break;
            case "ease-in": animator.setInterpolator(new PathInterpolator(.42f, 0, 1, 1)); break;
            case "ease-out": animator.setInterpolator(new PathInterpolator(0, 0, .58f, 1)); break;
            case "ease-in-out": animator.setInterpolator(new PathInterpolator(.42f, 0, .58f, 1)); break;
            default: animator.setInterpolator(new PathInterpolator(.25f, .1f, .25f, 1)); break;
        }
        return animator;
    }
    private void cancel() {
        ++generation;
        for (ValueAnimator animator : running) { animator.removeAllUpdateListeners(); animator.cancel(); }
        running.clear();
    }
    void finish() {
        cancel();
        if (target != null) { displayed = copy(target); if (paint != null) paint.accept(displayed); }
    }
    @Override public void onViewAttachedToWindow(View attached) {}
    @Override public void onViewDetachedFromWindow(View detached) { finish(); }

    private static GradientDrawable shape(Drawable background) {
        if (background instanceof RippleDrawable) {
            RippleDrawable ripple = (RippleDrawable) background;
            for (int i = 0; i < ripple.getNumberOfLayers(); ++i) {
                // A ripple may have no layers, or only a clipping mask. Neither
                // is a recolorable surface, and the mask must stay untouched.
                if (ripple.getId(i) == android.R.id.mask) continue;
                Drawable content = ripple.getDrawable(i);
                if (content instanceof GradientDrawable) return (GradientDrawable) content;
            }
            return null;
        }
        return background instanceof GradientDrawable ? (GradientDrawable) background : null;
    }

    /** Paints the current frame on the existing shape, preserving its ripple and layout. */
    static void colors(Drawable background, JSONObject style, float density) {
        GradientDrawable shape = shape(background);
        if (shape == null) return;
        if (style.has("radius")) shape.setCornerRadius((float) style.optDouble("radius") * density);
        if (style.has("background")) shape.setColor((int) style.optLong("background"));
        if (style.optBoolean("borderSolid") && style.has("borderColor")) shape.setStroke(
                Math.round((float) style.optDouble("borderWidth") * density), (int) style.optLong("borderColor"));
    }
}
