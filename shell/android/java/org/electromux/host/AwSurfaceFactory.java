// Copyright (c) 2026 Electromux contributors.
// Use of this source code is governed by the MIT license in Electron's root LICENSE file.
package org.electromux.host;

import org.chromium.android_webview.AwBrowserContext;
import org.chromium.android_webview.AwContents;
import org.chromium.android_webview.AwContentsClient;
import org.chromium.android_webview.AwSettings;
import java.util.function.Function;

/** Direct AW creation shared by the reference host and additional surfaces. */
final class AwSurfaceFactory {
    static void initialize(ChromiumView view, AwContentsClient client) {
        initialize(view, null, aw -> client);
    }

    static void initialize(ChromiumView view, AwBrowserContext profile, Function<AwContents, AwContentsClient> clientFactory) {
        view.initialize(new AwContents(profile == null ? AwBrowserContext.getDefault() : profile, view,
                view.getContext(), view.getInternalAccessDelegate(),
                new ChromiumView.RoutingDrawFnAccess(), aw -> clientFactory.apply(aw)));
        AwSettings settings = view.getAwContents().getSettings();
        settings.setMediaPlaybackRequiresUserGesture(true);
        settings.setBuiltInZoomControls(true);
        settings.setDisplayZoomControls(false);
        settings.setUseWideViewPort(true);
        settings.setLoadWithOverviewMode(true);
        settings.setLayoutAlgorithm(AwSettings.LAYOUT_ALGORITHM_TEXT_AUTOSIZING);
        settings.setJavaScriptEnabled(true);
        settings.setDomStorageEnabled(true);
    }
}
