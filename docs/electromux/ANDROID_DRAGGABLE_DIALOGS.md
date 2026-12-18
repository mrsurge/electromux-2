# Draggable title-bar dialogs: feasibility investigation

## Finding

Feasible with a native Android presentation adapter and Electron's existing CSS
drag-region contract. The initial source investigation has now led to a verified bounded prototype.
The user has now authorized a bounded implementation; its opt-in contract and
verified scope and remaining qualification are tracked in [ANDROID_WINDOW_DRAGGING.md](ANDROID_WINDOW_DRAGGING.md).

TE2's existing desktop dialog already declares its header
`-webkit-app-region: drag` and its close button, body, actions and inputs
`-webkit-app-region: no-drag` (`desktop_client/electron/src/dialog/dialog.css`,
lines 59–70 in the supplied TE2 release). That is the useful compatibility target:
keep the same web header and content, while Android moves the actual window.

## Existing path and missing Android connection

Pinned Blink collects document draggable regions when support is enabled
(`LocalFrameView::UpdateDocumentDraggableRegions`).
`WebViewImpl::DraggableRegionsChanged` converts bounds from Blink space to
**enclosed DIPs** and sends the existing main-frame Mojo update. Chromium's
`RenderFrameHostImpl` accepts only the primary main frame; `WebContentsImpl`
forwards updates to its **delegate**, not a WebContentsObserver.

Desktop Electron enables `SetSupportsDraggableRegions(true)` and implements
`WebContents::DraggableRegionsChanged` / `draggable_region()` in
`shell/browser/api/electron_api_web_contents.cc`. Its existing
`shell/browser/ui/drag_util.cc` preserves ordered drag/no-drag subtraction.

The Android host retains AW's delegate ownership. At the investigation baseline, the managed wrapper did not enable/consume
these regions and AW had no forwarding implementation. Replacing that delegate or casting its BrowserContext would
break the host contract. The implementation now adds an optional AW notification hook forwarding
regions only for an authorized, current managed window. The Electron fork would own the hook's patch, as with existing AW hooks;
Chromium remains the pinned upstream checkout. The first Pixel implementation and its measured acceptance are recorded in
[ANDROID_WINDOW_DRAGGING.md](ANDROID_WINDOW_DRAGGING.md).

## Native movement

`WindowSurfaceManager.position()` already moves the actual Android Dialog using
`WindowManager.LayoutParams.x/y` and `Window.setAttributes`. A drag does not need
a replacement renderer, another JavaScript engine or a reloaded BrowserWindow.
The baseline global-layout repositioning recomputed the hint anchor/offset, so
a one-off attribute change would snap back. The implementation retains a
per-surface user position separately from the app's requested anchor.

A presentation container can hit-test the published region on pointer down,
respect touch slop, and intercept a drag while correctly cancelling the child's
Chromium touch stream. Other regions remain normal web input/scrolling. Use the
existing ordered region semantics so the close button and form fields remain
clickable. Convert the supplied DIP bounds to actual view coordinates using the
host's rendering scale and insets; do not multiply CSS zoom/device scale twice.

Keep dragging on the native side after the initial region update. Sending every
pointer movement through renderer-to-main IPC would add unnecessary latency.
The independent presentation library can own gesture/movement policy once it
receives borrowed views, surface identity and region metadata; it need not link
Node or Chromium for each UI iteration.

## Policies and acceptance still required

- Start opt-in; the exact manifest/hint switch and bounds policy remain undecided.
- Clamp to the safe available area and keep the close/header controls reachable.
  Current almost-full-width mobile dialogs have little horizontal travel;
  vertical movement is the practical first test unless width is constrained.
- Retain real BrowserWindow/WebContents identity, parent, modality and IPC.
  Moving a modal must not enable background input or dismiss its request.
- Reconcile stored position with hint resets, owner movement, keyboard/insets,
  rotation, Activity reattachment and renderer replacement. Retire stale regions
  on navigation/recovery; raw reference views stay unauthorized.
- Define bounds/move-event behavior through the actual Electron window backend;
  moving only a DOM card would not implement this feature.
- Cancel or finish conflicting entrance/exit/drag work with generation checks.
  Interrupted native dismissal must use the current actual window geometry.
- Test header dragging versus close/input/no-drag controls, touch cancellation,
  second pointers, app switching, modal input blocking, recovery and accessibility.

The smallest next experiment would be one unchanged TE2-style header with real
region delivery and one native draggable window, exercising its existing IPC
before and after movement. Snapping, inertia, edge docking and resizing are
separate follow-ups. The bounded region/native-movement implementation is now verified on the Pixel; those
additional behaviors remain unstarted.
