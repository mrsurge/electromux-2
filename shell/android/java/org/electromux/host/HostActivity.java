// Copyright 2013 The Chromium Authors
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

package org.electromux.host;

import android.app.Activity;
import android.app.AlertDialog;
import android.content.DialogInterface;
import android.content.Intent;
import android.net.Uri;
import android.os.Build;
import android.os.Bundle;
import android.text.TextUtils;
import android.view.Gravity;
import android.view.KeyEvent;
import android.view.MotionEvent;
import android.view.View;
import android.view.ViewGroup;
import android.view.ViewGroup.LayoutParams;
import android.view.WindowManager;
import android.widget.FrameLayout;
import android.widget.LinearLayout;
import android.window.OnBackInvokedCallback;
import android.window.OnBackInvokedDispatcher;

import androidx.core.graphics.Insets;
import androidx.core.view.ViewCompat;
import androidx.core.view.WindowInsetsCompat;

import org.chromium.android_webview.AwContentsClient;
import org.chromium.android_webview.AwDevToolsServer;
import org.chromium.android_webview.AwGeolocationPermissions;
import org.chromium.android_webview.AwSettings;
import org.chromium.android_webview.AwRenderProcessGoneDetail;
import org.chromium.base.Log;
import org.chromium.android_webview.JsResultReceiver;
import org.chromium.content_public.browser.NavigationController;
import org.chromium.content_public.browser.WebContents;
import org.chromium.content_public.browser.WebContentsObserver;

import java.net.MalformedURLException;
import java.net.URL;

/** Direct Chromium host for the bundled reference page and Electron window surfaces. */
public class HostActivity extends Activity {
    private static final String TAG = "HostActivity";
    private static final String INITIAL_URL = "file:///android_asset/index.html";
    private String mLastCommittedUrl = INITIAL_URL;
    private boolean mHostResumed;
    private View mShellBackdrop;
    private android.widget.FrameLayout mWindowWorkspace;
    private android.widget.FrameLayout mWorkspaceBase;
    private KeyboardTaskbar mKeyboardTaskbar;

    private boolean consumingTaskbarSwipe;
    private MotionEvent pendingHandleDown;

    private void clearPendingHandleDown() {
        if (pendingHandleDown != null) {
            pendingHandleDown.recycle();
            pendingHandleDown = null;
        }
    }

    @Override public boolean dispatchTouchEvent(MotionEvent event) {
        int action = event.getActionMasked();
        if (action == MotionEvent.ACTION_DOWN) {
            clearPendingHandleDown();
            consumingTaskbarSwipe = false;
            if (mKeyboardTaskbar != null && mKeyboardTaskbar.hitCollapsedHandle(event)
                    && event.getToolType(0) == MotionEvent.TOOL_TYPE_FINGER) {
                // A page can act on pointerdown; cancellation cannot undo that action.
                pendingHandleDown = MotionEvent.obtain(event);
                return true;
            }
        }
        if (pendingHandleDown != null) {
            if (action == MotionEvent.ACTION_CANCEL || !mKeyboardTaskbar.hitCollapsedHandle(pendingHandleDown)) {
                consumingTaskbarSwipe = true;
            } else {
                float horizontal = Math.abs(event.getRawX() - pendingHandleDown.getRawX());
                float rise = pendingHandleDown.getRawY() - event.getRawY();
                int threshold = mKeyboardTaskbar.swipeThreshold();
                if (event.getPointerCount() == 1 && rise > threshold && rise > horizontal) {
                    consumingTaskbarSwipe = true;
                    mKeyboardTaskbar.reveal();
                } else if (action == MotionEvent.ACTION_MOVE && Math.max(horizontal, Math.abs(rise)) <= threshold) {
                    return true;
                } else {
                    // Deliver the original down before the tap's up or the first drag/pinch event.
                    super.dispatchTouchEvent(pendingHandleDown);
                }
            }
            clearPendingHandleDown();
        }
        if (!consumingTaskbarSwipe) return super.dispatchTouchEvent(event);
        if (action == MotionEvent.ACTION_UP || action == MotionEvent.ACTION_CANCEL) consumingTaskbarSwipe = false;
        return true;
    }

    KeyboardTaskbar keyboardTaskbar() { return mKeyboardTaskbar; }

    android.widget.FrameLayout windowWorkspace() { return mWindowWorkspace; }
    void enableWorkspaceBack() {
        if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.TIRAMISU)
            getOnBackInvokedDispatcher().registerOnBackInvokedCallback(
                    OnBackInvokedDispatcher.PRIORITY_DEFAULT, mOnBackInvokedCallback);
    }

    private boolean mOpenDemoOwner;
    private boolean mUsesManagedBacking;
    private Integer mStatusBarBackground;
    Integer getStatusBarBackground() { return mStatusBarBackground; }
    private WebContentsObserver mWebContentsObserver;
    private ChromiumView mChromiumView;
    private WebContents mWebContents;
    private NavigationController mNavigationController;
    private final OnBackInvokedCallback mOnBackInvokedCallback =
            Build.VERSION.SDK_INT >= Build.VERSION_CODES.TIRAMISU
                    ? () -> {
                        if (!WindowSurfaceManager.workspaceBack() && mNavigationController != null) mNavigationController.goBack();
                    }
                    : null;

    @Override
    public void onCreate(Bundle savedInstanceState) {
        super.onCreate(savedInstanceState);

        HostResourceProvider.registerResources(this);

        ((HostApplication) getApplication()).ensureBrowserStarted();

        setContentView(R.layout.host_activity);
        SystemBarAppearance.apply(getWindow());
        if (getActionBar() != null) getActionBar().hide();
        View root = findViewById(R.id.host_activity);
        ViewCompat.setOnApplyWindowInsetsListener(
                root,
                (view, insets) -> {
                    Insets safeArea =
                            insets.getInsets(
                                    WindowInsetsCompat.Type.systemBars()
                                            | WindowInsetsCompat.Type.displayCutout());
                    view.setPadding(safeArea.left, safeArea.top, safeArea.right, safeArea.bottom);
                    if (mKeyboardTaskbar != null) {
                        boolean docked = insets.isVisible(WindowInsetsCompat.Type.ime())
                                && insets.getInsets(WindowInsetsCompat.Type.ime()).bottom > safeArea.bottom;
                        if (mKeyboardTaskbar.setDocked(docked))
                            WindowSurfaceManager.keyboardChanged(this);
                    }
                    return insets;
                });
        root.requestApplyInsets();

        mChromiumView = createChromiumView();

        mWebContents = mChromiumView.getWebContents();
        mNavigationController = mWebContents.getNavigationController();
        LinearLayout contentContainer = (LinearLayout) findViewById(R.id.content_container);
        mChromiumView.setLayoutParams(
                new LinearLayout.LayoutParams(
                        LayoutParams.MATCH_PARENT, LayoutParams.MATCH_PARENT, 1f));
        android.widget.FrameLayout stack = new android.widget.FrameLayout(this);
        contentContainer.addView(stack, new LinearLayout.LayoutParams(-1, -1));
        mWorkspaceBase = new android.widget.FrameLayout(this);
        stack.addView(mWorkspaceBase, new android.widget.FrameLayout.LayoutParams(-1, -1));
        mWorkspaceBase.addView(mChromiumView, new android.widget.FrameLayout.LayoutParams(-1, -1));
        mWindowWorkspace = new android.widget.FrameLayout(this);
        stack.addView(mWindowWorkspace, new android.widget.FrameLayout.LayoutParams(-1, -1));
        mKeyboardTaskbar = new KeyboardTaskbar(this);
        stack.addView(mKeyboardTaskbar, new android.widget.FrameLayout.LayoutParams(
                -1, -2, android.view.Gravity.BOTTOM));
        mChromiumView.requestFocus();

        String startupUrl = getUrlFromIntent(getIntent());
        if (TextUtils.isEmpty(startupUrl)) {
            startupUrl = NodeRuntime.hasDemo ? INITIAL_URL : "about:blank";
        }

        mOpenDemoOwner = NodeRuntime.hasDemo && INITIAL_URL.equals(startupUrl);
        mUsesManagedBacking = mOpenDemoOwner || "about:blank".equals(startupUrl);
        WindowSurfaceManager.attach(this);
        NativeFilePicker.attach(this);
        if (mUsesManagedBacking) {
            mChromiumView.getAwContents().loadUrl("about:blank");
        } else if (savedInstanceState == null
                || !mChromiumView.getAwContents().restoreState(savedInstanceState)) {
            mChromiumView.getAwContents().loadUrl(startupUrl);
        }
        AwSettings.setShouldDownloadFaviconsGlobal();

        observeRootContents();
    }

    void setShellBackdrop(View backdrop) {
        android.widget.FrameLayout container = mWorkspaceBase;
        if (mShellBackdrop != null) container.removeView(mShellBackdrop);
        mShellBackdrop = backdrop;
        // Root and managed windows may share a crashed renderer. Shell
        // refreshes can run between root removal and replacement attachment.
        if (mChromiumView != null)
            mChromiumView.setVisibility(backdrop == null ? View.VISIBLE : View.GONE);
        if (backdrop != null) container.addView(backdrop,
                new android.widget.FrameLayout.LayoutParams(LayoutParams.MATCH_PARENT, LayoutParams.MATCH_PARENT));
    }

    void setManagedBackingBackground(int color) {
        // Explicit reference pages own their background. App windows share a blank backing view.
        if (!mUsesManagedBacking || mChromiumView == null) return;
        android.content.res.TypedArray colors = obtainStyledAttributes(
                new int[] {android.R.attr.colorBackground});
        int themeBackground;
        try { themeBackground = colors.getColor(0, android.graphics.Color.BLACK); }
        finally { colors.recycle(); }
        mStatusBarBackground = androidx.core.graphics.ColorUtils.compositeColors(
                color, themeBackground);
        findViewById(R.id.host_activity).setBackgroundColor(color);
        mChromiumView.getAwContents().setBackgroundColor(color);
        SystemBarAppearance.apply(getWindow());
    }

    private void observeRootContents() {
        mWebContentsObserver = new WebContentsObserver(mWebContents) {
            @Override
            public void navigationEntriesChanged() {
                if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.TIRAMISU) {
                    if (mOpenDemoOwner || mWindowWorkspace.getChildCount() > 0 || mNavigationController.canGoBack()) {
                        HostActivity.this
                                .getOnBackInvokedDispatcher()
                                .registerOnBackInvokedCallback(
                                        OnBackInvokedDispatcher.PRIORITY_DEFAULT,
                                        mOnBackInvokedCallback);
                    } else if (!mOpenDemoOwner && mWindowWorkspace.getChildCount() == 0 && !mNavigationController.canGoBack()) {
                        HostActivity.this
                                .getOnBackInvokedDispatcher()
                                .unregisterOnBackInvokedCallback(mOnBackInvokedCallback);
                    }
                }
            }
        };
    }

    @Override
    protected void onPause() {
        if (pendingHandleDown != null) {
            clearPendingHandleDown();
            consumingTaskbarSwipe = true;
        }
        mHostResumed = false;
        WindowSurfaceManager.setResumed(this, false);
        if (mChromiumView != null) mChromiumView.getAwContents().onPause();
        super.onPause();
    }

    @Override
    protected void onResume() {
        mHostResumed = true;
        super.onResume();
        WindowSurfaceManager.setResumed(this, true);
        if (mChromiumView != null) mChromiumView.getAwContents().onResume();
        if (mOpenDemoOwner) openDemoOwnerWhenReady(0);
    }

    private void openDemoOwnerWhenReady(int attempt) {
        if (!mHostResumed || isFinishing() || isDestroyed()) return;
        if (NodeRuntime.requestPresentationDemo("ipc-owner")) return;
        if (attempt < 100) getWindow().getDecorView().postDelayed(
                () -> openDemoOwnerWhenReady(attempt + 1), 100);
        else Log.e(TAG, "Electron demo owner did not become ready");
    }

    @Override
    protected void onSaveInstanceState(Bundle outState) {
        super.onSaveInstanceState(outState);
        if (mChromiumView != null) mChromiumView.getAwContents().saveState(outState);
    }

    @Override
    public void onDestroy() {
        NativeFilePicker.detach(this, isChangingConfigurations());
        WindowSurfaceManager.detach(this, isChangingConfigurations());
        if (mWebContentsObserver != null) mWebContentsObserver.observe(null);
        if (mChromiumView != null) {
            ViewGroup parent = (ViewGroup) mChromiumView.getParent();
            if (parent != null) parent.removeView(mChromiumView);
            mChromiumView.destroy();
        }
        super.onDestroy();
    }

    @Override
    @SuppressWarnings("deprecation")
    protected void onActivityResult(int request, int result, Intent data) {
        super.onActivityResult(request, result, data);
        if (!DocumentSelection.onResult(request, result, data))
            NativeFilePicker.onResult(this, request, result, data);
    }

    private void recoverRenderer(ChromiumView failedView, boolean crashed) {
        if (failedView != mChromiumView) return;
        Log.w(TAG, "Renderer exited; crashed=%s. Recreating page in the same host process.", crashed);
        if (mWebContentsObserver != null) {
            mWebContentsObserver.observe(null);
            mWebContentsObserver = null;
        }
        if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.TIRAMISU) {
            getOnBackInvokedDispatcher().unregisterOnBackInvokedCallback(mOnBackInvokedCallback);
        }
        mChromiumView = null;
        ViewGroup parent = (ViewGroup) failedView.getParent();
        int position = parent == null ? -1 : parent.indexOfChild(failedView);
        ViewGroup.LayoutParams layout = failedView.getLayoutParams();
        if (parent != null) parent.removeView(failedView);
        failedView.destroy();
        mNavigationController = null;
        mWebContents = null;
        getIntent().setData(Uri.parse(mOpenDemoOwner ? INITIAL_URL : mLastCommittedUrl));
        // Recreate only after returning from the native renderer-exit callback.
        getWindow().getDecorView().post(() -> {
            if (isFinishing() || isDestroyed()) return;
            if (((HostApplication) getApplication()).allowAutomaticRendererRecovery()) {
                restoreRootView(parent, position, layout);
            } else {
                new AlertDialog.Builder(this)
                        .setTitle("Page stopped repeatedly")
                        .setMessage("Reload the page or close this window.")
                        .setPositiveButton("Reload", (dialog, which) -> restoreRootView(parent, position, layout))
                        .setNegativeButton("Close", (dialog, which) -> finish())
                        .setCancelable(false)
                        .show();
            }
        });
    }

    private void restoreRootView(ViewGroup parent, int position, ViewGroup.LayoutParams layout) {
        if (isFinishing() || isDestroyed() || parent == null || mChromiumView != null) return;
        mChromiumView = createChromiumView();
        mWebContents = mChromiumView.getWebContents();
        mNavigationController = mWebContents.getNavigationController();
        mChromiumView.setVisibility(mShellBackdrop == null ? View.VISIBLE : View.GONE);
        parent.addView(mChromiumView, Math.min(position, parent.getChildCount()), layout);
        observeRootContents();
        if (mHostResumed) mChromiumView.getAwContents().onResume();
        else mChromiumView.getAwContents().onPause();
        mChromiumView.getAwContents().loadUrl(mLastCommittedUrl);
    }

    private ChromiumView createChromiumView() {
        ChromiumView containerView = new ChromiumView(this, true);
        containerView.setHostBackdropCompositionOrder();
        NodeRuntime.bindDemoView(containerView);
        AwContentsClient awContentsClient =
                new HostContentsClient() {
                    private View mCustomView;

                    @Override
                    public void handleJsConfirm(
                            String url, String message, JsResultReceiver receiver) {
                        String title = "From ";
                        try {
                            URL javaUrl = new URL(url);
                            title += javaUrl.getProtocol() + "://" + javaUrl.getHost();
                            if (javaUrl.getPort() != -1) {
                                title += ":" + javaUrl.getPort();
                            }
                        } catch (MalformedURLException e) {
                            title += url;
                        }

                        new AlertDialog.Builder(containerView.getContext())
                                .setTitle(title)
                                .setMessage(message)
                                .setPositiveButton(
                                        "OK",
                                        new DialogInterface.OnClickListener() {
                                            @Override
                                            public void onClick(
                                                    DialogInterface dialogInterface, int i) {
                                                receiver.confirm();
                                            }
                                        })
                                .setNegativeButton(
                                        "Cancel",
                                        new DialogInterface.OnClickListener() {
                                            @Override
                                            public void onClick(
                                                    DialogInterface dialogInterface, int i) {
                                                receiver.cancel();
                                            }
                                        })
                                .create()
                                .show();
                    }

                    @Override
                    public boolean onRenderProcessGone(AwRenderProcessGoneDetail detail) {
                        recoverRenderer(containerView, detail.didCrash());
                        return true;
                    }

                    @Override
                    public void onPageCommitVisible(String url) {
                        if (!url.startsWith("chrome:") && !url.startsWith("devtools:")) {
                            mLastCommittedUrl = url;
                        }
                    }

                    @Override
                    public void onShowCustomView(
                            View view, AwContentsClient.CustomViewCallback callback) {
                        getWindow()
                                .setFlags(
                                        WindowManager.LayoutParams.FLAG_FULLSCREEN,
                                        WindowManager.LayoutParams.FLAG_FULLSCREEN);

                        getWindow()
                                .addContentView(
                                        view,
                                        new FrameLayout.LayoutParams(
                                                ViewGroup.LayoutParams.MATCH_PARENT,
                                                ViewGroup.LayoutParams.MATCH_PARENT,
                                                Gravity.CENTER));
                        mCustomView = view;
                    }

                    @Override
                    public void onHideCustomView() {
                        getWindow().clearFlags(WindowManager.LayoutParams.FLAG_FULLSCREEN);
                        FrameLayout decorView = (FrameLayout) getWindow().getDecorView();
                        decorView.removeView(mCustomView);
                        mCustomView = null;
                    }

                    @Override
                    public boolean shouldOverrideKeyEvent(KeyEvent event) {
                        if (event.getKeyCode() == KeyEvent.KEYCODE_BACK) {
                            return true;
                        }
                        return false;
                    }

                    @Override
                    public void onGeolocationPermissionsShowPrompt(
                            String origin, AwGeolocationPermissions.Callback callback) {
                        callback.invoke(origin, false, false);
                    }
                };

        AwSurfaceFactory.initialize(containerView, awContentsClient);
        BrowserContextBridge.recordOwnership(this, containerView.getWebContents());
        AwDevToolsServer.setRemoteDebuggingEnabled(
                (getApplicationInfo().flags & android.content.pm.ApplicationInfo.FLAG_DEBUGGABLE) != 0);
        return containerView;
    }

    private static String getUrlFromIntent(Intent intent) {
        return intent != null ? intent.getDataString() : null;
    }

    @Override
    public boolean onKeyUp(int keyCode, KeyEvent event) {
        if (keyCode == KeyEvent.KEYCODE_BACK && WindowSurfaceManager.workspaceBack()) return true;
        if (keyCode == KeyEvent.KEYCODE_BACK) {
            if (mNavigationController != null && mNavigationController.canGoBack()) {
                mNavigationController.goBack();
                return true;
            }
        }

        return super.onKeyUp(keyCode, event);
    }
}
