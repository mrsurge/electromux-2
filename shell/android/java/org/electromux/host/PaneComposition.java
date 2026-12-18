// Copyright (c) 2026 Electromux contributors.
// Use of this source code is governed by the MIT license in Electron's root LICENSE file.
package org.electromux.host;

/** SurfaceView reserves consecutive media/browser layers for the owner and each pane. */
final class PaneComposition {
    private PaneComposition() {}

    static int ownerOrder(int windowsFromTop, int panesAtOrAboveOwner) {
        return -2 * (windowsFromTop + panesAtOrAboveOwner);
    }

    static int paneOrder(int ownerOrder, int paneIndex) {
        return ownerOrder + 2 * (paneIndex + 1);
    }
}
