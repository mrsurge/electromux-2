// Copyright (c) 2026 Electromux contributors.
// Use of this source code is governed by the MIT license in Electron's root LICENSE file.
package org.electromux.host;

import org.json.JSONException;
import org.json.JSONObject;

/** Plain presentation data; does not contain Chromium, Node or window ownership. */
final class PresentationHints {
    final String role;
    final String placement;
    final String animation;

    private PresentationHints(String role, String placement, String animation) {
        this.role = role;
        this.placement = placement;
        this.animation = animation;
    }

    static boolean isPlacement(String value) {
        return value.equals("center-owner") || value.equals("center-screen") || value.equals("center")
                || value.equals("top-left") || value.equals("top-center") || value.equals("top-right")
                || value.equals("center-left") || value.equals("center-right")
                || value.equals("bottom-left") || value.equals("bottom-center") || value.equals("bottom-right")
                || value.equals("bottom");
    }

    static boolean validOffset(String value) {
        try {
            boolean percent = value.endsWith("%");
            if (!percent && !value.endsWith("px")) return false;
            double number = Double.parseDouble(value.substring(0, value.length() - (percent ? 1 : 2)));
            return Double.isFinite(number) && Math.abs(number) <= (percent ? 1000 : 32768);
        } catch (NumberFormatException error) { return false; }
    }

    static double offsetPixels(String value, int extent, float density) {
        boolean percent = value.endsWith("%");
        double number = Double.parseDouble(value.substring(0, value.length() - (percent ? 1 : 2)));
        return number * (percent ? extent / 100.0 : density);
    }

    static void applyCornerRadius(android.view.View view, float radius) {
        view.setOutlineProvider(new android.view.ViewOutlineProvider() {
            @Override
            public void getOutline(android.view.View target, android.graphics.Outline outline) {
                outline.setRoundRect(0, 0, target.getWidth(), target.getHeight(), radius);
            }
        });
        view.setClipToOutline(radius > 0);
        view.invalidateOutline();
    }

    static float animatorScale(android.content.Context context) {
        if (android.os.Build.VERSION.SDK_INT >= 33) return android.animation.ValueAnimator.getDurationScale();
        return android.provider.Settings.Global.getFloat(context.getContentResolver(),
                android.provider.Settings.Global.ANIMATOR_DURATION_SCALE, 1);
    }

    static float windowScale(android.content.Context context) {
        return android.provider.Settings.Global.getFloat(context.getContentResolver(),
                android.provider.Settings.Global.WINDOW_ANIMATION_SCALE, 1);
    }

    static boolean animationsEnabled(android.content.Context context) {
        return android.animation.ValueAnimator.areAnimatorsEnabled()
                && animatorScale(context) > 0 && windowScale(context) > 0;
    }

    static boolean validTiming(String timing) {
        if (timing.equals("system")) return true;
        try {
            boolean multiplier = timing.endsWith("x");
            if (!multiplier && !timing.endsWith("ms")) return false;
            double number = Double.parseDouble(timing.substring(0, timing.length() - (multiplier ? 1 : 2)));
            return Double.isFinite(number) && (multiplier ? number >= .01 && number <= 100 : number >= 0 && number <= 60000);
        } catch (NumberFormatException error) { return false; }
    }

    static long duration(android.content.Context context, String timing, long base) {
        if (!animationsEnabled(context)) return 0;
        if (timing.equals("system")) return base;
        boolean multiplier = timing.endsWith("x");
        double number = Double.parseDouble(timing.substring(0, timing.length() - (multiplier ? 1 : 2)));
        double wall = multiplier ? base / number : number;
        return Math.round(wall / animatorScale(context));
    }

    static long watchdog(android.content.Context context, long nominalDuration) {
        return Math.max(1000, Math.round(nominalDuration * animatorScale(context)) + 500);
    }

    static String defaultExit(String enter) {
        return enter.equals("pop-up-from-bottom") ? "pop-down-to-bottom" : enter;
    }

    static boolean validAnimationPair(String enter, String exit) {
        if (enter.equals("system") || exit.equals("system"))
            return enter.equals("system") && exit.equals("system");
        return (enter.equals("none") || enter.equals("fade") || enter.equals("pop-up-from-bottom") || enter.equals("rise-fade"))
                && (exit.equals("none") || exit.equals("fade") || exit.equals("pop-down-to-bottom") || exit.equals("rise-fade"));
    }

    static void applyAnimation(android.view.Window window, String enter, String exit) {
        if (!animationsEnabled(window.getContext()) || (enter.equals("none") && exit.equals("none"))) {
            window.setWindowAnimations(0); return;
        }
        if (enter.equals("system") && exit.equals("system")) return;
        if (enter.equals("rise-fade") || exit.equals("rise-fade")) {
            window.setWindowAnimations(0);
            return;
        }
        int style;
        if (enter.equals("fade")) {
            style = exit.equals("fade") ? R.style.ElectromuxDialogFade
                    : exit.equals("none") ? R.style.ElectromuxDialogFadeNone : R.style.ElectromuxDialogFadePop;
        } else if (enter.equals("pop-up-from-bottom")) {
            style = exit.equals("fade") ? R.style.ElectromuxDialogPopFade
                    : exit.equals("none") ? R.style.ElectromuxDialogPopNone : R.style.ElectromuxDialogPopUp;
        } else {
            style = exit.equals("fade") ? R.style.ElectromuxDialogNoneFade : R.style.ElectromuxDialogNonePop;
        }
        window.setWindowAnimations(style);
    }

    static PresentationHints fromJson(JSONObject object) throws JSONException {
        String role = object.optString("role", "dialog");
        String placement = object.optString("placement", "center-owner");
        String animation = object.optString("animation", "system");
        if (!role.equals("dialog")) throw new JSONException("Only native dialog is implemented");
        if (!isPlacement(placement)) {
            throw new JSONException("Unsupported dialog placement");
        }
        if (!validAnimationPair(animation, defaultExit(animation))) {
            throw new JSONException("Unsupported dialog animation");
        }
        return new PresentationHints(role, placement, animation);
    }
}
