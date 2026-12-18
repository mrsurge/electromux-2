// Copyright (c) 2026 Electromux contributors. MIT license.
package org.electromux.host;

import android.content.Context;
import android.app.AlertDialog;
import android.graphics.Rect;
import android.graphics.drawable.Drawable;
import android.graphics.drawable.LayerDrawable;
import android.widget.Button;
import android.widget.LinearLayout;
import android.view.View;
import android.view.ViewGroup;
import android.widget.FrameLayout;
import android.widget.TextView;
import org.json.JSONArray;
import org.json.JSONException;
import org.json.JSONObject;

/** Applies resolved picker descriptors while retaining native widgets and event ownership. */
final class NativePickerStyle {
    private NativePickerStyle() {}
    /** Align actual field/button borders despite asymmetric decoration envelopes. */
    static final class PathRow extends LinearLayout {
        private View field;
        private View action;
        PathRow(Context context) { super(context); }
        void setControls(View field, View action) { this.field = field; this.action = action; }
        private View host(View control) {
            View result = control;
            while (result.getParent() instanceof View && result.getParent() != this)
                result = (View) result.getParent();
            return result;
        }
        private float before(View control) {
            float result = control.getMeasuredHeight() / 2f;
            for (View inner = control; inner.getParent() instanceof View && inner.getParent() != this;
                    inner = (View) inner.getParent()) result += ((View) inner.getParent()).getPaddingTop();
            return result;
        }
        @Override protected void onMeasure(int widthSpec, int heightSpec) {
            super.onMeasure(widthSpec, heightSpec);
            if (field == null || action == null) return;
            float above = Math.max(before(field), before(action));
            float below = Math.max(host(field).getMeasuredHeight() - before(field),
                    host(action).getMeasuredHeight() - before(action));
            setMeasuredDimension(getMeasuredWidth(), resolveSize(Math.max(getMeasuredHeight(),
                    (int) Math.ceil(above + below) + getPaddingTop() + getPaddingBottom()), heightSpec));
        }
        @Override protected void onLayout(boolean changed, int left, int top, int right, int bottom) {
            super.onLayout(changed, left, top, right, bottom);
            if (field == null || action == null) return;
            float center = getPaddingTop() + Math.max(before(field), before(action));
            for (View control : new View[]{field, action}) {
                View outer = host(control);
                outer.offsetTopAndBottom(Math.round(center - before(control)) - outer.getTop());
            }
        }
    }
    /** A real Button with a resource-backed icon, independent of text glyph metrics. */
    static final class NavigateButton extends Button {
        private final Drawable icon;
        private boolean tinted;
        private int tint;
        NavigateButton(Context context) {
            super(context);
            icon = java.util.Objects.requireNonNull(context.getDrawable(R.drawable.ic_picker_navigate)).mutate();
            icon.setAutoMirrored(true);
            icon.setCallback(this);
            setText("");
            setContentDescription("Navigate to path");
            setGravity(android.view.Gravity.CENTER);
        }
        @Override protected boolean verifyDrawable(Drawable who) { return who == icon || super.verifyDrawable(who); }
        @Override protected void onDraw(android.graphics.Canvas canvas) {
            super.onDraw(canvas);
            int color = getCurrentTextColor();
            if (!tinted || tint != color) { tint = color; tinted = true; icon.setTint(color); }
            icon.setLayoutDirection(getLayoutDirection());
            icon.setState(getDrawableState());
            int size = Math.max(0, Math.min(Math.round(24 * getResources().getDisplayMetrics().density),
                    Math.min(getWidth() - getPaddingLeft() - getPaddingRight(),
                            getHeight() - getPaddingTop() - getPaddingBottom())));
            int width = size;
            int height = size;
            if (icon.getIntrinsicWidth() > 0 && icon.getIntrinsicHeight() > 0) {
                float scale = Math.min((float) size / icon.getIntrinsicWidth(), (float) size / icon.getIntrinsicHeight());
                width = Math.round(icon.getIntrinsicWidth() * scale);
                height = Math.round(icon.getIntrinsicHeight() * scale);
            }
            int left = (getWidth() - width) / 2;
            int top = (getHeight() - height) / 2;
            icon.setBounds(left, top, left + width, top + height);
            icon.draw(canvas);
        }
    }
    /** Keep the hidden toggle and action buttons visible when shadow space grows. */
    static final class Footer extends LinearLayout {
        private boolean adaptive;
        private boolean measuredAdaptively;
        Footer(Context context) { super(context); }
        void reserveShadowSpace(boolean enabled) { adaptive = enabled; requestLayout(); }
        @Override protected void onMeasure(int widthSpec, int heightSpec) {
            if (!adaptive || getChildCount() != 3 || View.MeasureSpec.getMode(widthSpec) == View.MeasureSpec.UNSPECIFIED) {
                measuredAdaptively = false;
                super.onMeasure(widthSpec, heightSpec); return;
            }
            measuredAdaptively = true;
            int width = View.MeasureSpec.getSize(widthSpec);
            int available = Math.max(0, width - getPaddingLeft() - getPaddingRight());
            int height = View.MeasureSpec.makeMeasureSpec(0, View.MeasureSpec.UNSPECIFIED);
            View toggle = getChildAt(0);
            toggle.measure(View.MeasureSpec.makeMeasureSpec(available / 3, View.MeasureSpec.AT_MOST), height);
            int buttonSpace = Math.max(0, available - toggle.getMeasuredWidth());
            int buttonsWidth = 0;
            int buttonsHeight = 0;
            for (int i = 1; i < 3; ++i) {
                View child = getChildAt(i);
                child.measure(View.MeasureSpec.makeMeasureSpec(buttonSpace, View.MeasureSpec.AT_MOST), height);
                buttonsWidth += child.getMeasuredWidth();
                buttonsHeight = Math.max(buttonsHeight, child.getMeasuredHeight());
            }
            if (buttonsWidth > buttonSpace) {
                int first = Math.min(getChildAt(1).getMeasuredWidth(), buttonSpace / 2);
                int second = Math.min(getChildAt(2).getMeasuredWidth(), buttonSpace - first);
                first = Math.min(getChildAt(1).getMeasuredWidth(), buttonSpace - second);
                getChildAt(1).measure(View.MeasureSpec.makeMeasureSpec(first, View.MeasureSpec.AT_MOST), height);
                getChildAt(2).measure(View.MeasureSpec.makeMeasureSpec(second, View.MeasureSpec.AT_MOST), height);
                buttonsHeight = Math.max(getChildAt(1).getMeasuredHeight(), getChildAt(2).getMeasuredHeight());
            }
            int contentHeight = Math.max(toggle.getMeasuredHeight(), buttonsHeight);
            setMeasuredDimension(resolveSize(width, widthSpec), resolveSize(
                    contentHeight + getPaddingTop() + getPaddingBottom(), heightSpec));
        }
        @Override protected void onLayout(boolean changed, int left, int top, int right, int bottom) {
            if (!measuredAdaptively || getChildCount() != 3) { super.onLayout(changed, left, top, right, bottom); return; }
            View toggle = getChildAt(0);
            int rowTop = getPaddingTop();
            int rowHeight = getHeight() - getPaddingBottom() - rowTop;
            int toggleTop = rowTop + (rowHeight - toggle.getMeasuredHeight()) / 2;
            boolean rtl = getLayoutDirection() == View.LAYOUT_DIRECTION_RTL;
            int toggleLeft = rtl ? getWidth() - getPaddingRight() - toggle.getMeasuredWidth() : getPaddingLeft();
            toggle.layout(toggleLeft, toggleTop, toggleLeft + toggle.getMeasuredWidth(), toggleTop + toggle.getMeasuredHeight());
            int edge = rtl ? getPaddingLeft() : getWidth() - getPaddingRight();
            for (int i = 2; i >= 1; --i) {
                View child = getChildAt(i);
                int x = rtl ? edge : edge - child.getMeasuredWidth();
                int y = rowTop + (rowHeight - child.getMeasuredHeight()) / 2;
                child.layout(x, y, x + child.getMeasuredWidth(), y + child.getMeasuredHeight());
                edge += rtl ? child.getMeasuredWidth() : -child.getMeasuredWidth();
            }
        }
    }
    static JSONObject variants(JSONObject styles, String name) {
        return styles == null ? null : styles.optJSONObject(name);
    }
    static JSONObject normal(View view, JSONObject styles, String name) {
        return NativeMenuStyle.normal(view.getContext(), variants(styles, name));
    }
    /** The ListView still selects/checks its direct item; the original label draws it. */
    private static final class Row extends NativeDecoration implements android.widget.Checkable {
        private final TextView label;
        private boolean checked;
        Row(TextView label, JSONObject style, JSONArray states) {
            super(label, style, false, states); this.label = label;
            setDescendantFocusability(FOCUS_BLOCK_DESCENDANTS);
            setImportantForAccessibility(IMPORTANT_FOR_ACCESSIBILITY_YES);
            label.setImportantForAccessibility(IMPORTANT_FOR_ACCESSIBILITY_NO);
            label.setDuplicateParentStateEnabled(true);
            addView(label, new FrameLayout.LayoutParams(ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.WRAP_CONTENT));
        }
        @Override public boolean isChecked() { return checked; }
        @Override public void toggle() { setChecked(!checked); }
        @Override public void setChecked(boolean value) {
            checked = value;
            if (label instanceof android.widget.Checkable) ((android.widget.Checkable) label).setChecked(value);
            if (label != null) label.setActivated(value);
            setActivated(value); refreshDrawableState();
        }
        @Override protected int[] onCreateDrawableState(int extra) {
            int[] state = super.onCreateDrawableState(extra + 1);
            if (checked) mergeDrawableStates(state, new int[]{android.R.attr.state_checked});
            return state;
        }
        @Override public void setEnabled(boolean enabled) {
            super.setEnabled(enabled); if (label != null) label.setEnabled(enabled);
        }
        @Override public CharSequence getAccessibilityClassName() {
            return label == null ? super.getAccessibilityClassName() : label.getAccessibilityClassName();
        }
        @Override public void getHitRect(Rect rect) {
            // AbsListView.pointToPosition uses this native hook for taps and
            // long presses. Decorative space remains scrollable, not selectable.
            label.getHitRect(rect); rect.offset(getLeft(), getTop());
        }
        @Override public void onInitializeAccessibilityNodeInfo(android.view.accessibility.AccessibilityNodeInfo info) {
            super.onInitializeAccessibilityNodeInfo(info);
            info.setText(label.getText()); info.setCheckable(true); info.setChecked(checked);
        }
    }
    static TextView rowText(View row) { return row instanceof Row ? ((Row) row).label : (TextView) row; }
    static View row(TextView label, JSONObject styles, String name) {
        JSONObject style = normal(label, styles, name);
        JSONArray states = NativeMenuStyle.states(label.getContext(), variants(styles, name));
        View result = NativeDecoration.needed(style, states) ? new Row(label, style, states) : label;
        control(label, styles, name);
        return result;
    }
    static void decorate(View view, JSONObject styles, String name) {
        JSONObject style = normal(view, styles, name);
        JSONArray states = NativeMenuStyle.states(view.getContext(), variants(styles, name));
        if (NativeDecoration.needed(style, states)) NativeDecoration.attach(view, style, states, name.equals("root"));
    }
    static void panel(View view, JSONObject styles, String name) {
        JSONObject style = normal(view, styles, name);
        if (style == null || style.length() == 0) return;
        // The decoration host reserves margins once, outside the native border.
        JSONObject appearance;
        try { appearance = new JSONObject(style.toString()); appearance.remove("margin"); }
        catch (JSONException invalid) { throw new IllegalArgumentException(invalid); }
        NativeStyle.applyPart(view, appearance);
        view.setBackground(NativeMenuStyle.background(view.getContext(), style, view.getBackground(), false));
        if (style.has("radius")) view.setClipToOutline(true);
    }
    static void control(TextView view, JSONObject styles, String name) { control(view, styles, name, 0); }
    static int buttons(Button[] controls, String[] names, JSONObject styles) {
        JSONArray variants = new JSONArray();
        for (String name : names) variants.put(variants(styles, name));
        int inset = NativeStyle.buttonGroupInset(controls[0].getContext(), variants);
        for (int i = 0; i < controls.length; ++i) {
            control(controls[i], styles, names[i], inset);
        }
        return inset;
    }
    static View outer(View view, ViewGroup parent) {
        while (view.getParent() instanceof View && view.getParent() != parent) view = (View) view.getParent();
        return view;
    }
    static void control(TextView view, JSONObject styles, String name, int groupInset) {
        JSONObject variant = variants(styles, name);
        JSONArray states = NativeMenuStyle.states(view.getContext(), variant);
        String parent = name.equals("filter-row") ? "filter-panel" : name.equals("fileRow") || name.equals("directoryRow") ? "list"
                : name.equals("home") || name.equals("shared") || name.equals("up") || name.equals("path-toggle") ? "navigation"
                : name.equals("accept") || name.equals("cancel") || name.equals("hidden") ? "actions" : "root";
        JSONObject rootStyle = normal(view, styles, "root");
        JSONObject parentStyle = normal(view, styles, parent);
        boolean inheritedColor = (!name.equals("filter-row") && rootStyle != null && rootStyle.has("color"))
                || (parentStyle != null && parentStyle.has("color"));
        if (inheritedColor && states != null) {
            JSONArray resolved = new JSONArray();
            try {
                for (int i = 0; i < states.length(); ++i) {
                    JSONObject state = new JSONObject(states.getJSONObject(i).toString());
                    if (!state.has("color")) state.put("color", view.getCurrentTextColor());
                    resolved.put(state);
                }
                variant = new JSONObject().put("light", resolved).put("dark", resolved);
                states = resolved;
            } catch (JSONException invalid) { throw new IllegalArgumentException(invalid); }
        }
        boolean any = false;
        if (states != null) for (int i = 0; i < states.length(); ++i) {
            JSONObject state = states.optJSONObject(i);
            if (state != null && state.length() > 0) { any = true; break; }
        }
        if (view instanceof Button && !(view instanceof android.widget.CompoundButton)
                && states != null && (any || groupInset > 0)) {
            // Ordinary buttons have no checked state. Keep the shared 8-state
            // button renderer, while picker rows/checkboxes retain all 16 states.
            JSONObject button = new JSONObject();
            try {
                for (String theme : new String[]{"light", "dark"}) {
                    JSONArray source = variant.optJSONArray(theme);
                    if (source == null) continue;
                    JSONArray eight = new JSONArray();
                    for (int i = 0; i < 8; ++i) eight.put(source.optJSONObject(i));
                    button.put(theme, eight);
                }
            } catch (JSONException invalid) { throw new IllegalArgumentException(invalid); }
            NativeStyle.applyButton((Button) view, button, groupInset, true);
        } else if (any) {
            NativeDecoration surface = view.getParent() instanceof NativeDecoration ? (NativeDecoration) view.getParent() : null;
            NativeMenuStyle.applyItem(view, null, view, variant, surface == null ? null : surface::state);
        }
    }
    static android.widget.Spinner filter(Context context, JSONObject styles) {
        JSONObject style = NativeMenuStyle.normal(context, variants(styles, "filter-panel"));
        if (style == null || !style.has("shadow")) return new android.widget.Spinner(context);
        android.content.res.Resources.Theme theme = context.getResources().newTheme();
        theme.setTo(context.getTheme()); theme.applyStyle(R.style.ElectromuxPickerPopupOverlay, true);
        return new android.widget.Spinner(context, null, android.R.attr.spinnerStyle, 0,
                android.widget.Spinner.MODE_DROPDOWN, theme);
    }
    static void filterBackground(android.widget.Spinner spinner, JSONObject styles) {
        Drawable original = spinner.getPopupBackground();
        JSONObject style = normal(spinner, styles, "filter-panel");
        Drawable background = filterBackground(spinner, styles, original);
        if (background != null) spinner.setPopupBackgroundDrawable(background);
        if (style != null && (style.has("shadow") || style.has("margin")))
            spinner.addOnLayoutChangeListener((view, left, top, right, bottom, oldLeft, oldTop, oldRight, oldBottom) -> {
                Drawable updated = filterBackground(spinner, styles, original);
                if (updated != null) spinner.setPopupBackgroundDrawable(updated);
            });
    }
    private static Drawable filterBackground(android.widget.Spinner spinner, JSONObject styles, Drawable original) {
        JSONObject style = normal(spinner, styles, "filter-panel");
        if (style == null || style.length() == 0) return null;
        Drawable shape = NativeMenuStyle.background(spinner.getContext(), style, original, false);
        if (shape == null) return null;
        JSONArray padding = style.optJSONArray("padding");
        if (padding == null && !style.has("margin") && !style.has("shadow")) return shape;
        float density = spinner.getResources().getDisplayMetrics().density;
        Rect insets = new Rect();
        shape.getPadding(insets);
        if (padding != null) insets.set(Math.round((float) padding.optDouble(3) * density),
                Math.round((float) padding.optDouble(0) * density),
                Math.round((float) padding.optDouble(1) * density),
                Math.round((float) padding.optDouble(2) * density));
        Rect viewport = new Rect(); spinner.getWindowVisibleDisplayFrame(viewport);
        if (viewport.isEmpty()) viewport.set(0, 0, spinner.getResources().getDisplayMetrics().widthPixels,
                spinner.getResources().getDisplayMetrics().heightPixels);
        int nativeWidth = Math.max(Math.round(64 * density), spinner.getWidth() - spinner.getPaddingLeft() - spinner.getPaddingRight());
        int widthBudget = Math.max(0, viewport.width() - nativeWidth - insets.left - insets.right);
        int[] position = new int[2]; spinner.getLocationOnScreen(position);
        int regionHeight = spinner.getHeight() > 0 ? Math.max(Math.max(0, position[1] - viewport.top),
                Math.max(0, viewport.bottom - position[1] - spinner.getHeight())) : viewport.height();
        int heightBudget = Math.max(0, regionHeight - Math.round(48 * density) - insets.top - insets.bottom);
        Rect margin = NativeMenuStyle.margins(spinner.getContext(), style);
        NativeShadow.constrain(margin, widthBudget, heightBudget);
        Rect shadow = NativeShadow.envelope(style, density);
        NativeShadow.constrain(shadow, Math.max(0, widthBudget - margin.left - margin.right),
                Math.max(0, heightBudget - margin.top - margin.bottom));
        Rect allowance = new Rect(margin.left + shadow.left, margin.top + shadow.top,
                margin.right + shadow.right, margin.bottom + shadow.bottom);
        Drawable surface;
        if (style.has("shadow")) surface = NativeShadow.surface(style, shape, density, allowance,
                (int) style.optLong("color", 0xff000000));
        else {
            LayerDrawable layers = new LayerDrawable(new Drawable[]{shape});
            layers.setLayerInset(0, allowance.left, allowance.top, allowance.right, allowance.bottom);
            surface = layers;
        }
        insets.left += allowance.left; insets.top += allowance.top;
        insets.right += allowance.right; insets.bottom += allowance.bottom;
        return new LayerDrawable(new Drawable[]{surface}) {
            @Override public boolean getPadding(Rect rect) { rect.set(insets); return true; }
        };
    }
    static void showOverwrite(AlertDialog dialog, JSONObject styles) {
        Context context = dialog.getContext();
        JSONObject parts = styles == null ? null : styles.optJSONObject("partStyles");
        TextView title = null;
        if (NativeStyle.hasParts(context, parts)) {
            LinearLayout titleRow = new LinearLayout(context);
            float density = context.getResources().getDisplayMetrics().density;
            titleRow.setPadding(Math.round(24 * density), Math.round(16 * density),
                    Math.round(24 * density), Math.round(12 * density));
            title = new TextView(context);
            title.setTextAppearance(android.R.style.TextAppearance_Material_Title);
            title.setText("Replace file?"); title.setAccessibilityHeading(true);
            titleRow.addView(title, new LinearLayout.LayoutParams(
                    android.view.ViewGroup.LayoutParams.MATCH_PARENT, android.view.ViewGroup.LayoutParams.WRAP_CONTENT));
            dialog.setCustomTitle(titleRow);
        }
        dialog.create();
        TextView message = dialog.findViewById(android.R.id.message);
        View content = message != null && message.getParent() instanceof View
                ? (View) message.getParent() : dialog.getWindow().getDecorView();
        NativeStyle.applyMessage(dialog, content, styles == null ? null : styles.optJSONObject("nativeStyle"));
        NativeStyle.applyMessagePart(content, NativeStyle.part(context, parts, "content"));
        NativeStyle.applyMessagePart(title, NativeStyle.part(context, parts, "title"));
        NativeStyle.applyMessagePart(message, NativeStyle.part(context, parts, "message"));
        Button positive = dialog.getButton(AlertDialog.BUTTON_POSITIVE);
        Button negative = dialog.getButton(AlertDialog.BUTTON_NEGATIVE);
        if (positive.getParent() instanceof View)
            NativeStyle.applyMessagePart((View) positive.getParent(), NativeStyle.part(context, parts, "actions"));
        JSONArray buttons = styles == null ? null : styles.optJSONArray("buttonStyles");
        if (buttons != null) {
            int inset = NativeStyle.buttonGroupInset(context, buttons);
            NativeStyle.applyButton(positive, buttons.optJSONObject(0), inset);
            NativeStyle.applyButton(negative, buttons.optJSONObject(1), inset);
        }
        NativeStyle.applyMessageMargins(dialog, styles == null ? null : styles.optJSONObject("nativeStyle"));
        dialog.show();
    }
    static void inherit(TextView view, JSONObject styles) {
        NativeMenuStyle.inheritText(view, normal(view, styles, "root"));
        NativeMenuStyle.inheritText(view, normal(view, styles, "list"));
    }
}
