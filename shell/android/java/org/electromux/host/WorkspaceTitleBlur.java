// Copyright (c) 2026 Electromux contributors.
// Use of this source code is governed by the MIT license in Electron's root LICENSE file.
package org.electromux.host;

import android.graphics.Canvas;
import android.graphics.ColorFilter;
import android.graphics.PixelFormat;
import android.graphics.Rect;
import android.graphics.Region;
import android.graphics.RegionIterator;
import android.graphics.drawable.Drawable;
import android.view.View;
import android.view.ViewGroup;
import android.view.ViewTreeObserver;

import java.util.HashMap;
import java.util.Iterator;
import java.util.Map;

/** Blur the visible portions of browser surfaces below a floating window in workspace order. */
final class WorkspaceTitleBlur extends Drawable implements ViewTreeObserver.OnPreDrawListener,
        View.OnAttachStateChangeListener {
    private static final class Part {
        final NativePageBlur blur;
        final Region clip = new Region();
        boolean visible;
        Part(NativePageBlur blur) { this.blur = blur; }
    }

    private final FallbackTitleBar mOwner;
    private final View mTitle;
    private final float mRadius;
    private final Map<ChromiumView, Part> mParts = new HashMap<>();
    private final Region mRemaining = new Region();
    private final Region mClip = new Region();
    private final Rect mBounds = new Rect();
    private final int[] mLocation = new int[2];
    private ViewTreeObserver mObserver;

    WorkspaceTitleBlur(FallbackTitleBar owner, View title, float radius) {
        mOwner = owner;
        mTitle = title;
        mRadius = radius;
        title.addOnAttachStateChangeListener(this);
        if (title.isAttachedToWindow()) onViewAttachedToWindow(title);
    }

    @Override public void onViewAttachedToWindow(View view) {
        mObserver = view.getViewTreeObserver();
        mObserver.addOnPreDrawListener(this);
    }

    @Override public void onViewDetachedFromWindow(View view) {
        if (mObserver != null && mObserver.isAlive()) mObserver.removeOnPreDrawListener(this);
        mObserver = null;
        for (Part part : mParts.values()) part.blur.release();
        mParts.clear();
    }

    void release() {
        onViewDetachedFromWindow(mTitle);
        mTitle.removeOnAttachStateChangeListener(this);
    }

    private void bounds(View view, Rect rect) {
        view.getLocationOnScreen(mLocation);
        rect.set(mLocation[0], mLocation[1], mLocation[0] + view.getWidth(), mLocation[1] + view.getHeight());
    }

    @Override public boolean onPreDraw() {
        if (mObserver == null || !mTitle.isAttachedToWindow()) return true;
        if (!(mOwner.getParent() instanceof View frame) || !(frame.getParent() instanceof ViewGroup workspace)) return true;
        bounds(mTitle, mBounds);
        int x = mBounds.left;
        int y = mBounds.top;
        mRemaining.set(mBounds);
        boolean changed = false;
        for (Part part : mParts.values()) part.visible = false;
        for (int i = workspace.indexOfChild(frame) - 1; i >= 0 && !mRemaining.isEmpty(); i--) {
            View sibling = workspace.getChildAt(i);
            if (!sibling.isShown() || sibling.getAlpha() == 0) continue;
            bounds(sibling, mBounds);
            if (mRemaining.quickReject(mBounds)) continue;
            if (sibling instanceof ViewGroup group && group.getChildCount() == 1
                    && group.getChildAt(0) instanceof FallbackTitleBar chrome) {
                ChromiumView page = chrome.pageSource();
                if (page != null && page.isShown() && page.backdropSource() != null) {
                    bounds(page, mBounds);
                    mBounds.top = Math.max(mBounds.top, chrome.visiblePageTop());
                    mClip.set(mRemaining);
                    if (mClip.op(mBounds, Region.Op.INTERSECT)) {
                        Part part = mParts.get(page);
                        if (part == null) {
                            part = new Part(new NativePageBlur(page, mTitle, mRadius));
                            mParts.put(page, part);
                        }
                        part.visible = true;
                        mClip.translate(-x, -y);
                        if (!part.clip.equals(mClip)) {
                            part.clip.set(mClip);
                            changed = true;
                        }
                    }
                }
            }
            bounds(sibling, mBounds);
            mRemaining.op(mBounds, Region.Op.DIFFERENCE);
        }
        Iterator<Part> it = mParts.values().iterator();
        while (it.hasNext()) {
            Part part = it.next();
            if (!part.visible) {
                part.blur.release();
                it.remove();
                changed = true;
            }
        }
        if (changed) mTitle.invalidate();
        return true;
    }

    @Override public void draw(Canvas canvas) {
        for (Part part : mParts.values()) {
            RegionIterator it = new RegionIterator(part.clip);
            while (it.next(mBounds)) {
                int save = canvas.save();
                canvas.clipRect(mBounds);
                part.blur.draw(canvas);
                canvas.restoreToCount(save);
            }
        }
    }

    @Override public void setAlpha(int alpha) {}
    @Override public void setColorFilter(ColorFilter filter) {}
    @Override public int getOpacity() { return PixelFormat.TRANSLUCENT; }
}
