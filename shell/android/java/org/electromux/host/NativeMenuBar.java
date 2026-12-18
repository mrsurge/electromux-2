// Copyright (c) 2026 Electromux contributors.
// Use of this source code is governed by the MIT license in Electron's root LICENSE file.
package org.electromux.host;

import android.content.Context;
import android.content.res.TypedArray;
import android.util.TypedValue;
import android.view.View;
import android.view.KeyEvent;
import android.widget.HorizontalScrollView;
import android.widget.LinearLayout;
import android.widget.PopupWindow;
import android.widget.ScrollView;
import android.widget.CheckedTextView;
import android.graphics.Rect;
import android.graphics.Bitmap;
import android.graphics.BitmapFactory;
import android.graphics.Color;
import android.graphics.drawable.BitmapDrawable;
import android.graphics.drawable.ColorDrawable;
import android.graphics.drawable.Drawable;
import android.graphics.drawable.LayerDrawable;
import android.util.Base64;
import java.util.ArrayList;
import android.widget.TextView;
import org.json.JSONArray;
import org.json.JSONException;
import org.json.JSONObject;
import java.util.HashMap;
import java.util.Map;
import org.chromium.content_public.browser.WebContents;
import org.chromium.content_public.browser.SelectionPopupController;
import org.chromium.content_public.browser.GestureListenerManager;
import org.chromium.content_public.browser.GestureStateListener;

/** Native presentation of borrowed menu snapshots; Electron owns commands and state. */
final class NativeMenuBar extends HorizontalScrollView {
    interface Bridge {
        String prepare(int revision, String path);
        void select(int session, String path, int keyMetaState);
        void close(int session);
    }
    private final Bridge mBridge;
    private final LinearLayout mRow;
    private final Map<Integer, View> mAnchors = new HashMap<>();
    private JSONObject mModel = new JSONObject();
    private final ArrayList<PopupWindow> mPanes = new ArrayList<>();
    private static final class PaneKeys {
        final ArrayList<TextView> rows = new ArrayList<>();
        final Map<View, Boolean> submenus = new HashMap<>();
        View anchor;
        ScrollView scroll;
        PopupWindow popup;
        int focused = -1;
        Rect shadowInsets;
        Rect margin;
        Rect outerBounds;
    }
    private final ArrayList<PaneKeys> mPaneKeys = new ArrayList<>();
    private int mRootCommand;
    private boolean mOpeningFromKeyboard;
    private int mActivationKeyMetaState = -1;
    private int mRevision;
    private int mSession;
    private boolean mHasItems;
    private final Rect mBarShadowInsets = new Rect();
    private final Rect mNativePadding;
    private NativeShadow mBarShadow;
    private View mShadowHost;
    private final Rect mBarMargins = new Rect();
    private boolean mContextPopup;
    private View mContextHost;
    private boolean mContextPresented;
    private int mContextX;
    private int mContextY;
    private SelectionPopupController mSelection;
    private GestureListenerManager mGestures;
    private GestureStateListener mGestureListener;
    private android.view.ViewTreeObserver.OnPreDrawListener mSelectionDraw;
    private final Rect mSelectionBounds = new Rect();
    private final Rect mSelectionViewport = new Rect();
    private boolean mSelectionHidden;
    private boolean mGestureActive;
    private int mPresentationGeneration;
    private int mSelectionSuspensions;
    private int mSelectionResumes;
    private boolean mSelectionWaiting;
    private long mSelectionDeadline;
    private android.window.OnBackInvokedDispatcher mSelectionBackDispatcher;
    private final android.window.OnBackInvokedCallback mSelectionBack = this::closePopup;
    private final org.chromium.base.Callback<Boolean> mHandleDragObserver = dragging -> {
        if (dragging) suspendSelection();
        else scheduleSelection();
    };
    private final Runnable mSelectionResume = () -> updateSelection(true);

    NativeMenuBar(Context context, Bridge bridge) {
        super(context);
        mBridge = bridge;
        mNativePadding = new Rect(getPaddingLeft(), getPaddingTop(), getPaddingRight(), getPaddingBottom());
        setHorizontalScrollBarEnabled(false);
        mRow = new LinearLayout(context);
        mRow.setOrientation(LinearLayout.HORIZONTAL);
        TypedArray colors = context.obtainStyledAttributes(new int[]{android.R.attr.colorBackground});
        try { setBackgroundColor(colors.getColor(0, 0xfffafafa)); }
        finally { colors.recycle(); }
        addView(mRow, new LayoutParams(LayoutParams.WRAP_CONTENT, LayoutParams.WRAP_CONTENT));
    }
    void setShadowHost(View host) { mShadowHost = host; }
    /** Called after the owner's children: the shadow overlays content, never layout. */
    void drawMenuShadow(android.graphics.Canvas canvas, Rect borderBox) {
        if (mBarShadow == null || !isShown() || borderBox.isEmpty()) return;
        mBarShadow.setBounds(0, 0, borderBox.width() + mBarShadowInsets.left + mBarShadowInsets.right,
                borderBox.height() + mBarShadowInsets.top + mBarShadowInsets.bottom);
        int save = canvas.save();
        canvas.translate(borderBox.left - mBarShadowInsets.left, borderBox.top - mBarShadowInsets.top);
        mBarShadow.draw(canvas);
        canvas.restoreToCount(save);
    }
    boolean hasItems() { return mHasItems; }
    boolean showContext(String json, View anchor, int x, int y, WebContents contents, boolean automatic,
            boolean sameSelectionSource) throws JSONException {
        closePopup();
        JSONObject snapshot = new JSONObject(json);
        accept(snapshot);
        mContextPresented = false;
        mContextPopup = true; mContextHost = anchor; mContextX = x; mContextY = y;
        mSession = snapshot.getInt("session");
        boolean expected = automatic && snapshot.optBoolean("selectionExpected");
        SelectionPopupController selection = expected ? SelectionPopupController.fromWebContents(contents)
                : SelectionPopupController.fromWebContentsNoCreate(contents);
        // Blink can report selected text before the compositor publishes its
        // bounds. Keep keyboard focus in the page while those bounds arrive.
        boolean liveSelection = selection != null && !selection.getSelectedText().isEmpty();
        if (automatic && (expected || (sameSelectionSource && liveSelection)
                || hasSelectionAnchor(selection))) {
            mSelection = selection;
            selection.handleDragInProgressSupplier().addSyncObserver(mHandleDragObserver);
            mSelectionBackDispatcher = anchor.findOnBackInvokedDispatcher();
            if (mSelectionBackDispatcher != null)
                mSelectionBackDispatcher.registerOnBackInvokedCallback(
                        android.window.OnBackInvokedDispatcher.PRIORITY_OVERLAY, mSelectionBack);
            mGestures = GestureListenerManager.fromWebContents(contents);
            mGestureListener = new GestureStateListener() {
                @Override public void onScrollStarted(int offset, int extent, boolean up) {
                    mGestureActive = true; suspendSelection();
                }
                @Override public void onScrollUpdateGestureConsumed() { suspendSelection(); }
                @Override public void onScrollEnded(int offset, int extent) {
                    mGestureActive = false; scheduleSelection();
                }
                @Override public void onFlingStartGesture(int offset, int extent, boolean up) {
                    mGestureActive = true; suspendSelection();
                }
                @Override public void onFlingEndGesture(int offset, int extent) {
                    mGestureActive = false; scheduleSelection();
                }
                @Override public void onScrollOffsetOrExtentChanged(int offset, int extent) {
                    suspendSelection(); scheduleSelection();
                }
                @Override public void onSingleTap(boolean consumed) { closePopup(); }
                @Override public void onDestroyed() { closePopup(); }
            };
            if (mGestures != null) mGestures.addListener(mGestureListener);
            mSelectionDraw = () -> { updateSelection(false); return true; };
            anchor.getViewTreeObserver().addOnPreDrawListener(mSelectionDraw);
            if (!hasSelectionAnchor(selection)) {
                mSelectionWaiting = true;
                mSelectionDeadline = android.os.SystemClock.uptimeMillis() + 1000;
                mSelectionHidden = true;
                scheduleSelection();
                return true;
            }
            readSelectionBounds();
            // Handle release can request a menu before the renderer's final
            // selection bounds arrive. Use the same quiet period as a resumed
            // selection menu instead of briefly showing a stale anchor.
            mSelectionHidden = true;
            scheduleSelection();
            return true;
        }
        showPane(snapshot.getJSONArray("items"), new JSONArray(), mSession, anchor, 0, false);
        if (mPanes.isEmpty()) { closePopup(); return false; }
        return true;
    }
    private void closeFrom(int depth) {
        if (depth == 0) mPresentationGeneration++;
        while (mPanes.size() > depth) {
            PopupWindow pane = mPanes.remove(mPanes.size() - 1);
            mPaneKeys.remove(mPaneKeys.size() - 1);
            pane.setOnDismissListener(null); pane.dismiss();
        }
    }
    private void focusRow(PaneKeys pane, int index) {
        if (pane.rows.isEmpty() || !mPaneKeys.contains(pane) || !pane.popup.isShowing()) return;
        pane.focused = Math.floorMod(index, pane.rows.size());
        TextView row = pane.rows.get(pane.focused);
        row.requestFocus();
        row.requestRectangleOnScreen(new Rect(0, 0, row.getWidth(), row.getHeight()), false);
    }
    private void returnToParent(int depth) {
        if (depth <= 0 || depth >= mPaneKeys.size()) return;
        View anchor = mPaneKeys.get(depth).anchor;
        closeFrom(depth);
        if (anchor.isAttachedToWindow() && anchor.isEnabled()) anchor.requestFocus();
    }
    private void finishKeyboardMenu() {
        View restore = mContextPopup ? mContextHost : mAnchors.get(mRootCommand);
        closePopup();
        if (restore != null && restore.isAttachedToWindow() && restore.isShown()) restore.requestFocus();
    }
    private boolean handlePaneKey(PaneKeys pane, int session, int generation, KeyEvent event) {
        int depth = mPaneKeys.indexOf(pane);
        if (depth < 0 || depth != mPaneKeys.size() - 1 || mSession != session
                || generation != mPresentationGeneration || mSelectionHidden) return false;
        int key = event.getKeyCode();
        if (key != KeyEvent.KEYCODE_DPAD_DOWN && key != KeyEvent.KEYCODE_DPAD_UP
                && key != KeyEvent.KEYCODE_DPAD_LEFT && key != KeyEvent.KEYCODE_DPAD_RIGHT
                && key != KeyEvent.KEYCODE_MOVE_HOME && key != KeyEvent.KEYCODE_MOVE_END
                && key != KeyEvent.KEYCODE_ENTER && key != KeyEvent.KEYCODE_NUMPAD_ENTER
                && key != KeyEvent.KEYCODE_DPAD_CENTER && key != KeyEvent.KEYCODE_ESCAPE) return false;
        if (event.getAction() != KeyEvent.ACTION_DOWN) return true;
        if (key == KeyEvent.KEYCODE_DPAD_DOWN || key == KeyEvent.KEYCODE_DPAD_UP) {
            int next = pane.focused < 0 ? (key == KeyEvent.KEYCODE_DPAD_DOWN ? 0 : pane.rows.size() - 1)
                    : pane.focused + (key == KeyEvent.KEYCODE_DPAD_DOWN ? 1 : -1);
            focusRow(pane, next); return true;
        }
        if (key == KeyEvent.KEYCODE_MOVE_HOME || key == KeyEvent.KEYCODE_MOVE_END) {
            focusRow(pane, key == KeyEvent.KEYCODE_MOVE_HOME ? 0 : pane.rows.size() - 1); return true;
        }
        if (event.getRepeatCount() != 0) return true;
        if (key == KeyEvent.KEYCODE_ESCAPE || key == KeyEvent.KEYCODE_DPAD_LEFT) {
            if (depth > 0) returnToParent(depth);
            else if (key == KeyEvent.KEYCODE_ESCAPE) finishKeyboardMenu();
            return true;
        }
        if (pane.focused < 0 || pane.focused >= pane.rows.size()) return true;
        TextView row = pane.rows.get(pane.focused);
        boolean submenu = pane.submenus.containsKey(row);
        if (key == KeyEvent.KEYCODE_DPAD_RIGHT && !submenu) return true;
        View restore = mContextPopup ? mContextHost : mAnchors.get(mRootCommand);
        mOpeningFromKeyboard = true; mActivationKeyMetaState = event.getMetaState();
        try { row.performClick(); }
        finally { mOpeningFromKeyboard = false; mActivationKeyMetaState = -1; }
        if (!submenu && mSession == 0 && restore != null && restore.isAttachedToWindow()
                && restore.isShown()) restore.requestFocus();
        return true;
    }
    void closePopup() {
        if (mContextHost != null) {
            mContextHost.removeCallbacks(mSelectionResume);
            if (mSelectionDraw != null && mContextHost.getViewTreeObserver().isAlive())
                mContextHost.getViewTreeObserver().removeOnPreDrawListener(mSelectionDraw);
        }
        if (mSelectionBackDispatcher != null) {
            mSelectionBackDispatcher.unregisterOnBackInvokedCallback(mSelectionBack);
            mSelectionBackDispatcher = null;
        }
        if (mGestures != null && mGestureListener != null) mGestures.removeListener(mGestureListener);
        if (mSelection != null) mSelection.handleDragInProgressSupplier().removeObserver(mHandleDragObserver);
        mSelectionDraw = null; mGestureListener = null; mGestures = null; mSelection = null;
        mSelectionHidden = false; mGestureActive = false; mSelectionWaiting = false;
        closeFrom(0);
        if (mSession != 0) { int old = mSession; mSession = 0; mBridge.close(old); }
    }
    private static boolean hasSelectionAnchor(SelectionPopupController selection) {
        // hasSelection() belongs to Chromium's own selection-menu initialization,
        // which an Electron-handled context menu bypasses. Text and handle bounds
        // are independently maintained by renderer selection notifications.
        return selection != null && !selection.getSelectedText().isEmpty()
                && !selection.getSelectionRectRelativeToContainingView().isEmpty();
    }
    private static JSONArray edges(Rect rect) throws JSONException {
        return rect == null ? new JSONArray() : new JSONArray(new int[]{rect.left, rect.top, rect.right, rect.bottom});
    }
    JSONObject presentationState() throws JSONException {
        JSONObject state = new JSONObject();
        state.put("barShadowInsets", edges(mBarShadowInsets));
        state.put("barShadowAffectsLayout", false);
        state.put("barMargins", edges(mBarMargins));
        state.put("session", mSession); state.put("selectionAnchored", mSelection != null);
        state.put("handleDragging", mSelection != null && mSelection.handleDragInProgressSupplier().get());
        state.put("waitingForSelection", mSelectionWaiting);
        state.put("hidden", mSelectionHidden); state.put("paneCount", mPanes.size());
        state.put("suspensions", mSelectionSuspensions); state.put("resumes", mSelectionResumes);
        JSONArray keyboard = new JSONArray();
        for (PaneKeys pane : mPaneKeys) {
            JSONObject keys = new JSONObject();
            keys.put("shadowInsets", edges(pane.shadowInsets));
            keys.put("margin", edges(pane.margin));
            keys.put("outerBounds", edges(pane.outerBounds));
            keys.put("eligibleRows", pane.rows.size()); keys.put("focusedIndex", pane.focused);
            keys.put("focusedLabel", pane.focused >= 0 && pane.focused < pane.rows.size()
                    ? pane.rows.get(pane.focused).getText().toString() : JSONObject.NULL);
            keys.put("hasFocus", pane.scroll.hasFocus());
            keys.put("popupFocusable", pane.popup != null && pane.popup.isFocusable());
            keys.put("scrollY", pane.scroll.getScrollY());
            if (pane.focused >= 0 && pane.focused < pane.rows.size()) {
                View focused = pane.rows.get(pane.focused);
                Rect visible = new Rect();
                keys.put("focusedRowVisible", focused.getGlobalVisibleRect(visible)
                        && visible.height() >= focused.getHeight());
            }
            keyboard.put(keys);
        }
        state.put("keyboardPanes", keyboard);
        state.put("selectionBounds", new JSONArray(new int[]{mSelectionBounds.left,
                mSelectionBounds.top, mSelectionBounds.right, mSelectionBounds.bottom}));
        state.put("viewport", new JSONArray(new int[]{mSelectionViewport.left,
                mSelectionViewport.top, mSelectionViewport.right, mSelectionViewport.bottom}));
        if (mSelection != null) state.put("chromiumToolbarHasSelection", mSelection.hasSelection());
        return state;
    }
    private Rect selectionViewport() {
        Rect visible = new Rect(); mContextHost.getWindowVisibleDisplayFrame(visible);
        int[] origin = new int[2]; mContextHost.getLocationOnScreen(origin);
        if (!visible.intersect(origin[0], origin[1], origin[0] + mContextHost.getWidth(),
                origin[1] + mContextHost.getHeight())) visible.setEmpty();
        return visible;
    }
    private Rect selectionBounds() {
        Rect bounds = mSelection.getSelectionRectRelativeToContainingView();
        int[] origin = new int[2]; mContextHost.getLocationOnScreen(origin);
        bounds.offset(origin[0], origin[1]);
        return bounds;
    }
    private void readSelectionBounds() {
        mSelectionBounds.set(selectionBounds()); mSelectionViewport.set(selectionViewport());
    }
    private void suspendSelection() {
        if (mSelection == null || mSession == 0) return;
        mContextHost.removeCallbacks(mSelectionResume);
        if (!mSelectionHidden) mSelectionSuspensions++;
        mSelectionHidden = true;
        // Retain session/model; this is presentation suspension, not menu completion.
        closeFrom(0);
    }
    private void scheduleSelection() {
        if (mSelection == null || mSession == 0) return;
        mContextHost.removeCallbacks(mSelectionResume);
        if (!mSelection.handleDragInProgressSupplier().get()) mContextHost.postDelayed(mSelectionResume, 150);
    }
    private void updateSelection(boolean resume) {
        if (mSelection == null || mSession == 0) return;
        if (!mContextHost.isAttachedToWindow()) { closePopup(); return; }
        if (mSelection.handleDragInProgressSupplier().get()) return;
        if (!hasSelectionAnchor(mSelection)) {
            if (mSelectionWaiting && android.os.SystemClock.uptimeMillis() < mSelectionDeadline) {
                if (resume) scheduleSelection();
                return;
            }
            closePopup(); return;
        }
        mSelectionWaiting = false;
        boolean changed = !mSelectionBounds.equals(selectionBounds())
                || !mSelectionViewport.equals(selectionViewport());
        if (changed) {
            readSelectionBounds(); suspendSelection(); scheduleSelection();
            // Even a resume callback must wait for a new quiet period when
            // bounds changed; falling through would immediately reopen it.
            return;
        }
        if (mGestureActive || (mGestures != null
                && (mGestures.isScrollInProgress() || mGestures.hasActiveFlingScroll()))) {
            suspendSelection(); scheduleSelection(); return;
        }
        if (!resume || !mSelectionHidden) return;
        readSelectionBounds();
        if (mSelectionViewport.isEmpty()) { scheduleSelection(); return; }
        mSelectionHidden = false;
        mSelectionResumes++;
        try { showPane(mModel.getJSONArray("items"), new JSONArray(), mSession, mContextHost, 0, false); }
        catch (JSONException invalid) { closePopup(); }
    }
    private void applyBarMargins() {
        if (!(getLayoutParams() instanceof android.view.ViewGroup.MarginLayoutParams)) return;
        android.view.ViewGroup.MarginLayoutParams params = (android.view.ViewGroup.MarginLayoutParams) getLayoutParams();
        if (params.leftMargin == mBarMargins.left && params.topMargin == mBarMargins.top
                && params.rightMargin == mBarMargins.right && params.bottomMargin == mBarMargins.bottom) return;
        params.setMargins(mBarMargins.left, mBarMargins.top, mBarMargins.right, mBarMargins.bottom);
        setLayoutParams(params);
    }
    @Override protected void onAttachedToWindow() {
        super.onAttachedToWindow();
        applyBarMargins();
    }
    @Override protected void onDetachedFromWindow() {
        closePopup();
        super.onDetachedFromWindow();
    }
    void setModel(String json) {
        closePopup();
        try { accept(new JSONObject(json)); }
        catch (JSONException invalid) { mRow.removeAllViews(); mHasItems = false; }
    }
    private static String label(JSONObject entry) {
        return entry.optString("label").replace("&&", "\u0000").replace("&", "").replace("\u0000", "&");
    }
    private void applyIcon(TextView row, JSONObject entry, boolean reserveSlot) {
        String encoded = entry.optString("iconPng");
        Bitmap bitmap = null;
        if (!encoded.isEmpty() && encoded.length() <= 32768) {
            try {
                byte[] png = Base64.decode(encoded, Base64.DEFAULT);
                BitmapFactory.Options options = new BitmapFactory.Options();
                options.inJustDecodeBounds = true;
                BitmapFactory.decodeByteArray(png, 0, png.length, options);
                if (options.outWidth > 0 && options.outWidth <= 64
                        && options.outHeight > 0 && options.outHeight <= 64)
                    bitmap = BitmapFactory.decodeByteArray(png, 0, png.length);
            } catch (IllegalArgumentException invalid) { /* Keep a usable text row. */ }
        }
        if (bitmap == null && !reserveSlot) return;
        int slot = dp(20);
        Drawable icon = new ColorDrawable(Color.TRANSPARENT);
        if (bitmap != null) {
            BitmapDrawable pixels = new BitmapDrawable(getResources(), bitmap);
            pixels.setGravity(android.view.Gravity.FILL);
            LayerDrawable layer = new LayerDrawable(new Drawable[]{icon, pixels});
            float scale = (float) slot / Math.max(bitmap.getWidth(), bitmap.getHeight());
            layer.setLayerSize(1, Math.max(1, Math.round(bitmap.getWidth() * scale)),
                    Math.max(1, Math.round(bitmap.getHeight() * scale)));
            layer.setLayerGravity(1, android.view.Gravity.CENTER);
            icon = layer;
        }
        icon.setBounds(0, 0, slot, slot);
        row.setCompoundDrawablePadding(dp(8));
        row.setCompoundDrawablesRelative(icon, null, null, null);
    }
    private void accept(JSONObject model) throws JSONException {
        mModel = model; mRevision = model.getInt("revision");
        mRow.removeAllViews(); mAnchors.clear(); mHasItems = false;
        JSONObject barStyle = NativeMenuStyle.normal(getContext(), model.optJSONObject("barStyle"));
        // Shadow pixels are rendered by the owning chrome after its children.
        // Only native/CSS padding and explicit margins participate in layout.
        if (mBarShadow != null) mBarShadow.setCallback(null);
        mBarShadow = null;
        mBarShadowInsets.setEmpty();
        mBarMargins.set(NativeMenuStyle.margins(getContext(), barStyle));
        applyBarMargins();
        setBackground(new ColorDrawable(color(android.R.attr.colorBackground, 0xfffafafa)));
        setPadding(mNativePadding.left, mNativePadding.top, mNativePadding.right, mNativePadding.bottom);
        NativeStyle.applyPart(this, barStyle);
        if (barStyle != null && barStyle.has("shadow")) {
            float density = getResources().getDisplayMetrics().density;
            mBarShadowInsets.set(NativeShadow.envelope(barStyle, density));
            mBarShadow = new NativeShadow(density, mBarShadowInsets);
            mBarShadow.setCallback(new Drawable.Callback() {
                @Override public void invalidateDrawable(Drawable who) { if (mShadowHost != null) mShadowHost.invalidate(); }
                @Override public void scheduleDrawable(Drawable who, Runnable what, long when) {}
                @Override public void unscheduleDrawable(Drawable who, Runnable what) {}
            });
            mBarShadow.configure(barStyle, color(android.R.attr.textColorPrimary, 0xff202020));
            setElevation(0);
        }
        if (mShadowHost != null) mShadowHost.invalidate();
        JSONArray items = model.getJSONArray("items");
        float density = getResources().getDisplayMetrics().density;
        for (int i = 0; i < items.length(); i++) {
            JSONObject entry = items.getJSONObject(i);
            if (!entry.optBoolean("visible") || entry.optInt("type") == 1) continue;
            int command = entry.getInt("command");
            TextView item = new TextView(getContext());
            item.setText(label(entry)); item.setTextSize(14); item.setGravity(android.view.Gravity.CENTER);
            int padding = Math.round(12 * density); item.setPadding(padding, 0, padding, 0);
            TypedArray colors = getContext().obtainStyledAttributes(new int[]{android.R.attr.textColorPrimary});
            try { item.setTextColor(colors.getColorStateList(0)); } finally { colors.recycle(); }
            TypedValue background = new TypedValue();
            if (getContext().getTheme().resolveAttribute(android.R.attr.selectableItemBackground, background, true))
                item.setBackgroundResource(background.resourceId);
            item.setEnabled(entry.optBoolean("enabled"));
            applyIcon(item, entry, false);
            item.setAlpha(item.isEnabled() ? 1 : 0.45f);
            item.setClickable(true); item.setFocusable(true); item.setContentDescription(label(entry));
            item.setOnClickListener(ignored -> open(command, false));
            item.setOnKeyListener((view, key, event) -> {
                if (!item.isEnabled()) return false;
                if (key != KeyEvent.KEYCODE_DPAD_DOWN && key != KeyEvent.KEYCODE_DPAD_UP
                        && key != KeyEvent.KEYCODE_ENTER && key != KeyEvent.KEYCODE_NUMPAD_ENTER
                        && key != KeyEvent.KEYCODE_DPAD_CENTER) return false;
                if (event.getAction() == KeyEvent.ACTION_DOWN && event.getRepeatCount() == 0) {
                    mActivationKeyMetaState = event.getMetaState();
                    try { open(command, true); } finally { mActivationKeyMetaState = -1; }
                }
                return true;
            });
            mRow.addView(item, new LinearLayout.LayoutParams(LayoutParams.WRAP_CONTENT, Math.round(36 * density)));
            NativeMenuStyle.inheritText(item, barStyle);
            if (barStyle != null || entry.has("nativeStyle")) {
                item.setMinHeight(dp(36));
                item.setLayoutParams(new LinearLayout.LayoutParams(LayoutParams.WRAP_CONTENT, LayoutParams.WRAP_CONTENT));
            }
            styleEntry(item, null, item, entry);
            mAnchors.put(command, item); mHasItems = true;
        }
    }
    private View styleEntry(TextView row, TextView shortcut, View surface, JSONObject entry) {
        JSONObject variants = entry.optJSONObject("nativeStyle");
        JSONArray states = NativeMenuStyle.states(getContext(), variants);
        JSONObject normal = NativeMenuStyle.normal(getContext(), variants);
        // The framework otherwise paints a second rectangular focus highlight
        // over the rounded menu surface. Keep it for platform/default menus.
        if (states != null && normal != null) {
            JSONObject focus = states.optJSONObject(2);
            if (focus != null && focus.has("background")
                    && focus.optLong("background") != normal.optLong("background", 0)) {
                row.setDefaultFocusHighlightEnabled(false);
            }
        }
        if (NativeDecoration.needed(normal, states)) {
            NativeDecoration.attach(surface, normal, states, false);
            NativeDecoration outer = (NativeDecoration) surface.getParent();
            NativeMenuStyle.applyItem(row, shortcut, surface, variants, outer::state);
            return outer;
        }
        NativeMenuStyle.applyItem(row, shortcut, surface, variants);
        return surface;
    }
    private JSONObject topItem(int command) throws JSONException {
        JSONArray items = mModel.getJSONArray("items");
        for (int i = 0; i < items.length(); i++)
            if (items.getJSONObject(i).getInt("command") == command) return items.getJSONObject(i);
        throw new JSONException("Retired menu command");
    }
    private void open(int command, boolean keyboard) {
        closePopup();
        try {
            JSONObject item = topItem(command);
            if (!item.optBoolean("enabled") || !item.optBoolean("visible")) return;
            boolean submenu = item.has("items");
            JSONArray prefix = new JSONArray(); if (submenu) prefix.put(command);
            String prepared = mBridge.prepare(mRevision, prefix.toString());
            if (prepared.isEmpty()) return;
            JSONObject snapshot = new JSONObject(prepared);
            accept(snapshot); mSession = snapshot.getInt("session"); mRootCommand = command;
            if (!submenu) {
                int session = mSession; mSession = 0;
                mBridge.select(session, new JSONArray().put(command).toString(), mActivationKeyMetaState);
                mBridge.close(session); return;
            }
            View anchor = mAnchors.get(command);
            if (anchor == null || !anchor.isAttachedToWindow()) { closePopup(); return; }
            int session = mSession;
            JSONArray entries = snapshot.getJSONArray("popupItems");
            // prepare may rebuild the title row; measure its new anchor before placement.
            android.view.ViewTreeObserver observer = anchor.getViewTreeObserver();
            observer.addOnGlobalLayoutListener(new android.view.ViewTreeObserver.OnGlobalLayoutListener() {
                @Override public void onGlobalLayout() {
                    if (observer.isAlive()) observer.removeOnGlobalLayoutListener(this);
                    if (mSession != session) return;
                    try { showPane(entries, prefix, session, anchor, 0, keyboard); }
                    catch (JSONException invalid) { closePopup(); }
                }
            });
            anchor.requestLayout();
        } catch (JSONException invalid) { closePopup(); }
    }
    private int dp(int value) { return Math.round(value * getResources().getDisplayMetrics().density); }
    private int color(int attribute, int fallback) {
        TypedArray colors = getContext().obtainStyledAttributes(new int[]{attribute});
        try { return colors.getColor(0, fallback); } finally { colors.recycle(); }
    }
    private void showPane(JSONArray entries, JSONArray prefix, int session, View anchor, int depth, boolean keyboard)
            throws JSONException {
        if (mSession != session || !anchor.isAttachedToWindow()) return;
        closeFrom(depth);
        final int generation = mPresentationGeneration;
        final PaneKeys paneKeys = new PaneKeys(); paneKeys.anchor = anchor;
        // A row inside a PopupWindow can report its LAYOUT_NO_LIMITS display
        // frame. Keep every pane's overflow decisions in the owner's bounds.
        Rect available = new Rect();
        (mContextPopup ? mContextHost : this).getWindowVisibleDisplayFrame(available);
        if (mSelection != null) available = selectionViewport();
        if (available.isEmpty()) return;
        LinearLayout rows = new LinearLayout(getContext()); rows.setOrientation(LinearLayout.VERTICAL);
        rows.setPadding(0, dp(4), 0, dp(4));
        JSONObject panelStyle = NativeMenuStyle.normal(getContext(), mModel.optJSONObject("panelStyle"));
        NativeStyle.applyPart(rows, panelStyle);
        int desiredWidth = 0;
        float panelDensity = getResources().getDisplayMetrics().density;
        Rect panelMargin = NativeMenuStyle.margins(getContext(), panelStyle);
        NativeShadow.constrain(panelMargin, Math.max(0, available.width() - dp(64)), Math.max(0, available.height() - dp(48)));
        available.set(available.left + panelMargin.left, available.top + panelMargin.top,
                available.right - panelMargin.right, available.bottom - panelMargin.bottom);
        Rect panelInsets = NativeShadow.envelope(panelStyle, panelDensity);
        Rect requestedInsets = new Rect(panelInsets);
        NativeShadow.constrain(panelInsets, Math.max(0, Math.min(dp(280), available.width()) - dp(64)),
                Math.max(0, available.height() - dp(48)));
        if (!panelInsets.equals(requestedInsets)) org.chromium.base.Log.w("NativeMenuBar", "Shadow envelope constrained to viewport");
        int horizontalInsets = panelInsets.left + panelInsets.right;
        int verticalInsets = panelInsets.top + panelInsets.bottom;
        boolean hasIcons = false;
        for (int i = 0; i < entries.length(); i++) {
            JSONObject entry = entries.getJSONObject(i);
            if (entry.optBoolean("visible") && entry.optInt("type") != 1
                    && !entry.optString("iconPng").isEmpty()) hasIcons = true;
        }
        for (int i = 0; i < entries.length(); i++) {
            JSONObject entry = entries.getJSONObject(i);
            if (!entry.optBoolean("visible")) continue;
            int type = entry.getInt("type");
            if (type == 1) {
                View divider = new View(getContext());
                divider.setBackgroundColor(color(android.R.attr.textColorSecondary, 0xff808080));
                divider.setAlpha(0.25f);
                LinearLayout.LayoutParams bounds = new LinearLayout.LayoutParams(LayoutParams.MATCH_PARENT, dp(1));
                bounds.setMargins(dp(8), dp(4), dp(8), dp(4)); rows.addView(divider, bounds);
                JSONObject dividerStyle = NativeMenuStyle.normal(getContext(), entry.optJSONObject("nativeStyle"));
                NativeStyle.applyMessagePart(divider, dividerStyle);
                continue;
            }
            JSONArray path = new JSONArray(prefix.toString()).put(entry.getInt("command"));
            TextView row = type == 3 || type == 4 ? new CheckedTextView(getContext()) : new TextView(getContext());
            String shortcut = entry.optString("accelerator");
            row.setText(label(entry) + (entry.has("items") ? "   ▸" : ""));
            row.setTextSize(14); row.setGravity(android.view.Gravity.CENTER_VERTICAL);
            row.setPadding(dp(16), dp(8), dp(16), dp(8)); row.setMinHeight(dp(48));
            row.setTextColor(color(android.R.attr.textColorPrimary, 0xff202020));
            row.setSingleLine(true); row.setEllipsize(android.text.TextUtils.TruncateAt.END);
            TypedValue background = new TypedValue();
            if (getContext().getTheme().resolveAttribute(android.R.attr.selectableItemBackground, background, true))
                row.setBackgroundResource(background.resourceId);
            if (type == 3 || type == 4) {
                TypedArray check = getContext().obtainStyledAttributes(new int[]{type == 4
                        ? android.R.attr.listChoiceIndicatorSingle : android.R.attr.listChoiceIndicatorMultiple});
                try { ((CheckedTextView) row).setCheckMarkDrawable(check.getDrawable(0)); } finally { check.recycle(); }
                ((CheckedTextView) row).setChecked(entry.optBoolean("checked"));
            }
            row.setEnabled(entry.optBoolean("enabled") && type < 5);
            row.setAlpha(row.isEnabled() ? 1 : 0.45f); row.setFocusable(row.isEnabled());
            if (row.isEnabled()) {
                paneKeys.rows.add(row);
                if (entry.has("items")) paneKeys.submenus.put(row, true);
                row.setOnFocusChangeListener((view, focused) -> {
                    if (focused) paneKeys.focused = paneKeys.rows.indexOf(row);
                });
            }
            applyIcon(row, entry, hasIcons);
            row.setOnClickListener(ignored -> {
                if (mSession != session || mSelectionHidden || generation != mPresentationGeneration
                        || !row.isAttachedToWindow()) return;
                try {
                    if (entry.has("items")) showPane(entry.getJSONArray("items"), path, session, row, depth + 1, mOpeningFromKeyboard);
                    else { mBridge.select(session, path.toString(), mActivationKeyMetaState); closePopup(); }
                } catch (JSONException invalid) { closePopup(); }
            });
            NativeMenuStyle.inheritText(row, panelStyle);
            // Apply normal typography/padding before measuring; state geometry is frozen natively.
            JSONObject normalStyle = NativeMenuStyle.normal(getContext(), entry.optJSONObject("nativeStyle"));
            if (normalStyle != null) {
                NativeMenuStyle.inheritText(row, normalStyle);
                JSONArray padding = normalStyle.optJSONArray("padding");
                if (padding != null) {
                    float density = getResources().getDisplayMetrics().density;
                    row.setPadding(Math.round((float) padding.optDouble(3) * density),
                            Math.round((float) padding.optDouble(0) * density),
                            Math.round((float) padding.optDouble(1) * density),
                            Math.round((float) padding.optDouble(2) * density));
                }
            }
            // Measure each row unconstrained before making it fill the shared column.
            row.measure(View.MeasureSpec.makeMeasureSpec(0, View.MeasureSpec.UNSPECIFIED),
                    View.MeasureSpec.makeMeasureSpec(0, View.MeasureSpec.UNSPECIFIED));
            desiredWidth = Math.max(desiredWidth, row.getMeasuredWidth() + (type == 3 || type == 4 ? dp(10) : 0));
            if (!shortcut.isEmpty() && !entry.has("items")) {
                TextView keys = new TextView(getContext());
                keys.setText(shortcut); keys.setTextSize(12); keys.setSingleLine(true);
                keys.setEllipsize(android.text.TextUtils.TruncateAt.END);
                keys.setMaxWidth(Math.max(dp(40), Math.min(dp(140), available.width() / 2)));
                keys.setTextColor(color(android.R.attr.textColorSecondary, 0xff606060));
                keys.setPadding(dp(8), 0, dp(16), 0);
                keys.setAlpha(row.isEnabled() ? 1 : 0.45f);
                keys.setImportantForAccessibility(View.IMPORTANT_FOR_ACCESSIBILITY_NO);
                row.setContentDescription(label(entry) + ", " + shortcut);
                NativeMenuStyle.inheritText(keys, panelStyle);
                NativeMenuStyle.inheritText(keys, normalStyle);
                keys.measure(View.MeasureSpec.makeMeasureSpec(0, View.MeasureSpec.UNSPECIFIED),
                        View.MeasureSpec.makeMeasureSpec(0, View.MeasureSpec.UNSPECIFIED));
                desiredWidth = Math.max(desiredWidth, row.getMeasuredWidth() + keys.getMeasuredWidth()
                        + (type == 3 || type == 4 ? dp(10) : 0));
                LinearLayout line = new LinearLayout(getContext());
                line.setGravity(android.view.Gravity.CENTER_VERTICAL);
                line.setEnabled(row.isEnabled());
                line.setOnClickListener(ignored -> row.performClick());
                line.addView(row, new LinearLayout.LayoutParams(0, LayoutParams.WRAP_CONTENT, 1));
                line.addView(keys, new LinearLayout.LayoutParams(LayoutParams.WRAP_CONTENT, LayoutParams.WRAP_CONTENT));
                rows.addView(line, new LinearLayout.LayoutParams(LayoutParams.MATCH_PARENT, LayoutParams.WRAP_CONTENT));
                View outer = styleEntry(row, keys, line, entry);
                outer.measure(View.MeasureSpec.makeMeasureSpec(0, View.MeasureSpec.UNSPECIFIED),
                        View.MeasureSpec.makeMeasureSpec(0, View.MeasureSpec.UNSPECIFIED));
                desiredWidth = Math.max(desiredWidth, outer.getMeasuredWidth());
            } else {
                rows.addView(row, new LinearLayout.LayoutParams(LayoutParams.MATCH_PARENT, LayoutParams.WRAP_CONTENT));
                View outer = styleEntry(row, null, row, entry);
                outer.measure(View.MeasureSpec.makeMeasureSpec(0, View.MeasureSpec.UNSPECIFIED),
                        View.MeasureSpec.makeMeasureSpec(0, View.MeasureSpec.UNSPECIFIED));
                desiredWidth = Math.max(desiredWidth, outer.getMeasuredWidth());
            }
        }
        desiredWidth += rows.getPaddingLeft() + rows.getPaddingRight() + horizontalInsets;
        int maxWidth = Math.min(dp(280), available.width());
        int width = Math.min(maxWidth, Math.max(dp(64) + horizontalInsets, desiredWidth));
        int[] location = new int[2]; anchor.getLocationOnScreen(location);
        int x = location[0] + panelMargin.left - panelInsets.left;
        int y = (depth == 0 ? location[1] + anchor.getHeight() : location[1]) + panelMargin.top - panelInsets.top;
        if (depth == 0 && mContextPopup) { x = mContextX + panelMargin.left - panelInsets.left; y = mContextY + panelMargin.top - panelInsets.top; }
        if (depth > 0) {
            if (location[0] + anchor.getWidth() + panelMargin.left + width - panelInsets.left <= available.right)
                x = location[0] + anchor.getWidth() + panelMargin.left - panelInsets.left;
            else if (location[0] - panelMargin.right - width + panelInsets.right >= available.left) x = location[0] - panelMargin.right - width + panelInsets.right;
            else {
                TextView back = new TextView(getContext()); back.setText("‹ Back"); back.setTextSize(14);
                back.setTextColor(color(android.R.attr.textColorPrimary, 0xff202020));
                back.setPadding(dp(16), dp(12), dp(16), dp(12)); back.setFocusable(true);
                back.setOnClickListener(ignored -> returnToParent(depth));
                rows.addView(back, 0);
            }
        }
        rows.measure(View.MeasureSpec.makeMeasureSpec(Math.max(1, width - horizontalInsets), View.MeasureSpec.EXACTLY),
                View.MeasureSpec.makeMeasureSpec(0, View.MeasureSpec.UNSPECIFIED));
        int height = Math.min(rows.getMeasuredHeight() + verticalInsets, available.height());
        if (depth == 0 && mSelection != null) {
            Rect selected = mSelectionBounds;
            x = selected.centerX() - width / 2;
            // Off-screen selections keep their nearest viewport edge as the anchor.
            if (selected.bottom <= available.top) y = available.top;
            else if (selected.top >= available.bottom) y = available.bottom - height;
            else if (selected.right <= available.left) { x = available.left; y = selected.centerY() - height / 2; }
            else if (selected.left >= available.right) { x = available.right - width; y = selected.centerY() - height / 2; }
            else {
                int above = Math.max(0, selected.top - dp(8) - panelMargin.bottom - available.top);
                int below = Math.max(0, available.bottom - selected.bottom - dp(32) - panelMargin.top);
                if (above >= height) {
                    y = selected.top - dp(8) - panelMargin.bottom - height;
                } else if (below >= height) {
                    y = selected.bottom + dp(32) + panelMargin.top;
                } else {
                    // Preserve usable menu height when neither side fits (e.g.
                    // Select All). Overlap the selection from the roomier edge;
                    // ties prefer above. Only the viewport limits menu height.
                    y = above >= below ? available.top : available.bottom - height;
                }
            }
        }
        x = Math.max(available.left, Math.min(x, available.right - width));
        y = Math.max(available.top, Math.min(y, available.bottom - height));
        ScrollView scroll = new ScrollView(getContext()) {
            @Override public boolean dispatchKeyEvent(KeyEvent event) {
                return handlePaneKey(paneKeys, session, generation, event) || super.dispatchKeyEvent(event);
            }
        };
        scroll.setFillViewport(true); scroll.setFocusableInTouchMode(true);
        scroll.setDescendantFocusability(android.view.ViewGroup.FOCUS_BEFORE_DESCENDANTS);
        paneKeys.scroll = scroll;
        paneKeys.shadowInsets = new Rect(panelInsets);
        paneKeys.margin = new Rect(panelMargin);
        paneKeys.outerBounds = new Rect(x, y, x + width, y + height);
        scroll.addView(rows, new android.widget.FrameLayout.LayoutParams(LayoutParams.MATCH_PARENT, LayoutParams.WRAP_CONTENT));
        // Touch selection handles belong to the WebView's focused window.
        // A focusable panel hides them even while the DOM selection survives.
        // Keyboard-opened menus still need native focus for pane navigation.
        boolean takeFocus = mSelection == null || keyboard;
        PopupWindow popup = new PopupWindow(scroll, width, height, takeFocus);
        android.graphics.drawable.GradientDrawable surface = new android.graphics.drawable.GradientDrawable();
        surface.setColor(color(android.R.attr.colorBackground, 0xfffafafa)); surface.setCornerRadius(dp(4));
        Drawable panel = NativeMenuStyle.background(getContext(), panelStyle, surface, false);
        popup.setBackgroundDrawable(NativeShadow.surface(panelStyle, panel, panelDensity, panelInsets,
                color(android.R.attr.textColorPrimary, 0xff202020)));
        popup.setElevation(panelStyle != null && panelStyle.has("shadow") ? 0 : dp(8));
        if (horizontalInsets + verticalInsets > 0) popup.setTouchInterceptor((view, event) -> {
            if (mSession != session || generation != mPresentationGeneration || !mPanes.contains(popup)) return false;
            if (event.getAction() == android.view.MotionEvent.ACTION_DOWN && mSelection == null
                    && (event.getX() < panelInsets.left || event.getY() < panelInsets.top
                    || event.getX() >= width - panelInsets.right || event.getY() >= height - panelInsets.bottom)) {
                closePopup(); return true;
            }
            return false;
        });
        if (panelStyle != null && panelStyle.has("radius")) {
            float radius = (float) panelStyle.optDouble("radius") * getResources().getDisplayMetrics().density;
            scroll.setOutlineProvider(new android.view.ViewOutlineProvider() {
                @Override public void getOutline(View view, android.graphics.Outline outline) {
                    outline.setRoundRect(0, 0, view.getWidth(), view.getHeight(), radius);
                }
            });
            scroll.setClipToOutline(true);
        }
        float blur = panelStyle == null ? 0 : (float) panelStyle.optDouble("blur", 0);
        if (blur > 0 && android.os.Build.VERSION.SDK_INT >= 31) {
            View owner = mContextPopup ? mContextHost : mShadowHost;
            ChromiumView source = owner instanceof FallbackTitleBar ? ((FallbackTitleBar) owner).pageSource()
                    : owner instanceof ChromiumView ? (ChromiumView) owner : null;
            if (source != null && source.backdropSource() != null) {
                NativePageBlur glass = new NativePageBlur(source, scroll, blur * panelDensity);
                rows.setBackgroundColor(android.graphics.Color.TRANSPARENT);
                scroll.setBackground(new android.graphics.drawable.LayerDrawable(
                        new Drawable[]{glass, NativeMenuStyle.background(getContext(), panelStyle, surface, false)}));
            }
        }
        if (depth == 0 && mContextPopup && panelStyle != null && panelStyle.has("entryZoomMs")) {
            // A resumed selection popup is still the same logical menu.
            popup.setAnimationStyle(0);
            popup.setEnterTransition(null);
            long ms = Math.round(panelStyle.optDouble("entryZoomMs", 0));
            if (!mContextPresented && ms > 0 && PresentationHints.animationsEnabled(getContext())) {
                int originX = mSelection == null ? mContextX : mSelectionBounds.centerX();
                int originY = mSelection == null ? mContextY : mSelectionBounds.centerY();
                final float pivotX = Math.max(0, Math.min(width, originX - x));
                final float pivotY = Math.max(0, Math.min(height, originY - y));
                android.transition.Visibility zoom = new android.transition.Visibility() {
                    @Override public android.animation.Animator onAppear(android.view.ViewGroup root,
                            View view, android.transition.TransitionValues start,
                            android.transition.TransitionValues end) {
                        view.setPivotX(pivotX);
                        view.setPivotY(pivotY);
                        return android.animation.ObjectAnimator.ofPropertyValuesHolder(view,
                                android.animation.PropertyValuesHolder.ofFloat(View.SCALE_X, .78f, 1f),
                                android.animation.PropertyValuesHolder.ofFloat(View.SCALE_Y, .78f, 1f));
                    }
                };
                zoom.setDuration(ms);
                zoom.setInterpolator(new android.view.animation.DecelerateInterpolator());
                popup.setEnterTransition(zoom);
                popup.setExitTransition(null);
            }
            mContextPresented = true;
        }
        popup.setOutsideTouchable(mSelection == null); popup.setTouchModal(false);
        popup.setIsClippedToScreen(true); popup.setIsLaidOutInScreen(true);
        popup.setInputMethodMode(PopupWindow.INPUT_METHOD_NOT_NEEDED);
        popup.setOnDismissListener(() -> {
            if (depth == 0) closePopup(); else returnToParent(depth);
        });
        mPanes.add(popup); paneKeys.popup = popup; mPaneKeys.add(paneKeys);
        // Nested panes retain the original application-window token, not a
        // preceding PopupWindow's subwindow token. Preserve the bar path too.
        popup.showAtLocation(mContextPopup ? mContextHost : this,
                android.view.Gravity.TOP | android.view.Gravity.LEFT, x, y);
        if (takeFocus) scroll.requestFocus();
        if (keyboard) scroll.post(() -> {
            if (mSession == session && generation == mPresentationGeneration && mPaneKeys.contains(paneKeys))
                focusRow(paneKeys, 0);
        });
    }
}
