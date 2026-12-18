// Copyright (c) 2026 Electromux contributors.
// Use of this source code is governed by the MIT license in Electron's root LICENSE file.
package org.electromux.host;

import android.content.Context;
import android.content.res.TypedArray;
import android.text.TextUtils;
import android.view.Gravity;
import android.view.View;
import android.widget.LinearLayout;
import android.widget.TextView;

/** Native window chrome around a borrowed content View. */
final class FallbackTitleBar extends LinearLayout {
    private final TextView mLabel;
    private final View mContent;
    private final android.widget.FrameLayout mContentFrame;
    private NativePageBlur mTitleBlur;
    private WorkspaceTitleBlur mWorkspaceBlur;
    private float mBlurRadius;
    private float mOuterRadius;
    private final int mTitleBackground;
    private final int mTitleColor;
    private boolean mChromePainted;
    private org.json.JSONObject mPaintTheme;
    private boolean mPaintActive;
    private boolean mPaintFloating;
    private final android.content.res.ColorStateList mControlText;
    private final android.graphics.drawable.Drawable[] mOriginalControls;
    private boolean mCustomControlFill;
    private final LinearLayout mTitleRow;
    private final android.widget.Button mClose;
    private final android.widget.Button mMinimize;
    private final android.widget.Button mMode;
    private final View mResizeGrip;
    private View mMenu;
    private final android.widget.FrameLayout mMenuSlot;
    private View mWindowStrip;
    private FallbackTitleBar(Context context, View content, String title, boolean visible) {
        super(context);
        mContent = content;
        setOrientation(LinearLayout.VERTICAL);
        mMenuSlot = new android.widget.FrameLayout(context);
        mMenuSlot.setVisibility(View.GONE);
        mLabel = new TextView(context);
        mTitleRow = new LinearLayout(context);
        TextView label = mLabel;
        TypedArray colors = context.obtainStyledAttributes(new int[] {
                android.R.attr.colorBackground, android.R.attr.textColorPrimary});
        try {
            // The row owns the background. Sharing the label's drawable would
            // share its mutable bounds and leave gaps around larger controls.
            mTitleBackground = colors.getColor(0, 0xfffafafa);
            mTitleColor = colors.getColor(1, 0xff202124);
            mTitleRow.setBackgroundColor(mTitleBackground);
            mMenuSlot.setBackgroundColor(colors.getColor(0, 0xfffafafa));
            label.setTextColor(colors.getColor(1, 0xff202124));
        } finally { colors.recycle(); }
        float density = context.getResources().getDisplayMetrics().density;
        int padding = Math.round(12 * density);
        label.setPadding(padding, 0, padding, 0);
        label.setGravity(Gravity.CENTER_VERTICAL);
        label.setTextSize(16);
        label.setSingleLine(true);
        label.setEllipsize(TextUtils.TruncateAt.END);
        label.setText(title);
        label.setVisibility(visible ? View.VISIBLE : View.GONE);
        mTitleRow.setGravity(Gravity.CENTER_VERTICAL);
        mTitleRow.addView(label, new LinearLayout.LayoutParams(0, Math.round(40 * density), 1));
        mMinimize = new android.widget.Button(context);
        mMinimize.setText("−"); mMinimize.setContentDescription("Minimize window");
        mMode = new android.widget.Button(context);
        mClose = new android.widget.Button(context);
        mControlText = mClose.getTextColors();
        mOriginalControls = new android.graphics.drawable.Drawable[]{
                mMinimize.getBackground(), mMode.getBackground(), mClose.getBackground()};
        mClose.setText("×"); mClose.setContentDescription("Close window");
        for (android.widget.Button button : new android.widget.Button[]{mMinimize, mMode, mClose}) {
            button.setMinWidth(0); button.setMinimumWidth(0);
            button.setVisibility(View.GONE);
            mTitleRow.addView(button, new LinearLayout.LayoutParams(Math.round(48 * density), Math.round(48 * density)));
        }
        mTitleRow.setVisibility(visible ? View.VISIBLE : View.GONE);
        addView(mTitleRow, new LinearLayout.LayoutParams(LayoutParams.MATCH_PARENT, LayoutParams.WRAP_CONTENT));
        // An opaque owner-themed slot backs deliberate menu margins. It
        // never paints behind the borrowed Chromium content or transparent dialogs.
        addView(mMenuSlot, new LinearLayout.LayoutParams(LayoutParams.MATCH_PARENT, LayoutParams.WRAP_CONTENT));
        // The separate menu slot stays independent of the title label.
        android.widget.FrameLayout frame = new android.widget.FrameLayout(context);
        mContentFrame = frame;
        frame.addView(content, new android.widget.FrameLayout.LayoutParams(-1, -1));
        mResizeGrip = new View(context) {
            private final android.graphics.Paint mPaint = new android.graphics.Paint(android.graphics.Paint.ANTI_ALIAS_FLAG);
            @Override protected void onDraw(android.graphics.Canvas canvas) {
                super.onDraw(canvas);
                mPaint.setColor(mLabel.getCurrentTextColor()); mPaint.setStrokeWidth(2 * density);
                float x = getWidth() - 7 * density;
                float y = getHeight() - 7 * density;
                canvas.drawLine(x - 14 * density, y, x, y, mPaint);
                canvas.drawLine(x, y - 14 * density, x, y, mPaint);
            }
            @Override public boolean performClick() { super.performClick(); return true; }
        };
        mResizeGrip.setContentDescription("Resize window");
        mResizeGrip.setVisibility(View.GONE);
        frame.addView(mResizeGrip, new android.widget.FrameLayout.LayoutParams(
                Math.round(40 * density), Math.round(40 * density), Gravity.BOTTOM | Gravity.RIGHT));
        addView(frame, new LinearLayout.LayoutParams(LayoutParams.MATCH_PARENT, 0, 1));
    }
    static FallbackTitleBar wrap(Context context, View content, String title, boolean visible) {
        return new FallbackTitleBar(context, content, title, visible);
    }
    View contentArea() { return mContentFrame; }

    void addPane(ChromiumView view, int index) {
        // Slot zero is the owner document. Keep the native resize grip last.
        mContentFrame.addView(view, index + 1);
    }
    void setTitle(String title, boolean visible) {
        mLabel.setText(title); mLabel.setVisibility(View.VISIBLE);
        mTitleRow.setVisibility(visible ? View.VISIBLE : View.GONE);
    }
    void setPinMenu(java.util.function.BooleanSupplier pinned, Runnable toggle) {
        mLabel.setOnCreateContextMenuListener((menu, view, info) ->
                menu.add("Always on top").setCheckable(true).setChecked(pinned.getAsBoolean())
                        .setOnMenuItemClickListener(item -> { toggle.run(); return true; }));
    }

    void setControls(boolean close, boolean minimize, Runnable onClose, Runnable onMinimize) {
        mClose.setVisibility(close ? View.VISIBLE : View.GONE);
        mMinimize.setVisibility(minimize ? View.VISIBLE : View.GONE);
        mClose.setOnClickListener(v -> onClose.run());
        mMinimize.setOnClickListener(v -> onMinimize.run());
    }
    void setPresentationControls(boolean showMode, boolean floating, boolean resize,
            Runnable onMode, View.OnTouchListener onResize) {
        mMode.setVisibility(showMode ? View.VISIBLE : View.GONE);
        mMode.setText(floating ? "□" : "▣");
        mMode.setContentDescription(floating ? "Maximize window" : "Float window");
        mMode.setOnClickListener(v -> onMode.run());
        mResizeGrip.setVisibility(resize ? View.VISIBLE : View.GONE);
        mResizeGrip.setOnTouchListener(onResize);
    }
    static final int DEFAULT_WINDOW_RADIUS_DP = 12;
    float outerRadiusPx() { return mOuterRadius; }

    void paintChrome(org.json.JSONObject theme, boolean active, boolean floating, double radiusOverride) {
        if (mChromePainted && mPaintTheme == theme && mPaintActive == active && mPaintFloating == floating) return;
        mChromePainted = true;
        mPaintTheme = theme;
        mPaintActive = active;
        mPaintFloating = floating;
        String suffix = active ? ".active" : "";
        String title = "title-bar" + suffix;
        int tint = WindowSurfaceManager.chromeColor(theme, title, "background", mTitleBackground);
        org.json.JSONObject titleStyle = theme == null ? null : theme.optJSONObject(title);
        float blur = titleStyle == null ? 0 : (float) titleStyle.optDouble("blur", 0);
        ChromiumView source = pageSource();
        if (android.os.Build.VERSION.SDK_INT < 31 || source == null || source.backdropSource() == null) blur = 0;
        if (blur != mBlurRadius || (blur > 0 && floating != (mWorkspaceBlur != null))) {
            if (mTitleBlur != null) mTitleBlur.release();
            if (mWorkspaceBlur != null) mWorkspaceBlur.release();
            mBlurRadius = blur;
            mWorkspaceBlur = blur > 0 && floating ? new WorkspaceTitleBlur(this, mTitleRow,
                    blur * getResources().getDisplayMetrics().density) : null;
            mTitleBlur = blur > 0 && !floating ? new NativePageBlur(source, mTitleRow,
                    blur * getResources().getDisplayMetrics().density) : null;
            mTitleRow.setTranslationZ(blur > 0 ? 1 : 0);
            mMenuSlot.setTranslationZ(blur > 0 ? 1 : 0);
            mTitleRow.setClickable(blur > 0);
            requestLayout();
        }
        android.graphics.drawable.Drawable backdrop = floating ? mWorkspaceBlur : mTitleBlur;
        if (backdrop == null) mTitleRow.setBackgroundColor(tint);
        else mTitleRow.setBackground(new android.graphics.drawable.LayerDrawable(
                new android.graphics.drawable.Drawable[]{backdrop, new android.graphics.drawable.ColorDrawable(tint)}));
        mLabel.setTextColor(WindowSurfaceManager.chromeColor(theme, title, "color", mTitleColor));
        org.json.JSONObject control = theme == null ? null : theme.optJSONObject("title-bar-control" + suffix);
        android.widget.Button[] controls = {mMinimize, mMode, mClose};
        boolean customFill = control != null && (control.has("background") || control.has("radius"));
        for (int i = 0; i < controls.length; ++i) {
            android.widget.Button button = controls[i];
            button.setTextColor(control != null && control.has("color")
                    ? android.content.res.ColorStateList.valueOf((int) control.optLong("color")) : mControlText);
            if (customFill) {
                android.graphics.drawable.Drawable.ConstantState original = mOriginalControls[i].getConstantState();
                if (original != null) {
                    android.graphics.drawable.Drawable painted = NativeStyle.chromeButtonFace(mOriginalControls[i], getContext(), control);
                    if (painted == mOriginalControls[i]) painted = original.newDrawable(getResources(), getContext().getTheme()).mutate();
                    if (control.has("background")) painted.setTint((int) control.optLong("background"));
                    button.setBackground(painted);
                }
            } else if (mCustomControlFill) {
                button.setBackground(mOriginalControls[i]);
            }
        }
        mCustomControlFill = customFill;
        if (floating) {
            boolean dark = (getResources().getConfiguration().uiMode
                    & android.content.res.Configuration.UI_MODE_NIGHT_MASK)
                    == android.content.res.Configuration.UI_MODE_NIGHT_YES;
            org.json.JSONObject frame = theme == null ? null : theme.optJSONObject("floating-window" + suffix);
            int edge = WindowSurfaceManager.chromeColor(theme, "floating-window" + suffix, "borderColor",
                    dark ? 0xff303030 : 0xffd0d0d0);
            float width = frame == null ? 1 : (float) frame.optDouble("borderWidth", 1);
            if (frame != null && !frame.optBoolean("borderSolid", true)) width = 0;
            android.graphics.drawable.GradientDrawable outline = new android.graphics.drawable.GradientDrawable();
            double radiusDp = radiusOverride >= 0 ? radiusOverride
                    : frame == null ? DEFAULT_WINDOW_RADIUS_DP : frame.optDouble("radius", DEFAULT_WINDOW_RADIUS_DP);
            float radius = (float) (radiusDp * getResources().getDisplayMetrics().density);
            mOuterRadius = radius;
            PresentationHints.applyCornerRadius(this, radius);
            outline.setCornerRadius(radius);
            outline.setColor(android.graphics.Color.TRANSPARENT);
            outline.setStroke(Math.round(width * getResources().getDisplayMetrics().density), edge);
            setForeground(outline);
        } else {
            mOuterRadius = 0;
            setClipToOutline(false);
            setForeground(null);
        }
        updateContentMask();
    }
    ChromiumView pageSource() {
        return mContent instanceof ChromiumView ? (ChromiumView) mContent : null;
    }

    int visiblePageTop() {
        View header = mMenuSlot.isShown() ? mMenuSlot : mTitleRow;
        if (!header.isShown()) return Integer.MIN_VALUE;
        int[] xy = new int[2];
        header.getLocationOnScreen(xy);
        return xy[1] + header.getHeight();
    }

    private int underlapHeight() {
        if (mTitleBlur == null || mTitleRow.getVisibility() != VISIBLE) return 0;
        return mTitleRow.getMeasuredHeight() + (mMenuSlot.getVisibility() == VISIBLE ? mMenuSlot.getMeasuredHeight() : 0);
    }

    @Override protected void onMeasure(int widthSpec, int heightSpec) {
        super.onMeasure(widthSpec, heightSpec);
        int underlap = underlapHeight();
        if (underlap > 0) mContentFrame.measure(
                MeasureSpec.makeMeasureSpec(mContentFrame.getMeasuredWidth(), MeasureSpec.EXACTLY),
                MeasureSpec.makeMeasureSpec(mContentFrame.getMeasuredHeight() + underlap, MeasureSpec.EXACTLY));
    }

    @Override protected void onLayout(boolean changed, int l, int t, int r, int b) {
        super.onLayout(changed, l, t, r, b);
        int underlap = underlapHeight();
        if (underlap > 0) {
            mContentFrame.offsetTopAndBottom(-underlap);
            if (mWindowStrip != null) mWindowStrip.offsetTopAndBottom(-underlap);
        }
        updateContentMask();
    }
    private void updateContentMask() {
        if (!mChromePainted) return;
        // Each WebContentsView has an independently composited buffer. Express
        // the same outer window in each buffer's coordinates.
        for (int i = 0; i < mContentFrame.getChildCount(); i++) {
            View child = mContentFrame.getChildAt(i);
            if (!(child instanceof ChromiumView)) continue;
            int left = -mContentFrame.getLeft() - child.getLeft();
            int top = -mContentFrame.getTop() - child.getTop();
            ((ChromiumView) child).setWorkspaceCornerMask(mOuterRadius, left, top, getWidth(), getHeight());
        }
    }
    boolean chromeOwnsPoint(float x, float y) {
        return WindowSurfaceManager.containsScreenPoint(mTitleRow, x, y) ||
                WindowSurfaceManager.containsScreenPoint(mMenuSlot, x, y) ||
                WindowSurfaceManager.containsScreenPoint(mResizeGrip, x, y) ||
                isWindowStripTouch(x, y);
    }
    boolean isTitleDrag(float x, float y) {
        if (mTitleRow.getVisibility() != View.VISIBLE) return false;
        int[] location = new int[2]; mLabel.getLocationOnScreen(location);
        return x >= location[0] && x < location[0] + mLabel.getWidth()
                && y >= location[1] && y < location[1] + mLabel.getHeight();
    }
    boolean isWindowStripTouch(float x, float y) {
        if (mWindowStrip == null || !mWindowStrip.isShown()) return false;
        int[] location = new int[2]; mWindowStrip.getLocationOnScreen(location);
        return x >= location[0] && x < location[0] + mWindowStrip.getWidth()
                && y >= location[1] && y < location[1] + mWindowStrip.getHeight();
    }
    void setWindowStrip(View strip) {
        if (mWindowStrip != null) removeView(mWindowStrip);
        mWindowStrip = strip;
        if (strip != null) {
            addView(strip, new LinearLayout.LayoutParams(
                    LayoutParams.MATCH_PARENT, LayoutParams.WRAP_CONTENT));
        }
    }
    @Override protected void dispatchDraw(android.graphics.Canvas canvas) {
        super.dispatchDraw(canvas);
        if (mMenu instanceof NativeMenuBar && mMenu.isShown()) {
            android.graphics.Rect borderBox = new android.graphics.Rect(0, 0, mMenu.getWidth(), mMenu.getHeight());
            offsetDescendantRectToMyCoords(mMenu, borderBox);
            ((NativeMenuBar) mMenu).drawMenuShadow(canvas, borderBox);
        }
    }
    void setMenuView(View menu) {
        if (mMenu == menu) return;
        if (mMenu instanceof NativeMenuBar) ((NativeMenuBar) mMenu).setShadowHost(null);
        if (mMenu != null) mMenuSlot.removeView(mMenu);
        mMenu = menu;
        if (menu instanceof NativeMenuBar) ((NativeMenuBar) menu).setShadowHost(this);
        mMenuSlot.setVisibility(menu == null ? View.GONE : View.VISIBLE);
        if (menu != null) mMenuSlot.addView(menu, new android.widget.FrameLayout.LayoutParams(
                LayoutParams.MATCH_PARENT, LayoutParams.WRAP_CONTENT));
    }
}
