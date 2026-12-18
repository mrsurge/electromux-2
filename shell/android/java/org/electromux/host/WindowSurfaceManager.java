// Copyright (c) 2026 Electromux contributors.
// Use of this source code is governed by the MIT license in Electron's root LICENSE file.
package org.electromux.host;

import android.app.Dialog;
import android.app.AlertDialog;
import android.animation.Animator;
import android.animation.AnimatorListenerAdapter;
import android.animation.ValueAnimator;
import android.graphics.Bitmap;
import android.widget.ImageView;
import android.graphics.Color;
import android.graphics.Rect;
import android.graphics.Region;
import android.graphics.RegionIterator;
import android.view.MotionEvent;
import android.view.ViewConfiguration;
import org.json.JSONArray;
import org.json.JSONException;
import org.json.JSONObject;
import android.graphics.drawable.ColorDrawable;
import android.view.Gravity;
import android.view.View;
import android.view.ViewGroup;
import android.view.Window;
import android.view.WindowManager;

import org.chromium.android_webview.AwRenderProcessGoneDetail;
import org.chromium.base.Log;
import org.chromium.base.ThreadUtils;
import org.chromium.android_webview.AwBrowserContext;
import org.chromium.content_public.browser.WebContents;
import org.chromium.content_public.browser.WebContentsObserver;
import org.jni_zero.CalledByNative;
import org.jni_zero.JNINamespace;
import org.jni_zero.JniType;
import org.jni_zero.NativeMethods;

import java.lang.ref.WeakReference;
import java.util.ArrayList;
import java.util.LinkedHashMap;
import java.util.Map;

/** Owns Android surface resources. Electron's window lifecycle runs above this layer. */
@JNINamespace("electromux")
final class WindowSurfaceManager {
    private static WeakReference<HostActivity> sActivity = new WeakReference<>(null);
    private static boolean sResumed;
    private static final Rect sWorkspaceVisibleArea = new Rect();
    private static final Map<Integer, Surface> sSurfaces = new LinkedHashMap<>();
    // Negative IDs belong exclusively to embedded WebContentsViews. They never
    // enter the top-level window list, workspace switcher or modal close path.
    private static int sNextPane;
    private static final Map<Integer, ChildPane> sPanes = new LinkedHashMap<>();
    private static final class ChildPane {
        ChromiumView view;
        int owner;
        int x;
        int y;
        int width;
        int height;
        boolean visible = true;
        boolean resumed;
        final Region dragRegion = new Region();
        final Region titleRegion = new Region();
        int borderRadius;
        final int id;
        final WebContentsObserver navigationObserver;
        ChildPane(int id, ChromiumView view) {
            this.id = id;
            this.view = view;
            navigationObserver = new WebContentsObserver(view.getWebContents()) {
                @Override public void didStartNavigationInPrimaryMainFrame(
                        org.chromium.content_public.browser.NavigationHandle navigation) {
                    NativeApiDialogs.cancelBrowserSource(id);
                }
            };
        }
        void layout() {
            float density = view.getResources().getDisplayMetrics().density;
            android.widget.FrameLayout.LayoutParams lp = new android.widget.FrameLayout.LayoutParams(
                    Math.round(width * density), Math.round(height * density), Gravity.TOP | Gravity.LEFT);
            lp.leftMargin = Math.round(x * density);
            lp.topMargin = Math.round(y * density);
            view.setPaneRadius(Math.min(borderRadius, Math.min(width, height) / 2) * density);
            view.setLayoutParams(lp);
            view.setVisibility(visible ? View.VISIBLE : View.GONE);
        }
        void setResumed(boolean value) {
            if (resumed == value) return;
            resumed = value;
            if (value) view.getAwContents().onResume();
            else view.getAwContents().onPause();
        }
        void unmount() {
            NativeApiDialogs.cancelBrowserSource(id);
            view.setWorkspaceCornerMask(0, 0, 0, 0, 0);
            ViewGroup parent = (ViewGroup)view.getParent();
            if (parent != null) parent.removeView(view);
            view.setWorkspaceActive(false);
            setResumed(false);
        }
    }
    @CalledByNative
    private static int createChildPane(AwBrowserContext profile) {
        if (!isReady() || sNextPane == Integer.MIN_VALUE) return 0;
        int id = --sNextPane;
        ChromiumView view = new ChromiumView(sActivity.get(), true);
        try {
            initializeView(id, view, profile);
            view.enableWorkspaceRendering();
            sPanes.put(id, new ChildPane(id, view));
            return id;
        } catch (RuntimeException error) {
            if (view.getAwContents() != null) view.destroy();
            Log.e("WindowSurface", "Cannot create child view", error);
            return 0;
        }
    }
    @CalledByNative
    private static void setPaneBackground(int id, int color) {
        ChildPane pane = sPanes.get(id);
        Surface surface = sSurfaces.get(id);
        ChromiumView view = pane != null ? pane.view : surface == null ? null : surface.view;
        if (view != null) view.getAwContents().setBackgroundColor(color);
    }
    @CalledByNative
    private static void destroyChildPane(int id) {
        ChildPane pane = sPanes.remove(id);
        if (pane == null) return;
        Surface owner = sSurfaces.get(pane.owner);
        if (owner != null) owner.panes.remove(Integer.valueOf(id));
        pane.unmount();
        pane.navigationObserver.observe(null);
        pane.view.destroy();
        if (owner != null) refreshPaneOrders();
    }
    private static void mountPane(ChildPane pane, Surface owner, int index) {
        if (pane.view.getParent() != null) pane.unmount();
        owner.chrome.addPane(pane.view, index);
        pane.layout();
        updatePaneState(pane, owner);
    }
    private static void updatePaneState(ChildPane pane, Surface owner) {
        boolean shown = sResumed && owner.visible && pane.visible && owner.dialog != null;
        pane.setResumed(shown);
        pane.view.setWorkspaceActive(shown && (owner.workspaceFrame == null || owner.id == sActiveSurface));
    }
    @CalledByNative
    private static boolean attachChildPane(int id, int ownerId, int index) {
        ChildPane pane = sPanes.get(id);
        if (pane == null) return false;
        Surface owner = sSurfaces.get(ownerId);
        if (ownerId != 0 && owner == null) return false;
        Surface previous = sSurfaces.get(pane.owner);
        if (previous != null && previous == owner &&
                previous.panes.indexOf(id) == Math.min(index, previous.panes.size() - 1)) return true;
        if (previous != null) previous.panes.remove(Integer.valueOf(id));
        pane.unmount();
        pane.owner = ownerId;
        if (owner != null) {
            int position = Math.min(index, owner.panes.size());
            owner.panes.add(position, id);
            if (owner.dialog != null) {
                if (owner.chrome == null) installSurfaceContent(owner);
                else mountPane(pane, owner, position);
            }
        }
        refreshPaneOrders();
        return true;
    }
    private static void refreshPaneOrders() {
        for (Surface surface : sSurfaces.values()) reportWorkspaceFocus(surface);
    }
    @CalledByNative
    private static void configureChildPane(int id, int x, int y, int width, int height, boolean visible, int radius) {
        ChildPane pane = sPanes.get(id);
        if (pane == null) return;
        pane.x = x;
        pane.y = y;
        pane.width = width;
        pane.height = height;
        pane.visible = visible;
        if (!visible) NativeApiDialogs.cancelBrowserSource(id);
        pane.borderRadius = radius;
        if (pane.view.getParent() != null) pane.layout();
        Surface owner = sSurfaces.get(pane.owner);
        if (owner != null) updatePaneState(pane, owner);
    }
    private static String sLastError = "";
    private static long sShowOrder;
    // Last managed owner to gain native focus. Menu subwindows do not change ownership.
    private static int sActiveSurface;
    private static final ArrayList<android.widget.Button> sWindowButtons = new ArrayList<>();
    private static final Map<Integer, ClosingImage> sClosingImages = new LinkedHashMap<>();

    /** Disposable pixels after logical close, with no WebContents or IPC capability. */
    private static final class ClosingImage {
        final int id;
        final Dialog dialog;
        final ImageView image;
        final HostActivity activity;
        final android.widget.FrameLayout workspaceImage;
        final ValueAnimator animator = ValueAnimator.ofFloat(0, 1);

        ClosingImage(int id, Surface surface, Bitmap bitmap) {
            this.id = id;
            activity = sActivity.get();
            dialog = surface.workspaceFrame == null ? surface.dialog : null;
            Window window = surface.dialog.getWindow();
            image = new ImageView(surface.view.getContext());
            image.setScaleType(ImageView.ScaleType.FIT_XY);
            image.setImageBitmap(bitmap);
            PresentationHints.applyCornerRadius(image, surface.presentationRadiusPx());
            if (surface.workspaceFrame != null) {
                workspaceImage = new android.widget.FrameLayout(activity);
                workspaceImage.addView(image, new android.widget.FrameLayout.LayoutParams(-1, -1));
                activity.windowWorkspace().addView(workspaceImage,
                        activity.windowWorkspace().indexOfChild(surface.workspaceFrame) + 1,
                        new android.widget.FrameLayout.LayoutParams(
                                (android.widget.FrameLayout.LayoutParams)surface.workspaceFrame.getLayoutParams()));
            } else {
                workspaceImage = null;
                dialog.setOnDismissListener(null);
                window.setWindowAnimations(0);
                clearBackdropBlur(window);
                window.clearFlags(WindowManager.LayoutParams.FLAG_DIM_BEHIND);
                window.addFlags(WindowManager.LayoutParams.FLAG_NOT_TOUCHABLE
                        | WindowManager.LayoutParams.FLAG_NOT_FOCUSABLE);
                dialog.setContentView(image);
                surface.dialog = null;
            }
            WindowManager.LayoutParams attributes = window.getAttributes();
            boolean riseFade = surface.exitAnimation.equals("rise-fade");
            float distance = riseFade ? shortRise(surface) : attributes.height;
            boolean scale = defaultFloatingTransition(surface);
            boolean translate = surface.exitAnimation.equals("pop-down-to-bottom");
            animator.setDuration(PresentationHints.duration(image.getContext(), surface.timing, closingDuration(surface)));
            float initialAlpha = surface.presentationAlpha;
            float initialY = surface.presentationY;
            float initialScale = surface.presentationScale;
            image.setAlpha(initialAlpha);
            image.setTranslationY(initialY);
            image.setScaleX(initialScale); image.setScaleY(initialScale);
            animator.setInterpolator(new android.view.animation.AccelerateInterpolator());
            animator.addUpdateListener(value -> {
                if (sClosingImages.get(id) != this) return;
                float progress = (float)value.getAnimatedValue();
                image.setAlpha(initialAlpha * (1 - progress));
                if (scale) {
                    float size = initialScale + (.96f - initialScale) * progress;
                    image.setScaleX(size); image.setScaleY(size);
                }
                if (translate || riseFade) image.setTranslationY(initialY + (distance - initialY) * progress);
            });
            animator.addListener(new AnimatorListenerAdapter() {
                @Override public void onAnimationEnd(Animator ignored) { finish(); }
            });
        }

        void start() {
            Log.i("WindowSurface", "Closing image start id=%d", id);
            image.postOnAnimation(() -> {
                if (sClosingImages.get(id) == this) animator.start();
            });
            // A detached/stopped view may never receive an animation frame.
            ThreadUtils.postOnUiThreadDelayed(this::finish, PresentationHints.watchdog(image.getContext(), animator.getDuration()));
        }

        void finish() {
            if (sClosingImages.get(id) != this) return;
            sClosingImages.remove(id);
            animator.cancel();
            if (dialog != null) dialog.dismiss();
            if (workspaceImage != null && workspaceImage.getParent() instanceof ViewGroup)
                ((ViewGroup)workspaceImage.getParent()).removeView(workspaceImage);
            image.setImageDrawable(null);
            // RenderThread may still hold the last display list; let GC release pixels.
            Log.i("WindowSurface", "Closing image finished id=%d", id);
        }
    }

    private static void finishClosingImages(HostActivity activity) {
        for (ClosingImage image : new ArrayList<>(sClosingImages.values()))
            if (image.activity == activity) image.finish();
    }

    private static final class Surface {
        final int id;
        final int owner;
        ChromiumView view;
        WebContentsObserver backgroundObserver;
        Dialog dialog;
        android.widget.FrameLayout workspaceFrame;
        boolean reportedFocus;
        float presentationScale = 1;
        final boolean modal;
        int width;
        int height;
        final String placement;
        final String animation;
        boolean visible;
        boolean shellEligible;
        boolean floating;
        boolean allowFloating = true;
        boolean resizable = true;
        boolean maximizable = true;
        boolean everFloated;
        int resizePointer = -1;
        float resizeRawX;
        float resizeRawY;
        int resizeWidth;
        int resizeHeight;
        boolean resizing;
        int contentWidthDip;
        int contentHeightDip;
        boolean minimized;
        boolean everPresented;
        String shellTitle = "Electron";
        boolean alwaysOnTop;
        long showOrder;
        String exitAnimation;
        boolean mobileFill;
        double mobilePadding;
        boolean frameless;
        // Negative means use the presentation default or the floating-window stylesheet.
        double cornerRadius = -1;
        float presentationRadiusPx() {
            if (shellEligible) return chrome == null ? 0 : chrome.outerRadiusPx();
            double dp = cornerRadius >= 0 ? cornerRadius
                    : frameless ? FallbackTitleBar.DEFAULT_WINDOW_RADIUS_DP : 0;
            float radius = (float) (dp * view.getResources().getDisplayMetrics().density);
            // At 45 degrees a radius increase moves the arc inward by (sqrt(2)-1)
            // times that increase. Trim one physical pixel at the diagonal.
            return dialogRole && radius > 0 ? radius + 2.4142f : radius;
        }
        boolean dialogRole;
        JSONObject demoBackdrop;
        String timing = "1x";
        ValueAnimator entrance;
        long entranceGeneration;
        boolean entrancePending;
        float presentationAlpha = 1;
        float presentationY;
        String offsetX = "0px";
        String offsetY = "0px";
        boolean rendererFailed;
        boolean draggable;
        boolean suppressOverscroll;
        String fallbackTitle;
        boolean titleBarVisible = true;
        final ArrayList<Integer> panes = new ArrayList<>();
        String menuData = "";
        boolean menuVisible = true;
        FallbackTitleBar chrome;
        NativeMenuBar menuBar;
        NativeMenuBar contextMenu;
        int contextSession;
        boolean hasTouchPosition;
        float touchScreenX;
        float touchScreenY;
        AlertDialog nativeFallback;
        final Region dragRegion = new Region();
        final Region titleRegion = new Region();
        int regionUpdates;
        boolean initialPaintRequested;
        boolean prepainting;
        int savedInputFlags;
        int savedAccessibility;
        boolean userPosition;
        double userLeftDp;
        double userTopDp;
        int dragPointer = -1;
        boolean dragging;
        boolean consumeDragTail;
        float dragStartRawX;
        float dragStartRawY;
        int dragStartX;
        int dragStartY;
        int dragStartMoveCount;
        int dragMoves;
        int dragCompletions;
        int collapsedHeaderHeightDip;
        int tile; // 0: free, 1: upper half, 2: lower half
        int tileCandidate;
        long tileGeneration;
        boolean tileReady;
        android.graphics.drawable.GradientDrawable tilePreview;
        android.widget.PopupWindow tilePreviewWindow;
        int freeWidth;
        int freeHeight;
        double freeLeft;
        double freeTop;

        Surface(int id, int owner, ChromiumView view, Dialog dialog, boolean modal, int width, int height,
                String placement, String animation) {
            this.id = id;
            this.owner = owner;
            this.view = view;
            this.dialog = dialog;
            this.modal = modal;
            this.width = width;
            this.height = height;
            this.placement = placement;
            this.animation = animation;
            this.exitAnimation = PresentationHints.defaultExit(animation);
        }
    }

    // Host fallback policy. Future resolved hint/CSS values belong here;
    // Electron lifetime and focus must remain independent of these effects.
    private static boolean defaultFloatingTransition(Surface surface) {
        return surface.workspaceFrame != null && surface.floating
                && surface.animation.equals("system") && surface.exitAnimation.equals("system");
    }

    private static void applyEntrancePose(Surface surface, float alpha, float y, float scale) {
        surface.presentationAlpha = alpha;
        surface.presentationY = y;
        surface.presentationScale = scale;
        if (surface.workspaceFrame != null) {
            surface.workspaceFrame.setAlpha(alpha);
            surface.workspaceFrame.setTranslationY(y);
            surface.workspaceFrame.setScaleX(scale);
            surface.workspaceFrame.setScaleY(scale);
        } else surface.view.setPresentationPose(alpha, y);
    }

    private static void cancelEntrance(Surface surface, boolean reset) {
        surface.entranceGeneration++;
        surface.view.whenBufferPresented(null);
        boolean active = surface.entrancePending || surface.entrance != null;
        surface.entrancePending = false;
        ValueAnimator animator = surface.entrance;
        surface.entrance = null;
        if (animator != null) animator.cancel();
        if (reset && active) {
            applyEntrancePose(surface, 1, 0, 1);
        }
    }

    private static long floatingDuration(Surface surface, int baseMs) {
        JSONObject theme = chromeTheme(surface.view.getContext());
        JSONObject style = theme == null ? null : theme.optJSONObject("floating-window");
        return Math.round(baseMs * (style == null ? 1 : style.optDouble("motionScale", 1)));
    }

    private static float shortRise(Surface surface) {
        return 16 * surface.view.getResources().getDisplayMetrics().density;
    }

    private static long closingDuration(Surface surface) {
        if (defaultFloatingTransition(surface)) return floatingDuration(surface, 140);
        if (surface.exitAnimation.equals("rise-fade")) return 150;
        return surface.exitAnimation.equals("pop-down-to-bottom") ? 160 : 120;
    }

    private static boolean customEntrance(Surface surface) {
        if (!PresentationHints.animationsEnabled(surface.view.getContext())) return false;
        if (defaultFloatingTransition(surface)) return true;
        if (surface.animation.equals("none") || surface.animation.equals("system")) return false;
        if (surface.shellEligible || surface.animation.equals("rise-fade")
                || surface.exitAnimation.equals("rise-fade")) return true;
        return !surface.timing.equals("system") && !(surface.timing.equals("1x")
                && PresentationHints.windowScale(surface.view.getContext()) == 1);
    }

    private static void prepareEntrance(int id, Surface surface) {
        cancelEntrance(surface, true);
        surface.dialog.getWindow().setWindowAnimations(0);
        long duration = PresentationHints.duration(surface.view.getContext(), surface.timing,
                defaultFloatingTransition(surface) ? floatingDuration(surface, 180)
                        : surface.animation.equals("rise-fade") ? 210
                        : surface.animation.equals("pop-up-from-bottom") ? 240 : 180);
        if (duration == 0) return;
        surface.entrancePending = true;
        long generation = surface.entranceGeneration;
        ChromiumView view = surface.view;
        boolean scale = defaultFloatingTransition(surface);
        // Keep the texture participating in composition while awaiting its first
        // presented buffer. The whole native frame owns the entrance transform.
        applyEntrancePose(surface, surface.workspaceFrame != null ? .001f : 0, 0, scale ? .96f : 1);
        view.whenBufferPresented(() -> {
            if (sSurfaces.get(id) != surface || surface.view != view || !surface.visible
                    || !sResumed || surface.entranceGeneration != generation) return;
            surface.entrancePending = false;
            boolean translate = surface.animation.equals("pop-up-from-bottom");
            float distance = surface.animation.equals("rise-fade") ? shortRise(surface)
                    : translate ? view.getHeight() : 0;
            ValueAnimator animator = ValueAnimator.ofFloat(0, 1);
            surface.entrance = animator;
            animator.setDuration(duration);
            animator.setInterpolator(new android.view.animation.DecelerateInterpolator(2));
            animator.addUpdateListener(value -> {
                if (surface.entranceGeneration != generation) return;
                float progress = (float)value.getAnimatedValue();
                applyEntrancePose(surface, progress, distance * (1 - progress),
                        scale ? .96f + .04f * progress : 1);
            });
            animator.addListener(new AnimatorListenerAdapter() {
                @Override public void onAnimationEnd(Animator ignored) {
                    if (surface.entranceGeneration != generation) return;
                    surface.entrance = null;
                    applyEntrancePose(surface, 1, 0, 1);
                    Log.i("WindowSurface", "Entrance finished id=%d timing=%s", id, surface.timing);
                }
            });
            Log.i("WindowSurface", "Entrance start id=%d timing=%s nominalMs=%d", id, surface.timing, duration);
            animator.start();
        });
        ThreadUtils.postOnUiThreadDelayed(() -> {
            if (sSurfaces.get(id) == surface && surface.entranceGeneration == generation
                    && surface.entrancePending) cancelEntrance(surface, true);
        }, 1000);
    }

    static void attach(HostActivity activity) {
        ThreadUtils.assertOnUiThread();
        HostActivity previous = sActivity.get();
        // Android may create the replacement before destroying its predecessor.
        // Retain only a configuration replacement; normal finish/clear-top
        // still closes its windows. Later callbacks from the old owner are ignored.
        if (previous != null && previous != activity)
            detach(previous, previous.isChangingConfigurations());
        sActivity = new WeakReference<>(activity);
        for (ChildPane pane : sPanes.values()) {
            ChromiumView view = new ChromiumView(activity, true);
            view.adoptContentsFrom(pane.view);
            view.enableWorkspaceRendering();
            pane.view = view;
        }
        sWorkspaceVisibleArea.setEmpty();
        activity.getWindow().getDecorView().getViewTreeObserver().addOnGlobalLayoutListener(
                () -> repositionVisible(activity));
        for (int id : new ArrayList<>(sSurfaces.keySet())) {
            Surface surface = sSurfaces.get(id);
            if (surface == null || surface.dialog != null) continue;
            try {
                ChromiumView replacement = new ChromiumView(activity, true);
                replacement.adoptContentsFrom(surface.view);
                surface.view = replacement;
                replacement.setPresentationCornerRadius(surface.shellEligible ? 0 : surface.presentationRadiusPx());
                surface.dialog = createDialog(activity, id, surface.owner, surface.view, surface.modal,
                        surface.width, surface.height, surface.placement, surface.animation, surface.exitAnimation);
                installSurfaceContent(surface);
                if (surface.rendererFailed) recover(id, surface.view);
            } catch (RuntimeException error) {
                Log.e("WindowSurface", "Cannot attach retained surface", error);
                destroy(id);
            }
        }
    }

    static void setResumed(HostActivity activity, boolean resumed) {
        ThreadUtils.assertOnUiThread();
        if (sActivity.get() != activity) return;
        sResumed = resumed;
        if (!resumed) finishClosingImages(activity);
        ArrayList<Integer> ids = new ArrayList<>(sSurfaces.keySet());
        ids.sort((left, right) -> stackOrder(sSurfaces.get(left), sSurfaces.get(right)));
        for (int id : ids) {
            Surface surface = sSurfaces.get(id);
            if (surface == null) continue;
            if (!resumed) { closeContext(surface); cancelDrag(surface); cancelEntrance(surface, true); }
            if (resumed && surface.visible && surface.dialog != null && !showing(surface)) {
                if (surface.workspaceFrame != null) {
                    surface.workspaceFrame.setVisibility(android.view.View.VISIBLE);
                    surface.workspaceFrame.bringToFront();
                } else surface.dialog.show();
            }
            if (resumed && surface.initialPaintRequested && !surface.everPresented) prepareInitialPaint(id);
            if (resumed && (surface.visible || surface.prepainting)) {
                position(id, surface, activity);
                surface.view.getAwContents().onResume();
            }
            else surface.view.getAwContents().onPause();
        }
        if (resumed) restoreWorkspaceFocus();
        WindowSurfaceManagerJni.get().onActivityState(isReady());
        updateBackingBackground();
        updateWindowStrips();
    }

    private static void suspend(HostActivity activity) {
        if (sActivity.get() != activity) return;
        finishClosingImages(activity);
        sResumed = false;
        WindowSurfaceManagerJni.get().onActivityState(false);
        for (ChildPane pane : sPanes.values()) {
            pane.unmount();
            ChromiumView parked = new ChromiumView(activity.getApplicationContext(), true);
            parked.adoptContentsFrom(pane.view);
            pane.view = parked;
        }
        // Detach child windows before parents and release every old Activity
        // reference before retaining the live view across configuration change.
        ArrayList<Integer> ids = new ArrayList<>(sSurfaces.keySet());
        java.util.Collections.reverse(ids);
        for (int id : ids) {
            Surface surface = sSurfaces.get(id);
            if (surface == null) continue;
            if (!WindowSurfaceManagerJni.get().isManaged(id)) {
                destroy(id);
                continue;
            }
            cancelEntrance(surface, true);
            surface.view.getAwContents().onPause();
            readContentSize(surface);
            surface.prepainting = false;
            releaseDialog(surface);
            // A fresh application-context container releases the Activity and
            // changes AW's context-cache key, removing its old WindowAndroid.
            ChromiumView parked = new ChromiumView(activity.getApplicationContext(), true);
            parked.adoptContentsFrom(surface.view);
            surface.view = parked;
        }
        sActivity.clear();
    }

    static void detach(HostActivity activity, boolean retaining) {
        ThreadUtils.assertOnUiThread();
        if (sActivity.get() != activity) return;
        NativeApiDialogs.detach(activity);
        if (retaining) { suspend(activity); return; }
        finishClosingImages(activity);
        sResumed = false;
        WindowSurfaceManagerJni.get().onActivityState(false);
        for (int id : new ArrayList<>(sSurfaces.keySet())) destroy(id);
        for (int id : new ArrayList<>(sPanes.keySet())) destroyChildPane(id);
        sActivity.clear();
    }

    @CalledByNative
    private static String openExternal(String address) {
        ThreadUtils.assertOnUiThread();
        HostActivity activity = sActivity.get();
        if (!isReady() || activity == null) return "No resumed Android Activity";
        android.net.Uri uri = android.net.Uri.parse(address);
        String scheme = uri.getScheme();
        android.content.Intent intent;
        if ("electromux-settings".equalsIgnoreCase(scheme)) {
            String destination = uri.getEncodedAuthority();
            if (destination == null || uri.getEncodedQuery() != null || uri.getEncodedFragment() != null
                    || !(uri.getEncodedPath().isEmpty() || uri.getEncodedPath().equals("/")))
                return "Unknown Electromux settings destination";
            switch (destination) {
                case "app-details":
                    intent = new android.content.Intent(android.provider.Settings.ACTION_APPLICATION_DETAILS_SETTINGS,
                            android.net.Uri.fromParts("package", activity.getPackageName(), null));
                    break;
                case "notifications":
                    intent = new android.content.Intent(android.provider.Settings.ACTION_APP_NOTIFICATION_SETTINGS)
                            .putExtra(android.provider.Settings.EXTRA_APP_PACKAGE, activity.getPackageName());
                    break;
                case "battery-optimization":
                    intent = new android.content.Intent(android.provider.Settings.ACTION_IGNORE_BATTERY_OPTIMIZATION_SETTINGS);
                    break;
                default:
                    return "Unknown Electromux settings destination";
            }
        } else {
            if (scheme == null || !(scheme.equalsIgnoreCase("http") || scheme.equalsIgnoreCase("https")
                    || scheme.equalsIgnoreCase("mailto") || scheme.equalsIgnoreCase("tel")
                    || scheme.equalsIgnoreCase("sms") || scheme.equalsIgnoreCase("geo")
                    || scheme.equalsIgnoreCase("market")))
                return "External URL scheme is not supported on Android";
            intent = new android.content.Intent(android.content.Intent.ACTION_VIEW, uri);
            intent.addCategory(android.content.Intent.CATEGORY_BROWSABLE);
        }
        try {
            activity.startActivity(intent);
            return "";
        } catch (android.content.ActivityNotFoundException | SecurityException error) {
            return "Unable to open external URL: " + error.getMessage();
        }
    }

    @CalledByNative
    private static void beep() {
        ThreadUtils.assertOnUiThread();
        HostActivity activity = sActivity.get();
        if (activity != null) {
            android.media.AudioManager audio = (android.media.AudioManager)
                    activity.getSystemService(android.content.Context.AUDIO_SERVICE);
            if (audio != null) audio.playSoundEffect(android.media.AudioManager.FX_KEY_CLICK);
        }
    }

    @CalledByNative
    private static void finishHostActivity() {
        ThreadUtils.assertOnUiThread();
        HostActivity activity = sActivity.get();
        if (activity != null && !activity.isDestroyed()) activity.finishAndRemoveTask();
    }

    @CalledByNative
    private static boolean isReady() {
        ThreadUtils.assertOnUiThread();
        HostActivity activity = sActivity.get();
        return sResumed && activity != null && !activity.isFinishing() && !activity.isDestroyed();
    }

    @CalledByNative
    private static boolean isPresented(int id) {
        ThreadUtils.assertOnUiThread();
        Surface surface = sSurfaces.get(id);
        return isReady() && surface != null && surface.visible && surface.dialog != null
                && surface.dialog.getOwnerActivity() == sActivity.get()
                && showing(surface) && surface.view.isAttachedToWindow();
    }

    @CalledByNative
    private static String lastError() { return sLastError; }

    @CalledByNative
    private static boolean create(AwBrowserContext profile, int id, int owner, boolean modal, int width, int height,
            String placement, String animation) {
        ThreadUtils.assertOnUiThread();
        if (!isReady() || sSurfaces.containsKey(id) || (owner != 0 && !sSurfaces.containsKey(owner))) {
            sLastError = "Activity/owner is unavailable or surface ID already exists";
            return false;
        }
        HostActivity activity = sActivity.get();
        ChromiumView view = new ChromiumView(activity, true);
        boolean initialized = false;
        Dialog dialog = null;
        try {
            initializeView(id, view, profile);
            initialized = true;
            dialog = createDialog(activity, id, owner, view, modal, width, height, placement, animation, PresentationHints.defaultExit(animation));
            sSurfaces.put(id, new Surface(id, owner, view, dialog, modal, width, height,
                    placement, animation));
            observeBackground(sSurfaces.get(id));
            sLastError = "";
            return true;
        } catch (RuntimeException error) {
            if (dialog != null) {dialog.setOnDismissListener(null); dialog.dismiss();}
            if (initialized) view.destroy();
            sLastError = error.toString();
            Log.e("WindowSurface", "Cannot create surface", error);
            return false;
        }
    }

    @CalledByNative
    private static boolean setDemoBackdrop(int id, String json) {
        Surface surface = sSurfaces.get(id);
        if (surface == null || !surface.modal || surface.owner == 0 || surface.visible) return false;
        try { surface.demoBackdrop = new JSONObject(json); }
        catch (JSONException invalid) { return false; }
        return true;
    }

    private static void clearBackdropBlur(Window window) {
        if (android.os.Build.VERSION.SDK_INT < 31) return;
        WindowManager.LayoutParams attrs = window.getAttributes();
        if ((attrs.flags & WindowManager.LayoutParams.FLAG_BLUR_BEHIND) == 0) return;
        attrs.flags &= ~WindowManager.LayoutParams.FLAG_BLUR_BEHIND;
        attrs.setBlurBehindRadius(0);
        window.setAttributes(attrs);
    }

    private static Dialog createDialog(HostActivity activity, int id, int owner, ChromiumView view,
            boolean modal, int width, int height, String placement, String animation, String exitAnimation) {
        Dialog dialog = new Dialog(activity) {
            private android.view.View tintHost;
            private ColorDrawable tint;
            private final android.view.View.OnLayoutChangeListener resizeTint =
                    (v, l, t, r, b, ol, ot, or, ob) -> tint.setBounds(0, 0, r - l, b - t);

            private void clearTint() {
                if (tintHost == null) return;
                tintHost.removeOnLayoutChangeListener(resizeTint);
                tintHost.getOverlay().remove(tint);
                tintHost = null;
                tint = null;
            }

            @Override public void show() {
                boolean publishBackdrop = false;
                Surface entry = sSurfaces.get(id);
                if (modal && owner != 0 && entry != null && !entry.prepainting && (!isShowing() || !entry.everPresented)) {
                    // A modal may be the first presentation after startup or Activity reattachment.
                    refreshChromeStyles();
                    JSONObject theme = chromeTheme(activity);
                    JSONObject effect = theme == null ? null : theme.optJSONObject("modal-backdrop");
                    Surface current = sSurfaces.get(id);
                    if (current != null && current.demoBackdrop != null) {
                        boolean dark = (activity.getResources().getConfiguration().uiMode
                                & android.content.res.Configuration.UI_MODE_NIGHT_MASK)
                                == android.content.res.Configuration.UI_MODE_NIGHT_YES;
                        effect = current.demoBackdrop.optJSONObject(dark ? "dark" : "light");
                    }
                    if (effect != null) {
                        publishBackdrop = true;
                        Window window = getWindow();
                        WindowManager.LayoutParams attrs = window.getAttributes();
                        if (android.os.Build.VERSION.SDK_INT >= 31 && effect.optDouble("blur", 0) > 0) {
                            attrs.flags |= WindowManager.LayoutParams.FLAG_BLUR_BEHIND;
                            attrs.setBlurBehindRadius(Math.round((float) effect.optDouble("blur")
                                    * activity.getResources().getDisplayMetrics().density));
                        }
                        int argb = (int) effect.optLong("tint");
                        boolean blackTint = (argb & 0xffffff) == 0;
                        if (effect.has("tint")) {
                            if (blackTint && Color.alpha(argb) > 0) {
                                attrs.flags |= WindowManager.LayoutParams.FLAG_DIM_BEHIND;
                                attrs.dimAmount = Color.alpha(argb) / 255f;
                            } else {
                                attrs.flags &= ~WindowManager.LayoutParams.FLAG_DIM_BEHIND;
                                attrs.dimAmount = 0;
                            }
                        }
                        window.setAttributes(attrs);
                        if (effect.has("tint") && !blackTint) {
                            Surface parent = sSurfaces.get(owner);
                            Window ownerWindow = parent != null && parent.dialog != null && parent.dialog.isShowing()
                                    ? parent.dialog.getWindow() : activity.getWindow();
                            tintHost = ownerWindow.getDecorView();
                            tint = new ColorDrawable((int) effect.optLong("tint"));
                            tint.setBounds(0, 0, tintHost.getWidth(), tintHost.getHeight());
                            tintHost.getOverlay().add(tint);
                            tintHost.addOnLayoutChangeListener(resizeTint);
                        }
                    }
                }
                try {
                    super.show();
                    if (publishBackdrop) {
                        // Dialog forwards attribute updates to WindowManager only after attachment.
                        // Publish now, including on reshow, without waiting for a focus/input update.
                        Window window = getWindow();
                        window.setAttributes(window.getAttributes());
                        window.getDecorView().postInvalidateOnAnimation();
                    }
                } catch (RuntimeException e) { clearTint(); throw e; }
            }
            @Override public void hide() { clearTint(); clearBackdropBlur(getWindow()); super.hide(); }
            @Override public void dismiss() { clearTint(); clearBackdropBlur(getWindow()); super.dismiss(); }

            @Override
            public boolean dispatchTouchEvent(MotionEvent event) {
                Surface current = sSurfaces.get(id);
                if (current == null || current.dialog != this) return true;
                if (event.getActionMasked() == MotionEvent.ACTION_DOWN) {
                    current.hasTouchPosition = true;
                    current.touchScreenX = event.getRawX(); current.touchScreenY = event.getRawY();
                }
                boolean alreadyDragging = current.dragging;
                if (handleDrag(id, current, event)) {
                    if (!alreadyDragging && current.dragging) {
                        MotionEvent cancel = MotionEvent.obtain(event);
                        cancel.setAction(MotionEvent.ACTION_CANCEL);
                        super.dispatchTouchEvent(cancel);
                        cancel.recycle();
                    }
                    return true;
                }
                boolean windowStripTouch = current.chrome != null
                        && current.chrome.isWindowStripTouch(event.getRawX(), event.getRawY());
                long orderBeforeDispatch = sShowOrder;
                boolean handled = super.dispatchTouchEvent(event);
                if (!windowStripTouch && sShowOrder == orderBeforeDispatch
                        && event.getActionMasked() == MotionEvent.ACTION_UP && current.shellEligible
                        && current.contextMenu == null
                        && event.getEventTime() - event.getDownTime() < ViewConfiguration.getLongPressTimeout()
                        && current.visible && !isTopSurface(current)) {
                    // Finish delivery before a necessary native reorder detaches the decor.
                    // Repeated interaction in the raised window never reattaches it.
                    view.post(() -> {
                        if (sShowOrder == orderBeforeDispatch && sSurfaces.get(id) == current
                                && current.visible && !isTopSurface(current)) focus(id);
                    });
                }
                return handled;
            }

            @Override
            public void onWindowFocusChanged(boolean focused) {
                super.onWindowFocusChanged(focused);
                if (focused) SystemBarAppearance.apply(getWindow());
                Surface current = sSurfaces.get(id);
                // A retired Activity/Dialog must not change its replacement's state.
                if (current != null && current.dialog == this) {
                    if (focused && current.visible) {
                        if (sActiveSurface != id) {
                            Surface previous = sSurfaces.get(sActiveSurface);
                            sActiveSurface = id;
                            if (previous != null) closeContext(previous);
                            refreshWindowIndicators();
                        }
                    }
                    WindowSurfaceManagerJni.get().onFocusChanged(id, focused);
                }
            }

            @Override
            public void cancel() {
                Surface current = sSurfaces.get(id);
                if (current == null || current.dialog != this) return;
                if (!WindowSurfaceManagerJni.get().onCloseRequested(id)) destroy(id);
            }
        };
        try {
            dialog.requestWindowFeature(Window.FEATURE_NO_TITLE);
            dialog.setOwnerActivity(activity);
            dialog.setContentView(view);
            dialog.setCanceledOnTouchOutside(false);
            dialog.setOnDismissListener(ignored -> destroy(id));
            Window window = dialog.getWindow();
            if (window == null) throw new IllegalStateException("No Android window");
            SystemBarAppearance.apply(window);
            window.setBackgroundDrawable(new ColorDrawable(Color.TRANSPARENT));
            window.addFlags(WindowManager.LayoutParams.FLAG_HARDWARE_ACCELERATED);
            if (modal) {
                window.addFlags(WindowManager.LayoutParams.FLAG_DIM_BEHIND);
                WindowManager.LayoutParams attributes = window.getAttributes();
                attributes.dimAmount = 0.32f;
                window.setAttributes(attributes);
            } else {
                window.clearFlags(WindowManager.LayoutParams.FLAG_DIM_BEHIND);
                window.addFlags(WindowManager.LayoutParams.FLAG_NOT_TOUCH_MODAL);
            }
            window.setGravity(placement.equals("bottom") ? Gravity.BOTTOM : Gravity.CENTER);
            PresentationHints.applyAnimation(window, animation, exitAnimation);
            float density = activity.getResources().getDisplayMetrics().density;
            int maxWidth = activity.getResources().getDisplayMetrics().widthPixels;
            int maxHeight = activity.getResources().getDisplayMetrics().heightPixels;
            window.setLayout(Math.min(Math.round(width * density), maxWidth),
                    Math.min(Math.round(height * density), maxHeight));
            return dialog;
        } catch (RuntimeException error) {
            dialog.setOnDismissListener(null);
            dialog.dismiss();
            ViewGroup parent = (ViewGroup) view.getParent();
            if (parent != null) parent.removeView(view);
            throw error;
        }
    }

    private static boolean showing(Surface surface) {
        return surface.workspaceFrame != null
                ? surface.workspaceFrame.getVisibility() == android.view.View.VISIBLE
                    && surface.workspaceFrame.isAttachedToWindow()
                : !surface.prepainting && surface.dialog != null && surface.dialog.isShowing();
    }

    private static void reportWorkspaceFocus(Surface surface) {
        if (surface.workspaceFrame == null) {
            for (int id : surface.panes) updatePaneState(sPanes.get(id), surface);
            return;
        }
        ViewGroup workspace = (ViewGroup)surface.workspaceFrame.getParent();
        if (workspace != null) {
            int windowIndex = workspace.indexOfChild(surface.workspaceFrame);
            int panesAtOrAbove = 0;
            for (Surface other : sSurfaces.values()) {
                if (other.workspaceFrame != null && workspace.indexOfChild(other.workspaceFrame)
                        >= windowIndex) panesAtOrAbove += other.panes.size();
            }
            int order = PaneComposition.ownerOrder(workspace.getChildCount() - windowIndex, panesAtOrAbove);
            surface.view.setWorkspaceCompositionOrder(order);
            for (int i = 0; i < surface.panes.size(); ++i) {
                ChildPane pane = sPanes.get(surface.panes.get(i));
                pane.view.setWorkspaceCompositionOrder(PaneComposition.paneOrder(order, i));
                updatePaneState(pane, surface);
            }
        }
        boolean active = surface.visible && sActiveSurface == surface.id;
        boolean focused = active && surface.workspaceFrame.hasWindowFocus();
        surface.view.setWorkspaceActive(active);
        if (surface.reportedFocus != focused) {
            surface.reportedFocus = focused;
            // Deliver after this presentation transaction. App focus handlers may
            // close/reorder windows; never reenter a partially completed show.
            surface.view.post(() -> {
                if (sSurfaces.get(surface.id) == surface && surface.reportedFocus == focused)
                    WindowSurfaceManagerJni.get().onFocusChanged(surface.id, focused);
            });
        }
    }

    private static int stackOrder(Surface a, Surface b) {
        int layer = Boolean.compare(a.workspaceFrame == null || a.alwaysOnTop, b.workspaceFrame == null || b.alwaysOnTop);
        return layer == 0 ? Long.compare(a.showOrder, b.showOrder) : layer;
    }

    private static void raisePinnedWindows() {
        ArrayList<Surface> pinned = new ArrayList<>();
        for (Surface surface : sSurfaces.values()) {
            if (surface.alwaysOnTop && surface.visible && surface.workspaceFrame != null)
                pinned.add(surface);
        }
        pinned.sort(WindowSurfaceManager::stackOrder);
        for (Surface surface : pinned) surface.workspaceFrame.bringToFront();
    }

    @CalledByNative
    private static void setAlwaysOnTop(int id, boolean value) {
        Surface surface = sSurfaces.get(id);
        if (surface == null) return;
        surface.alwaysOnTop = value;
        if (surface.workspaceFrame == null) return;
        ArrayList<Surface> visible = new ArrayList<>();
        for (Surface other : sSurfaces.values())
            if (other.visible && other.workspaceFrame != null) visible.add(other);
        visible.sort(WindowSurfaceManager::stackOrder);
        for (Surface other : visible) other.workspaceFrame.bringToFront();
        for (Surface other : visible) reportWorkspaceFocus(other);
    }

    private static void activateWorkspace(Surface surface, boolean raise) {
        Surface previous = sSurfaces.get(sActiveSurface);
        if (previous != null && previous != surface) closeContext(previous);
        sActiveSurface = surface.id;
        if (raise) {
            surface.showOrder = ++sShowOrder;
            surface.workspaceFrame.bringToFront();
            raisePinnedWindows();
        }
        for (Surface candidate : sSurfaces.values()) reportWorkspaceFocus(candidate);
        surface.view.requestFocus();
        refreshWindowIndicators();
    }

    private static void restoreWorkspaceFocus() {
        Surface top = null;
        for (Surface candidate : sSurfaces.values())
            if (candidate.visible && showing(candidate)
                    && (top == null || stackOrder(candidate, top) > 0)) top = candidate;
        if (top != null && top.workspaceFrame != null) activateWorkspace(top, false);
    }

    static boolean workspaceBack() {
        Surface active = sSurfaces.get(sActiveSurface);
        if (active == null || active.workspaceFrame == null || !active.visible) return false;
        requestClose(active.id);
        return true;
    }

    private static android.widget.FrameLayout createWorkspaceFrame(Surface surface) {
        HostActivity activity = sActivity.get();
        surface.view.enableWorkspaceRendering();
        android.widget.FrameLayout frame = new android.widget.FrameLayout(activity) {
            private boolean titleSequence;
            private final android.view.GestureDetector titleGestures = new android.view.GestureDetector(activity,
                    new android.view.GestureDetector.SimpleOnGestureListener() {
                @Override public void onLongPress(MotionEvent e) {
                    if (titleSequence && !surface.dragging && surface.visible && !shellBlocked()) {
                        cancelTitleDrag(surface);
                        showTitleMenu(e);
                    }
                }
            });

            private void showTitleMenu(MotionEvent e) {
                int[] origin = new int[2];
                getLocationOnScreen(origin);
                showContextMenu(e.getRawX() - origin[0], e.getRawY() - origin[1]);
            }

            @Override protected void onCreateContextMenu(android.view.ContextMenu menu) {
                super.onCreateContextMenu(menu);
                if (!titleSequence) return;
                menu.add("Always on top").setCheckable(true).setChecked(surface.alwaysOnTop)
                        .setOnMenuItemClickListener(item -> {
                            if (sSurfaces.get(surface.id) == surface && !shellBlocked())
                                WindowSurfaceManagerJni.get().onTogglePin(surface.id);
                            return true;
                        });
            }
            @Override public boolean dispatchTouchEvent(MotionEvent event) {
                if (event.getActionMasked() == MotionEvent.ACTION_DOWN) {
                    surface.hasTouchPosition = true;
                    surface.touchScreenX = event.getRawX(); surface.touchScreenY = event.getRawY();
                    boolean strip = surface.chrome != null
                            && surface.chrome.isWindowStripTouch(event.getRawX(), event.getRawY());
                    if (!strip && !shellBlocked()) {
                        boolean raise = !isTopSurface(surface);
                        // Reactivating the top window would focus its root before the
                        // touched WebContentsView receives this event and disrupt its IME.
                        if (raise || sActiveSurface != surface.id) activateWorkspace(surface, raise);
                    }
                }
                int action = event.getActionMasked();
                if (action == MotionEvent.ACTION_DOWN) {
                    titleSequence = !shellBlocked() && domDragHit(surface, event.getRawX(), event.getRawY());
                }
                if (titleSequence) {
                    if (action == MotionEvent.ACTION_DOWN && (event.getButtonState() & MotionEvent.BUTTON_SECONDARY) != 0) {
                        showTitleMenu(event);
                    } else {
                        titleGestures.onTouchEvent(event);
                        handleDrag(surface.id, surface, event);
                    }
                    if (action == MotionEvent.ACTION_UP || action == MotionEvent.ACTION_CANCEL) titleSequence = false;
                    return true;
                }
                boolean wasDragging = surface.dragging;
                if (handleDrag(surface.id, surface, event)) {
                    if (!wasDragging && surface.dragging) {
                        MotionEvent cancel = MotionEvent.obtain(event);
                        cancel.setAction(MotionEvent.ACTION_CANCEL);
                        super.dispatchTouchEvent(cancel); cancel.recycle();
                    }
                    return true;
                }
                return super.dispatchTouchEvent(event);
            }
            @Override public void onWindowFocusChanged(boolean focused) {
                super.onWindowFocusChanged(focused);
                reportWorkspaceFocus(surface);
            }
        };
        frame.setClickable(true);
        frame.setVisibility(android.view.View.INVISIBLE);
        activity.windowWorkspace().addView(frame, new android.widget.FrameLayout.LayoutParams(1, 1));
        activity.enableWorkspaceBack();
        return frame;
    }

    private static void releaseDialog(Surface surface) {
        closeContext(surface);
        NativeApiDialogs.cancelOwner(surface.id);
        cancelDrag(surface);
        if (surface.menuBar != null) surface.menuBar.closePopup();
        surface.menuBar = null; surface.chrome = null;
        if (surface.workspaceFrame != null) {
            ViewGroup parentFrame = (ViewGroup)surface.workspaceFrame.getParent();
            if (parentFrame != null) parentFrame.removeView(surface.workspaceFrame);
            surface.workspaceFrame.removeAllViews();
            surface.workspaceFrame = null;
        }
        if (surface.nativeFallback != null) surface.nativeFallback.dismiss();
        if (surface.dialog != null) {
            surface.dialog.setOnDismissListener(null);
            surface.dialog.dismiss();
            surface.dialog = null;
        }
        ViewGroup parent = (ViewGroup) surface.view.getParent();
        if (parent != null) parent.removeView(surface.view);
    }

    private static void installSurfaceContent(Surface surface) {
        if (surface.dialog == null) return;
        // Application surfaces stay in the workspace. Their unshown Dialog
        // retains themed context/geometry metadata, not a WindowManager attachment.
        if (surface.shellEligible) surface.dialog.getWindow().setWindowAnimations(0);
        ViewGroup parent = (ViewGroup) surface.view.getParent();
        if (parent != null) parent.removeView(surface.view);
        if (surface.shellEligible) surface.view.enableWorkspaceRendering();
        surface.chrome = surface.fallbackTitle == null && surface.menuData.isEmpty() && surface.panes.isEmpty() && !surface.shellEligible ? null
                : FallbackTitleBar.wrap(surface.dialog.getContext(), surface.view,
                        surface.fallbackTitle == null ? "" : surface.fallbackTitle,
                        surface.fallbackTitle != null && surface.titleBarVisible);
        if (surface.shellEligible) {
            FallbackTitleBar chrome = surface.chrome;
            chrome.contentArea().addOnLayoutChangeListener(new View.OnLayoutChangeListener() {
                private int previousChromeHeight = -1;

                @Override
                public void onLayoutChange(View view, int l, int t, int r, int b,
                        int oldL, int oldT, int oldR, int oldB) {
                    int chromeHeight = chrome.getHeight() - (b - t);
                    boolean changed = previousChromeHeight >= 0 && previousChromeHeight != chromeHeight;
                    previousChromeHeight = chromeHeight;
                    if (changed && surface.visible && surface.chrome == chrome
                            && sSurfaces.get(surface.id) == surface) {
                        // The outer window may stay filled while its client area changes.
                        WindowSurfaceManagerJni.get().onResized(surface.id, false);
                    }
                }
            });
            if (surface.workspaceFrame == null) surface.workspaceFrame = createWorkspaceFrame(surface);
            surface.workspaceFrame.removeAllViews();
            android.view.View content = surface.chrome == null ? surface.view : surface.chrome;
            ViewGroup contentParent = (ViewGroup)content.getParent();
            if (contentParent != null) contentParent.removeView(content);
            surface.workspaceFrame.addView(content, new android.widget.FrameLayout.LayoutParams(-1, -1));
        } else {
            surface.dialog.setContentView(surface.chrome == null ? surface.view : surface.chrome);
            applyDialogCorners(surface);
        }
        for (int i = 0; i < surface.panes.size(); i++)
            mountPane(sPanes.get(surface.panes.get(i)), surface, i);
        surface.menuBar = null;
        updateMenuView(surface);
        updateWindowStrips();
    }
    private static void applyDialogCorners(Surface surface) {
        float radius = surface.presentationRadiusPx();
        View content = surface.dialog.findViewById(android.R.id.content);
        if (content != null) PresentationHints.applyCornerRadius(content, radius);
        surface.view.setPresentationCornerRadius(radius);
    }

    private static boolean sShellEnabled = true;
    private static boolean sUpdatingShell;
    private static boolean sStripVisible;

    @CalledByNative
    private static void configureShell(int id, boolean eligible, boolean floating, boolean allowFloating,
            boolean resizable, boolean maximizable) {
        Surface surface = sSurfaces.get(id);
        if (surface == null) return;
        sShellEnabled = !org.chromium.base.CommandLine.getInstance().hasSwitch("electromux-disable-window-shell");
        surface.shellEligible = eligible;
        if (eligible) surface.view.setPresentationCornerRadius(0);
        surface.floating = eligible && floating;
        surface.everFloated = surface.floating;
        surface.allowFloating = allowFloating;
        surface.resizable = resizable;
        surface.maximizable = maximizable;
        installSurfaceContent(surface);
        updateWindowStrips();
    }

    @CalledByNative
    private static boolean setFilled(int id, boolean filled) {
        Surface surface = sSurfaces.get(id);
        if (surface == null || !surface.shellEligible || !sShellEnabled || shellBlocked()
                || (!filled && !surface.allowFloating)) return false;
        if (surface.floating == !filled) return true;
        if (!filled && !surface.everFloated) {
            HostActivity activity = sActivity.get();
            if (activity == null) return false;
            Rect area = new Rect(); activity.getWindow().getDecorView().getWindowVisibleDisplayFrame(area);
            float density = activity.getResources().getDisplayMetrics().density;
            surface.width = Math.min(surface.width, Math.max(160, (int)(area.width() / density * .85)));
            surface.height = Math.min(surface.height, Math.max(160, (int)(area.height() / density * .75)));
        }
        cancelDrag(surface); surface.resizePointer = -1; surface.resizing = false;
        surface.floating = !filled; surface.everFloated |= surface.floating;
        updateWindowStrips();
        position(id, surface, sActivity.get());
        return true;
    }

    @CalledByNative
    private static void setCapabilities(int id, boolean resizable, boolean maximizable) {
        Surface surface = sSurfaces.get(id);
        if (surface == null) return;
        surface.resizable = resizable; surface.maximizable = maximizable;
        surface.resizePointer = -1; surface.resizing = false;
        updateWindowStrips();
    }

    private static JSONObject sChromeStyles = new JSONObject();
    private static String sChromeJson = "{}";
    private static void refreshChromeStyles() {
        String json = WindowSurfaceManagerJni.get().chromeStyles();
        if (!sChromeJson.equals(json)) {
            try { sChromeStyles = new JSONObject(json); }
            catch (JSONException invalid) { throw new IllegalStateException(invalid); }
            sChromeJson = json;
        }
    }
    private static JSONObject chromeTheme(android.content.Context context) {
        boolean dark = (context.getResources().getConfiguration().uiMode
                & android.content.res.Configuration.UI_MODE_NIGHT_MASK)
                == android.content.res.Configuration.UI_MODE_NIGHT_YES;
        return sChromeStyles.optJSONObject(dark ? "dark" : "light");
    }
    static int chromeColor(JSONObject theme, String part, String key, int fallback) {
        JSONObject style = theme == null ? null : theme.optJSONObject(part);
        return style == null ? fallback : (int) style.optLong(key, fallback);
    }

    private static android.view.View makeWindowStrip(android.content.Context context,
            ArrayList<Surface> windows, boolean blocked) {
        android.widget.HorizontalScrollView scroll = new android.widget.HorizontalScrollView(context);
        android.content.res.TypedArray colors = context.obtainStyledAttributes(new int[]{android.R.attr.colorBackground});
        JSONObject theme = chromeTheme(context);
        try { scroll.setBackgroundColor(chromeColor(theme, "taskbar", "background", colors.getColor(0, 0xfffafafa))); }
        finally { colors.recycle(); }
        JSONObject stripStyle = theme == null ? null : theme.optJSONObject("taskbar");
        if (stripStyle != null && stripStyle.has("radius")) {
            PresentationHints.applyCornerRadius(scroll, (float) stripStyle.optDouble("radius")
                    * context.getResources().getDisplayMetrics().density);
        }
        android.widget.LinearLayout row = new android.widget.LinearLayout(context);
        scroll.addView(row);
        for (Surface target : windows) {
            android.widget.Button button = new android.widget.Button(context);
            button.setText((target.minimized ? "▁ " : "") + target.shellTitle);
            button.setSingleLine(true);
            button.setTag(target.id);
            android.content.res.TypedArray palette = context.obtainStyledAttributes(new int[]{
                    android.R.attr.colorAccent, android.R.attr.colorButtonNormal});
            int accent;
            int normal;
            try { accent = palette.getColor(0, 0xff4488ff); normal = palette.getColor(1, 0xff777777); }
            finally { palette.recycle(); }
            accent = chromeColor(theme, "taskbar-button.active", "background", accent);
            normal = chromeColor(theme, "taskbar-button", "background", normal);
            int[][] states = new int[][]{new int[]{android.R.attr.state_selected}, new int[]{}};
            JSONObject idleStyle = theme == null ? null : theme.optJSONObject("taskbar-button");
            JSONObject activeStyle = theme == null ? null : theme.optJSONObject("taskbar-button.active");
            if ((idleStyle != null && idleStyle.has("radius")) || (activeStyle != null && activeStyle.has("radius"))) {
                android.graphics.drawable.Drawable original = button.getBackground();
                android.graphics.drawable.StateListDrawable faces = new android.graphics.drawable.StateListDrawable();
                faces.addState(states[0], NativeStyle.chromeButtonFace(original, context, activeStyle));
                faces.addState(states[1], NativeStyle.chromeButtonFace(original, context, idleStyle));
                button.setBackground(faces);
            }
            button.setBackgroundTintList(new android.content.res.ColorStateList(states, new int[]{accent, normal}));
            button.setTextColor(new android.content.res.ColorStateList(states, new int[]{
                    chromeColor(theme, "taskbar-button.active", "color", NativeStyle.contrastingText(accent)),
                    chromeColor(theme, "taskbar-button", "color",
                            chromeColor(theme, "taskbar", "color", button.getCurrentTextColor()))}));
            button.setSelected(target == activeShellOwner() && target.visible && !target.minimized);
            sWindowButtons.add(button);
            button.setContentDescription((target.minimized ? "Restore " : "Switch to ") + button.getText());
            button.setMaxWidth(Math.round(200 * context.getResources().getDisplayMetrics().density));
            button.setEnabled(!blocked);
            button.setOnClickListener(v -> {
                if (sSurfaces.get(target.id) != target || shellBlocked()) return;
                if (target.minimized) WindowSurfaceManagerJni.get().onShellAction(target.id, true);
                else focus(target.id);
            });
            row.addView(button);
        }
        return scroll;
    }

    private static Surface activeShellOwner() {
        Surface active = sSurfaces.get(sActiveSurface);
        while (active != null && !active.shellEligible) active = sSurfaces.get(active.owner);
        return active;
    }

    private static void refreshWindowIndicators() {
        Surface active = activeShellOwner();
        for (Surface surface : sSurfaces.values())
            if (surface.chrome != null && surface.shellEligible)
                surface.chrome.paintChrome(chromeTheme(surface.chrome.getContext()), surface == active, surface.floating, surface.cornerRadius);
        for (android.widget.Button button : sWindowButtons)
            button.setSelected(active != null && active.visible && !active.minimized
                    && Integer.valueOf(active.id).equals(button.getTag()));
    }

    private static boolean isTopSurface(Surface surface) {
        for (Surface other : sSurfaces.values())
            if (other != surface && other.visible && other.dialog != null && showing(other)
                    && (other.workspaceFrame == null || other.alwaysOnTop == surface.alwaysOnTop)
                    && other.showOrder > surface.showOrder) return false;
        return true;
    }

    private static boolean shellBlocked() {
        if (NativeApiDialogs.hasActiveRequest()) return true;
        for (Surface candidate : sSurfaces.values())
            if (candidate.visible && candidate.modal) return true;
        return false;
    }

    static void keyboardChanged(HostActivity activity) {
        if (sActivity.get() == activity) updateWindowStrips();
    }

    private static void updateWindowStrips() {
        if (sUpdatingShell) return;
        sUpdatingShell = true;
        sWindowButtons.clear();
        try {
            refreshChromeStyles();
            ArrayList<Surface> windows = new ArrayList<>();
            boolean backdrop = false;
            boolean minimized = false;
            for (Surface candidate : sSurfaces.values()) {
                if (!candidate.shellEligible || (!candidate.visible && !candidate.minimized)) continue;
                windows.add(candidate);
                backdrop |= candidate.floating || candidate.minimized;
                minimized |= candidate.minimized;
            }
            boolean blocked = shellBlocked();
            boolean strip = sShellEnabled && (windows.size() > 1 || minimized);
            HostActivity activity = sActivity.get();
            boolean overlay = strip && activity != null && activity.keyboardTaskbar().isDocked();
            sStripVisible = strip && !overlay;
            for (Surface surface : sSurfaces.values()) {
                if (!surface.shellEligible || surface.chrome == null) continue;
                String title = surface.fallbackTitle != null ? surface.fallbackTitle : surface.shellTitle;
                surface.chrome.setTitle(title, surface.fallbackTitle == null || surface.titleBarVisible);
                surface.chrome.setPinMenu(() -> surface.alwaysOnTop, () -> {
                    if (sSurfaces.get(surface.id) == surface && !shellBlocked())
                        WindowSurfaceManagerJni.get().onTogglePin(surface.id);
                });
                surface.chrome.setControls(sShellEnabled && (surface.floating || windows.size() > 1),
                        sShellEnabled && surface.floating,
                        () -> { if (sSurfaces.get(surface.id) == surface && !shellBlocked()) requestClose(surface.id); },
                        () -> { if (sSurfaces.get(surface.id) == surface) WindowSurfaceManagerJni.get().onShellAction(surface.id, false); });
                surface.chrome.setPresentationControls(sShellEnabled && (surface.floating ? surface.maximizable : surface.allowFloating),
                        surface.floating, sShellEnabled && surface.floating && surface.resizable,
                        () -> { if (sSurfaces.get(surface.id) == surface) WindowSurfaceManagerJni.get().onShellMode(surface.id, surface.floating); },
                        (view, event) -> handleResize(surface, view, event));
                surface.chrome.setWindowStrip(sStripVisible && !surface.floating
                        ? makeWindowStrip(surface.dialog.getContext(), windows, blocked) : null);
            }
            if (activity != null) {
                activity.keyboardTaskbar().setStrip(overlay && !blocked && sResumed
                        ? makeWindowStrip(activity, windows, false) : null);
                android.widget.LinearLayout background = null;
                if (sShellEnabled && backdrop) {
                    background = new android.widget.LinearLayout(activity);
                    background.setOrientation(android.widget.LinearLayout.VERTICAL);
                    android.content.res.TypedArray colors = activity.obtainStyledAttributes(new int[]{android.R.attr.colorBackground});
                    try { background.setBackgroundColor(colors.getColor(0, 0xfffafafa)); }
                    finally { colors.recycle(); }
                    background.addView(new android.view.View(activity), new android.widget.LinearLayout.LayoutParams(-1, 0, 1));
                    if (sStripVisible) background.addView(makeWindowStrip(activity, windows, blocked));
                }
                activity.setShellBackdrop(background);
            }
            refreshWindowIndicators();
        } finally { sUpdatingShell = false; }
    }

    private static void updateMenuView(Surface surface) {
        if (surface.chrome == null) return;
        if (surface.menuData.isEmpty()) {
            if (surface.menuBar != null) surface.menuBar.closePopup();
            surface.chrome.setMenuView(null); surface.menuBar = null; return;
        }
        if (surface.menuBar == null) {
            int id = 0;
            for (Map.Entry<Integer, Surface> entry : sSurfaces.entrySet())
                if (entry.getValue() == surface) { id = entry.getKey(); break; }
            final int surfaceId = id;
            NativeMenuBar[] instance = new NativeMenuBar[1];
            surface.menuBar = new NativeMenuBar(surface.dialog.getContext(), new NativeMenuBar.Bridge() {
                private boolean current() {
                    return sSurfaces.get(surfaceId) == surface && surface.menuBar == instance[0]
                            && surface.dialog != null && surface.visible && isReady();
                }
                @Override public String prepare(int revision, String path) {
                    closeContext(surface);
                    return current() ? WindowSurfaceManagerJni.get().prepareMenu(surfaceId, revision, path) : "";
                }
                @Override public void select(int session, String path, int keyMetaState) {
                    if (current()) WindowSurfaceManagerJni.get().selectMenu(surfaceId, session, path, keyMetaState);
                }
                @Override public void close(int session) {
                    WindowSurfaceManagerJni.get().closeMenu(surfaceId, session);
                }
            });
            instance[0] = surface.menuBar;
            surface.chrome.setMenuView(surface.menuBar);
        }
        surface.menuBar.setModel(surface.menuData);
        surface.menuBar.setVisibility(surface.menuVisible && surface.menuBar.hasItems()
                ? android.view.View.VISIBLE : android.view.View.GONE);
    }
    @CalledByNative
    private static boolean setMenuData(int id, String json, boolean visible) {
        Surface surface = sSurfaces.get(id);
        if (surface == null) return false;
        surface.menuData = json; surface.menuVisible = visible;
        if (surface.chrome == null && !json.isEmpty()) installSurfaceContent(surface);
        else updateMenuView(surface);
        return true;
    }

    private static void closeContext(Surface surface) {
        NativeMenuBar menu = surface.contextMenu;
        if (menu != null) WindowSurfaceManagerJni.get().cancelContextMenu(surface.id, surface.contextSession);
        surface.contextMenu = null; surface.contextSession = 0;
        if (menu != null) menu.closePopup();
    }
    @CalledByNative
    private static void closeContextMenu(int id, int session) {
        Surface surface = sSurfaces.get(id);
        if (surface != null && surface.contextSession == session) closeContext(surface);
    }
    @CalledByNative
    private static boolean openContextMenu(int id, String json, int x, int y) {
        ThreadUtils.assertOnUiThread();
        Surface surface = sSurfaces.get(id);
        if (surface == null || !isPresented(id)) return false;
        closeContext(surface);
        if (surface.menuBar != null) surface.menuBar.closePopup();
        try {
            JSONObject snapshot = new JSONObject(json);
            int session = snapshot.getInt("session");
            NativeMenuBar[] instance = new NativeMenuBar[1];
            NativeMenuBar menu = new NativeMenuBar(surface.dialog.getContext(), new NativeMenuBar.Bridge() {
                @Override public String prepare(int revision, String path) { return ""; }
                @Override public void select(int token, String path, int keyMetaState) {
                    if (sSurfaces.get(id) == surface && surface.contextMenu == instance[0]
                            && surface.contextSession == token && isPresented(id))
                        WindowSurfaceManagerJni.get().selectMenu(id, token, path, keyMetaState);
                }
                @Override public void close(int token) {
                    if (surface.contextMenu == instance[0]) {
                        surface.contextMenu = null; surface.contextSession = 0;
                    }
                    WindowSurfaceManagerJni.get().closeMenu(id, token);
                }
            });
            instance[0] = menu;
            surface.contextMenu = menu; surface.contextSession = session;
            int anchorId = id;
            ChromiumView anchor = surface.view;
            if (x == -1 && y == -1) {
                for (int paneId : surface.panes) {
                    ChildPane pane = sPanes.get(paneId);
                    if (pane != null && pane.view.isShown() && pane.view.hasFocus()) {
                        anchorId = paneId;
                        anchor = pane.view;
                        break;
                    }
                }
            }
            int[] origin = new int[2]; anchor.getLocationOnScreen(origin);
            float density = surface.view.getResources().getDisplayMetrics().density;
            int screenX = Math.round(origin[0] + x * density);
            int screenY = Math.round(origin[1] + y * density);
            if (x == -1 || y == -1) {
                screenX = Math.round(surface.hasTouchPosition ? surface.touchScreenX
                        : origin[0] + surface.view.getWidth() / 2f);
                screenY = Math.round(surface.hasTouchPosition ? surface.touchScreenY
                        : origin[1] + surface.view.getHeight() / 2f);
            }
            return menu.showContext(json, anchor, screenX, screenY,
                    anchor.getWebContents(), x == -1 && y == -1,
                    snapshot.optInt("selectionSourceSurface", 0) == anchorId);
        } catch (RuntimeException | JSONException error) {
            closeContext(surface);
            Log.w("WindowSurface", "Cannot present context menu", error);
            return false;
        }
    }

    // Use the same client area and density as addChildView/setBounds.
    private static void readContentSize(Surface surface) {
        if (surface.dialog == null) return;
        View area = surface.chrome == null ? surface.view : surface.chrome.contentArea();
        View root = surface.workspaceFrame != null ? surface.workspaceFrame
                : surface.dialog.getWindow().getDecorView();
        int width = area.getWidth();
        int height = area.getHeight();
        if (!area.isLaidOut() || root.isLayoutRequested() || area.isLayoutRequested()) {
            // JS can query synchronously before the first traversal, or immediately
            // after reconfiguring chrome. Measure without laying out or showing it.
            WindowManager.LayoutParams bounds = surface.dialog.getWindow().getAttributes();
            if (bounds.width > 0 && bounds.height > 0) {
                root.measure(View.MeasureSpec.makeMeasureSpec(bounds.width, View.MeasureSpec.EXACTLY),
                        View.MeasureSpec.makeMeasureSpec(bounds.height, View.MeasureSpec.EXACTLY));
                width = area.getMeasuredWidth();
                height = area.getMeasuredHeight();
            }
        }
        float density = area.getResources().getDisplayMetrics().density;
        surface.contentWidthDip = Math.round(width / density);
        surface.contentHeightDip = Math.round(height / density);
    }

    @CalledByNative
    private static int[] getBounds(int id) {
        Surface surface = sSurfaces.get(id);
        HostActivity activity = sActivity.get();
        if (surface == null || activity == null || surface.dialog == null) return new int[4];
        position(id, surface, activity);
        Rect frame = new Rect();
        activity.getWindow().getDecorView().getWindowVisibleDisplayFrame(frame);
        WindowManager.LayoutParams attr = surface.dialog.getWindow().getAttributes();
        float density = activity.getResources().getDisplayMetrics().density;
        return new int[]{Math.round((frame.left + attr.x) / density),
                Math.round((frame.top + attr.y) / density), Math.round(attr.width / density),
                Math.round(attr.height / density)};
    }

    @CalledByNative
    private static void setCollapsedHeaderHeight(int id, int height) {
        Surface surface = sSurfaces.get(id);
        if (surface == null) return;
        surface.collapsedHeaderHeightDip = Math.max(0, height);
        position(id, surface, sActivity.get());
    }

    @CalledByNative
    private static void setBounds(int id, int x, int y, int width, int height) {
        Surface surface = sSurfaces.get(id);
        HostActivity activity = sActivity.get();
        if (surface == null || activity == null || surface.dialog == null) return;
        Rect frame = new Rect();
        activity.getWindow().getDecorView().getWindowVisibleDisplayFrame(frame);
        float density = activity.getResources().getDisplayMetrics().density;
        surface.userPosition = true;
        surface.userLeftDp = x - frame.left / (double)density;
        surface.userTopDp = y - frame.top / (double)density;
        surface.width = Math.max(1, width);
        surface.height = Math.max(1, height);
        position(id, surface, activity, true);
    }

    @CalledByNative
    private static int[] getContentSize(int id) {
        ThreadUtils.assertOnUiThread();
        Surface surface = sSurfaces.get(id);
        if (surface == null) return new int[2];
        readContentSize(surface);
        return new int[] {surface.contentWidthDip, surface.contentHeightDip};
    }

    @CalledByNative
    private static void setWindowTitle(int id, String title, boolean fromApi) {
        Surface surface = sSurfaces.get(id);
        if (surface == null) return;
        surface.shellTitle = title;
        if (fromApi && surface.fallbackTitle != null) {
            surface.fallbackTitle = title;
            if (surface.chrome != null)
                surface.chrome.setTitle(title, surface.titleBarVisible);
        }
        updateWindowStrips();
    }

    @CalledByNative
    private static boolean configureTitleBar(int id, String title, boolean visible) {
        ThreadUtils.assertOnUiThread();
        Surface surface = sSurfaces.get(id);
        if (surface == null || surface.dialog == null) return false;
        surface.fallbackTitle = title;
        surface.titleBarVisible = visible;
        if (surface.chrome != null) surface.chrome.setTitle(title, visible);
        else installSurfaceContent(surface);
        return true;
    }

    @CalledByNative
    private static int batteryOptimizationExemption() {
        return HostPermissions.batteryOptimizationExemption(org.chromium.base.ContextUtils.getApplicationContext());
    }
    @CalledByNative
    private static String storageAccess(String path) {
        return DocumentSelection.storageAccess(path);
    }

    @CalledByNative
    private static String startSession(String token, String title, boolean awake) {
        if (!isReady()) return "Start the Android session from a resumed Activity";
        return HostSessionService.request(token, title, awake);
    }

    @CalledByNative
    private static boolean sessionAwake(String token, boolean awake) {
        return HostSessionService.changeAwake(token, awake);
    }

    @CalledByNative
    private static boolean stopSession(String token) { return HostSessionService.end(token, false); }

    @CalledByNative
    private static String startWork(String token, String title, String body, int timeoutMs) {
        return HostNotifications.startWork(token, title, body, timeoutMs);
    }

    @CalledByNative
    private static boolean finishWork(String token) { return HostNotifications.finishWork(token); }

    @CalledByNative
    private static void finishAllWork() {
        HostSessionService.shutdown();
        HostNotifications.finishAllWork();
    }

    @CalledByNative
    private static void notifyDownload(String guid, String name, long bytes, int percent, int state) {
        HostNotifications.download(guid, name, bytes, percent, state);
    }

    @CalledByNative
    private static String postNotification(String token, String title, String body, boolean silent, byte[] icon) {
        return HostNotifications.post(token, title, body, silent, icon);
    }

    @CalledByNative
    private static void cancelNotification(String token) {
        HostNotifications.cancel(token);
    }

    @CalledByNative
    private static String notificationDelivery(String channelId) {
        return HostPermissions.notificationDelivery(org.chromium.base.ContextUtils.getApplicationContext(), channelId);
    }
    @CalledByNative
    private static String checkPermissions(String[] names) {
        return HostPermissions.check(org.chromium.base.ContextUtils.getApplicationContext(), names);
    }
    @CalledByNative
    private static int openSelectedDocument(String path, boolean truncateWrite) {
        return DocumentSelection.open(path, truncateWrite);
    }
    @CalledByNative
    private static boolean openStandardDialog(int owner, int token, String settings) {
        ThreadUtils.assertOnUiThread();
        if (!isReady()) return false;
        HostActivity activity = sActivity.get();
        Surface surface = sSurfaces.get(owner);
        if (owner != 0 && (surface == null || !isPresented(owner))) return false;
        return NativeApiDialogs.open(activity,
                owner == 0 ? activity : surface.dialog.getContext(), owner, token, settings);
    }
    @CalledByNative
    private static void closeStandardDialog(int token) { NativeApiDialogs.close(token); }
    static void standardDialogResult(int token, String json) {
        WindowSurfaceManagerJni.get().onStandardDialogResult(token, json);
    }

    @CalledByNative
    private static boolean openNativeFallback(int id, int token) {
        ThreadUtils.assertOnUiThread();
        Surface surface = sSurfaces.get(id);
        if (surface == null || surface.dialog == null || !surface.visible || !isReady()
                || surface.nativeFallback != null) return false;
        boolean[] finished = {false};
        java.util.function.Consumer<Boolean> finish = accepted -> {
            if (finished[0]) return;
            finished[0] = true;
            surface.nativeFallback = null;
            WindowSurfaceManagerJni.get().onNativeFallbackResult(token, accepted);
        };
        AlertDialog dialog = new AlertDialog.Builder(surface.dialog.getContext())
                .setTitle("Native fallback")
                .setMessage("Basic Android confirmation · result returns through Electron IPC.")
                .setPositiveButton("OK", (ignored, which) -> finish.accept(true))
                .setNegativeButton("Cancel", (ignored, which) -> finish.accept(false))
                .create();
        dialog.setOnDismissListener(ignored -> finish.accept(false));
        surface.nativeFallback = dialog;
        try {
            dialog.show();
            SystemBarAppearance.apply(dialog.getWindow());
        }
        catch (RuntimeException error) {
            surface.nativeFallback = null;
            dialog.setOnDismissListener(null);
            Log.w("WindowSurface", "Native fallback unavailable", error);
            return false;
        }
        return true;
    }

    // A pane owns the file callback, but its containing Electron window owns the dialog.
    private static Surface fileChooserOwner(int id, org.chromium.android_webview.AwContents aw) {
        ChildPane pane = sPanes.get(id);
        Surface owner = sSurfaces.get(pane == null ? id : pane.owner);
        if (owner == null || !isPresented(owner.id)
                || !WindowSurfaceManagerJni.get().isManaged(owner.id)) return null;
        if (pane == null) return owner.view.getAwContents() == aw ? owner : null;
        return pane.view.getAwContents() == aw && pane.visible && pane.view.isShown()
                && pane.view.isAttachedToWindow() && owner.panes.contains(id) ? owner : null;
    }

    private static void initializeView(int id, ChromiumView view, AwBrowserContext profile) {
        AwSurfaceFactory.initialize(view, profile, aw -> new HostContentsClient() {
            @Override
            public boolean onCreateWindow(boolean isDialog, boolean isUserGesture) {
                WebContents owner = aw.getWebContents();
                if (owner == null || contents(id) != owner ||
                        !WindowSurfaceManagerJni.get().hasPopup(owner)) return false;
                // AW stores the pending guest after this callback returns.
                ThreadUtils.postOnUiThread(() -> {
                    if (contents(id) == owner &&
                            !WindowSurfaceManagerJni.get().presentPopup(owner, id)) {
                        aw.supplyContentsForPopup(null);
                    }
                });
                return true;
            }
            @Override
            public void onCloseWindow() {
                if (sSurfaces.containsKey(id) && contents(id) == aw.getWebContents()) requestClose(id);
            }
            @Override
            public void showFileChooser(org.chromium.base.Callback<String[]> callback,
                    FileChooserParamsImpl params) {
                Surface surface = fileChooserOwner(id, aw);
                int mode = params.getMode();
                if (surface == null
                        || (mode != android.webkit.WebChromeClient.FileChooserParams.MODE_OPEN
                        && mode != android.webkit.WebChromeClient.FileChooserParams.MODE_OPEN_MULTIPLE)) {
                    callback.onResult(null); return;
                }
                JSONObject settings = new JSONObject();
                try {
                    settings.put("kind", "open"); settings.put("files", true);
                    settings.put("multiple", mode == android.webkit.WebChromeClient.FileChooserParams.MODE_OPEN_MULTIPLE);
                    settings.put("title", "Choose file");
                    settings.put("browserAccept", new JSONArray(params.getAcceptTypes()));
                    settings.put("pickerStyles", new JSONObject(WindowSurfaceManagerJni.get().fileInputStyles(surface.id,
                            mode == android.webkit.WebChromeClient.FileChooserParams.MODE_OPEN_MULTIPLE)));
                } catch (JSONException impossible) { throw new IllegalStateException(impossible); }
                if (!NativeApiDialogs.openBrowser(sActivity.get(), surface.dialog.getContext(), surface.id, id, settings, result -> {
                    if (fileChooserOwner(id, aw) != surface
                            || result.optBoolean("canceled") || result.has("error")) {
                        callback.onResult(null); return;
                    }
                    JSONArray paths = result.optJSONArray("paths");
                    if (paths == null && result.has("path")) paths = new JSONArray().put(result.optString("path"));
                    if (paths == null || paths.length() == 0) { callback.onResult(null); return; }
                    String[] selected = new String[paths.length()];
                    for (int i = 0; i < selected.length; i++) selected[i] = android.net.Uri.fromFile(new java.io.File(paths.optString(i))).toString();
                    callback.onResult(selected);
                })) callback.onResult(null);
            }
            @Override
            public boolean onRenderProcessGone(AwRenderProcessGoneDetail detail) {
                ChildPane pane = sPanes.get(id);
                if (pane != null && pane.view.getAwContents() == aw) {
                    NativeApiDialogs.cancelBrowserSource(id);
                    ThreadUtils.postOnUiThread(() -> destroyChildPane(id));
                    return true;
                }
                Surface surface = sSurfaces.get(id);
                if (surface == null || surface.view.getAwContents() != aw) return true;
                NativeApiDialogs.cancelBrowserOwner(id);
                ChromiumView failed = surface.view;
                surface.rendererFailed = true;
                WindowSurfaceManagerJni.get().onRendererGone(id, aw.getWebContents(), detail.didCrash());
                ThreadUtils.postOnUiThread(() -> recover(id, failed));
                return true;
            }
        });
        view.enableKeyboardEvents();
        // Keep DOM text metrics aligned with canvas fonts at every Android font scale.
        view.getAwContents().getSettings().setTextZoom(100);
        view.getAwContents().getSettings().setSupportMultipleWindows(true);
        view.getAwContents().getSettings().setJavaScriptCanOpenWindowsAutomatically(true);
        configureSelectStyle(id, view);
        view.getAwContents().onPause();
        view.getAwContents().getSettings().setAllowFileAccess(true);
    }

    private static void configureSelectStyle(int id, ChromiumView view) {
        org.chromium.content.browser.input.SelectPopup.fromWebContents(view.getWebContents())
                .setStyleProvider(multiple -> NativeSelectStyle.create(view,
                        WindowSurfaceManagerJni.get().selectStyles(id, multiple)));
    }

    @CalledByNative
    private static boolean adoptPopup(int id, int source) {
        Surface child = sSurfaces.get(id);
        ChildPane openerPane = sPanes.get(source);
        Surface openerWindow = sSurfaces.get(source);
        ChromiumView opener = openerPane != null ? openerPane.view
                : openerWindow == null ? null : openerWindow.view;
        ChildPane pane = sPanes.get(id);
        ChromiumView guest = child != null ? child.view : pane == null ? null : pane.view;
        if (guest == null || opener == null) return false;
        opener.getAwContents().supplyContentsForPopup(guest.getAwContents());
        if (guest.getWebContents() == null) return false;
        if (child != null) observeBackground(child);
        configureSelectStyle(id, guest);
        return true;
    }

    private static void observeBackground(Surface surface) {
        if (surface.backgroundObserver != null) surface.backgroundObserver.observe(null);
        WebContents contents = surface.view.getWebContents();
        surface.backgroundObserver = new WebContentsObserver(contents) {
            @Override public void didStartNavigationInPrimaryMainFrame(
                    org.chromium.content_public.browser.NavigationHandle navigation) {
                if (sSurfaces.get(surface.id) == surface && surface.view.getWebContents() == contents) {
                    closeContext(surface);
                    NativeApiDialogs.cancelBrowserOwner(surface.id);
                }
            }
            @Override public void onBackgroundColorChanged() {
                // Retired renderer/view callbacks must not recolor a replacement.
                if (sSurfaces.get(surface.id) == surface
                        && surface.view.getWebContents() == contents)
                    updateBackingBackground();
            }
        };
    }

    private static void updateBackingBackground() {
        HostActivity activity = sActivity.get();
        if (activity == null) return;
        Surface main = null;
        for (Surface candidate : sSurfaces.values()) {
            if (candidate.owner != 0 || !candidate.visible || candidate.rendererFailed
                    || !WindowSurfaceManagerJni.get().isManaged(candidate.id)) continue;
            if (main == null || candidate.showOrder > main.showOrder) main = candidate;
        }
        if (main == null) return;
        WebContents contents = main.view.getWebContents();
        if (contents != null && !contents.isDestroyed())
            activity.setManagedBackingBackground(contents.getBackgroundColor());
    }

    private static void recover(int id, ChromiumView failed) {
        ThreadUtils.assertOnUiThread();
        Surface surface = sSurfaces.get(id);
        HostActivity activity = sActivity.get();
        if (surface == null || surface.view != failed) return;
        if (activity == null || activity.isChangingConfigurations()) return;
        if (activity.isFinishing() || activity.isDestroyed()) {destroy(id); return;}
        cancelEntrance(surface, true);
        ChromiumView replacement = WindowSurfaceManagerJni.get().createRecoveryView(
                activity, failed.getWebContents());
        closeContext(surface);
        boolean rebound = false;
        try {
            initializeView(id, replacement, failed.getAwContents().getBrowserContextInternal());
            if (!WindowSurfaceManagerJni.get().replaceContents(
                    id, failed.getWebContents(), replacement.getWebContents())) {
                replacement.destroy();
                destroy(id);
                return;
            }
            rebound = true;
            if (surface.dialogRole) replacement.getAwContents().getSettings().setSupportZoom(false);
            applyOverscroll(surface, replacement);
            surface.view = replacement;
            observeBackground(surface);
            replacement.setPresentationCornerRadius(surface.shellEligible ? 0 : surface.presentationRadiusPx());
            installSurfaceContent(surface);
            surface.rendererFailed = false;
            updateBackingBackground();
            if (sResumed && surface.visible) replacement.getAwContents().onResume();
        } catch (RuntimeException error) {
            Log.e("WindowSurface", "Cannot replace failed surface", error);
            if (surface.view != replacement) replacement.destroy();
            destroy(id);
        } finally {
            if (rebound) failed.destroy();
        }
    }

    @CalledByNative
    private static WebContents contents(int id) {
        ChildPane pane = sPanes.get(id);
        if (pane != null) return pane.view.getWebContents();
        ThreadUtils.assertOnUiThread();
        Surface surface = sSurfaces.get(id);
        return surface == null ? null : surface.view.getWebContents();
    }

    private static final int INITIAL_PAINT_FLAGS = WindowManager.LayoutParams.FLAG_NOT_TOUCHABLE
            | WindowManager.LayoutParams.FLAG_NOT_FOCUSABLE | WindowManager.LayoutParams.FLAG_DIM_BEHIND
            | WindowManager.LayoutParams.FLAG_BLUR_BEHIND;

    // A hidden Electron modal can wait for its renderer's first animation frame
    // before asking to show. AW needs an attached, measured presentation to paint.
    @CalledByNative
    private static void prepareInitialPaint(int id) {
        Surface surface = sSurfaces.get(id);
        if (surface == null || !surface.modal || surface.owner == 0 || surface.everPresented) return;
        surface.initialPaintRequested = true;
        if (!sResumed || surface.prepainting || surface.dialog == null) return;
        Window window = surface.dialog.getWindow();
        WindowManager.LayoutParams attrs = window.getAttributes();
        surface.savedInputFlags = attrs.flags & INITIAL_PAINT_FLAGS;
        surface.savedAccessibility = window.getDecorView().getImportantForAccessibility();
        window.getDecorView().setImportantForAccessibility(View.IMPORTANT_FOR_ACCESSIBILITY_NO_HIDE_DESCENDANTS);
        attrs.flags = (attrs.flags & ~INITIAL_PAINT_FLAGS) | WindowManager.LayoutParams.FLAG_NOT_FOCUSABLE
                | WindowManager.LayoutParams.FLAG_NOT_TOUCHABLE;
        attrs.alpha = 0;
        attrs.windowAnimations = 0;
        window.setAttributes(attrs);
        surface.prepainting = true;
        position(id, surface, sActivity.get());
        surface.dialog.show();
        surface.view.getAwContents().onResume();
    }

    private static void finishInitialPaint(Surface surface) {
        surface.initialPaintRequested = false;
        if (!surface.prepainting) return;
        surface.prepainting = false;
        Window window = surface.dialog.getWindow();
        WindowManager.LayoutParams attrs = window.getAttributes();
        attrs.flags = (attrs.flags & ~INITIAL_PAINT_FLAGS) | surface.savedInputFlags;
        attrs.alpha = 1;
        window.setAttributes(attrs);
        window.getDecorView().setImportantForAccessibility(surface.savedAccessibility);
    }

    @CalledByNative
    private static boolean show(int id) {
        ThreadUtils.assertOnUiThread();
        Surface surface = sSurfaces.get(id);
        if (surface == null || surface.dialog == null || !isReady()) return false;
        try {
            boolean newShow = !showing(surface);
            finishInitialPaint(surface);
            if (newShow && (!surface.shellEligible || !surface.everPresented) && customEntrance(surface))
                prepareEntrance(id, surface);
            else if (newShow && !surface.shellEligible)
                PresentationHints.applyAnimation(surface.dialog.getWindow(), surface.animation, surface.exitAnimation);
            if (surface.shellEligible) surface.dialog.getWindow().setWindowAnimations(0);
            if (surface.workspaceFrame != null) surface.workspaceFrame.setVisibility(android.view.View.VISIBLE);
            else surface.dialog.show();
            surface.everPresented = true;
            surface.visible = true;
            surface.minimized = false;
            surface.showOrder = ++sShowOrder;
            if (surface.workspaceFrame != null) activateWorkspace(surface, true);
            updateBackingBackground();
            position(id, surface, sActivity.get());
            surface.view.getAwContents().onResume();
            updateWindowStrips();
            return true;
        } catch (RuntimeException error) {
            sLastError = error.toString();
            Log.e("WindowSurface", "Cannot show surface", error);
            return false;
        }
    }

    private static boolean isDescendantOf(Surface child, int owner) {
        for (Surface current = child; current != null && current.owner != 0;
                current = sSurfaces.get(current.owner)) {
            if (current.owner == owner) return true;
        }
        return false;
    }

    @CalledByNative
    private static void focusContents(int id) {
        ChildPane pane = sPanes.get(id);
        int ownerId = pane == null ? id : pane.owner;
        Surface owner = sSurfaces.get(ownerId);
        if (owner == null || (pane != null && !pane.visible)) return;
        if (focus(ownerId) && sActiveSurface == ownerId) {
            ChromiumView target = pane == null ? owner.view : pane.view;
            if (target.isShown()) target.requestFocus();
        }
    }

    @CalledByNative
    private static boolean focus(int id) {
        ThreadUtils.assertOnUiThread();
        Surface surface = sSurfaces.get(id);
        if (!isReady() || surface == null || !surface.visible || surface.dialog == null
                || !showing(surface) || NativeApiDialogs.hasActiveRequest()) return false;
        // Native dialogs and modal descendants keep their existing input ownership.
        Surface target = surface;
        for (Surface candidate : sSurfaces.values()) {
            if (candidate.nativeFallback != null && candidate.nativeFallback.isShowing()) return false;
            if (candidate.visible && candidate.modal && candidate.dialog != null
                    && showing(candidate) && isDescendantOf(candidate, id)
                    && (target == surface || candidate.showOrder > target.showOrder)) target = candidate;
        }
        final Surface selected = target;
        if (selected.workspaceFrame != null) {
            if (sActiveSurface == selected.id && isTopSurface(selected)) return true;
            cancelDrag(selected);
            activateWorkspace(selected, true);
            updateBackingBackground();
            return true;
        }
        final Dialog dialog = selected.dialog;
        final Window window = dialog.getWindow();
        if (window == null) return false;
        if ((window.getDecorView().hasWindowFocus() || sActiveSurface == selected.id)
                && isTopSurface(selected)) return true;
        closeContext(selected);
        cancelDrag(selected);
        cancelEntrance(selected, true);
        try {
            // Dialog has no public raise/activate operation. Reattach the same
            // presentation to WindowManager without retiring its live AW contents.
            // Suppress dismiss destruction and transitions for this reorder only.
            window.setWindowAnimations(0);
            dialog.setOnDismissListener(null);
            dialog.dismiss();
            dialog.show();
            selected.showOrder = ++sShowOrder;
            sActiveSurface = selected.id;
            refreshWindowIndicators();
            position(selected.id, selected, sActivity.get());
            selected.view.requestFocus();
            updateBackingBackground();
            return true;
        } catch (RuntimeException error) {
            sLastError = error.toString();
            Log.e("WindowSurface", "Cannot focus surface", error);
            return false;
        } finally {
            dialog.setOnDismissListener(ignored -> {
                if (sSurfaces.get(selected.id) == selected && selected.dialog == dialog)
                    destroy(selected.id);
            });
            // Leave animations disabled for this live presentation. Restoring
            // them here races WindowManager's asynchronous attach/first draw.
        }
    }

    private static void repositionVisible(HostActivity activity) {
        if (sActivity.get() != activity) return;
        Rect available = new Rect();
        activity.getWindow().getDecorView().getWindowVisibleDisplayFrame(available);
        activity.keyboardTaskbar().positionAboveKeyboard(available.bottom);
        boolean viewportChanged = !sWorkspaceVisibleArea.equals(available);
        sWorkspaceVisibleArea.set(available);
        for (int id : new ArrayList<>(sSurfaces.keySet())) {
            Surface surface = sSurfaces.get(id);
            if (surface != null && surface.visible) {
                // Moving an attached workspace child also causes global layout.
                // Only a changed viewport (IME/insets/configuration) invalidates
                // the preview's screen coordinates and pending dwell.
                if (viewportChanged) clearTilePreview(surface);
                position(id, surface, activity);
            }
        }
    }

    private static void position(int id, Surface surface, HostActivity activity) {
        position(id, surface, activity, false);
    }

    private static void position(int id, Surface surface, HostActivity activity, boolean commitPosition) {
        if (sSurfaces.get(id) != surface || activity == null || surface.dialog == null) return;
        Window window = surface.dialog.getWindow();
        if (window == null) return;
        Rect available = new Rect();
        activity.getWindow().getDecorView().getWindowVisibleDisplayFrame(available);
        if (available.isEmpty()) return;
        int originX = available.left;
        int originY = available.top;
        float density = activity.getResources().getDisplayMetrics().density;
        boolean compact = available.width() / density <= 560;
        if (compact && surface.mobilePadding > 0) {
            int inset = Math.min((int)Math.round(surface.mobilePadding * density),
                    Math.max(0, (Math.min(available.width(), available.height()) - 1) / 2));
            available.inset(inset, inset);
        }
        if (surface.floating && sStripVisible) {
            int stripHeight = Math.round(48 * density);
            available.bottom = Math.max(available.top + 1, available.bottom - stripHeight);
        }
        int width = compact && surface.mobileFill ? available.width()
                : Math.min(Math.round(surface.width * density), available.width());
        int height = Math.min(Math.round(surface.height * density), available.height());
        if (surface.shellEligible && sShellEnabled && !surface.floating) {
            width = available.width();
            height = available.height();
        }
        if (surface.floating && surface.tile != 0) {
            width = available.width();
            height = surface.tile == 1 ? available.height() / 2
                    : available.height() - available.height() / 2;
        }
        Rect anchor = new Rect(available);
        Surface owner = sSurfaces.get(surface.owner);
        if (surface.placement.equals("center-owner") && owner != null && owner.dialog != null
                && showing(owner) && owner.view.getWidth() > 0) {
            int[] location = new int[2]; owner.view.getLocationOnScreen(location);
            anchor.set(location[0], location[1], location[0] + owner.view.getWidth(),
                    location[1] + owner.view.getHeight());
        }
        String placement = surface.placement;
        double horizontal = placement.endsWith("left") ? 0 : placement.endsWith("right") ? 1 : .5;
        double vertical = placement.startsWith("top") ? 0 : placement.startsWith("bottom") ? 1 : .5;
        double x = anchor.left + (anchor.width() - width) * horizontal
                + PresentationHints.offsetPixels(surface.offsetX, anchor.width(), density);
        double y = anchor.top + (anchor.height() - height) * vertical
                + PresentationHints.offsetPixels(surface.offsetY, anchor.height(), density);
        if (surface.userPosition && (!surface.shellEligible || surface.floating)) {
            x = originX + surface.userLeftDp * density;
            y = originY + surface.userTopDp * density;
        }
        if (surface.floating && surface.tile != 0) {
            x = available.left;
            y = surface.tile == 1 ? available.top : available.top + available.height() / 2;
        }
        // Collapse the actual presenter after resolving its expanded geometry.
        // Keep the saved free bounds and the tile assignment for expansion.
        if (surface.collapsedHeaderHeightDip > 0) {
            height = Math.min(height, Math.max(1, Math.round(surface.collapsedHeaderHeightDip * density)));
            if (surface.floating && surface.tile == 2) y = available.bottom - height;
        }
        int left = Math.max(available.left, Math.min((int)Math.round(x), available.right - width));
        int top = Math.max(available.top, Math.min((int)Math.round(y), available.bottom - height));
        // Layout may temporarily displace a free window (for example while typing).
        // Only an explicit bounds change commits that clamped position.
        boolean freeFloating = surface.shellEligible && surface.floating && surface.tile == 0;
        if (surface.userPosition && (!surface.shellEligible || surface.floating)
                && (!freeFloating || commitPosition)) {
            surface.userLeftDp = (left - originX) / (double)density;
            surface.userTopDp = (top - originY) / (double)density;
        }
        WindowManager.LayoutParams attributes = window.getAttributes();
        int gravity = Gravity.TOP | Gravity.LEFT;
        // Layout belongs to the attached presenter, not the cached Dialog
        // attributes. ConfigurePresentation may populate those before the
        // workspace frame exists; its initial 1x1 layout still needs updating.
        if (surface.workspaceFrame != null) {
            int[] origin = new int[2]; activity.windowWorkspace().getLocationOnScreen(origin);
            android.widget.FrameLayout.LayoutParams layout =
                    (android.widget.FrameLayout.LayoutParams)surface.workspaceFrame.getLayoutParams();
            if (layout.width != width || layout.height != height
                    || layout.leftMargin != left - origin[0] || layout.topMargin != top - origin[1]) {
                layout = new android.widget.FrameLayout.LayoutParams(width, height);
                layout.leftMargin = left - origin[0]; layout.topMargin = top - origin[1];
                surface.workspaceFrame.setLayoutParams(layout);
            }
        }
        if (attributes.x == left - originX && attributes.y == top - originY
                && attributes.width == width && attributes.height == height && attributes.gravity == gravity) return;
        boolean resized = attributes.width != width || attributes.height != height;
        boolean moved = attributes.x != left - originX || attributes.y != top - originY;
        attributes.gravity = gravity; attributes.x = left - originX; attributes.y = top - originY;
        attributes.width = width; attributes.height = height;
        window.setAttributes(attributes);
        if (resized && surface.visible) WindowSurfaceManagerJni.get().onResized(id, false);
        if (moved && surface.userPosition && surface.visible) {
            surface.dragMoves++;
            WindowSurfaceManagerJni.get().onMoved(id, false);
        }
    }

    private static boolean handleResize(Surface surface, android.view.View grip, MotionEvent event) {
        if (sSurfaces.get(surface.id) != surface || !surface.floating || !surface.resizable
                || !surface.visible || !sResumed || shellBlocked()) return false;
        int action = event.getActionMasked();
        if (action == MotionEvent.ACTION_DOWN) {
            WindowManager.LayoutParams attrs = surface.dialog.getWindow().getAttributes();
            surface.resizePointer = event.getPointerId(0);
            surface.resizeRawX = event.getRawX(); surface.resizeRawY = event.getRawY();
            surface.resizeWidth = attrs.width; surface.resizeHeight = attrs.height;
            surface.resizing = false;
            return true;
        }
        if (surface.resizePointer < 0) return false;
        if (action == MotionEvent.ACTION_UP || action == MotionEvent.ACTION_CANCEL
                || event.getPointerCount() != 1 || action == MotionEvent.ACTION_POINTER_DOWN) {
            boolean completed = surface.resizing && action == MotionEvent.ACTION_UP;
            surface.resizePointer = -1; surface.resizing = false;
            if (completed) WindowSurfaceManagerJni.get().onResized(surface.id, true);
            if (action == MotionEvent.ACTION_UP) grip.performClick();
            return true;
        }
        int index = event.findPointerIndex(surface.resizePointer);
        if (index < 0) { surface.resizePointer = -1; return true; }
        if (action != MotionEvent.ACTION_MOVE) return true;
        float dx = event.getRawX(index) - surface.resizeRawX;
        float dy = event.getRawY(index) - surface.resizeRawY;
        if (!surface.resizing && Math.hypot(dx, dy) <= ViewConfiguration.get(grip.getContext()).getScaledTouchSlop()) return true;
        float density = grip.getResources().getDisplayMetrics().density;
        if (!surface.resizing) {
            WindowManager.LayoutParams attrs = surface.dialog.getWindow().getAttributes();
            surface.tile = 0;
            surface.userPosition = true;
            surface.userLeftDp = attrs.x / (double)density;
            surface.userTopDp = attrs.y / (double)density;
            surface.resizing = true;
        }
        HostActivity activity = sActivity.get();
        if (activity == null) return true;
        Rect area = new Rect(); activity.getWindow().getDecorView().getWindowVisibleDisplayFrame(area);
        int maxWidth = Math.max(1, (int)(area.width() / density - surface.userLeftDp));
        int maxHeight = Math.max(1, (int)(area.height() / density - (sStripVisible ? 48 : 0) - surface.userTopDp));
        surface.width = Math.min(maxWidth, Math.max(Math.min(160, maxWidth), Math.round((surface.resizeWidth + dx) / density)));
        surface.height = Math.min(maxHeight, Math.max(Math.min(160, maxHeight), Math.round((surface.resizeHeight + dy) / density)));
        position(surface.id, surface, activity, true);
        return true;
    }

    private static void cancelDrag(Surface surface) {
        surface.resizePointer = -1;
        surface.resizing = false;
        cancelTitleDrag(surface);
    }

    private static void cancelTitleDrag(Surface surface) {
        clearTilePreview(surface);
        surface.dragging = false;
        surface.consumeDragTail = false;
        surface.dragPointer = -1;
    }

    static boolean startsInTitle(ChromiumView view, MotionEvent event) {
        for (ChildPane pane : sPanes.values())
            if (pane.view == view) return regionContains(view, pane.titleRegion, event.getRawX(), event.getRawY());
        for (Surface surface : sSurfaces.values())
            if (surface.view == view) return regionContains(view, surface.titleRegion, event.getRawX(), event.getRawY());
        return false;
    }

    private static boolean domDragHit(Surface surface, float rawX, float rawY) {
        if (surface.chrome != null && surface.chrome.chromeOwnsPoint(rawX, rawY)) return false;
        // Regions are in content-local DIP. A pane above the owner wins hit testing,
        // including when its own region is empty or explicitly no-drag.
        for (int i = surface.panes.size() - 1; i >= 0; --i) {
            ChildPane pane = sPanes.get(surface.panes.get(i));
            if (pane == null || !pane.visible || !pane.view.isShown()) continue;
            if (containsScreenPoint(pane.view, rawX, rawY))
                return regionContains(pane.view, pane.dragRegion, rawX, rawY);
        }
        return containsScreenPoint(surface.view, rawX, rawY)
                && regionContains(surface.view, surface.dragRegion, rawX, rawY);
    }
    static boolean containsScreenPoint(View view, float x, float y) {
        if (!view.isShown()) return false;
        Rect visible = new Rect();
        int[] origin = new int[2];
        view.getLocationOnScreen(origin);
        return view.getLocalVisibleRect(visible)
                && visible.contains((int)Math.floor(x - origin[0]), (int)Math.floor(y - origin[1]));
    }
    private static boolean regionContains(View view, Region region, float x, float y) {
        int[] origin = new int[2];
        view.getLocationOnScreen(origin);
        float density = view.getResources().getDisplayMetrics().density;
        return region.contains((int)Math.floor((x - origin[0]) / density),
                (int)Math.floor((y - origin[1]) / density));
    }

    private static boolean handleDrag(int id, Surface surface, MotionEvent event) {
        int action = event.getActionMasked();
        if (action == MotionEvent.ACTION_DOWN) {
            cancelDrag(surface);
            boolean nativeTitle = surface.floating && surface.chrome != null
                    && surface.chrome.isTitleDrag(event.getRawX(), event.getRawY());
            if ((surface.shellEligible && !surface.floating) || (!surface.draggable && !nativeTitle) || !surface.visible || !sResumed
                    || surface.entrancePending || surface.entrance != null) return false;
            if (!nativeTitle && !domDragHit(surface, event.getRawX(), event.getRawY())) return false;
            WindowManager.LayoutParams attrs = surface.dialog.getWindow().getAttributes();
            surface.dragPointer = event.getPointerId(0);
            surface.dragStartRawX = event.getRawX();
            surface.dragStartRawY = event.getRawY();
            surface.dragStartX = attrs.x; surface.dragStartY = attrs.y;
            surface.dragStartMoveCount = surface.dragMoves;
            return false;
        }
        if (surface.consumeDragTail) {
            if (action == MotionEvent.ACTION_UP || action == MotionEvent.ACTION_CANCEL) cancelDrag(surface);
            return true;
        }
        if (surface.dragPointer < 0) return false;
        if (event.getPointerCount() != 1 || action == MotionEvent.ACTION_POINTER_DOWN) {
            boolean consumed = surface.dragging;
            cancelDrag(surface);
            surface.consumeDragTail = consumed;
            return consumed;
        }
        if (action == MotionEvent.ACTION_UP || action == MotionEvent.ACTION_CANCEL) {
            boolean consumed = surface.dragging;
            if (consumed && action == MotionEvent.ACTION_UP && surface.tileReady) {
                if (surface.tile == 0) {
                    surface.freeWidth = surface.width; surface.freeHeight = surface.height;
                    surface.freeLeft = surface.userLeftDp; surface.freeTop = surface.userTopDp;
                }
                surface.tile = surface.tileCandidate;
                position(id, surface, sActivity.get());
                WindowSurfaceManagerJni.get().onResized(id, true);
            }
            cancelDrag(surface);
            if (consumed && action == MotionEvent.ACTION_UP) {
                surface.dragCompletions++;
                if (surface.dragMoves > surface.dragStartMoveCount)
                    WindowSurfaceManagerJni.get().onMoved(id, true);
                Log.i("WindowSurface", "Drag completed id=%d", id);
                if (surface.shellEligible && !isTopSurface(surface)) surface.view.post(() -> {
                    if (sSurfaces.get(id) == surface && surface.visible && !isTopSurface(surface)) focus(id);
                });
            }
            return consumed;
        }
        if (action != MotionEvent.ACTION_MOVE) return surface.dragging;
        int index = event.findPointerIndex(surface.dragPointer);
        if (index < 0) { cancelDrag(surface); return false; }
        float dx = event.getRawX(index) - surface.dragStartRawX;
        float dy = event.getRawY(index) - surface.dragStartRawY;
        int slop = ViewConfiguration.get(surface.view.getContext()).getScaledTouchSlop();
        if (!surface.dragging && Math.hypot(dx, dy) <= slop) return false;
        if (!surface.dragging && surface.tile != 0) {
            surface.tile = 0;
            surface.width = surface.freeWidth; surface.height = surface.freeHeight;
            surface.userPosition = true;
            surface.userLeftDp = surface.freeLeft; surface.userTopDp = surface.freeTop;
            position(id, surface, sActivity.get());
            WindowManager.LayoutParams restored = surface.dialog.getWindow().getAttributes();
            surface.dragStartX = restored.x; surface.dragStartY = restored.y;
        }
        surface.dragging = true;
        float density = surface.view.getResources().getDisplayMetrics().density;
        surface.userPosition = true;
        surface.userLeftDp = (surface.dragStartX + dx) / density;
        surface.userTopDp = (surface.dragStartY + dy) / density;
        position(id, surface, sActivity.get(), true);
        updateTilePreview(surface, surface.dragStartY + dy);
        return true;
    }

    private static void clearTilePreview(Surface surface) {
        surface.tileGeneration++;
        surface.tileCandidate = 0; surface.tileReady = false;
        if (surface.tilePreviewWindow != null) surface.tilePreviewWindow.dismiss();
        surface.tilePreview = null; surface.tilePreviewWindow = null;
    }

    private static void updateTilePreview(Surface surface, float requestedTop) {
        HostActivity activity = sActivity.get();
        if (activity == null || !surface.shellEligible || !surface.floating
                || !surface.resizable || !sShellEnabled || shellBlocked()) {
            clearTilePreview(surface); return;
        }
        Rect area = new Rect();
        activity.getWindow().getDecorView().getWindowVisibleDisplayFrame(area);
        float density = activity.getResources().getDisplayMetrics().density;
        int usableHeight = Math.max(1, area.height() - (sStripVisible ? Math.round(48 * density) : 0));
        int height = surface.dialog.getWindow().getAttributes().height;
        float pressure = 8 * density;
        // Pressure arms the preview; continued border contact retains it.
        // The user need not maintain the extra 8dp push after it has armed.
        int candidate = surface.tileCandidate == 1 && requestedTop <= 0 ? 1
                : surface.tileCandidate == 2 && requestedTop + height >= usableHeight ? 2
                : requestedTop < -pressure ? 1
                : requestedTop + height > usableHeight + pressure ? 2 : 0;
        if (candidate == surface.tileCandidate) return;
        clearTilePreview(surface);
        if (candidate == 0) return;
        surface.tileCandidate = candidate;
        long generation = surface.tileGeneration;
        surface.view.postDelayed(() -> {
            if (surface.tileGeneration != generation || !surface.dragging || !surface.visible
                    || !sResumed || sActivity.get() != activity || shellBlocked()) return;
            android.view.View host = surface.workspaceFrame != null ? surface.workspaceFrame : surface.dialog.getWindow().getDecorView();
            android.graphics.drawable.GradientDrawable preview = new android.graphics.drawable.GradientDrawable();
            preview.setColor(0x224488ff);
            preview.setStroke(Math.max(1, Math.round(2 * density)), 0xff669dff);
            int top = area.top + (candidate == 1 ? 0 : usableHeight / 2);
            int bottom = area.top + (candidate == 1 ? usableHeight / 2 : usableHeight);
            android.view.View outline = new android.view.View(activity);
            outline.setBackground(preview);
            outline.setImportantForAccessibility(android.view.View.IMPORTANT_FOR_ACCESSIBILITY_NO);
            android.widget.PopupWindow popup = new android.widget.PopupWindow(
                    outline, area.width(), bottom - top, false);
            popup.setTouchable(false);
            popup.setInputMethodMode(android.widget.PopupWindow.INPUT_METHOD_NOT_NEEDED);
            popup.setBackgroundDrawable(new android.graphics.drawable.ColorDrawable(android.graphics.Color.TRANSPARENT));
            surface.tilePreviewWindow = popup; surface.tilePreview = preview;
            popup.showAtLocation(host, Gravity.TOP | Gravity.LEFT, area.left, top);
            surface.tileReady = true;
        }, 300);
    }

    private static void applyOverscroll(Surface surface, ChromiumView view) {
        int mode = surface.suppressOverscroll ? android.view.View.OVER_SCROLL_NEVER
                : android.view.View.OVER_SCROLL_IF_CONTENT_SCROLLS;
        view.setOverScrollMode(mode);
        view.getAwContents().setOverScrollMode(mode);
    }

    @CalledByNative
    private static boolean configureOverscroll(int id, String policy) {
        ThreadUtils.assertOnUiThread();
        Surface surface = sSurfaces.get(id);
        if (surface == null || !(policy.equals("auto") || policy.equals("none"))) return false;
        surface.suppressOverscroll = policy.equals("none");
        applyOverscroll(surface, surface.view);
        return true;
    }

    @CalledByNative
    private static boolean configureDragging(int id, boolean enabled) {
        ThreadUtils.assertOnUiThread();
        Surface surface = sSurfaces.get(id);
        if (surface == null) return false;
        cancelDrag(surface);
        surface.draggable = enabled;
        surface.dragRegion.setEmpty();
        return true;
    }

    @CalledByNative
    private static void setDraggableRegions(int id, int[] rectangles, int[] title) {
        ThreadUtils.assertOnUiThread();
        Surface surface = sSurfaces.get(id);
        ChildPane pane = sPanes.get(id);
        if (pane == null && surface == null) return;
        Region region = pane == null ? surface.dragRegion : pane.dragRegion;
        Surface owner = pane == null ? surface : sSurfaces.get(pane.owner);
        if (owner != null) {
            boolean consumeTail = owner.dragging || owner.consumeDragTail;
            // Blink can refresh these regions on every resize of the content.
            cancelTitleDrag(owner);
            owner.consumeDragTail = consumeTail;
        }
        replaceRegion(pane == null ? surface.titleRegion : pane.titleRegion, title);
        replaceRegion(region, rectangles);
        if (surface != null) surface.regionUpdates++;
    }

    private static void replaceRegion(Region region, int[] rectangles) {
        region.setEmpty();
        for (int i = 0; i < rectangles.length; i += 4) {
            region.op(rectangles[i], rectangles[i+1], rectangles[i+2], rectangles[i+3], Region.Op.UNION);
        }
    }

    @CalledByNative
    private static double pageZoom(int id, double level, boolean set) {
        ThreadUtils.assertOnUiThread();
        WebContents page = contents(id);
        HostActivity activity = sActivity.get();
        if (page == null || activity == null) return 0;
        org.chromium.content_public.browser.HostZoomMap.setSystemFontScale(
                activity.getResources().getConfiguration().fontScale);
        if (set) org.chromium.content_public.browser.HostZoomMap.setZoomLevel(page, level);
        return org.chromium.content_public.browser.HostZoomMap.getZoomLevel(page);
    }

    @CalledByNative
    private static boolean probePageZoom(int id, double level) {
        ThreadUtils.assertOnUiThread();
        Surface surface = sSurfaces.get(id);
        if (surface == null || !Double.isFinite(level) || level < -8 || level > 8) return false;
        org.chromium.content_public.browser.HostZoomMap.setSystemFontScale(
                surface.view.getResources().getConfiguration().fontScale);
        org.chromium.content_public.browser.HostZoomMap.setZoomLevel(
                surface.view.getWebContents(), level);
        return true;
    }

    @CalledByNative
    private static boolean dragHit(int id, int x, int y) {
        Surface surface = sSurfaces.get(id);
        if (surface == null) return false;
        int[] origin = new int[2];
        surface.view.getLocationOnScreen(origin);
        float density = surface.view.getResources().getDisplayMetrics().density;
        return domDragHit(surface, origin[0] + x * density, origin[1] + y * density);
    }

    @CalledByNative
    private static String draggingState(int id) {
        ThreadUtils.assertOnUiThread();
        Surface surface = sSurfaces.get(id);
        if (surface == null) return "null";
        JSONObject state = new JSONObject();
        try {
            state.put("workspace", surface.workspaceFrame != null);
            if (surface.workspaceFrame != null && surface.workspaceFrame.getParent() instanceof ViewGroup) {
                ViewGroup parent = (ViewGroup)surface.workspaceFrame.getParent();
                state.put("stackIndex", parent.indexOfChild(surface.workspaceFrame));
            }
            state.put("surfaceCreates", surface.view.workspaceSurfaceCreates());
            state.put("surfaceDestroys", surface.view.workspaceSurfaceDestroys());
            state.put("shellEligible", surface.shellEligible);
            state.put("floating", surface.floating);
            state.put("cornerRadiusPx", surface.presentationRadiusPx());
            state.put("density", surface.view.getResources().getDisplayMetrics().density);
            state.put("everPresented", surface.everPresented);
            state.put("windowAnimations", surface.dialog != null && surface.dialog.getWindow() != null
                    ? surface.dialog.getWindow().getAttributes().windowAnimations : 0);
            state.put("allowFloating", surface.allowFloating);
            state.put("resizable", surface.resizable);
            state.put("maximizable", surface.maximizable);
            state.put("tile", surface.tile);
            state.put("tileCandidate", surface.tileCandidate);
            state.put("tileReady", surface.tileReady);
            state.put("floatingWidth", surface.width);
            state.put("floatingHeight", surface.height);
            state.put("minimized", surface.minimized);
            state.put("showOrder", surface.showOrder);
            state.put("activeWindow", sActiveSurface == id && surface.visible && !surface.minimized);
            state.put("nativeWindowFocused", surface.dialog != null && surface.dialog.getWindow() != null
                    && (surface.workspaceFrame != null ? surface.reportedFocus : surface.dialog.getWindow().getDecorView().hasWindowFocus()));
            state.put("shellEnabled", sShellEnabled);
            state.put("enabled", surface.draggable);
            state.put("gestureZoomSupported", surface.view.getAwContents().getSettings().supportZoom());
            state.put("overscroll", surface.suppressOverscroll ? "none" : "auto");
            state.put("titleOverscrollSuppressed", surface.view.suppressesTitleOverscroll());
            JSONArray paneOverscroll = new JSONArray();
            for (int paneId : surface.panes) {
                ChildPane pane = sPanes.get(paneId);
                if (pane != null) paneOverscroll.put(pane.view.suppressesTitleOverscroll());
            }
            state.put("paneTitleOverscroll", paneOverscroll);
            state.put("overScrollMode", surface.view.getOverScrollMode());
            state.put("titleBar", surface.fallbackTitle);
            state.put("titleBarVisible", surface.fallbackTitle != null && surface.titleBarVisible);
            state.put("menuBarVisible", surface.menuBar != null && surface.menuBar.getVisibility() == android.view.View.VISIBLE);
            state.put("menu", surface.menuData.isEmpty() ? JSONObject.NULL : new JSONObject(surface.menuData));
            if (surface.menuBar != null)
                state.put("menuPresentation", surface.menuBar.presentationState());
            if (surface.contextMenu != null)
                state.put("contextMenuPresentation", surface.contextMenu.presentationState());
            state.put("regionUpdates", surface.regionUpdates);
            JSONArray rectangles = new JSONArray();
            RegionIterator iterator = new RegionIterator(surface.dragRegion);
            Rect rect = new Rect();
            while (iterator.next(rect)) rectangles.put(new JSONArray(new int[]{rect.left, rect.top, rect.right, rect.bottom}));
            state.put("regions", rectangles);
            state.put("userPosition", surface.userPosition);
            state.put("moves", surface.dragMoves);
            state.put("completed", surface.dragCompletions);
            state.put("dragging", surface.dragging);
            state.put("density", surface.view.getResources().getDisplayMetrics().density);
            if (surface.dialog != null) {
                WindowManager.LayoutParams attrs = surface.dialog.getWindow().getAttributes();
                state.put("boundsPixels", new JSONArray(new int[]{attrs.x, attrs.y, attrs.width, attrs.height}));
            }
        } catch (JSONException impossible) { throw new IllegalStateException(impossible); }
        return state.toString();
    }

    @CalledByNative
    private static boolean configurePresentation(int id, String x, String y, String exitAnimation,
            boolean mobileFill, double mobilePadding, double cornerRadius, String timing, boolean dialogRole, boolean frameless) {
        Surface surface = sSurfaces.get(id);
        if (surface == null || !PresentationHints.validOffset(x) || !PresentationHints.validOffset(y)
                || !PresentationHints.validAnimationPair(surface.animation, exitAnimation)
                || !Double.isFinite(mobilePadding) || mobilePadding < 0 || mobilePadding > 64
                || !Double.isFinite(cornerRadius) || (cornerRadius < 0 && cornerRadius != -1) || cornerRadius > 256
                || !PresentationHints.validTiming(timing)) return false;
        surface.dialogRole = dialogRole;
        if (dialogRole) surface.view.getAwContents().getSettings().setSupportZoom(false);
        surface.timing = timing;
        surface.frameless = frameless;
        surface.cornerRadius = cornerRadius;
        applyDialogCorners(surface);
        surface.exitAnimation = exitAnimation; surface.mobileFill = mobileFill; surface.mobilePadding = mobilePadding;
        if (surface.shellEligible) surface.dialog.getWindow().setWindowAnimations(0);
        else PresentationHints.applyAnimation(surface.dialog.getWindow(), surface.animation, exitAnimation);
        surface.offsetX = x; surface.offsetY = y;
        position(id, surface, sActivity.get());
        return true;
    }

    @CalledByNative
    private static boolean minimize(int id) {
        Surface surface = sSurfaces.get(id);
        if (surface == null || !surface.shellEligible || !sShellEnabled || !surface.visible || shellBlocked()) return false;
        // Do not strand an owned visible surface by removing its owner.
        for (Surface child : sSurfaces.values())
            if (child.visible && isDescendantOf(child, id)) return false;
        if (!hide(id)) return false;
        surface.minimized = true;
        updateWindowStrips();
        return true;
    }

    @CalledByNative
    private static boolean hide(int id) {
        ThreadUtils.assertOnUiThread();
        Surface surface = sSurfaces.get(id);
        if (surface == null) return false;
        closeContext(surface);
        cancelDrag(surface);
        cancelEntrance(surface, true);
        NativeApiDialogs.cancelOwner(id);
        surface.visible = false;
        surface.minimized = false;
        surface.view.getAwContents().onPause();
        if (surface.workspaceFrame != null) {
            surface.workspaceFrame.setVisibility(android.view.View.INVISIBLE);
            reportWorkspaceFocus(surface);
            restoreWorkspaceFocus();
        } else if (surface.dialog != null) {
            surface.dialog.hide();
            finishInitialPaint(surface);
        }
        updateBackingBackground();
        updateWindowStrips();
        return true;
    }

    @CalledByNative
    private static boolean loadUrl(int id, String url) {
        ChildPane pane = sPanes.get(id);
        if (pane != null) { pane.view.getAwContents().loadUrl(url); return true; }
        ThreadUtils.assertOnUiThread();
        Surface surface = sSurfaces.get(id);
        if (surface == null) return false;
        surface.view.getAwContents().loadUrl(url);
        return true;
    }

    @CalledByNative
    private static boolean requestClose(int id) {
        ThreadUtils.assertOnUiThread();
        Surface surface = sSurfaces.get(id);
        if (surface == null) return false;
        if (surface.dialog == null) return WindowSurfaceManagerJni.get().onCloseRequested(id);
        surface.dialog.cancel();
        return true;
    }

    @CalledByNative
    private static boolean destroy(int id) {
        ThreadUtils.assertOnUiThread();
        Surface surface = sSurfaces.remove(id);
        if (surface == null) return false;
        for (int paneId : surface.panes) {
            ChildPane pane = sPanes.get(paneId);
            pane.unmount();
            pane.owner = 0;
        }
        surface.panes.clear();
        if (surface.backgroundObserver != null) surface.backgroundObserver.observe(null);
        for (int child : new ArrayList<>(sSurfaces.keySet())) {
            Surface candidate = sSurfaces.get(child);
            if (candidate != null && candidate.owner == id) destroy(child);
        }
        cancelEntrance(surface, false);
        ClosingImage closing = null;
        HostActivity activity = sActivity.get();
        if (surface.visible && isReady() && !surface.rendererFailed && surface.dialog != null
                && showing(surface) && activity != null && !activity.isChangingConfigurations()
                && PresentationHints.duration(surface.view.getContext(), surface.timing,
                        closingDuration(surface)) > 0
                && (defaultFloatingTransition(surface) || surface.exitAnimation.equals("fade") || surface.exitAnimation.equals("pop-down-to-bottom") || surface.exitAnimation.equals("rise-fade"))) {
            Bitmap bitmap = surface.workspaceFrame != null
                    ? surface.view.copyWorkspaceForClose(surface.workspaceFrame) : surface.view.copyForClose();
            if (bitmap != null) {
                try {
                    closing = new ClosingImage(id, surface, bitmap);
                    sClosingImages.put(id, closing);
                } catch (RuntimeException error) {
                    Log.w("WindowSurface", "Cannot prepare closing image", error);
                }
            } else Log.w("WindowSurface", "Closing image unavailable id=%d", id);
        }
        releaseDialog(surface);
        surface.view.destroy();
        restoreWorkspaceFocus();
        updateBackingBackground();
        updateWindowStrips();
        if (closing != null) closing.start();
        return true;
    }

    @CalledByNative
    private static ChromiumView createRendererView(HostActivity activity) {
        return new ChromiumView(activity, true);
    }

    @NativeMethods
    interface Natives {
        void sessionReady(String token, String error);
        void workInterrupted(String token, String reason);
        void notificationInteraction(String token, boolean clicked);
        ChromiumView createRecoveryView(HostActivity activity,
                @JniType("content::WebContents*") WebContents oldContents);
        void onStandardDialogResult(int token, @JniType("std::string") String json);
        @JniType("std::string") String prepareMenu(int id, int revision, @JniType("std::string") String path);
        void selectMenu(int id, int session, @JniType("std::string") String path, int keyMetaState);
        void closeMenu(int id, int session);
        void cancelContextMenu(int id, int session);
        void onNativeFallbackResult(int token, boolean accepted);
        void onActivityState(boolean ready);
        boolean hasPopup(@JniType("content::WebContents*") WebContents owner);
        boolean presentPopup(@JniType("content::WebContents*") WebContents owner, int source);
        boolean isManaged(int id);
        @JniType("std::string") String fileInputStyles(int id, boolean multiple);
        @JniType("std::string") String chromeStyles();
        @JniType("std::string") String selectStyles(int id, boolean multiple);
        boolean onCloseRequested(int id);
        void onFocusChanged(int id, boolean focused);
        void onTogglePin(int id);
        void onShellAction(int id, boolean restore);
        void onShellMode(int id, boolean filled);
        void onResized(int id, boolean completed);
        void onMoved(int id, boolean completed);
        void onRendererGone(int id, @JniType("content::WebContents*") WebContents contents, boolean crashed);
        boolean replaceContents(int id,
                @JniType("content::WebContents*") WebContents oldContents,
                @JniType("content::WebContents*") WebContents replacement);
    }
}
