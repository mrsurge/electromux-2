// Copyright (c) 2026 Electromux contributors.
// Use of this source code is governed by the MIT license in Electron's root LICENSE file.
package org.electromux.host;

import android.content.Context;
import android.content.res.Configuration;
import android.graphics.drawable.GradientDrawable;
import android.view.Gravity;
import android.view.MotionEvent;
import android.view.View;
import android.view.ViewConfiguration;
import android.widget.FrameLayout;

/** Activity overlay with a touch-transparent reveal handle above the workspace. */
final class KeyboardTaskbar extends FrameLayout {
    private final FrameLayout handle;
    private View strip;
    private boolean docked;
    private boolean collapsed;
    private boolean touching;
    private boolean collapsing;
    private final int[] handleLocation = new int[2];
    private final Runnable collapse = this::collapse;

    KeyboardTaskbar(Context context) {
        super(context);
        setVisibility(GONE);
        setClipChildren(true);
        handle = new FrameLayout(context);
        handle.setContentDescription("Reveal window taskbar");
        handle.setOnClickListener(view -> reveal()); // Accessibility activation.
        handle.setFocusable(false);
        boolean dark = (getResources().getConfiguration().uiMode & Configuration.UI_MODE_NIGHT_MASK)
                == Configuration.UI_MODE_NIGHT_YES;
        GradientDrawable face = new GradientDrawable();
        face.setColor(dark ? 0x99dddddd : 0x99555555);
        face.setCornerRadius(dp(2));
        View line = new View(context);
        line.setBackground(face);
        handle.addView(line, new LayoutParams(dp(48), dp(4), Gravity.CENTER));
        addView(handle, new LayoutParams(dp(72), dp(24), Gravity.BOTTOM | Gravity.CENTER_HORIZONTAL));
    }

    private int dp(int value) { return Math.round(value * getResources().getDisplayMetrics().density); }
    boolean isDocked() { return docked; }
    boolean setDocked(boolean value) {
        if (docked == value) return false;
        docked = value;
        return true;
    }

    void positionAboveKeyboard(int visibleBottom) {
        if (strip == null || !(getParent() instanceof View parent)) return;
        int[] origin = new int[2];
        parent.getLocationOnScreen(origin);
        setTranslationY(-Math.max(0, origin[1] + parent.getHeight() - visibleBottom));
    }

    void setStrip(View replacement) {
        boolean entering = strip == null;
        if (collapsing) collapsed = true;
        collapsing = false;
        if (strip != null) {
            strip.animate().cancel();
            removeView(strip);
        }
        strip = replacement;
        if (strip == null) {
            removeCallbacks(collapse);
            touching = false;
            collapsed = false;
            setVisibility(GONE);
            setTranslationY(0);
            return;
        }
        addView(strip, 0, new LayoutParams(-1, -2, Gravity.BOTTOM));
        setVisibility(VISIBLE);
        strip.setVisibility(collapsed ? GONE : VISIBLE);
        handle.setVisibility(collapsed ? VISIBLE : GONE);
        if (entering) scheduleCollapse(150);
    }

    private void scheduleCollapse(long delay) {
        removeCallbacks(collapse);
        postDelayed(collapse, delay);
    }

    private void collapse() {
        if (strip == null || touching || collapsed) return;
        collapsing = true;
        View current = strip;
        current.animate().translationY(current.getHeight()).alpha(0).setDuration(140)
                .withEndAction(() -> {
                    if (strip != current || touching) return;
                    collapsing = false;
                    collapsed = true;
                    current.setVisibility(GONE);
                    handle.setVisibility(VISIBLE);
                }).start();
    }

    void reveal() {
        if (strip == null) return;
        collapsed = false;
        handle.setVisibility(GONE);
        strip.setTranslationY(0);
        strip.setAlpha(1);
        strip.setVisibility(VISIBLE);
        scheduleCollapse(3000);
    }

    boolean hitCollapsedHandle(MotionEvent event) {
        if (!collapsed || !handle.isShown()) return false;
        handle.getLocationOnScreen(handleLocation);
        float x = event.getRawX() - handleLocation[0];
        float y = event.getRawY() - handleLocation[1];
        return x >= 0 && x < handle.getWidth() && y >= 0 && y < handle.getHeight();
    }

    int swipeThreshold() {
        return Math.max(dp(10), ViewConfiguration.get(getContext()).getScaledTouchSlop());
    }

    @Override public boolean dispatchTouchEvent(MotionEvent event) {
        if (collapsed) return false;
        int action = event.getActionMasked();
        if (strip != null && !collapsed && action == MotionEvent.ACTION_DOWN) {
            touching = true;
            collapsing = false;
            removeCallbacks(collapse);
            strip.animate().cancel();
            strip.setTranslationY(0);
            strip.setAlpha(1);
        }
        boolean handled = super.dispatchTouchEvent(event);
        if (touching && (action == MotionEvent.ACTION_UP || action == MotionEvent.ACTION_CANCEL)) {
            touching = false;
            if (strip != null && !collapsed) scheduleCollapse(3000);
        }
        return handled;
    }
}
