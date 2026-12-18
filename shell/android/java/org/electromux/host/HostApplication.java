// Copyright (c) 2026 Electromux contributors.
// Use of this source code is governed by the MIT license in Electron's root LICENSE file.
package org.electromux.host;

import android.app.Application;
import android.content.Context;
import android.os.SystemClock;
import java.io.File;

import org.chromium.android_webview.AwBrowserProcess;
import org.chromium.android_webview.AwLocaleConfig;
import org.chromium.android_webview.common.WebViewCachedFlags;
import org.chromium.base.CommandLine;
import org.chromium.base.ContextUtils;
import org.chromium.base.PathUtils;
import org.chromium.base.ThreadUtils;
import org.chromium.ui.base.ResourceBundle;

/** Owns initialization once per process, independently of Activity recreation. */
public class HostApplication extends Application {
    private boolean mBrowserStarted;
    private long mRecoveryWindowStart;
    private int mRecoveryCount;

    /** Bound automatic reloads so a repeatedly crashing page cannot loop forever. */
    public boolean allowAutomaticRendererRecovery() {
        ThreadUtils.assertOnUiThread();
        long now = SystemClock.elapsedRealtime();
        if (now - mRecoveryWindowStart > 60_000) {
            mRecoveryWindowStart = now;
            mRecoveryCount = 0;
        }
        return ++mRecoveryCount <= 2;
    }

    @Override
    protected void attachBaseContext(Context context) {
        super.attachBaseContext(context);
        ContextUtils.initApplicationContext(this);
        // Isolated renderer services cannot access the browser's private preferences.
        if (!ContextUtils.isIsolatedProcess()) {
            WebViewCachedFlags.init(getSharedPreferences("webview_flags", MODE_PRIVATE));
        }
        PathUtils.setPrivateDataDirectorySuffix("webview", "WebView");
        File commandLine = Application.getProcessName().equals(getPackageName())
                ? new File(getFilesDir(), "electromux-command-line") : null;
        if (commandLine != null && commandLine.isFile()) {
            CommandLine.initFromFile(commandLine.getAbsolutePath());
        } else {
            CommandLine.init(new String[] {"electromux"});
        }
        CommandLine.getInstance().appendSwitch("webview-sandboxed-renderer");
        ResourceBundle.setAvailablePakLocales(AwLocaleConfig.getWebViewSupportedPakLocales());
    }

    public void ensureBrowserStarted() {
        ThreadUtils.assertOnUiThread();
        if (mBrowserStarted) return;
        AwBrowserProcess.loadLibrary(null);
        NestedUiDispatcher.install();
        BrowserContextBridge.installFactory();
        ChromiumView.installDrawFnFunctionTable(false);
        AwBrowserProcess.configureChildProcessLauncherForTesting();
        // Direct embedder startup; unlike a provider, no framework WebView initializes us.
        AwBrowserProcess.startForTesting();
        mBrowserStarted = true;
        updateSystemTheme(getResources().getConfiguration());
        NodeRuntime.start(this, getFilesDir().getAbsolutePath() + "/node-runtime");
    }
    private void updateSystemTheme(android.content.res.Configuration configuration) {
        org.chromium.ui.native_theme.OsSettingsProviderAndroidBridge.setPreferredColorScheme(
                (configuration.uiMode & android.content.res.Configuration.UI_MODE_NIGHT_MASK)
                        == android.content.res.Configuration.UI_MODE_NIGHT_YES);
    }

    @Override public void onConfigurationChanged(android.content.res.Configuration configuration) {
        super.onConfigurationChanged(configuration);
        if (mBrowserStarted) updateSystemTheme(configuration);
    }

}
