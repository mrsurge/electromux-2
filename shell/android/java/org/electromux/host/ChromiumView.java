// Copyright 2012 The Chromium Authors
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

package org.electromux.host;

import android.content.Context;
import android.content.Intent;
import android.content.res.Configuration;
import android.graphics.Bitmap;
import android.graphics.Canvas;
import android.graphics.PixelFormat;
import android.graphics.Rect;
import android.os.Bundle;
import android.os.Handler;
import android.os.HandlerThread;
import android.os.Trace;
import android.view.DragEvent;
import android.view.KeyEvent;
import android.view.MotionEvent;
import android.view.PixelCopy;
import android.view.Surface;
import android.view.SurfaceControl;
import android.view.SurfaceHolder;
import android.view.SurfaceView;
import android.view.TextureView;
import android.graphics.SurfaceTexture;
import android.view.View;
import android.view.WindowInsets;
import android.view.accessibility.AccessibilityNodeProvider;
import android.view.inputmethod.EditorInfo;
import android.view.inputmethod.InputConnection;
import android.widget.FrameLayout;

import org.chromium.android_webview.AwContents;
import org.chromium.android_webview.gfx.AwDrawFnImpl;
import org.chromium.base.Callback;
import org.chromium.content_public.browser.WebContents;

/**
 * Direct AwContents container, adapted from Chromium’s standalone shell.
 *
 * This class takes the place android.webkit.WebView would have in the production configuration.
 */
public class ChromiumView extends FrameLayout implements
        org.chromium.content_public.browser.SelectionPopupController.MagnifierSource {
    @Override
    public View getSelectionMagnifierSource() {
        SurfaceView surface = backdropSource();
        return surface == null ? this : surface;
    }

    private static HandlerThread sRenderThread;
    private static Handler sRenderThreadHandler;

    private AwContents mAwContents;
    private final AwContents.InternalAccessDelegate mInternalAccessDelegate;

    private HardwareView mHardwareView;
    private boolean mAttachedContents;
    private boolean mWorkspace;
    private boolean mWorkspaceActive;

    void setWorkspaceActive(boolean active) {
        if (mWorkspaceActive == active) return;
        mWorkspaceActive = active;
        onWindowFocusChanged(super.hasWindowFocus());
        updateRendererFocus();
    }

    @Override public boolean hasWindowFocus() {
        return super.hasWindowFocus() && (!mWorkspace || mWorkspaceActive);
    }

    private static boolean useWorkspaceSurfaceView() {
        // Explicit composition ordering is available from Android 16. Older
        // devices retain TextureView; diagnostics can select it on newer ones.
        return android.os.Build.VERSION.SDK_INT >= 36
                && !org.chromium.base.CommandLine.getInstance()
                        .hasSwitch("electromux-workspace-texture-view");
    }

    void enableWorkspaceRendering() {
        if (mWorkspace) return;
        if (isAttachedToWindow()) throw new IllegalStateException("Workspace rendering must precede attachment");
        mWorkspace = true;
        if (mHardwareView != null && !useWorkspaceSurfaceView()) {
            mHardwareView.enableTextures(this);
        }
    }

    void setWorkspaceCompositionOrder(int order) {
        if (!mWorkspace || mHardwareView == null || mHardwareView.mTexture != null
                || android.os.Build.VERSION.SDK_INT < 36) return;
        // Keep both surfaces below the Activity's native controls, with media
        // immediately below its own browser content. No surface reattachment.
        mHardwareView.getOverlaysView().setCompositionOrder(order - 1);
        mHardwareView.setCompositionOrder(order);
    }

    void setHostBackdropCompositionOrder() {
        if (mHardwareView == null || !useWorkspaceSurfaceView()) return;
        // The raw host is below every managed workspace window. Reserve the
        // bottom two layers above SurfaceView's own MIN_VALUE background layer.
        mHardwareView.getOverlaysView().setCompositionOrder(Integer.MIN_VALUE + 1);
        mHardwareView.setCompositionOrder(Integer.MIN_VALUE + 2);
    }

    private Rect mWindowVisibleDisplayFrameOverride;

    private static final class WaitableEvent {
        private final Object mLock = new Object();
        private boolean mSignaled;

        public void waitForEvent() {
            synchronized (mLock) {
                while (!mSignaled) {
                    try {
                        mLock.wait();
                    } catch (InterruptedException e) {
                        throw new RuntimeException(e);
                    }
                }
            }
        }

        public void signal() {
            synchronized (mLock) {
                assert !mSignaled;
                mSignaled = true;
                mLock.notifyAll();
            }
        }

    }

    public static void installDrawFnFunctionTable(boolean useVulkan) {
        AwDrawFnImpl.setDrawFnFunctionTable(ContextManager.getDrawFnFunctionTable(useVulkan));
    }

    private static class HardwareView extends SurfaceView implements SurfaceHolder.Callback {
        // Only accessed on UI thread.
        private int mWidth;
        private int mHeight;
        private int mLastScrollX;
        private int mLastScrollY;
        private boolean mHaveSurface;
        private TextureView mTexture;
        private TextureView mMediaTexture;
        private final java.util.concurrent.atomic.AtomicLong mPresentedFrames = new java.util.concurrent.atomic.AtomicLong();
        private int mSurfaceCreates;
        private int mSurfaceDestroys;
        private static int sDrawTraceSequence; // UI-thread cookies shared by all windows.

        void enableTextures(FrameLayout parent) {
            setVisibility(GONE);
            mOverlaysSurfaceView.setVisibility(GONE);
            // Texture-backed windows have no SurfaceControl overlay parent.
            // A null overlay surface selects AW_DRAW_FN_OVERLAYS_MODE_DISABLED,
            // keeping ordinary media in the Chromium compositor.
            sRenderThreadHandler.post(() -> mContextManager.setOverlaysSurface(null));
            mTexture = texture(parent, false);
        }

        void updateFrameRateHints(View source) {
            if (mTexture == null || android.os.Build.VERSION.SDK_INT
                    < android.os.Build.VERSION_CODES.VANILLA_ICE_CREAM) return;
            // AW sets these on its container. The workspace's actual drawing
            // child must carry the same hints into HWUI's frame-rate voting.
            float rate = source.getRequestedFrameRate();
            float velocity = source.getFrameContentVelocity();
            mTexture.setRequestedFrameRate(rate);
            mTexture.setFrameContentVelocity(velocity);
            if (mMediaTexture != null) {
                mMediaTexture.setRequestedFrameRate(rate);
                mMediaTexture.setFrameContentVelocity(velocity);
            }
        }

        private TextureView texture(FrameLayout parent, boolean media) {
            TextureView texture = new TextureView(getContext());
            texture.setOpaque(false);
            texture.setSurfaceTextureListener(new TextureView.SurfaceTextureListener() {
                private Surface surface;
                @Override public void onSurfaceTextureAvailable(SurfaceTexture buffer, int width, int height) {
                    surface = new Surface(buffer);
                    if (!media) mSurfaceCreates++;
                    resize(width, height);
                }
                private void resize(int width, int height) {
                    Surface target = surface;
                    if (!media) { mWidth = width; mHeight = height; mHaveSurface = true; }
                    sRenderThreadHandler.post(() -> {
                        if (media) mContextManager.setOverlaysSurface(target);
                        else mContextManager.setSurface(target, width, height);
                    });
                }
                @Override public void onSurfaceTextureSizeChanged(SurfaceTexture buffer, int width, int height) {
                    resize(width, height);
                }
                @Override public boolean onSurfaceTextureDestroyed(SurfaceTexture buffer) {
                    if (!media) { mHaveSurface = false; mSurfaceDestroys++; }
                    WaitableEvent done = new WaitableEvent();
                    sRenderThreadHandler.post(() -> {
                        if (media) mContextManager.setOverlaysSurface(null);
                        else mContextManager.setSurface(null, 0, 0);
                        done.signal();
                    });
                    done.waitForEvent();
                    surface.release(); surface = null;
                    return true;
                }
                @Override public void onSurfaceTextureUpdated(SurfaceTexture buffer) {}
            });
            parent.addView(texture, new FrameLayout.LayoutParams(-1, -1));
            return texture;
        }
        private boolean mPresentationActive;
        private float mPresentationAlpha = 1;
        private volatile Runnable mNextPresentedFrame;

        void setPresentationAlpha(float alpha) {
            mPresentationActive = true;
            mPresentationAlpha = alpha;
            applyPresentationAlpha();
        }

        private void applyPresentationAlpha() {
            if (!mPresentationActive) return;
            if (mTexture != null) {
                mTexture.setAlpha(mPresentationAlpha);
                if (mMediaTexture != null) mMediaTexture.setAlpha(mPresentationAlpha);
                return;
            }
            try (SurfaceControl.Transaction transaction = new SurfaceControl.Transaction()) {
                for (SurfaceView target : new SurfaceView[]{this, mOverlaysSurfaceView}) {
                    SurfaceControl control = target.getSurfaceControl();
                    if (control != null && control.isValid()) transaction.setAlpha(control, mPresentationAlpha);
                }
                transaction.apply();
            }
        }

        private final SurfaceView mOverlaysSurfaceView;

        // Only accessed on render thread.
        private final ContextManager mContextManager;

        public HardwareView(Context context) {
            super(context);
            if (sRenderThread == null) {
                sRenderThread = new HandlerThread("ElectromuxRender");
                sRenderThread.start();
                sRenderThreadHandler = new Handler(sRenderThread.getLooper());
            }
            mContextManager = new ContextManager();
            getHolder().setFormat(PixelFormat.TRANSLUCENT);
            getHolder().addCallback(this);

            // Main SurfaceView needs to be positioned above the media content.
            setZOrderMediaOverlay(true);

            mOverlaysSurfaceView = new SurfaceView(context);
            mOverlaysSurfaceView.getHolder().setFormat(PixelFormat.TRANSLUCENT);
            mOverlaysSurfaceView.getHolder().addCallback(this);

            // This SurfaceView is used to present media and must be positioned below main surface.
            mOverlaysSurfaceView.setZOrderMediaOverlay(false);
        }

        public void readbackQuadrantColors(Callback<int[]> callback) {
            sRenderThreadHandler.post(
                    () -> {
                        callback.onResult(
                                mContextManager.draw(
                                        mWidth,
                                        mHeight,
                                        mLastScrollX,
                                        mLastScrollY,
                                        /* readbackQuadrants= */ true));
                    });
        }

        public SurfaceView getOverlaysView() {
            return mOverlaysSurfaceView;
        }

        @Override
        public void surfaceCreated(SurfaceHolder holder) {
            if (holder == getHolder()) mSurfaceCreates++;
            applyPresentationAlpha();
        }

        @Override
        public void surfaceChanged(SurfaceHolder holder, int format, int width, int height) {
            applyPresentationAlpha();
            if (holder == mOverlaysSurfaceView.getHolder()) {
                Surface surface = holder.getSurface();
                sRenderThreadHandler.post(
                        () -> {
                            mContextManager.setOverlaysSurface(surface);
                        });
                return;
            }

            mWidth = width;
            mHeight = height;
            mHaveSurface = true;

            Surface surface = holder.getSurface();
            sRenderThreadHandler.post(
                    () -> {
                        mContextManager.setSurface(surface, width, height);
                    });
        }

        @Override
        public void surfaceDestroyed(SurfaceHolder holder) {
            if (holder == mOverlaysSurfaceView.getHolder()) {
                WaitableEvent event = new WaitableEvent();
                sRenderThreadHandler.post(
                        () -> {
                            mContextManager.setOverlaysSurface(null);
                            event.signal();
                        });
                event.waitForEvent();
                return;
            }

            mSurfaceDestroys++;
            mHaveSurface = false;
            WaitableEvent event = new WaitableEvent();
            sRenderThreadHandler.post(
                    () -> {
                        mContextManager.setSurface(null, 0, 0);
                        event.signal();
                    });
            event.waitForEvent();
        }

        void setPaneRadius(float radius) {
            sRenderThreadHandler.post(() -> mContextManager.setPaneRadius(radius));
        }

        void setPresentationRadius(float radius, int x, int y, int width, int height) {
            sRenderThreadHandler.post(() -> mContextManager.setCornerRadius(radius, x, y, width, height));
        }

        public void updateScroll(int x, int y) {
            mLastScrollX = x;
            mLastScrollY = y;
        }

        public void drawWebViewFunctor(int functor) {
            if (!mHaveSurface) {
                return;
            }

            WaitableEvent syncEvent = new WaitableEvent();
            int traceSequence = ++sDrawTraceSequence;
            Trace.beginSection("Electromux.UI.SyncWait");
            Trace.beginAsyncSection("Electromux.RenderQueue", traceSequence);
            try {
                sRenderThreadHandler.post(
                        () -> {
                            Trace.endAsyncSection("Electromux.RenderQueue", traceSequence);
                            drawOnRt(syncEvent, functor, mWidth, mHeight, mLastScrollX, mLastScrollY);
                        });
                syncEvent.waitForEvent();
            } finally { Trace.endSection(); }
        }

        private void drawOnRt(
                WaitableEvent syncEvent,
                int functor,
                int width,
                int height,
                int scrollX,
                int scrollY) {
            Trace.beginSection("Electromux.RT.Sync");
            try { mContextManager.sync(functor, false); }
            finally { Trace.endSection(); }
            syncEvent.signal();
            Trace.beginSection("Electromux.RT.Draw");
            try { mContextManager.draw(width, height, scrollX, scrollY, /* readbackQuadrants= */ false); }
            finally { Trace.endSection(); }
            mPresentedFrames.incrementAndGet();
            Runnable callback = mNextPresentedFrame;
            if (callback != null) post(() -> {
                if (mNextPresentedFrame == callback) { mNextPresentedFrame = null; callback.run(); }
            });
        }
    }

    SurfaceView backdropSource() {
        return mHardwareView != null && mHardwareView.mTexture == null ? mHardwareView : null;
    }

    long backdropFrame() {
        return mHardwareView == null ? 0 : mHardwareView.mPresentedFrames.get();
    }

    private Bitmap mCloseSnapshot;

    @Override public void draw(Canvas canvas) {
        if (mCloseSnapshot != null) {
            // The frame's software snapshot draws native chrome normally and
            // substitutes the last GPU buffer for AW, without detaching it or
            // attempting to draw a TextureView into a software canvas.
            canvas.drawBitmap(mCloseSnapshot, null, new Rect(0, 0, getWidth(), getHeight()), null);
            return;
        }
        super.draw(canvas);
    }

    Bitmap copyWorkspaceForClose(View frame) {
        int width = frame.getWidth();
        int height = frame.getHeight();
        if (width <= 0 || height <= 0 || (long)width * height > 4 * 1024 * 1024) return null;
        Bitmap content = copyForClose();
        if (content == null) return null;
        Bitmap snapshot = Bitmap.createBitmap(width, height, Bitmap.Config.ARGB_8888);
        mCloseSnapshot = content;
        try {
            frame.draw(new Canvas(snapshot));
            return snapshot;
        } catch (RuntimeException error) {
            org.chromium.base.Log.w("WindowSurface", "Cannot snapshot workspace chrome", error);
            snapshot.recycle();
            return null;
        } finally {
            mCloseSnapshot = null;
            content.recycle();
        }
    }

    private static final class CloseCopy {
        final java.util.concurrent.CountDownLatch ready = new java.util.concurrent.CountDownLatch(1);
        boolean complete;
        boolean abandoned;
        int status;
    }

    /** Frozen main compositor buffer only; never retains AW or Electron objects. */
    Bitmap copyForClose() {
        if (mHardwareView == null) return null;
        if (mHardwareView.mTexture != null) {
            int width = getWidth();
            int height = getHeight();
            return width > 0 && height > 0 && (long)width * height <= 4 * 1024 * 1024
                    ? mHardwareView.mTexture.getBitmap() : null;
        }
        if (!mHardwareView.getHolder().getSurface().isValid()) return null;
        int width = getWidth();
        int height = getHeight();
        // Bound transient memory; unavailable/oversized captures close immediately.
        if (width <= 0 || height <= 0 || (long)width * height > 4 * 1024 * 1024) return null;
        Bitmap bitmap = Bitmap.createBitmap(width, height, Bitmap.Config.ARGB_8888);
        CloseCopy copy = new CloseCopy();
        try {
            PixelCopy.request(mHardwareView, bitmap, status -> {
                synchronized (copy) {
                    copy.complete = true;
                    copy.status = status;
                    if (copy.abandoned) bitmap.recycle();
                }
                copy.ready.countDown();
            }, sRenderThreadHandler);
        } catch (IllegalArgumentException error) { bitmap.recycle(); return null; }
        try { copy.ready.await(80, java.util.concurrent.TimeUnit.MILLISECONDS); }
        catch (InterruptedException error) { Thread.currentThread().interrupt(); }
        synchronized (copy) {
            if (!copy.complete) { copy.abandoned = true; return null; }
            if (copy.status == PixelCopy.SUCCESS) return bitmap;
            bitmap.recycle(); return null;
        }
    }

    int workspaceSurfaceCreates() { return mHardwareView == null ? 0 : mHardwareView.mSurfaceCreates; }
    int workspaceSurfaceDestroys() { return mHardwareView == null ? 0 : mHardwareView.mSurfaceDestroys; }

    void whenBufferPresented(Runnable callback) {
        if (mHardwareView != null) mHardwareView.mNextPresentedFrame = callback;
        else if (callback != null) post(callback);
    }

    void setPresentationPose(float alpha, float translation) {
        setTranslationY(translation);
        if (mHardwareView != null) mHardwareView.setPresentationAlpha(alpha);
        else setAlpha(alpha);
    }

    private float mPaneRadius;
    void setPaneRadius(float radius) {
        if (radius == mPaneRadius) return;
        mPaneRadius = radius;
        PresentationHints.applyCornerRadius(this, radius);
        if (mHardwareView != null) {
            PresentationHints.applyCornerRadius(mHardwareView.getOverlaysView(), radius);
            mHardwareView.setPaneRadius(radius);
        }
        invalidate();
    }

    private final Rect mCornerWindow = new Rect();
    private float mCornerRadius = -1;

    void setWorkspaceCornerMask(float radius, int x, int y, int width, int height) {
        if (mHardwareView == null) return;
        if (radius == mCornerRadius && (radius == 0 ||
                (mCornerWindow.left == x && mCornerWindow.top == y &&
                        mCornerWindow.width() == width && mCornerWindow.height() == height))) return;
        mCornerRadius = radius;
        mCornerWindow.set(x, y, x + width, y + height);
        mHardwareView.setPresentationRadius(radius, x, y, width, height);
        invalidate();
    }

    void setPresentationCornerRadius(float radius) {
        PresentationHints.applyCornerRadius(this, radius);
        if (mHardwareView != null) {
            setWorkspaceCornerMask(radius, 0, 0, 0, 0);
            PresentationHints.applyCornerRadius(mHardwareView, radius);
            PresentationHints.applyCornerRadius(mHardwareView.getOverlaysView(), radius);
        }
    }

    private static boolean sCreatedOnce;

    private HardwareView createHardwareView(Context context, boolean allowMultiple) {
        if (!allowMultiple && sCreatedOnce) return null;
        sCreatedOnce = true;
        return new HardwareView(context);
    }

    public ChromiumView(Context context, boolean allowHardwareAcceleration) {
        this(context, allowHardwareAcceleration, true);
    }

    public ChromiumView(
            Context context,
            boolean allowHardwareAcceleration,
            boolean allowMultipleHardwareViews) {
        super(context);
        if (allowHardwareAcceleration) {
            mHardwareView = createHardwareView(context, allowMultipleHardwareViews);
        }
        if (isBackedByHardwareView()) {
            addView(
                    mHardwareView.getOverlaysView(),
                    new FrameLayout.LayoutParams(
                            FrameLayout.LayoutParams.MATCH_PARENT,
                            FrameLayout.LayoutParams.MATCH_PARENT));
            addView(
                    mHardwareView,
                    new FrameLayout.LayoutParams(
                            FrameLayout.LayoutParams.MATCH_PARENT,
                            FrameLayout.LayoutParams.MATCH_PARENT));
        } else {
            setLayerType(LAYER_TYPE_SOFTWARE, null);
        }
        mInternalAccessDelegate = new InternalAccessAdapter();
        setOverScrollMode(View.OVER_SCROLL_IF_CONTENT_SCROLLS);
        setFocusable(true);
        setFocusableInTouchMode(true);
    }

    public void initialize(AwContents awContents) {
        mAwContents = awContents;
    }

    /** Moves the live AW document into a detached replacement Java container. */
    public void adoptContentsFrom(ChromiumView previous) {
        if (mAwContents != null || previous == this || previous.mAwContents == null) {
            throw new IllegalStateException("Invalid AW contents adoption");
        }
        AwContents contents = previous.mAwContents;
        setOverScrollMode(previous.getOverScrollMode());
        initialize(contents);
        try {
            contents.adopt(this, getInternalAccessDelegate());
        } catch (RuntimeException error) {
            mAwContents = null;
            throw error;
        }
        mKeyboardEventsEnabled = previous.mKeyboardEventsEnabled;
        previous.mAwContents = null;
    }

    public void setWindowVisibleDisplayFrameOverride(Rect rect) {
        mWindowVisibleDisplayFrameOverride = rect;
    }

    @Override
    public void getWindowVisibleDisplayFrame(Rect outRect) {
        if (mWindowVisibleDisplayFrameOverride != null) {
            outRect.set(mWindowVisibleDisplayFrameOverride);
        } else {
            super.getWindowVisibleDisplayFrame(outRect);
        }
    }

    public boolean isBackedByHardwareView() {
        return mHardwareView != null;
    }

    /** Use glReadPixels to get 4 pixels from center of 4 quadrants. Result is in row-major order. */
    public void readbackQuadrantColors(Callback<int[]> callback) {
        assert isBackedByHardwareView();
        mHardwareView.readbackQuadrantColors(callback);
    }

    public WebContents getWebContents() {
        return mAwContents.getWebContents();
    }

    public AwContents getAwContents() {
        return mAwContents;
    }

    public static class RoutingDrawFnAccess implements AwDrawFnImpl.DrawFnAccess {
        private HardwareView mHardwareView;

        private void setHardwareView(HardwareView hardwareView) {
            mHardwareView = hardwareView;
        }

        @Override
        public void drawWebViewFunctor(Canvas canvas, int functor) {
            if (mHardwareView != null) {
                mHardwareView.drawWebViewFunctor(functor);
            }
        }
    }

    public AwContents.InternalAccessDelegate getInternalAccessDelegate() {
        return mInternalAccessDelegate;
    }

    public void destroy() {
        mAwContents.destroy();
    }

    @Override
    public void onConfigurationChanged(Configuration newConfig) {
        super.onConfigurationChanged(newConfig);
        mAwContents.getViewMethods().onConfigurationChanged(newConfig);
    }

    private void attachedContentsInternal() {
        assert !mAttachedContents;
        mAwContents.getViewMethods().onAttachedToWindow();
        mAttachedContents = true;
    }

    @Override
    public void onAttachedToWindow() {
        super.onAttachedToWindow();
        attachedContentsInternal();
    }

    @Override
    public void onDetachedFromWindow() {
        mAppliedImeInsets = null;
        mImeVisible = false;
        super.onDetachedFromWindow();
        if (mAttachedContents) {
            mAwContents.getViewMethods().onDetachedFromWindow();
            mAttachedContents = false;
        }
    }

    private void updateRendererFocus() {
        if (mAwContents == null) return;
        WebContents contents = mAwContents.getWebContents();
        // Independent Android windows keep their locally focused child Views.
        // Renderer input focus must also follow the native window's activation.
        // Do not clear View/DOM focus: retain the editor and selection position.
        // A native select dialog temporarily owns Android window focus while
        // this document remains the active workspace owner. AW separately tracks
        // Activity/top-resumed focus; do not turn transient window blur into DOM blur.
        if (contents != null && !contents.isDestroyed())
            contents.setFocus(hasFocus() && (!mWorkspace || mWorkspaceActive));
    }

    @Override
    public void onWindowFocusChanged(boolean focused) {
        super.onWindowFocusChanged(focused);
        if (mAwContents == null) return;
        mAwContents.getViewMethods().onWindowFocusChanged(focused && (!mWorkspace || mWorkspaceActive));
    }

    @Override
    public void onFocusChanged(boolean focused, int direction, Rect previouslyFocusedRect) {
        super.onFocusChanged(focused, direction, previouslyFocusedRect);
        if (mAwContents == null) return;
        if (mWorkspace && !focused && !mWorkspaceActive) {
            WebContents contents = mAwContents.getWebContents();
            if (contents != null && !contents.isDestroyed()) {
                // Switching native workspace owners must hide selection UI,
                // not collapse the inactive document's editor selection.
                org.chromium.content_public.browser.SelectionPopupController
                        .fromWebContents(contents).setPreserveSelectionOnNextLossOfFocus(true);
            }
        }
        mAwContents.getViewMethods().onFocusChanged(focused, direction, previouslyFocusedRect);
        updateRendererFocus();
    }

    @Override
    public InputConnection onCreateInputConnection(EditorInfo outAttrs) {
        return mAwContents.getViewMethods().onCreateInputConnection(outAttrs);
    }

    @Override
    public boolean onKeyUp(int keyCode, KeyEvent event) {
        return mAwContents.getViewMethods().onKeyUp(keyCode, event);
    }

    @Override
    public boolean dispatchKeyEvent(KeyEvent event) {
        return mAwContents.getViewMethods().dispatchKeyEvent(event);
    }

    @Override
    public void onMeasure(int widthMeasureSpec, int heightMeasureSpec) {
        super.onMeasure(widthMeasureSpec, heightMeasureSpec);
        mAwContents.getViewMethods().onMeasure(widthMeasureSpec, heightMeasureSpec);
    }

    @Override
    public void onSizeChanged(int w, int h, int ow, int oh) {
        super.onSizeChanged(w, h, ow, oh);
        // The workspace can shrink after Android has already dispatched IME insets.
        // Recompute AW's overlap against the new bounds before publishing their size.
        if (mWorkspace && mAppliedImeInsets != null && h != oh) {
            mAwContents.onApplyWindowInsets(mAppliedImeInsets);
        }
        mAwContents.getViewMethods().onSizeChanged(w, h, ow, oh);
    }

    @Override
    public void onOverScrolled(int scrollX, int scrollY, boolean clampedX, boolean clampedY) {
        mAwContents
                .getViewMethods()
                .onContainerViewOverScrolled(scrollX, scrollY, clampedX, clampedY);
    }

    @Override
    public void onScrollChanged(int l, int t, int oldl, int oldt) {
        super.onScrollChanged(l, t, oldl, oldt);
        if (mAwContents != null) {
            mAwContents.getViewMethods().onContainerViewScrollChanged(l, t, oldl, oldt);
        }
    }

    @Override
    public void computeScroll() {
        mAwContents.getViewMethods().computeScroll();
    }

    @Override
    public void onVisibilityChanged(View changedView, int visibility) {
        super.onVisibilityChanged(changedView, visibility);
        mAwContents.getViewMethods().onVisibilityChanged(changedView, visibility);
    }

    @Override
    public void onWindowVisibilityChanged(int visibility) {
        super.onWindowVisibilityChanged(visibility);
        mAwContents.getViewMethods().onWindowVisibilityChanged(visibility);
    }

    private boolean mKeyboardEventsEnabled;
    private boolean mImeVisible;

    void enableKeyboardEvents() {
        if (android.os.Build.VERSION.SDK_INT < android.os.Build.VERSION_CODES.R) return;
        // AW restores document-start scripts when adopting a renderer-created popup.
        mAwContents.addDocumentStartJavaScript("""
                (() => {
                  try { void window.top.document; } catch { return; }
                  const host = window.electromux ??= {};
                  if (host.virtualKeyboard) return;
                  let subscribers = 0;
                  host.virtualKeyboard = Object.freeze({
                    subscribe() {
                      subscribers++;
                      let active = true;
                      return () => { if (active) { active = false; subscribers--; } };
                    }
                  });
                  window[Symbol.for('electromux.dispatchIme')] = visible => {
                    if (subscribers) window.dispatchEvent(new CustomEvent(
                      visible ? 'te2:android-ime-opened' : 'te2:android-ime-dismissed',
                      {detail: {source: 'android-window-insets'}}));
                  };
                })();
                """, new String[]{"*"});
        mKeyboardEventsEnabled = true;
    }

    private void notifyKeyboardVisibility(boolean visible) {
        if (mImeVisible == visible) return;
        mImeVisible = visible;
        if (!hasWindowFocus() || !hasFocus() || !isShown() || mAwContents == null) return;
        // Each managed WebContents receives its own insets. Deliver only into the
        // focused document, descending into same-origin frames as Cefrium does.
        mAwContents.evaluateJavaScript("""
                (visible => {
                  let target = window;
                  if (!document.hasFocus()) return;
                  while (target.document.activeElement instanceof target.HTMLIFrameElement) {
                    const child = target.document.activeElement.contentWindow;
                    try { if (!child?.document) return; } catch { return; }
                    target = child;
                  }
                  target[Symbol.for('electromux.dispatchIme')]?.(visible);
                })(""" + visible + ")", null);
    }

    private WindowInsets mAppliedImeInsets;

    @Override
    public WindowInsets onApplyWindowInsets(WindowInsets insets) {
        if (mKeyboardEventsEnabled && android.os.Build.VERSION.SDK_INT >= android.os.Build.VERSION_CODES.R) {
            notifyKeyboardVisibility(insets.isVisible(WindowInsets.Type.ime()));
        }
        if (android.os.Build.VERSION.SDK_INT >= android.os.Build.VERSION_CODES.S) {
            mAppliedImeInsets = insets.getInsets(WindowInsets.Type.ime()).bottom > 0 ? insets : null;
        }
        return mAwContents.onApplyWindowInsets(insets);
    }

    private boolean mTitleOverscrollSuppressed;

    boolean suppressesTitleOverscroll() { return mTitleOverscrollSuppressed; }

    private void updateTitleOverscroll(MotionEvent event) {
        boolean suppress = WindowSurfaceManager.startsInTitle(this, event);
        if (suppress == mTitleOverscrollSuppressed) return;
        mTitleOverscrollSuppressed = suppress;
        mAwContents.setOverScrollMode(suppress ? View.OVER_SCROLL_NEVER : getOverScrollMode());
    }

    @Override
    public boolean onTouchEvent(MotionEvent ev) {
        if (ev.getActionMasked() == MotionEvent.ACTION_DOWN) updateTitleOverscroll(ev);
        if (ev.getActionMasked() == MotionEvent.ACTION_DOWN && !mAwContents.getSettings().supportZoom()) {
            // AW sends the settings notification once. A navigation can attach a
            // new RenderWidgetHostView afterwards, with its own gesture provider.
            // Apply the policy to the current widget before it receives this sequence.
            org.chromium.content_public.browser.GestureListenerManager gestures =
                    org.chromium.content_public.browser.GestureListenerManager.fromWebContents(getWebContents());
            gestures.updateDoubleTapSupport(false);
            gestures.updateMultiTouchZoomSupport(false);
        }
        super.onTouchEvent(ev);
        return mAwContents.getViewMethods().onTouchEvent(ev);
    }

    @Override
    public boolean onGenericMotionEvent(MotionEvent ev) {
        if (ev.getActionMasked() == MotionEvent.ACTION_SCROLL) updateTitleOverscroll(ev);
        super.onGenericMotionEvent(ev);
        return mAwContents.getViewMethods().onGenericMotionEvent(ev);
    }

    @Override
    public boolean onHoverEvent(MotionEvent ev) {
        super.onHoverEvent(ev);
        return mAwContents.getViewMethods().onHoverEvent(ev);
    }

    @Override
    public void onDraw(Canvas canvas) {
        RoutingDrawFnAccess routingAccess = null;
        if (mAwContents != null) {
            routingAccess = (RoutingDrawFnAccess) mAwContents.getDrawFnAccess();
            routingAccess.setHardwareView(mHardwareView);
        }
        try {
            if (isBackedByHardwareView()) {
                mHardwareView.updateScroll(getScrollX(), getScrollY());
            }
            if (mAwContents != null) {
                mAwContents.getViewMethods().onDraw(canvas);
                if (mHardwareView != null) mHardwareView.updateFrameRateHints(this);
            }
        } finally {
            if (routingAccess != null) {
                routingAccess.setHardwareView(null);
            }
        }
        super.onDraw(canvas);
    }

    @Override
    public AccessibilityNodeProvider getAccessibilityNodeProvider() {
        AccessibilityNodeProvider provider =
                mAwContents.getViewMethods().getAccessibilityNodeProvider();
        return provider == null ? super.getAccessibilityNodeProvider() : provider;
    }

    @Override
    public boolean performAccessibilityAction(int action, Bundle arguments) {
        return mAwContents.getViewMethods().performAccessibilityAction(action, arguments);
    }

    @Override
    public boolean onDragEvent(DragEvent event) {
        return mAwContents.getViewMethods().onDragEvent(event);
    }

    // TODO: AwContents could define a generic class that holds an implementation similar to
    // the one below.
    private class InternalAccessAdapter implements AwContents.InternalAccessDelegate {

        @Override
        public boolean super_onKeyUp(int keyCode, KeyEvent event) {
            return ChromiumView.super.onKeyUp(keyCode, event);
        }

        @Override
        public boolean super_dispatchKeyEvent(KeyEvent event) {
            return ChromiumView.super.dispatchKeyEvent(event);
        }

        @Override
        public boolean super_onGenericMotionEvent(MotionEvent event) {
            return ChromiumView.super.onGenericMotionEvent(event);
        }

        @Override
        public void super_onConfigurationChanged(Configuration newConfig) {
            ChromiumView.super.onConfigurationChanged(newConfig);
        }

        @Override
        public void super_scrollTo(int scrollX, int scrollY) {
            // We're intentionally not calling super.scrollTo here to make testing easier.
            ChromiumView.this.scrollTo(scrollX, scrollY);
            if (isBackedByHardwareView()) {
                // Undo the scroll that will be applied because of mHardwareView
                // being a child of |this|.
                mHardwareView.setTranslationX(scrollX);
                mHardwareView.setTranslationY(scrollY);
                if (mHardwareView.mTexture != null) {
                    mHardwareView.mTexture.setTranslationX(scrollX);
                    mHardwareView.mTexture.setTranslationY(scrollY);
                }
            }
        }

        @Override
        public void overScrollBy(
                int deltaX,
                int deltaY,
                int scrollX,
                int scrollY,
                int scrollRangeX,
                int scrollRangeY,
                int maxOverScrollX,
                int maxOverScrollY,
                boolean isTouchEvent) {
            // We're intentionally not calling super.scrollTo here to make testing easier.
            ChromiumView.this.overScrollBy(
                    deltaX,
                    deltaY,
                    scrollX,
                    scrollY,
                    scrollRangeX,
                    scrollRangeY,
                    maxOverScrollX,
                    maxOverScrollY,
                    isTouchEvent);
        }

        @Override
        public void onScrollChanged(int l, int t, int oldl, int oldt) {
            ChromiumView.super.onScrollChanged(l, t, oldl, oldt);
        }

        @Override
        public void setMeasuredDimension(int measuredWidth, int measuredHeight) {
            ChromiumView.super.setMeasuredDimension(measuredWidth, measuredHeight);
        }

        @Override
        public int super_getScrollBarStyle() {
            return ChromiumView.super.getScrollBarStyle();
        }

        @Override
        public void super_startActivityForResult(Intent intent, int requestCode) {}
    }
}
