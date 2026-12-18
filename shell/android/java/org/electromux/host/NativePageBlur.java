// Copyright (c) 2026 Electromux contributors.
// Use of this source code is governed by the MIT license in Electron's root LICENSE file.
package org.electromux.host;

import android.graphics.Bitmap;
import android.graphics.Canvas;
import android.graphics.ColorFilter;
import android.graphics.Paint;
import android.graphics.PixelFormat;
import android.graphics.Rect;
import android.graphics.RenderEffect;
import android.graphics.RenderNode;
import android.graphics.Shader;
import android.graphics.drawable.Drawable;
import android.os.Handler;
import android.view.PixelCopy;
import android.view.SurfaceView;
import android.view.View;
import android.view.ViewTreeObserver;

/** A clipped sample of the owning browser surface; the chrome and its input stay native. */
final class NativePageBlur extends Drawable implements View.OnAttachStateChangeListener,
        ViewTreeObserver.OnPreDrawListener {
    private final ChromiumView mSource;
    private final View mTarget;
    private final RenderNode mLayer = new RenderNode("Electromux chrome backdrop");
    private final Paint mPaint = new Paint(Paint.FILTER_BITMAP_FLAG);
    private final int[] mLocation = new int[2];
    private final Rect mLastCrop = new Rect();
    private final Runnable mSample = this::sample;
    private ViewTreeObserver mObserver;
    private Handler mHandler;
    private boolean mReleased;
    private boolean mPending;
    private int mGeneration;
    private long mFrame = -1;
    private int mLastX;
    private int mLastY;

    NativePageBlur(ChromiumView source, View target, float radius) {
        mSource = source;
        mTarget = target;
        mLayer.setRenderEffect(RenderEffect.createBlurEffect(radius, radius, Shader.TileMode.CLAMP));
        target.addOnAttachStateChangeListener(this);
        source.addOnAttachStateChangeListener(this);
        onViewAttachedToWindow(target);
    }

    @Override public void onViewAttachedToWindow(View view) {
        if (mReleased || mObserver != null || !mTarget.isAttachedToWindow() || !mSource.isAttachedToWindow()) return;
        mHandler = mTarget.getHandler();
        if (mHandler == null) return;
        mObserver = mSource.getViewTreeObserver();
        mObserver.addOnPreDrawListener(this);
        mHandler.post(mSample);
    }

    @Override public void onViewDetachedFromWindow(View view) {
        if (mObserver != null && mObserver.isAlive()) mObserver.removeOnPreDrawListener(this);
        mObserver = null;
        if (mHandler != null) mHandler.removeCallbacks(mSample);
        mHandler = null;
        mGeneration++;
        mFrame = -1;
        mLayer.discardDisplayList();
    }

    void release() {
        mReleased = true;
        onViewDetachedFromWindow(mTarget);
        mSource.removeOnAttachStateChangeListener(this);
        mTarget.removeOnAttachStateChangeListener(this);
    }

    @Override public boolean onPreDraw() {
        // Coalesce layout and renderer updates; PixelCopy must never block UI or render.
        // A listener removed during traversal can still be in its dispatch snapshot.
        if (isActive() && !mPending && !mHandler.hasCallbacks(mSample)) mHandler.postDelayed(mSample, 32);
        return true;
    }

    private boolean isActive() {
        return mHandler != null && mTarget.isAttachedToWindow() && mSource.isAttachedToWindow();
    }

    private void sample() {
        if (!isActive()) return;
        SurfaceView source = mSource.backdropSource();
        if (mPending || !mTarget.isShown() || source == null || !source.isShown()
                || !source.getHolder().getSurface().isValid()) return;
        source.getLocationOnScreen(mLocation);
        int sx = mLocation[0];
        int sy = mLocation[1];
        mTarget.getLocationOnScreen(mLocation);
        int x = mLocation[0] - sx;
        int y = mLocation[1] - sy;
        Rect crop = new Rect(x, y, x + mTarget.getWidth(), y + mTarget.getHeight());
        if (!crop.intersect(0, 0, source.getWidth(), source.getHeight())) {
            if (mLayer.hasDisplayList()) {
                mLayer.discardDisplayList();
                mTarget.invalidate();
            }
            mFrame = -1;
            return;
        }
        long frame = mSource.backdropFrame();
        if (mFrame == frame && mLastCrop.equals(crop) && x == mLastX && y == mLastY) return;
        // Downsample the requested rectangle only. Keep a single request in flight.
        int width = Math.max(1, (crop.width() + 3) / 4);
        int height = Math.max(1, (crop.height() + 3) / 4);
        if ((long) width * height > 512 * 1024) return;
        Bitmap bitmap = Bitmap.createBitmap(width, height, Bitmap.Config.ARGB_8888);
        int generation = mGeneration;
        mPending = true;
        try {
            PixelCopy.request(source, crop, bitmap, status -> {
                mPending = false;
                if (generation != mGeneration || !isActive() || status != PixelCopy.SUCCESS) {
                    bitmap.recycle();
                    if (generation != mGeneration && isActive() && !mHandler.hasCallbacks(mSample)) mHandler.post(mSample);
                    return;
                }
                mFrame = frame;
                mLastCrop.set(crop);
                mLastX = x;
                mLastY = y;
                mLayer.setPosition(crop.left - x, crop.top - y, crop.right - x, crop.bottom - y);
                Canvas canvas = mLayer.beginRecording(crop.width(), crop.height());
                canvas.drawBitmap(bitmap, null, new Rect(0, 0, crop.width(), crop.height()), mPaint);
                mLayer.endRecording();
                mTarget.invalidate();
            }, mHandler);
        } catch (IllegalArgumentException staleSurface) {
            mPending = false;
            bitmap.recycle();
        }
    }

    @Override public void draw(Canvas canvas) {
        if (canvas.isHardwareAccelerated() && mLayer.hasDisplayList()) canvas.drawRenderNode(mLayer);
    }

    @Override public void setAlpha(int alpha) {}
    @Override public void setColorFilter(ColorFilter filter) {}
    @Override public int getOpacity() { return PixelFormat.TRANSLUCENT; }
}
