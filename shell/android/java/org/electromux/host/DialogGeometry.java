// Copyright (c) 2026 Electromux contributors. MIT license.
package org.electromux.host;

/** Native dialog clearance on one axis, in physical pixels. */
final class DialogGeometry {
    final int before;
    final int after;

    private DialogGeometry(int before, int after) {
        this.before = before;
        this.after = after;
    }

    static int leadingShare(int before, int total, int budget) {
        return Math.round(before * (budget / (float) total));
    }

    static DialogGeometry constrain(int before, int after, int available) {
        int budget = Math.max(0, available);
        int total = before + after;
        if (total <= budget) return new DialogGeometry(before, after);
        int first = leadingShare(before, total, budget);
        return new DialogGeometry(first, budget - first);
    }

    static DialogGeometry horizontal(int frameWidth, int preferredWidth, float density,
            int decorPadding, int left, int right) {
        int minimum = Math.min(preferredWidth, Math.round(240 * density) + decorPadding);
        return constrain(left, right, frameWidth - minimum);
    }

    static DialogGeometry vertical(int frameHeight, int measuredHeight, int top, int bottom) {
        DialogGeometry viewport = constrain(top, bottom, frameHeight);
        return constrain(viewport.before, viewport.after, frameHeight - measuredHeight);
    }

    int contentSize(int extent, int preferred) {
        return Math.min(preferred, extent - before - after);
    }

    int centerOffset() {
        return (before - after) / 2;
    }
}
