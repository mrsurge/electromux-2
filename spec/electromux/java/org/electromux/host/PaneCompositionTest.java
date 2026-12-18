// Copyright (c) 2026 Electromux contributors.
// Use of this source code is governed by the MIT license in Electron's root LICENSE file.
package org.electromux.host;

public final class PaneCompositionTest {
    public static void main(String[] args) {
        // Exercise a pane moving across three independent workspace windows,
        // including empty windows. No pane may overlap another media/browser pair.
        for (int bottom = 0; bottom <= 4; ++bottom) {
            for (int middle = 0; middle <= 4; ++middle) {
                for (int top = 0; top <= 4; ++top) {
                    int[] counts = {bottom, middle, top};
                    int remaining = bottom + middle + top;
                    int previous = Integer.MIN_VALUE;
                    for (int i = 0; i < counts.length; ++i) {
                        int owner = PaneComposition.ownerOrder(counts.length - i, remaining);
                        if (owner - 1 <= previous) throw new AssertionError("overlapping owner");
                        previous = owner;
                        for (int j = 0; j < counts[i]; ++j) {
                            int pane = PaneComposition.paneOrder(owner, j);
                            if (pane - 1 <= previous) throw new AssertionError("overlapping pane");
                            previous = pane;
                        }
                        remaining -= counts[i];
                    }
                    if (previous != -2) throw new AssertionError("native chrome overlap");
                }
            }
        }
        System.out.println("PASS 125 workspace/pane layer configurations");
    }
}
