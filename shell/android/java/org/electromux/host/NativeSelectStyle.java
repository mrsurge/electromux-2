// Copyright (c) 2026 Electromux contributors. MIT license.
package org.electromux.host;

import android.app.AlertDialog;
import android.content.res.ColorStateList;
import android.graphics.Typeface;
import android.graphics.Rect;
import android.graphics.drawable.GradientDrawable;
import android.view.Window;
import android.view.WindowManager;
import android.graphics.drawable.Drawable;
import android.view.View;
import android.widget.ListView;
import android.widget.TextView;
import org.chromium.content.browser.input.SelectPopup;
import org.json.JSONException;
import org.json.JSONObject;
import java.util.WeakHashMap;

/** Appearance only: Chromium retains all selection, scrolling and dismissal ownership. */
final class NativeSelectStyle implements SelectPopup.Style {
    private final ChromiumView source;
    private final JSONObject styles;
    private final WeakHashMap<TextView, Defaults> rows = new WeakHashMap<>();
    private DialogGeometry dialogGeometry;
    private static final class Defaults {
        final Drawable background;
        final ColorStateList color;
        final ColorStateList indicatorTint;
        final Typeface font;
        final float size;
        final float alpha;
        final int left;
        final int top;
        final int right;
        final int bottom;
        Defaults(TextView row) {
            indicatorTint = row instanceof android.widget.CheckedTextView checked ? checked.getCheckMarkTintList() : null;
            background = row.getBackground(); color = row.getTextColors();
            font = row.getTypeface(); size = row.getTextSize(); alpha = row.getAlpha();
            left = row.getPaddingLeft(); top = row.getPaddingTop();
            right = row.getPaddingRight(); bottom = row.getPaddingBottom();
        }
        void restore(TextView row) {
            row.jumpDrawablesToCurrentState();
            row.setBackground(background); row.setTextColor(color); row.setTypeface(font);
            row.setTextSize(android.util.TypedValue.COMPLEX_UNIT_PX, size); row.setAlpha(alpha);
            // CheckedTextView's indicator is included in reported padding. Let the
            // shared adapter account for it instead of adding it on every bind.
            int l = left;
            int r = right;
            if (row instanceof android.widget.CheckedTextView) {
                ((android.widget.CheckedTextView) row).setCheckMarkTintList(indicatorTint);
                Drawable mark = ((android.widget.CheckedTextView) row).getCheckMarkDrawable();
                if (mark != null) {
                    if (row.getLayoutDirection() == View.LAYOUT_DIRECTION_RTL) l = Math.max(0, l - mark.getIntrinsicWidth());
                    else r = Math.max(0, r - mark.getIntrinsicWidth());
                }
            }
            row.setPadding(l, top, r, bottom);
        }
    }
    private NativeSelectStyle(ChromiumView source, JSONObject styles) {
        this.source = source;
        this.styles = styles;
    }
    static NativeSelectStyle create(ChromiumView source, String json) {
        try {
            JSONObject styles = new JSONObject(json);
            return styles.length() == 0 ? null : new NativeSelectStyle(source, styles);
        } catch (JSONException invalid) { throw new IllegalArgumentException(invalid); }
    }
    private JSONObject normal(View view, String name) {
        return NativeMenuStyle.normal(view.getContext(), styles.optJSONObject(name));
    }
    private static JSONObject appearance(JSONObject value) {
        if (value == null) return null;
        try {
            JSONObject result = new JSONObject(value.toString());
            result.remove("margin"); result.remove("shadow");
            return result;
        } catch (JSONException invalid) { throw new IllegalArgumentException(invalid); }
    }
    @Override public void panel(ListView list) {
        JSONObject style = appearance(normal(list, "panel"));
        if (style == null || style.length() == 0) return;
        NativeStyle.applyPart(list, style);
        list.setBackground(NativeMenuStyle.background(list.getContext(), style, list.getBackground(), false));
        if (style.has("radius")) {
            list.setOutlineProvider(android.view.ViewOutlineProvider.BACKGROUND);
            list.setClipToOutline(true);
        }
    }
    private void applyGlass(View target, JSONObject style) {
        float density = target.getResources().getDisplayMetrics().density;
        float blur = (float) style.optDouble("blur", 0);
        if (blur <= 0 || android.os.Build.VERSION.SDK_INT < 31 || source.backdropSource() == null) return;
        NativePageBlur glass = new NativePageBlur(source, target, blur * density);
        JSONObject paint = appearance(style);
        try {
            if (!paint.has("background")) paint.put("background", android.graphics.Color.TRANSPARENT);
        } catch (JSONException invalid) { throw new IllegalArgumentException(invalid); }
        Drawable tint = NativeMenuStyle.background(target.getContext(), paint, null, false);
        target.setBackground(new android.graphics.drawable.LayerDrawable(new Drawable[]{glass, tint}));
        float radius = (float) style.optDouble("radius", 0) * density;
        target.setOutlineProvider(new android.view.ViewOutlineProvider() {
            @Override public void getOutline(View view, android.graphics.Outline outline) {
                outline.setRoundRect(0, 0, view.getWidth(), view.getHeight(), radius);
            }
        });
        target.setClipToOutline(true);
        target.addOnAttachStateChangeListener(new View.OnAttachStateChangeListener() {
            @Override public void onViewAttachedToWindow(View view) {}
            @Override public void onViewDetachedFromWindow(View view) {
                glass.release();
                view.removeOnAttachStateChangeListener(this);
            }
        });
    }

    @Override public void prepareDialog(AlertDialog dialog, ListView list, View anchor) {
        // Inflate the ordinary AlertDialog hierarchy without attaching a window.
        // Its own theme/measurement still determines the natural card size.
        dialog.create();
        JSONObject style = normal(list, "panel");
        if (style != null && style.has("shadow")) {
            Window window = dialog.getWindow();
            window.getDecorView().setElevation(0);
            window.setElevation(0);
        }
        applyDialogAppearance(dialog, list, style);
        View card = dialog.findViewById(android.R.id.content);
        if (card != null && style != null && style.optDouble("blur", 0) > 0
                && android.os.Build.VERSION.SDK_INT >= 31 && source.backdropSource() != null) {
            list.setBackgroundColor(android.graphics.Color.TRANSPARENT);
            applyGlass(card, style);
        }
        if (style != null && (style.has("shadow") || style.has("margin"))) {
            dialogGeometry = new DialogGeometry(dialog, style, list);
            dialogGeometry.prepare(anchor);
        }
    }
    @Override public void dialog(AlertDialog dialog, ListView list) {
        if (dialogGeometry != null) dialogGeometry.install();
    }
    private void applyDialogAppearance(AlertDialog dialog, ListView list, JSONObject style) {
        if (style != null) {
            try {
                JSONObject clean = appearance(style);
                JSONObject variants = new JSONObject().put("light", clean).put("dark", clean);
                NativeStyle.applyMessage(dialog, list, variants);
            } catch (JSONException invalid) { throw new IllegalArgumentException(invalid); }
        }
        panel(list);
        for (int which : new int[]{AlertDialog.BUTTON_POSITIVE, AlertDialog.BUTTON_NEGATIVE}) {
            android.widget.Button button = dialog.getButton(which);
            if (button != null) {
                NativeMenuStyle.inheritText(button, style);
                NativeMenuStyle.applyItem(button, null, button,
                        styles.optJSONObject(which == AlertDialog.BUTTON_POSITIVE ? "accept" : "cancel"));
            }
        }
        android.widget.Button accept = dialog.getButton(AlertDialog.BUTTON_POSITIVE);
        android.widget.Button cancel = dialog.getButton(AlertDialog.BUTTON_NEGATIVE);
        if (accept != null && cancel != null && accept.getVisibility() == View.VISIBLE
                && cancel.getVisibility() == View.VISIBLE) {
            float density = list.getResources().getDisplayMetrics().density;
            int gap = Math.round(4 * density);
            for (android.widget.Button action : new android.widget.Button[]{cancel, accept}) {
                if (action.getLayoutParams() instanceof android.view.ViewGroup.MarginLayoutParams margins) {
                    margins.setMarginStart(margins.getMarginStart() + gap);
                    margins.setMarginEnd(margins.getMarginEnd() + gap);
                    int labelHeight = action.getPaint().getFontMetricsInt(null);
                    margins.height = Math.max(Math.round(48 * density),
                            labelHeight + action.getCompoundPaddingTop() + action.getCompoundPaddingBottom());
                    action.setLayoutParams(margins);
                }
            }
        }
    }
    private static Rect available(View view) {
        Rect result = new Rect();
        view.getWindowVisibleDisplayFrame(result);
        if (result.isEmpty()) result.set(0, 0, view.getResources().getDisplayMetrics().widthPixels,
                view.getResources().getDisplayMetrics().heightPixels);
        return result;
    }
    private static android.util.Size minimumOption(ListView list) {
        float density = list.getResources().getDisplayMetrics().density;
        int width = Math.round(64 * density);
        int height = Math.round(48 * density);
        android.widget.ListAdapter adapter = list.getAdapter();
        if (adapter != null && adapter.getCount() > 0) {
            int position = 0;
            for (int i = 0; i < adapter.getCount(); ++i) {
                if (adapter.isEnabled(i)) { position = i; break; }
            }
            View option = adapter.getView(position, null, list);
            int unspecified = View.MeasureSpec.makeMeasureSpec(0, View.MeasureSpec.UNSPECIFIED);
            option.measure(unspecified, unspecified);
            width = Math.max(width, option.getMeasuredWidth() + list.getPaddingLeft() + list.getPaddingRight());
            height = Math.max(height, option.getMeasuredHeight() + list.getPaddingTop() + list.getPaddingBottom());
        }
        return new android.util.Size(width, height);
    }
    private static Rect margins(View view, JSONObject style, Rect available, int minimumWidth, int minimumHeight) {
        Rect margin = NativeMenuStyle.margins(view.getContext(), style);
        NativeShadow.constrain(margin, Math.max(0, available.width() - minimumWidth),
                Math.max(0, available.height() - minimumHeight));
        return margin;
    }
    private static Rect shadow(View view, JSONObject style, int width, int height, int minimumWidth, int minimumHeight) {
        float density = view.getResources().getDisplayMetrics().density;
        Rect shadow = NativeShadow.envelope(style, density);
        NativeShadow.constrain(shadow, Math.max(0, width - minimumWidth), Math.max(0, height - minimumHeight));
        return shadow;
    }
    private static GradientDrawable nativeShape(Drawable original) {
        if (original instanceof GradientDrawable) return (GradientDrawable) original;
        if (original instanceof android.graphics.drawable.InsetDrawable)
            return nativeShape(((android.graphics.drawable.InsetDrawable) original).getDrawable());
        return null;
    }
    private static Drawable surface(View view, JSONObject style, Drawable fallback, Rect shadow) {
        try {
            JSONObject resolved = appearance(style);
            if (style.has("shadow")) resolved.put("shadow", style.get("shadow"));
            GradientDrawable nativeShape = nativeShape(fallback);
            float density = view.getResources().getDisplayMetrics().density;
            if (!resolved.has("radius")) {
                float radius = nativeShape == null ? 0 : nativeShape.getCornerRadius();
                resolved.put("radius", Float.isFinite(radius) ? Math.max(0, radius) / density : 0);
            }
            if (!resolved.has("background") && nativeShape != null && nativeShape.getColor() != null)
                resolved.put("background", nativeShape.getColor().getDefaultColor());
            Drawable shape = NativeMenuStyle.background(view.getContext(), resolved, fallback, false);
            android.content.res.TypedArray colors = view.getContext().obtainStyledAttributes(
                    new int[]{android.R.attr.textColorPrimary});
            int textColor;
            try { textColor = colors.getColor(0, 0xff202020); } finally { colors.recycle(); }
            return NativeShadow.surface(resolved, shape, density, shadow,
                    (int) style.optLong("color", textColor));
        } catch (JSONException invalid) { throw new IllegalArgumentException(invalid); }
    }
    @Override public void dropdown(org.chromium.ui.DropdownPopupWindow popup, View anchor) {
        JSONObject style = normal(anchor, "panel");
        if (style != null) applyGlass(popup.getListView(), style);
        if (style == null || !(style.has("margin") || style.has("shadow"))) return;
        Rect available = available(anchor);
        android.util.Size minimum = minimumOption(popup.getListView());
        Rect margin = margins(anchor, style, available, minimum.getWidth(), minimum.getHeight());
        Rect shadow = shadow(anchor, style, available.width() - margin.left - margin.right,
                available.height() - margin.top - margin.bottom, minimum.getWidth(), minimum.getHeight());
        // Opposite shadow insets shrink the native anchor rectangle. Retain a
        // nonempty rectangle so Chromium's above/below placement stays defined.
        int anchorHeight = anchor.getHeight();
        if (anchorHeight <= 0 && anchor.getLayoutParams() != null)
            anchorHeight = anchor.getLayoutParams().height;
        NativeShadow.constrain(shadow, Integer.MAX_VALUE,
                Math.max(0, Math.max(1, anchorHeight) + margin.top + margin.bottom - 1));
        // Chromium accounts for this Drawable's padding in its native popup sizing.
        Drawable background = style.has("shadow")
                ? surface(anchor, style, popup.getListView().getBackground(), shadow) : null;
        popup.setPanelAppearance(background, margin);
    }
    /** One native dialog, one geometry owner; layout callbacks never accumulate padding. */
    private static final class DialogGeometry implements View.OnLayoutChangeListener {
        private final AlertDialog dialog;
        private final JSONObject style;
        private final View decor;
        private final Drawable background;
        private final Rect padding;
        private final Rect shadow = new Rect();
        private final ListView list;
        private int minimumWidth;
        private int minimumHeight;
        private int baseWidth;
        private int baseHeight;
        private boolean painted;
        DialogGeometry(AlertDialog dialog, JSONObject style, ListView list) {
            this.dialog = dialog; this.style = style; this.list = list;
            decor = dialog.getWindow().getDecorView(); background = decor.getBackground();
            padding = new Rect(decor.getPaddingLeft(), decor.getPaddingTop(),
                    decor.getPaddingRight(), decor.getPaddingBottom());
        }
        private static int measureSpec(int requested, int available) {
            return View.MeasureSpec.makeMeasureSpec(
                    requested > 0 ? Math.min(requested, available) : available,
                    requested == WindowManager.LayoutParams.WRAP_CONTENT
                            ? View.MeasureSpec.AT_MOST : View.MeasureSpec.EXACTLY);
        }
        void prepare(View anchor) {
            Rect viewport = available(anchor);
            WindowManager.LayoutParams params = dialog.getWindow().getAttributes();
            int heightSpec = measureSpec(params.height, viewport.height());
            boolean measured = false;
            if (params.width == WindowManager.LayoutParams.WRAP_CONTENT) {
                // Match the platform's preferred-dialog-width pass before its
                // full-width fallback. The optional resource is looked up through
                // public Resources APIs, without a non-SDK method/field hook.
                android.content.res.Resources resources = decor.getResources();
                int preferred = resources.getIdentifier("config_prefDialogWidth", "dimen", "android");
                int width = preferred == 0 ? 0 : resources.getDimensionPixelSize(preferred);
                for (int pass = 0; width > 0 && width < viewport.width() && pass < 2; ++pass) {
                    decor.measure(measureSpec(params.width, width), heightSpec);
                    if ((decor.getMeasuredWidthAndState() & View.MEASURED_STATE_TOO_SMALL) == 0) {
                        measured = true; break;
                    }
                    width = (width + viewport.width()) / 2;
                }
            }
            if (!measured) decor.measure(measureSpec(params.width, viewport.width()), heightSpec);
            baseWidth = decor.getMeasuredWidth(); baseHeight = decor.getMeasuredHeight();
            android.util.Size option = minimumOption(list);
            int footerWidth = 0;
            int footerHeight = 0;
            View footer = null;
            for (int which : new int[]{AlertDialog.BUTTON_POSITIVE, AlertDialog.BUTTON_NEGATIVE,
                    AlertDialog.BUTTON_NEUTRAL}) {
                android.widget.Button button = dialog.getButton(which);
                if (button == null || button.getVisibility() != View.VISIBLE) continue;
                footerWidth += button.getMeasuredWidth();
                if (button.getLayoutParams() instanceof android.view.ViewGroup.MarginLayoutParams margins)
                    footerWidth += margins.getMarginStart() + margins.getMarginEnd();
                if (footer == null && button.getParent() instanceof View) footer = (View) button.getParent();
            }
            if (footer != null) {
                footerWidth += footer.getPaddingLeft() + footer.getPaddingRight();
                footerHeight = footer.getMeasuredHeight();
            }
            minimumWidth = Math.min(baseWidth, padding.left + padding.right + Math.max(option.getWidth(), footerWidth));
            minimumHeight = Math.min(baseHeight, padding.top + padding.bottom + option.getHeight() + footerHeight);
            applyLayout(viewport);
        }
        void install() {
            decor.addOnLayoutChangeListener(this);
            decor.setOnTouchListener((view, event) -> {
                if (event.getAction() == android.view.MotionEvent.ACTION_DOWN
                        && (event.getX() < shadow.left || event.getY() < shadow.top
                        || event.getX() >= view.getWidth() - shadow.right
                        || event.getY() >= view.getHeight() - shadow.bottom)) {
                    dialog.cancel(); return true;
                }
                return false;
            });
            decor.post(this::update);
        }
        @Override public void onLayoutChange(View view, int left, int top, int right, int bottom,
                int oldLeft, int oldTop, int oldRight, int oldBottom) { update(); }
        private void update() {
            if (!dialog.isShowing() || decor.getWidth() <= 0 || decor.getHeight() <= 0) return;
            applyLayout(available(decor));
        }
        private void applyLayout(Rect viewport) {
            Rect margin = margins(decor, style, viewport, minimumWidth, minimumHeight);
            Rect allowed = new Rect(viewport.left + margin.left, viewport.top + margin.top,
                    viewport.right - margin.right, viewport.bottom - margin.bottom);
            Rect next = shadow(decor, style, allowed.width(), allowed.height(), minimumWidth, minimumHeight);
            Window window = dialog.getWindow();
            if (style.has("shadow") && (!painted || !shadow.equals(next))) {
                shadow.set(next); painted = true;
                window.setBackgroundDrawable(surface(decor, style, background, shadow));
                decor.setPadding(padding.left + shadow.left, padding.top + shadow.top,
                        padding.right + shadow.right, padding.bottom + shadow.bottom);
                decor.setClipToOutline(false);
            }
            int width = Math.min(baseWidth + next.left + next.right, allowed.width());
            int height = Math.min(baseHeight + next.top + next.bottom, allowed.height());
            int x = Math.max(allowed.left, Math.min(allowed.right - width,
                    allowed.centerX() - width / 2 + (next.right - next.left) / 2));
            int y = Math.max(allowed.top, Math.min(allowed.bottom - height,
                    allowed.centerY() - height / 2 + (next.bottom - next.top) / 2));
            WindowManager.LayoutParams params = window.getAttributes();
            int offsetX = x + width / 2 - viewport.centerX();
            int offsetY = y + height / 2 - viewport.centerY();
            if (params.width != width || params.height != height || params.x != offsetX || params.y != offsetY) {
                params.gravity = android.view.Gravity.CENTER;
                params.width = width; params.height = height; params.x = offsetX; params.y = offsetY;
                window.setAttributes(params);
            }
        }
    }
    @Override public void row(TextView label, boolean group, boolean selected) {
        Defaults defaults = rows.get(label);
        if (defaults == null) { defaults = new Defaults(label); rows.put(label, defaults); }
        else defaults.restore(label);
        label.setTypeface(Typeface.create(defaults.font, group ? Typeface.BOLD : Typeface.NORMAL));
        // Dropdown labels receive the stock row's pressed/focus states; dialog
        // CheckedTextViews already receive checked state from ListView.
        if (!(label instanceof android.widget.CheckedTextView)) {
            label.setDuplicateParentStateEnabled(true);
            label.setActivated(selected);
        }
        NativeMenuStyle.inheritText(label, normal(label, "panel"));
        NativeMenuStyle.applyItem(label, null, label, styles.optJSONObject(group ? "group" : "row"));
    }
}
