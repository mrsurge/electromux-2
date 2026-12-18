// Copyright (c) 2026 Electromux contributors. MIT license.
package org.electromux.host;

import android.app.Dialog;
import android.content.Context;
import android.content.res.ColorStateList;
import android.content.res.Configuration;
import android.content.res.TypedArray;
import android.graphics.Rect;
import android.graphics.drawable.Drawable;
import android.graphics.drawable.GradientDrawable;
import android.view.View;
import android.view.ViewGroup;
import android.widget.CheckedTextView;
import android.widget.CompoundButton;
import android.widget.TextView;
import org.json.JSONArray;
import org.json.JSONObject;

/** Applies typed native descriptors. No CSS syntax or selector handling belongs here. */
final class NativeStyle {
    static int contrastingText(int background) {
        double luminance = android.graphics.Color.luminance(background);
        return (luminance + .05) / .05 >= 1.05 / (luminance + .05)
                ? android.graphics.Color.BLACK : android.graphics.Color.WHITE;
    }
    // Clone the themed button so its insets, ripple and padding stay native.
    static Drawable chromeButtonFace(Drawable original, Context context, JSONObject style) {
        if (style == null || !style.has("radius") || original.getConstantState() == null) return original;
        Drawable face = original.getConstantState().newDrawable(context.getResources(), context.getTheme()).mutate();
        roundButtonLayers(face, (float) style.optDouble("radius") * context.getResources().getDisplayMetrics().density);
        return face;
    }

    private static void roundButtonLayers(Drawable drawable, float radius) {
        if (drawable instanceof GradientDrawable) {
            ((GradientDrawable) drawable).setCornerRadius(radius);
        } else if (drawable instanceof android.graphics.drawable.LayerDrawable) {
            android.graphics.drawable.LayerDrawable layers = (android.graphics.drawable.LayerDrawable) drawable;
            for (int i = 0; i < layers.getNumberOfLayers(); i++) roundButtonLayers(layers.getDrawable(i), radius);
        } else if (drawable instanceof android.graphics.drawable.DrawableWrapper) {
            roundButtonLayers(((android.graphics.drawable.DrawableWrapper) drawable).getDrawable(), radius);
        }
    }
    private NativeStyle() {}

    static void applyMessage(Dialog dialog, View content, JSONObject variants) {
        if (variants == null || dialog.getWindow() == null) return;
        Context context = dialog.getContext();
        boolean dark = (context.getResources().getConfiguration().uiMode
                & Configuration.UI_MODE_NIGHT_MASK) == Configuration.UI_MODE_NIGHT_YES;
        JSONObject style = variants.optJSONObject(dark ? "dark" : "light");
        if (style == null || style.length() == 0) return;
        float density = context.getResources().getDisplayMetrics().density;
        View decor = dialog.getWindow().getDecorView();
        typography(decor, style);
        JSONArray padding = style.optJSONArray("padding");
        if (padding != null && padding.length() == 4) {
            content.setPadding(Math.round((float) padding.optDouble(3) * density),
                    Math.round((float) padding.optDouble(0) * density),
                    Math.round((float) padding.optDouble(1) * density),
                    Math.round((float) padding.optDouble(2) * density));
        }
        int originalLeft = decor.getPaddingLeft();
        int originalTop = decor.getPaddingTop();
        int originalRight = decor.getPaddingRight();
        int originalBottom = decor.getPaddingBottom();
        Drawable original = decor.getBackground();
        JSONObject shadowStyle = style.optJSONObject("shadow");
        int shadowInset = NativeShadow.extent(style, density);
        if (style.has("radius") || shadowStyle != null) {
            TypedArray colors = context.obtainStyledAttributes(new int[]{android.R.attr.colorBackground});
            int background;
            try { background = colors.getColor(0, dark ? 0xff303030 : 0xfffafafa); }
            finally { colors.recycle(); }
            // Keep the platform's content insets while replacing its outer shape.
            Rect insets = new Rect();
            if (original != null) original.getPadding(insets);
            GradientDrawable shape = new GradientDrawable() {
                @Override public boolean getPadding(Rect paddingRect) {
                    paddingRect.set(insets);
                    return insets.left != 0 || insets.top != 0 || insets.right != 0 || insets.bottom != 0;
                }
            };
            shape.setColor(style.has("background") ? (int) style.optLong("background") : background);
            shape.setCornerRadius((float) style.optDouble("radius") * density);
            if (shadowStyle != null) {
                NativeShadow shadow = new NativeShadow(density, shadowInset);
                shadow.configure(style, style.has("color") ? (int) style.optLong("color") : themeText(context));
                android.graphics.drawable.LayerDrawable layers = new android.graphics.drawable.LayerDrawable(
                        new Drawable[]{shadow, shape});
                layers.setLayerInset(1, shadowInset, shadowInset, shadowInset, shadowInset);
                dialog.getWindow().setBackgroundDrawable(layers);
                decor.setPadding(originalLeft + shadowInset, originalTop + shadowInset,
                        originalRight + shadowInset, originalBottom + shadowInset);
                decor.setClipToOutline(false);
                decor.setElevation(0);
            } else {
                dialog.getWindow().setBackgroundDrawable(shape);
                decor.setClipToOutline(true);
            }
        } else if (style.has("background") && original != null) {
            Drawable tinted = original.mutate();
            tinted.setTint((int) style.optLong("background"));
            dialog.getWindow().setBackgroundDrawable(tinted);
        }
    }

    // Resolve screen clearance after the native template and its buttons are complete.
    static void applyMessageMargins(Dialog dialog, JSONObject variants) {
        if (variants == null || dialog.getOwnerActivity() == null) return;
        Context context = dialog.getContext();
        boolean dark = (context.getResources().getConfiguration().uiMode
                & Configuration.UI_MODE_NIGHT_MASK) == Configuration.UI_MODE_NIGHT_YES;
        JSONObject style = variants.optJSONObject(dark ? "dark" : "light");
        if (style == null || !style.has("margin")) return;
        Rect margin = NativeMenuStyle.margins(context, style);
        if (margin.equals(new Rect())) return;

        Rect frame = new Rect();
        dialog.getOwnerActivity().getWindow().getDecorView().getWindowVisibleDisplayFrame(frame);
        if (frame.isEmpty()) return;
        android.view.Window window = dialog.getWindow();
        View decor = window.getDecorView();
        int widthLimit = View.MeasureSpec.makeMeasureSpec(frame.width(), View.MeasureSpec.AT_MOST);
        int heightLimit = View.MeasureSpec.makeMeasureSpec(frame.height(), View.MeasureSpec.AT_MOST);
        decor.measure(widthLimit, heightLimit);
        int preferredWidth = decor.getMeasuredWidth();
        DialogGeometry horizontal = DialogGeometry.horizontal(frame.width(), preferredWidth,
                context.getResources().getDisplayMetrics().density, decor.getPaddingLeft() + decor.getPaddingRight(),
                margin.left, margin.right);
        int width = horizontal.contentSize(frame.width(), preferredWidth);
        // Narrowing the dialog can wrap its message. Measure again before budgeting vertical clearance.
        decor.measure(View.MeasureSpec.makeMeasureSpec(width, View.MeasureSpec.EXACTLY), heightLimit);
        DialogGeometry vertical = DialogGeometry.vertical(frame.height(), decor.getMeasuredHeight(), margin.top, margin.bottom);
        android.view.WindowManager.LayoutParams layout = window.getAttributes();
        layout.gravity = android.view.Gravity.CENTER;
        layout.width = width;
        layout.x = horizontal.centerOffset();
        layout.y = vertical.centerOffset();
        window.setAttributes(layout);
    }

    static JSONObject part(Context context, JSONObject parts, String name) {
        if (parts == null) return null;
        boolean dark = (context.getResources().getConfiguration().uiMode
                & Configuration.UI_MODE_NIGHT_MASK) == Configuration.UI_MODE_NIGHT_YES;
        return parts.optJSONObject(name + (dark ? "Dark" : "Light"));
    }

    static boolean hasParts(Context context, JSONObject parts) {
        for (String name : new String[]{"title", "message", "detail", "checkbox", "content", "actions"}) {
            JSONObject style = part(context, parts, name);
            if (style != null && style.length() > 0) return true;
        }
        return false;
    }

    private static void typography(View view, JSONObject style) {
        if (style == null) return;
        if (view instanceof TextView) {
            TextView text = (TextView) view;
            if (style.has("color")) text.setTextColor((int) style.optLong("color"));
            if (style.has("fontSize")) text.setTextSize(android.util.TypedValue.COMPLEX_UNIT_SP,
                    (float) style.optDouble("fontSize"));
            if (style.has("fontWeight")) text.setTypeface(android.graphics.Typeface.create(
                    text.getTypeface(), style.optInt("fontWeight"), text.getTypeface() != null && text.getTypeface().isItalic()));
        }
        if (view instanceof ViewGroup) {
            ViewGroup group = (ViewGroup) view;
            for (int i = 0; i < group.getChildCount(); i++) typography(group.getChildAt(i), style);
        }
    }

    static void applyIndicatorAccent(View view, JSONObject style) {
        if (!style.has("accentColor") || !(view instanceof TextView label)) return;
        ColorStateList original;
        if (label instanceof CompoundButton button) original = button.getButtonTintList();
        else if (label instanceof CheckedTextView checked) original = checked.getCheckMarkTintList();
        else return;
        int accent = (int) style.optLong("accentColor");
        int normal = label.getCurrentTextColor();
        int disabled = android.graphics.Color.argb(96, android.graphics.Color.red(normal),
                android.graphics.Color.green(normal), android.graphics.Color.blue(normal));
        int enabled = android.R.attr.state_enabled;
        int[][] states = {{-enabled}, {android.R.attr.state_checked}, {}};
        int[] colors = {original == null ? disabled : original.getColorForState(states[0], disabled),
                accent, original == null ? normal : original.getColorForState(new int[]{enabled}, normal)};
        ColorStateList tint = new ColorStateList(states, colors);
        if (label instanceof CompoundButton button) button.setButtonTintList(tint);
        else ((CheckedTextView) label).setCheckMarkTintList(tint);
    }

    static void applyPart(View view, JSONObject style) {
        if (view == null || style == null || style.length() == 0) return;
        typography(view, style);
        applyIndicatorAccent(view, style);
        float density = view.getResources().getDisplayMetrics().density;
        JSONArray padding = style.optJSONArray("padding");
        if (padding != null) view.setPadding(Math.round((float) padding.optDouble(3) * density),
                Math.round((float) padding.optDouble(0) * density),
                Math.round((float) padding.optDouble(1) * density),
                Math.round((float) padding.optDouble(2) * density));
        JSONArray margin = style.optJSONArray("margin");
        if (margin != null && view.getLayoutParams() instanceof ViewGroup.MarginLayoutParams) {
            ViewGroup.MarginLayoutParams params = (ViewGroup.MarginLayoutParams) view.getLayoutParams();
            params.setMargins(Math.round((float) margin.optDouble(3) * density),
                    Math.round((float) margin.optDouble(0) * density),
                    Math.round((float) margin.optDouble(1) * density),
                    Math.round((float) margin.optDouble(2) * density));
            view.setLayoutParams(params);
        }
        if (style.has("background") || style.has("radius") || style.has("borderWidth")
                || style.has("borderColor") || style.has("borderSolid")) {
            GradientDrawable shape = new GradientDrawable();
            shape.setColor((int) style.optLong("background", 0));
            shape.setCornerRadius((float) style.optDouble("radius", 0) * density);
            if (style.optBoolean("borderSolid")) shape.setStroke(
                    Math.round((float) style.optDouble("borderWidth", 0) * density),
                    style.has("borderColor") ? (int) style.optLong("borderColor")
                            : view instanceof TextView ? ((TextView) view).getCurrentTextColor() : themeText(view.getContext()));
            // Preserve explicit/native padding when replacing the background.
            int left = view.getPaddingLeft();
            int top = view.getPaddingTop();
            int right = view.getPaddingRight();
            int bottom = view.getPaddingBottom();
            view.setBackground(shape);
            view.setPadding(left, top, right, bottom);
        }
    }

    static void applyMessagePart(View view, JSONObject style) {
        if (view == null || style == null || style.length() == 0) return;
        JSONObject appearance;
        try { appearance = new JSONObject(style.toString()); appearance.remove("margin"); appearance.remove("shadow"); }
        catch (org.json.JSONException invalid) { throw new IllegalArgumentException(invalid); }
        applyPart(view, appearance);
        if (NativeDecoration.needed(style, null)) NativeDecoration.attach(view, style, null, false);
    }

    private static int themeText(Context context) {
        TypedArray colors = context.obtainStyledAttributes(new int[]{android.R.attr.textColorPrimary});
        try { return colors.getColor(0, 0xff000000); } finally { colors.recycle(); }
    }

    static int buttonGroupInset(Context context, JSONArray buttons) {
        if (buttons == null) return 0;
        float density = context.getResources().getDisplayMetrics().density;
        int inset = 0;
        for (int i = 0; i < buttons.length(); i++) {
            JSONObject variants = buttons.optJSONObject(i);
            if (variants == null) continue;
            for (String theme : new String[]{"light", "dark"}) {
                JSONArray states = variants.optJSONArray(theme);
                if (states == null) continue;
                for (int state = 0; state < states.length(); state++)
                    inset = Math.max(inset, NativeShadow.extent(states.optJSONObject(state), density));
            }
        }
        return inset;
    }

    private static android.widget.FrameLayout shadowHost(android.widget.Button button, JSONArray values, int groupInset) {
        boolean present = false;
        int inset = groupInset;
        float density = button.getResources().getDisplayMetrics().density;
        for (int i = 0; i < values.length(); i++) {
            JSONObject style = values.optJSONObject(i);
            present |= style != null && style.has("shadow");
            inset = Math.max(inset, NativeShadow.extent(style, density));
        }
        if ((!present && inset == 0) || !(button.getParent() instanceof android.widget.LinearLayout)) return null;
        android.widget.LinearLayout parent = (android.widget.LinearLayout) button.getParent();
        int index = parent.indexOfChild(button);
        ViewGroup.LayoutParams parameters = button.getLayoutParams();
        parent.removeView(button);
        android.widget.FrameLayout host = new android.widget.FrameLayout(button.getContext());
        host.setPadding(inset, inset, inset, inset);
        host.setClipChildren(false);
        host.setClipToPadding(false);
        host.addView(button, new android.widget.FrameLayout.LayoutParams(
                ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.WRAP_CONTENT));
        parent.addView(host, index, parameters);
        host.setBackground(new NativeShadow(density, inset));
        if (present) {
            button.setStateListAnimator(null);
            button.setElevation(0);
            button.setTranslationZ(0);
        }
        return host;
    }

    static void applyButton(android.widget.Button button, JSONObject variants, int groupInset) {
        applyButton(button, variants, groupInset, false);
    }
    static void applyButton(android.widget.Button button, JSONObject variants, int groupInset, boolean picker) {
        if (variants == null) return;
        boolean dark = (button.getResources().getConfiguration().uiMode
                & Configuration.UI_MODE_NIGHT_MASK) == Configuration.UI_MODE_NIGHT_YES;
        JSONArray values = variants.optJSONArray(dark ? "dark" : "light");
        if (values == null || values.length() != 8) return;
        boolean styled = false;
        for (int i = 0; i < 8; i++) {
            JSONObject value = values.optJSONObject(i);
            if (value != null && value.length() != 0) styled = true;
        }
        if (!styled && groupInset == 0) return;
        final android.widget.FrameLayout shadowContainer = shadowHost(button, values, groupInset);
        final Drawable original = button.getBackground();
        final android.content.res.ColorStateList originalText = button.getTextColors();
        final float originalTextSize = button.getTextSize();
        final android.graphics.Typeface originalTypeface = button.getTypeface();
        final float originalAlpha = button.getAlpha();
        TypedArray disabled = button.getContext().obtainStyledAttributes(new int[]{android.R.attr.disabledAlpha});
        float alpha;
        try { alpha = disabled.getFloat(0, .5f); } finally { disabled.recycle(); }
        final float disabledAlpha = alpha;
        final int left = button.getPaddingLeft();
        final int top = button.getPaddingTop();
        final int right = button.getPaddingRight();
        final int bottom = button.getPaddingBottom();
        final float density = button.getResources().getDisplayMetrics().density;
        // Native Drawable state changes supply pressed/focused/enabled transitions;
        // click listeners, focus handling and accessibility stay on the real Button.
        final NativeTransition transition = new NativeTransition(button);
        Drawable drawable = new Drawable() {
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
                }
                if (mask == lastMask) { if (current != null) current.setState(state); return false; }
                lastMask = mask;
                JSONObject style = values.optJSONObject(mask);
                if (style == null) return false;
                button.setTextColor(style.has("color") ? (int) style.optLong("color")
                        : originalText.getColorForState(state, originalText.getDefaultColor()));
                if (picker) {
                    JSONObject normal = values.optJSONObject(0);
                    button.setAlpha((mask & 4) != 0 && style.has("color") && normal != null
                            && style.optLong("color") == normal.optLong("color")
                            ? originalAlpha * disabledAlpha : originalAlpha);
                }
                if (style.has("fontSize")) button.setTextSize(android.util.TypedValue.COMPLEX_UNIT_SP,
                        (float) style.optDouble("fontSize"));
                else button.setTextSize(android.util.TypedValue.COMPLEX_UNIT_PX, originalTextSize);
                button.setTypeface(style.has("fontWeight") ? android.graphics.Typeface.create(originalTypeface,
                        style.optInt("fontWeight"), originalTypeface != null && originalTypeface.isItalic()) : originalTypeface);
                JSONArray padding = style.optJSONArray("padding");
                button.setPadding(padding == null ? left : Math.round((float) padding.optDouble(3) * density),
                        padding == null ? top : Math.round((float) padding.optDouble(0) * density),
                        padding == null ? right : Math.round((float) padding.optDouble(1) * density),
                        padding == null ? bottom : Math.round((float) padding.optDouble(2) * density));
                boolean shapeNeeded = style.has("background") || style.has("radius")
                        || style.has("borderWidth") || style.has("borderColor") || style.has("borderSolid");
                if (shapeNeeded) {
                    GradientDrawable shape = new GradientDrawable();
                    TypedArray colors = button.getContext().obtainStyledAttributes(new int[]{
                            android.R.attr.colorButtonNormal, android.R.attr.colorControlHighlight});
                    int background;
                    int ripple;
                    try { background = colors.getColor(0, 0xff808080); ripple = colors.getColor(1, 0x33000000); }
                    finally { colors.recycle(); }
                    shape.setColor(style.has("background") ? (int) style.optLong("background") : background);
                    shape.setCornerRadius((float) style.optDouble("radius", 0) * density);
                    if (style.optBoolean("borderSolid", false)) shape.setStroke(
                            Math.round((float) style.optDouble("borderWidth", 0) * density),
                            (int) style.optLong("borderColor", button.getCurrentTextColor()));
                    current = new android.graphics.drawable.RippleDrawable(
                            android.content.res.ColorStateList.valueOf(ripple), shape, null);
                } else current = original;
                if (current != null) {
                    current.setCallback(new Drawable.Callback() {
                        @Override public void invalidateDrawable(Drawable who) { invalidateSelf(); }
                        @Override public void scheduleDrawable(Drawable who, Runnable what, long when) { scheduleSelf(what, when); }
                        @Override public void unscheduleDrawable(Drawable who, Runnable what) { unscheduleSelf(what); }
                    });
                    current.setBounds(getBounds()); current.setState(state);
                }
                transition.move(style, current, button.getCurrentTextColor(), frame -> {
                    if (shadowContainer != null) ((NativeShadow) shadowContainer.getBackground()).configure(
                            frame, (int) frame.optLong("color"));
                    button.setTextColor((int) frame.optLong("color"));
                    NativeTransition.colors(current, frame, density);
                    invalidateSelf();
                });
                invalidateSelf();
                return true;
            }
            @Override protected void onBoundsChange(Rect bounds) {
                if (current != null) current.setBounds(bounds);
            }
            @Override public void draw(android.graphics.Canvas canvas) {
                if (current != null) current.draw(canvas);
            }
            @Override public void setAlpha(int alpha) { if (current != null) current.setAlpha(alpha); }
            @Override public void setColorFilter(android.graphics.ColorFilter filter) {
                if (current != null) current.setColorFilter(filter);
            }
            @SuppressWarnings("deprecation")
            @Override public int getOpacity() { return android.graphics.PixelFormat.TRANSLUCENT; }
        };
        button.setBackground(drawable);
        drawable.setState(button.getDrawableState());
        NativeDecoration.margin(shadowContainer == null ? button : shadowContainer, values.optJSONObject(0));
    }

    private static void tintText(View view, int color) {
        if (view instanceof TextView) ((TextView) view).setTextColor(color);
        if (view instanceof ViewGroup) {
            ViewGroup group = (ViewGroup) view;
            for (int i = 0; i < group.getChildCount(); i++) tintText(group.getChildAt(i), color);
        }
    }
}
