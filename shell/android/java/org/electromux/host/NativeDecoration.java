// Copyright (c) 2026 Electromux contributors. MIT license.
package org.electromux.host;

import android.graphics.Rect;
import android.view.View;
import android.view.ViewGroup;
import android.widget.FrameLayout;
import android.widget.LinearLayout;
import android.widget.TextView;
import org.json.JSONArray;
import org.json.JSONObject;

/** Frozen layout envelope around the real native widget. */
class NativeDecoration extends FrameLayout {
    private final Rect requestedMargin;
    private final Rect requestedShadow;
    private JSONObject paintStyle;
    private int paintColor;
    private NativeShadow drawable;
    private final View content;
    private final boolean root;
    private final Rect applied = new Rect(-1, -1, -1, -1);
    NativeDecoration(View content, JSONObject style, boolean root, JSONArray states) {
        super(content.getContext());
        this.content = content; this.root = root;
        requestedMargin = NativeMenuStyle.margins(getContext(), style);
        requestedShadow = NativeShadow.envelope(style, getResources().getDisplayMetrics().density);
        if (states != null) for (int i = 0; i < states.length(); ++i) {
            Rect extent = NativeShadow.envelope(states.optJSONObject(i), getResources().getDisplayMetrics().density);
            requestedShadow.left = Math.max(requestedShadow.left, extent.left);
            requestedShadow.top = Math.max(requestedShadow.top, extent.top);
            requestedShadow.right = Math.max(requestedShadow.right, extent.right);
            requestedShadow.bottom = Math.max(requestedShadow.bottom, extent.bottom);
        }
        paintStyle = style;
        android.content.res.TypedArray colors = getContext().obtainStyledAttributes(new int[]{android.R.attr.textColorPrimary});
        try { paintColor = colors.getColor(0, 0xff000000); } finally { colors.recycle(); }
        if (content instanceof TextView) paintColor = ((TextView) content).getCurrentTextColor();
        setClipChildren(false); setClipToPadding(false);
    }
    void state(JSONObject value, int color) {
        paintStyle = value; paintColor = color;
        if (drawable != null) drawable.configure(value, color);
    }
    private int minimumHeight(View view) {
        int floor = Math.round(48 * getResources().getDisplayMetrics().density);
        if (!(view instanceof LinearLayout)) return Math.min(view.getMeasuredHeight(), Math.max(floor, view.getMinimumHeight()));
        LinearLayout group = (LinearLayout) view;
        int result = 0;
        for (int i = 0; i < group.getChildCount(); ++i) {
            View child = group.getChildAt(i);
            if (child.getVisibility() == GONE) continue;
            int height = child.getMeasuredHeight();
            ViewGroup.LayoutParams params = child.getLayoutParams();
            if (params instanceof LinearLayout.LayoutParams && ((LinearLayout.LayoutParams) params).weight > 0)
                height = Math.min(height, floor);
            else if (child instanceof LinearLayout) height = minimumHeight(child);
            result = group.getOrientation() == LinearLayout.VERTICAL ? result + height : Math.max(result, height);
        }
        return result + group.getPaddingTop() + group.getPaddingBottom();
    }
    @Override protected void onMeasure(int widthSpec, int heightSpec) {
        // Measure the native template without decoration first, so large CSS
        // allowances cannot consume its fixed headers/footer or field height.
        ViewGroup.LayoutParams params = content.getLayoutParams();
        content.measure(getChildMeasureSpec(widthSpec, 0, params.width), getChildMeasureSpec(heightSpec, 0, params.height));
        int width = MeasureSpec.getMode(widthSpec) == MeasureSpec.UNSPECIFIED ? Integer.MAX_VALUE : MeasureSpec.getSize(widthSpec);
        int height = MeasureSpec.getMode(heightSpec) == MeasureSpec.UNSPECIFIED ? Integer.MAX_VALUE : MeasureSpec.getSize(heightSpec);
        int minWidth = Math.min(width, Math.max(content.getMinimumWidth(), Math.round((root ? 240 : 64) * getResources().getDisplayMetrics().density)));
        int minHeight = Math.min(height, minimumHeight(content));
        Rect margin = new Rect(requestedMargin);
        NativeShadow.constrain(margin, Math.max(0, width - minWidth), Math.max(0, height - minHeight));
        Rect shadow = new Rect(requestedShadow);
        NativeShadow.constrain(shadow, Math.max(0, width - minWidth - margin.left - margin.right),
                Math.max(0, height - minHeight - margin.top - margin.bottom));
        Rect total = new Rect(margin.left + shadow.left, margin.top + shadow.top,
                margin.right + shadow.right, margin.bottom + shadow.bottom);
        if (!applied.equals(total)) {
            applied.set(total);
            drawable = new NativeShadow(getResources().getDisplayMetrics().density, total);
            drawable.configure(paintStyle, (int) paintStyle.optLong("color", paintColor));
            setBackground(drawable);
        }
        setPadding(total.left, total.top, total.right, total.bottom);
        super.onMeasure(widthSpec, heightSpec);
    }
    static boolean needed(JSONObject style, JSONArray states) {
        if (style == null) return false;
        if (style.has("margin") || style.has("shadow")) return true;
        if (states != null) for (int i = 0; i < states.length(); ++i) {
            JSONObject value = states.optJSONObject(i);
            if (value != null && value.has("shadow")) return true;
        }
        return false;
    }
    static void margin(View view, JSONObject style) {
        if (style == null || !style.has("margin")) return;
        JSONObject only = new JSONObject();
        try { only.put("margin", style.get("margin")); }
        catch (org.json.JSONException invalid) { throw new IllegalArgumentException(invalid); }
        attach(view, only, null, false);
    }

    static void attach(View view, JSONObject style, JSONArray states, boolean root) {
        if (!(view.getParent() instanceof ViewGroup)) return;
        ViewGroup parent = (ViewGroup) view.getParent();
        ViewGroup.LayoutParams params = view.getLayoutParams();
        if (style.has("margin") && params instanceof ViewGroup.MarginLayoutParams) {
            ViewGroup.MarginLayoutParams margins = (ViewGroup.MarginLayoutParams) params;
            margins.setMargins(0, 0, 0, 0); margins.setMarginStart(0); margins.setMarginEnd(0);
        }
        int index = parent.indexOfChild(view);
        parent.removeView(view);
        NativeDecoration surface = new NativeDecoration(view, style, root, states);
        if (style.has("shadow")) { view.setStateListAnimator(null); view.setElevation(0); view.setTranslationZ(0); }
        int childHeight = params.height;
        if (childHeight > 0) {
            // Keep a fixed-height border box (e.g. a 1dp divider) inside its decoration.
            params.height = ViewGroup.LayoutParams.WRAP_CONTENT;
        } else if (childHeight != ViewGroup.LayoutParams.WRAP_CONTENT) {
            childHeight = ViewGroup.LayoutParams.MATCH_PARENT;
        }
        surface.addView(view, new FrameLayout.LayoutParams(ViewGroup.LayoutParams.MATCH_PARENT, childHeight));
        parent.addView(surface, index, params);
    }
}
