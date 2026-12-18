// Copyright (c) 2026 Electromux contributors. MIT license.
package org.electromux.host;

import android.content.Context;
import android.content.res.Configuration;
import android.content.res.ColorStateList;
import android.content.res.TypedArray;
import android.graphics.Canvas;
import android.graphics.ColorFilter;
import android.graphics.Rect;
import android.graphics.drawable.Drawable;
import android.graphics.drawable.GradientDrawable;
import android.graphics.drawable.RippleDrawable;
import android.view.View;
import android.widget.TextView;
import org.json.JSONArray;
import org.json.JSONException;
import org.json.JSONObject;

/** Typed native menu styling. Menu sessions, commands and keyboard policy stay elsewhere. */
final class NativeMenuStyle {
    private NativeMenuStyle() {}
    static JSONArray states(Context context, JSONObject variants) {
        if (variants == null) return null;
        boolean dark = (context.getResources().getConfiguration().uiMode
                & Configuration.UI_MODE_NIGHT_MASK) == Configuration.UI_MODE_NIGHT_YES;
        return variants.optJSONArray(dark ? "dark" : "light");
    }
    static JSONObject normal(Context context, JSONObject variants) {
        JSONArray values = states(context, variants);
        return values == null ? null : values.optJSONObject(0);
    }
    static Rect margins(Context context, JSONObject style) {
        JSONArray values = style == null ? null : style.optJSONArray("margin");
        if (values == null) return new Rect();
        float density = context.getResources().getDisplayMetrics().density;
        return new Rect(Math.round((float) values.optDouble(3) * density), Math.round((float) values.optDouble(0) * density),
                Math.round((float) values.optDouble(1) * density), Math.round((float) values.optDouble(2) * density));
    }
    private static JSONObject text(JSONObject style) {
        JSONObject result = new JSONObject();
        if (style == null) return result;
        try {
            for (String key : new String[]{"color", "fontSize", "fontWeight"})
                if (style.has(key)) result.put(key, style.get(key));
        } catch (JSONException invalid) { throw new IllegalArgumentException(invalid); }
        return result;
    }
    static void inheritText(TextView view, JSONObject parent) { NativeStyle.applyPart(view, text(parent)); }

    static Drawable background(Context context, JSONObject style, Drawable fallback, boolean ripple) {
        if (style == null || !(style.has("background") || style.has("radius") || style.has("borderWidth")
                || style.has("borderColor") || style.has("borderSolid"))) return fallback;
        float density = context.getResources().getDisplayMetrics().density;
        GradientDrawable shape = new GradientDrawable();
        int background = 0;
        if (!ripple) {
            TypedArray colors = context.obtainStyledAttributes(new int[]{android.R.attr.colorBackground});
            try { background = colors.getColor(0, 0xfffafafa); } finally { colors.recycle(); }
        }
        shape.setColor((int) style.optLong("background", background));
        shape.setCornerRadius((float) style.optDouble("radius", 0) * density);
        if (style.optBoolean("borderSolid")) shape.setStroke(
                Math.round((float) style.optDouble("borderWidth") * density),
                (int) style.optLong("borderColor", style.optLong("color", 0xff808080)));
        if (!ripple) return shape;
        TypedArray colors = context.obtainStyledAttributes(new int[]{android.R.attr.colorControlHighlight});
        int highlight;
        try { highlight = colors.getColor(0, 0x33000000); } finally { colors.recycle(); }
        return new RippleDrawable(ColorStateList.valueOf(highlight), shape, null);
    }

    static void applyItem(TextView row, TextView shortcut, View surface, JSONObject variants) {
        applyItem(row, shortcut, surface, variants, null);
    }
    static void applyItem(TextView row, TextView shortcut, View surface, JSONObject variants,
            java.util.function.BiConsumer<JSONObject, Integer> decoration) {
        JSONArray values = states(row.getContext(), variants);
        if (values == null || (values.length() != 8 && values.length() != 16)) return;
        Drawable original = row.getBackground();
        JSONObject normal = values.optJSONObject(0);
        if (normal != null) {
            JSONObject layout = text(normal);
            try { if (normal.has("padding")) layout.put("padding", normal.get("padding")); }
            catch (JSONException invalid) { throw new IllegalArgumentException(invalid); }
            NativeStyle.applyPart(row, layout);
            NativeStyle.applyIndicatorAccent(row, normal);
            if (shortcut != null) inheritText(shortcut, normal);
        }
        ColorStateList originalText = row.getTextColors();
        ColorStateList shortcutText = shortcut == null ? null : shortcut.getTextColors();
        float originalAlpha = row.getAlpha();
        TypedArray disabled = row.getContext().obtainStyledAttributes(new int[]{android.R.attr.disabledAlpha});
        float disabledAlpha;
        try { disabledAlpha = disabled.getFloat(0, .5f); } finally { disabled.recycle(); }
        final float pickerDisabledAlpha = disabledAlpha;
        NativeTransition transition = new NativeTransition(row);
        Drawable observer = new Drawable() {
            private Drawable current;
            private int lastMask = -1;
            @Override public void jumpToCurrentState() { transition.finish(); if (current != null) current.jumpToCurrentState(); }
            @Override public boolean isStateful() { return true; }
            @Override protected boolean onStateChange(int[] state) {
                int mask = 4;
                for (int item : state) {
                    if (item == android.R.attr.state_enabled) mask &= ~4;
                    if (item == android.R.attr.state_pressed) mask |= 1;
                    if (item == android.R.attr.state_focused) mask |= 2;
                    if (values.length() == 16 && (item == android.R.attr.state_checked
                            || item == android.R.attr.state_activated)) mask |= 8;
                }
                if (mask == lastMask) { if (current != null) current.setState(state); return false; }
                lastMask = mask;
                JSONObject style = values.optJSONObject(mask);
                if (style == null) return false;
                row.setTextColor(style.has("color") ? (int) style.optLong("color")
                        : originalText.getColorForState(state, originalText.getDefaultColor()));
                row.setAlpha(style.has("color") ? 1 : originalAlpha);
                // Picker controls retain a disabled affordance when an app only
                // supplied a normal text color. A distinct disabled color wins.
                if (values.length() == 16 && (mask & 4) != 0 && style.has("color")
                        && normal != null && style.optLong("color") == normal.optLong("color"))
                    row.setAlpha(originalAlpha * pickerDisabledAlpha);
                if (shortcut != null) {
                    shortcut.setTextColor(style.has("color") ? (int) style.optLong("color")
                            : shortcutText.getColorForState(state, shortcutText.getDefaultColor()));
                    shortcut.setAlpha(row.getAlpha());
                }
                current = background(row.getContext(), style, original, true);
                if (surface != row) surface.setBackground(current);
                if (current != null) {
                    if (surface == row) current.setCallback(new Drawable.Callback() {
                        @Override public void invalidateDrawable(Drawable who) { invalidateSelf(); }
                        @Override public void scheduleDrawable(Drawable who, Runnable what, long when) { scheduleSelf(what, when); }
                        @Override public void unscheduleDrawable(Drawable who, Runnable what) { unscheduleSelf(what); }
                    });
                    current.setBounds(surface == row ? getBounds() : new Rect(0, 0, surface.getWidth(), surface.getHeight()));
                    current.setState(state);
                }
                transition.move(style, current, row.getCurrentTextColor(), frame -> {
                    if (decoration != null) decoration.accept(frame, (int) frame.optLong("color"));
                    row.setTextColor((int) frame.optLong("color"));
                    if (shortcut != null && style.has("color")) shortcut.setTextColor((int) frame.optLong("color"));
                    NativeTransition.colors(current, frame, row.getResources().getDisplayMetrics().density);
                    invalidateSelf();
                });
                invalidateSelf(); return true;
            }
            @Override protected void onBoundsChange(Rect bounds) { if (current != null && surface == row) current.setBounds(bounds); }
            @Override public void draw(Canvas canvas) { if (surface == row && current != null) current.draw(canvas); }
            @Override public void setAlpha(int value) { if (current != null) current.setAlpha(value); }
            @Override public void setColorFilter(ColorFilter value) { if (current != null) current.setColorFilter(value); }
            @SuppressWarnings("deprecation")
            @Override public int getOpacity() { return android.graphics.PixelFormat.TRANSLUCENT; }
        };
        int left = row.getPaddingLeft();
        int top = row.getPaddingTop();
        int right = row.getPaddingRight();
        int bottom = row.getPaddingBottom();
        // CheckedTextView's reported padding includes its indicator allowance.
        // Reapplying it as user padding would reserve that allowance twice.
        JSONArray declaredPadding = normal == null ? null : normal.optJSONArray("padding");
        if (declaredPadding != null) {
            float density = row.getResources().getDisplayMetrics().density;
            left = Math.round((float) declaredPadding.optDouble(3) * density);
            top = Math.round((float) declaredPadding.optDouble(0) * density);
            right = Math.round((float) declaredPadding.optDouble(1) * density);
            bottom = Math.round((float) declaredPadding.optDouble(2) * density);
        } else if (row instanceof android.widget.CheckedTextView) {
            android.widget.CheckedTextView checked = (android.widget.CheckedTextView) row;
            Drawable indicator = checked.getCheckMarkDrawable();
            if (indicator != null) {
                if (row.getLayoutDirection() == View.LAYOUT_DIRECTION_RTL) left = Math.max(0, left - indicator.getIntrinsicWidth());
                else right = Math.max(0, right - indicator.getIntrinsicWidth());
            }
        }
        row.setBackground(observer);
        row.setPadding(left, top, right, bottom);
        observer.setState(row.getDrawableState());
    }
}
