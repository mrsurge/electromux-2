# Android native title-bar dragging

The bounded opt-in adapter is verified on the Pixel. No snapping, resizing or
inertia is included. Runtime evidence
records source/artifact fingerprints and the exact tested scope.

```js
new BrowserWindow({
  parent: owner,
  modal: true,
  presentationHints: {
    role: 'dialog',
    placement: 'center-owner',
    animation: {enter: 'fade', exit: 'fade'},
    android: {draggable: true}
  }
});
```

`android.draggable` defaults to false and accepts only a boolean. Other types
reject before window allocation. Desktop Electron keeps its existing behavior;
this Android presentation hint does not alter its CSS drag-region handling.

Use ordinary Electron CSS on the shared page:

```css
header { -webkit-app-region: drag; user-select: none; }
button, main, footer { -webkit-app-region: no-drag; }
```

## Region and ownership path

Pinned Blink reports drag/no-drag rectangles in DIPs over its original primary
main-frame Mojo route. A new optional AW delegate observer forwards those updates
without transferring AW delegate or WebContents ownership. The Electron wrapper
accepts only a live, current managed BrowserWindow main frame with a native owner
that opted in. Metadata/reference views and ordinary non-opt-in windows are
excluded. Original `DraggableRegionsToSkRegion` computes ordered drag/no-drag
subtraction; canonical rectangles cross JNI into a Java Region.

Normal document navigation clears the hit region; renderer-loss recovery clears
it and re-enables the renderer feature on the replacement physical WebContents.
Activity configuration adoption retains the live region and logical window.
Stale old-Dialog touch callbacks are rejected by current surface/Dialog identity.
Region changes cancel any ongoing gesture and consume the rest of its touch
stream after Chromium has received cancellation.

Chromium changes remain in
`patches/chromium/feat_android_webview_optional_draggable_regions_observer.patch`.
The upstream Chromium DEPS revision is unchanged.

## Native movement and lifetime

The Android Dialog intercepts a single-pointer gesture starting inside an allowed
region after native touch slop. It cancels the web touch stream once, then moves
its actual Window using native layout attributes. No-drag controls retain their
normal web input and Electron IPC. A second pointer cancels a claimed drag;
ordinary non-drag web input remains with AW. Movement never requires a renderer
IPC round trip. Existing Electron NativeWindow observers receive `move` and
`moved` notifications; these do not command the gesture.

Movement clamps the whole window into the safe visible Activity area, including
configured mobile edge padding. The native Surface stores the user's position
in logical units relative to that area's original origin. It takes precedence
over the initial anchor/offset for the window's remaining lifetime. Hide/show,
configuration adoption and physical renderer replacement retain it; screen,
inset and keyboard changes reclamp it. Closing/recreating the logical window
starts at its configured anchor again. Pause/hide/release cancels gesture state.
An entrance animation in progress cannot start a drag; existing close/dismissal
continues using the actual window geometry.

The first demo remains unchanged. Only the centered fade modal opts in, retaining
native modal background blocking and real BrowserWindow/preload/IPC identity.
Its header declares drag; X, body and action buttons declare no-drag. The bundled
owner exposes read-only native drag state and a narrow demo hide/show action for
verification through its existing isolated preload/IPC, not a replacement
Electron API. General imperative bounds APIs remain a separate compatibility gap.

## Verified scope and remaining qualification

The genuine constructor rejects8 invalid drag-option values before allocation;
omitted/false stays disabled and true enables it. Original timing/radius and
close-cancellation validation still passes. Renderer CSS updates reach native
regions; title points are included while X/OK/Cancel are excluded. Removing and
restoring header CSS clears/restores the native region without document reload.
A non-opt-in owner's body CSS cannot enable native dragging.

The user physically moved the whole dialog and confirmed it stays where released.
Native y changed from719 to1394; a later drag reached the exact bottom clamp1418
in the2049px available area (612px window,19px edge padding). Actual `move` and
`moved` notifications arrived. Body gestures remained ordinary web input. The
same native/window/contents IDs, parent, bounds and page nonce survived hide/show
and two actual night-mode Activity recreations. New logical windows reset to the
configured center instead of inheriting a destroyed window's user position.

Navigating to about:blank retired the region and returning restored it at the
same native position. A marker-confirmed fresh-document reload restored the
original preload/drag CSS with the same logical window and bounds. The user
confirmed background input remains blocked after dragging, X works as a no-drag
control, and background input resumes after close. The actual IPC result was
`{example:'centered', choice:'close', modal:true}`. All6 dialog examples, the TE2
picker, and the packaged CLI/N-API/fork/fuse/filesystem regressions pass this APK.

The owner and dialog reported the same renderer isolate. No forced shared-process
crash was issued; destructive renderer-loss qualification of this drag adapter
remains pending. The existing source paths clear regions on loss and re-enable
support on rebind, and retain native position, but those are not claimed as a new
runtime acceptance result here. Existing general renderer-recovery evidence
predates this adapter. Process death, orientation/IME size changes, mouse/desktop
nonclient details, and accessibility-specific movement actions are not fully
qualified by these portrait single-pointer tests. General imperative bounds APIs
remain a separate gap.

No synthetic device touches or scroll gestures were injected. The user drove
physical drags, edge/body/control and modal checks; owned DOM clicks and native
metadata were used only for other automated checks. One retention attempt was
restarted because the user closed the dialog. A UI regression request timed out
while another app was foreground; the same APK passed after foreground resume,
with no source change. Neither interruption is counted as a feature pass.


### Custom title bars on Android

Independent workspace windows use the Electron draggable region for their native title menu. Hold still on the region or use the secondary mouse button to open **Always on top**. The menu toggles the owning window even when the title belongs to an embedded WebContentsView. A floating window can still move when the pointer travels beyond the drag threshold. Owned modal dialogs retain their modal ordering and title-drag behavior.

Electromux also keeps the original area declared draggable before Blink's no-drag exclusions. A touch starting inside that area suppresses Android WebView edge effects for the gesture, including on a no-drag button. Buttons continue receiving ordinary input. A new gesture starting in page content uses the view's configured overscroll policy. Applications can declare an entire custom header as draggable and exclude its interactive controls with ordinary Electron CSS.
