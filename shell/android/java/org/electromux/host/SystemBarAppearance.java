// Copyright (c) 2026 Electromux contributors.
// Use of this source code is governed by the MIT license in Electron's root LICENSE file.
package org.electromux.host;

import android.content.res.Configuration;
import android.content.Context;
import android.content.ContextWrapper;
import android.graphics.Color;
import android.view.Window;
import androidx.core.graphics.ColorUtils;
import androidx.core.view.WindowInsetsControllerCompat;

/** Match icons to the background actually drawn behind each system bar. */
final class SystemBarAppearance {
    static void apply(Window window) {
        if (window == null) return;
        boolean light = (window.getContext().getResources().getConfiguration().uiMode
                & Configuration.UI_MODE_NIGHT_MASK) != Configuration.UI_MODE_NIGHT_YES;
        WindowInsetsControllerCompat controller =
                new WindowInsetsControllerCompat(window, window.getDecorView());
        Integer background = null;
        Context context = window.getContext();
        while (context instanceof ContextWrapper) {
            if (context instanceof HostActivity) {
                background = ((HostActivity) context).getStatusBarBackground();
                break;
            }
            Context base = ((ContextWrapper) context).getBaseContext();
            if (base == context) break;
            context = base;
        }
        controller.setAppearanceLightStatusBars(background == null ? light
                : ColorUtils.calculateContrast(Color.BLACK, background)
                        >= ColorUtils.calculateContrast(Color.WHITE, background));
        controller.setAppearanceLightNavigationBars(light);
    }
}
