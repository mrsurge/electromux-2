# Android application-window shell

User-approved direction: a single independent application window has no extra
shell chrome; multiple independent application windows get a minimal switcher.
The shell is optionally disabled for application-managed presentation. Existing
dialog/tool/modal surfaces do not automatically count as application windows.
Future master CSS supplies presentation settings; Electron continues owning
window creation, parent relationships, modality, lifecycle and IPC.

## First implementation boundary

Reuse the managed surface registry and existing real BrowserWindow identities.
Keep presentation settings independent of their future CSS authoring syntax.
Start with a compact window switcher and one active application window on phones.
No public CSS declaration names are selected yet.

User-selected initial classification: parentless, non-modal BrowserWindows without an explicit
dialog presentation hint are application-window candidates. Explicit dialog
hints and modal windows are excluded. Parent relationships alone are insufficient
for every app; a later explicit presentation override must cover independent
parented documents and parentless transient windows. Hidden/background-created
windows must not force shell chrome to appear before first presentation.

Switching must retain WebContents, renderer/preload, DOM, pending IPC and logical
Electron identity. Logical visibility is distinct from being covered by another
window: switching must not masquerade as app-requested hide/minimize. Preserve
real focus/blur events and modal ownership. Modal children must never become
invisible while their owner is interactive. Close remains cancellable and returns
to another eligible window only after actual closure.

Automatic shell mode counts eligible presented application windows; disabled
mode leaves app-managed window access. Shell disablement never overrides modal
input blocking or changes window lifetime. CSS later controls presentation only.

## Initial acceptance

- One ordinary window: no switcher or reserved strip.
- Two ordinary windows: discoverable switching; state/IPC retained.
- Dialog-only additions: existing presentation, no shell activation.
- Close veto leaves selection intact; accepted close returns to remaining window.
- App focus/show/hide and native modal requests reconcile with active selection.
- Activity recreation restores selection and identities without reload.
- Disabling shell removes its chrome without destroying windows.

Minimize/restore, backdrop and floating layouts extend the first implementation
as described below. Immersive fullscreen, richer taskbars and CSS resolver
integration remain later work. Existing source uses Android Dialog per managed surface, with focus
reordering and configuration adoption already implemented; these are reuse points,
not proof the shell's new behavior is already implemented.

## Initial implementation status (published baseline)

Bottom horizontal window strip selected by user. Candidate classification is
applied only to actual BrowserWindows: no parent, non-modal, no presentationHints.
BaseWindow/raw diagnostic surfaces are excluded. Eligible windows fill the visible
area, with a strip only when at least two are logically visible. Switching uses
existing native focus/reorder; covered windows remain logically visible and retain
their WebContents. No synthetic hide/minimize state is introduced.

The command-line switch --electromux-disable-window-shell disables the automatic
shell and fill policy at window creation. It is an initial host configuration
route, not the future CSS declaration. Dynamic policy changes and explicit
classification overrides remain pending. Visible modal windows conservatively
block strip switching; native dialog guards also remain in the focus path.

Build and streamed installation passed. Device qualification is partial as
detailed below; shell-specific modality, close veto, IME, title refresh,
show/hide and disabled-shell behavior still require qualification. Background
windows are covered, not suspended. Minimize/restore was not part of this published baseline.

## Initial device qualification

On the unchanged installed APK, single-window/no-strip and two-window/strip
geometry pass screenshot inspection. The user verified both native switching
buttons with scrcpy off. Unicode input, counter and document nonce survive
switching and light/dark Activity recreation. IPC closing the second window
returns to the first and removes the strip. Native-menu, menu-icon, browser-dialog
and window-focus regression fixtures pass, including existing modal-owner focus
protection and IPC. Guarded test staging was removed; the normal demo is restored.

The initial APK had a white strip background in dark mode, confirmed by the user
with scrcpy off. The correction and its acceptance are recorded below. Shell-specific
close veto, disablement, modal strip interaction, show/hide reconciliation, IME
and title/menu mutation remain unqualified. This is partial acceptance only.
See runtime evidence.

### Strip theme correction

The strip slot now paints Android's `colorBackground`, using the same themed
context as the title and menu. Previously the transparent scroll container left
the backing color visible around the buttons. This changes only the host Java
presentation; switching and Electron lifecycle behavior are unchanged. The
Java/errorprone rebuild passed. On the updated APK, dark and light screenshots
confirm the strip follows the system theme. One-to-two-to-one window transitions
pass; Unicode input, counter and document nonce survive both theme recreations
and closing the second window. The prior APK and its defect evidence are preserved.

All four regression fixtures pass on the theme-corrected APK; guarded staging
cleanup restored the normal demo. Theme acceptance evidence.

## Permanent bundled demonstration

The main `file:///android_asset/index.html` page offers “Open second full-screen
window”. This means a full available-area application surface, not an immersive
Electron fullscreen API demonstration. It opens one independent BrowserWindow
with no parent or dialog hints; repeat requests focus the existing instance.
Its isolated preload exposes only an IPC close action, validated against the
current window, main frame and exact bundled URL. The second page has a retained
text field and counter; closing it removes the strip when only the owner remains.
The six existing dialog examples are unchanged. This addition awaits installed
device acceptance.

## Floating application windows and minimize/restore

User-approved designation: `presentationHints: {role: 'document', presentation:
'floating'}`. `presentation: 'fill'` and ordinary independent windows fill the
available area by default. These are application windows, not modal dialogs.
Dimensions/placement continue through the existing presentation adapter. Existing
Electron window identities and native surface records remain the owners; no
parallel window class is introduced.

The native title row supplies close/minimize controls for floating application
windows; filled application windows show close only when multiple presented or
minimized application windows exist. Close routes through cancellable Electron
close. Title text follows the document title (with constructor fallback), while
the existing demo-specific title/hide setting remains supported. Floating title
text is draggable with the existing bounded movement implementation. Independent
menus remain actual Electron Menu instances.

The existing show-order sequence tracks activation and configuration restoration.
Floating windows expose the surfaces underneath them. A themed native Activity
background sits behind those windows and exposes restore buttons when all
application windows are minimized. System light/dark colors are the default;
future master CSS may override them. The shell does not restyle page content.

`minimize()`, `restore()` and `isMinimized()` use the real Android NativeWindow
backend and Electron events. Minimize retains the WebContents but removes its
native presentation; restore raises it, and `show()` also restores it. Explicit
`hide()` clears minimized membership and removes its switcher entry. The shell
keeps a restore entry even for one minimized application window. Conservative
initial limits: minimize is a no-op for non-shell windows, disabled shell, active
modal/native dialogs, or an owner with a visible descendant. Full upstream
platform parity is not claimed. Programmatic runtime fill/floating policy changes
are not introduced in this slice.

Permanent demo: keep both full-size and floating application-window buttons. Each
secondary window has its own Window/Demo menus, with minimize, cancellable close
and a close-veto test checkbox. Main View menu can minimize the main window so
the all-minimized backdrop/restore path can be exercised. Six dialog cases remain
unchanged. `window-shell-state-app` adds API/state/identity qualification.

Required device acceptance: native controls, stacking after focus/close/minimize,
all-minimized restore (including a lone window), close veto, independent menu
callbacks, retained DOM/IPC, themed backdrop, title dragging, modal protection,
Activity recreation, disabled shell, keyboard/insets and existing regressions.
Build/install alone does not qualify any of these new runtime behaviors.

### Floating title-row paint defect

User reported detached-looking title/menu bars on the first floating build and
confirmed persistence with scrcpy off. The screenshot shows transparent space
beneath the title text and around close/minimize controls. Accessibility bounds
confirm the floating title row ends at y=1004 and its menu begins at y=1004;
there is no physical gap between those rows. The label is shorter/narrower than
the controls, and the row reused that label's mutable background Drawable.
The correction gives only the full title row its own themed background. It does
not change stacking, window geometry, menu ownership or Electron lifecycle.
Updated title-paint and backdrop corrections have bounded acceptance below. Before evidence is preserved in
workspace evidence/m2/floating-shell-detached-bars.png and floating-shell-bars.xml.

### All-minimized recovery defect

On the title-paint-corrected build, the API state fixture and four existing
regression fixtures passed. User-driven title dragging and single-window native
minimize/restore worked, but minimizing both windows exposed a blank background
without restore controls. Both live renderer targets remained present.

The Activity's content_container is horizontal; setShellBackdrop supplied height
zero plus weight, which cannot allocate vertical space in that parent. The
correction sets the backdrop to MATCH_PARENT in both dimensions. Before-fix
screenshot and hierarchy are preserved as floating-all-minimized-failure.png
and floating-all-min.xml in workspace evidence/m2. Requalification is recorded below.

## Floating slice acceptance

Final APK `dbcd3837` passes the shell-state, native-menu, browser-dialog, menu-icon
and window-focus fixtures. The state fixture covers minimize/restore events,
same WebContents/frame/document, show-to-restore, explicit hide and close veto.
The user verified native controls and dragging, then the corrected all-minimized
path with three application windows. Screenshots/hierarchy confirm three visible,
enabled restore entries and correct dark/light backdrop. A native restore tap
after both theme recreations returned the floating window with joined title/menu.

All guarded staging was removed and the normal demo restored. No universal window
compatibility claim: disabled-shell and lone-minimized device variants, exhaustive
IME, renderer/process recovery and stacking combinations remain unqualified.
The new state fixture has not yet been run on stock desktop.
Exact results and limits.

## Live fill/floating transitions and resize grip (awaiting acceptance)

User-approved controls retain minus for minimize and add a separate square
fill/float control. The main demo opts out of floating through
`presentationHints.android.allowFloating: false`; both secondary demos can change
presentation on their existing BrowserWindow/WebContents. Floating bounds remain
stored while filled and are restored when floating again. An initially filled
window without prior floating geometry uses its requested dimensions capped to
85% of available width and 75% of height on its first transition.

Android maps `maximize()` / `unmaximize()` / `isMaximized()` to filled versus
floating application presentation. Thus an ordinary initially filled application
window reports maximized on this backend. This is separate from immersive
fullscreen. The standard `isFullScreen()` query returns false in both Android
workspace modes. The TE2 detached File Editor uses this query before toggling
maximize/restore. Its title-bar control passed a 527 × 1023 → 448 × 720 →
527 × 1023 DIP round trip on the Pixel with the same panel and child contents.
Normal `resizable` / `maximizable` constructor options, properties
and setters/getters control native affordances. As in desktop NativeWindowViews,
programmatic maximize remains available when its user control is disabled; the
Android-specific allowFloating permission blocks unmaximize into floating mode.
Document floating with allowFloating false is rejected rather than contradicted.
Existing modal/native-dialog guards and shell-disabled exclusions remain.

The lower-right corner mark has a 40dp touch target over the content. Single-pointer
resize uses touch slop, preserves the top-left position, clamps to the available
area above the strip, and imposes a 160dp practical minimum (reduced only when the
available area is smaller). Gesture cancellation and Activity suspension clear
resize state. Size changes deliver Electron resize; a completed native resize
gesture delivers resized. General get/setBounds, min/max-size options and
keyboard/accessibility resize actions are not implemented by this slice.

Secondary Window menus expose fill/float and capability checkboxes; the main demo
remains fill-only. The new window-mode-app fixture checks state, events, retained
frame/document/viewport geometry, capability setters/properties and input
validation. Physical grip/mode controls, saved geometry, config retention, IME
and lifecycle regression checks remain required after installation.


### Top/bottom gesture tiling

Resizable floating application windows can be tiled into the upper or lower half of the available workspace. Continue a title-bar drag 8dp beyond its vertical clamp and hold for 300ms to display a translucent outline. Release with that preview active to apply; pull back or cancel the gesture to dismiss. Side/corner snapping and gesture maximization are excluded: filled presentation remains a title-button action. The shell strip is excluded from the tile area.

Tiling retains the actual Electron window and document. Dragging a tiled window restores its previous free-floating dimensions and position before continuing the drag. Resizing with the grip exits tiling. Tiled bounds recompute for the available viewport; normal gesture cancellation clears pending previews. The preview is a noninteractive native PopupWindow, with no Electron window identity or renderer.

Build and installation evidence is recorded separately; the user accepted the installed tiling behavior before commit 9c30729728. Automated physical-gesture qualification was not performed.


### Activation and selection ownership

Repeated `BrowserWindow.focus()` on the active, raised window is a no-op: it does not close its context menu, detach its Android decor, request element focus, or change stacking order. Native focus gain updates the active managed owner; temporary menu subwindows retain that owner. Switching to another managed owner dismisses the previous owned Electron context menu. Chromium continues to own its DOM focus, selection handles and selection lifetime.

A completed short tap in an exposed application window (page, native title or window edge) raises that window after delivering the touch, preserving the page action. Long-presses and gestures with an open context menu skip this reattachment so selection can remain stable. A drag raises on completion. The host performs a native reorder only when needed; modal/native-dialog restrictions remain in the focus path. Focus callbacks alone do not rewrite physical stacking order.

Taskbar entries use Android selected state and system `colorAccent` for the active application window; child dialogs map to their application owner. Updates change existing button state without rebuilding the bar. Theme button colors remain the inactive defaults. This state is the future master-CSS customization anchor; CSS parsing is still deferred.

The window-focus fixture additionally checks repeated focus preserves the selected text range, focused DOM element, focus/lifecycle events and Android stacking order. New APK runtime acceptance remains pending.

The permanent filled and floating secondary demo pages also subscribe to genuine `webContents` `context-menu` events. Each owns its own Electron Menu with editing roles, checkbox and nested demo actions. Selection requests omit explicit coordinates to preserve selection-aware placement; other requests use Chromium's event coordinates and frame. The owner page's IPC readout records originating window IDs and demo actions. This provides a manual selection/focus exercise across application windows without adding a public API.


Selection-focus follow-up: the user reported missing primary-window handles with two application windows, reproduced with scrcpy already off. Live DOM retained selected text while the owner reported native window focus false and the context PopupWindow was focusable. Upstream AW PopupTouchHandleDrawable requires container window focus to display handles. Touch-opened selection-anchored menus now avoid taking native focus; ordinary menus and keyboard-opened panes keep it for navigation. New `popupFocusable` diagnostics expose this distinction. The replacement APK still requires physical handle/menu acceptance.


### Demo mobile viewport controls

The owner and secondary application pages include an independent **Pinch zoom: locked/unlocked** button, initially locked. It toggles standard viewport minimum/maximum scale and `user-scalable` restrictions plus `touch-action: pan-x pan-y`; unlocking restores the ordinary viewport and gesture policy. This is app-authored web behavior, separate from the existing page-size demo and Electron zoom APIs. Window resizing still changes the responsive viewport; Android accessibility magnification is unaffected. Physical Chromium gesture acceptance remains required on the installed APK.

Floating application chrome draws a thin outline using dark gray (#303030) in dark mode and light gray (#d0d0d0) in light mode, distinguishing its edge in both light and dark mode. Filled windows omit this outline. Future master CSS can supply appearance overrides through the planned resolver.

The floating outline color and width are intended to be controlled by the future master CSS native-surface styling resolver, with these theme-dependent defaults. No new CSS parser or public styling API is introduced by this demo adjustment.


Final focus acceptance on the subtle-outline APK (`6394106f…`): user extensive physical testing accepted the current changes. All six fresh fixtures passed: window-mode, window-shell-state, native-menu, browser-dialog, menu-icons and updated window-focus. Repeated active focus retained DOM selection/element and native stacking order without extra focus/lifecycle events. Modal owner-focus restriction, hidden focus, cross-window editing/IPC and frame/document retention passed. Guarded cleanup restored the permanent owner demo and verified real IPC plus initial pinch-lock state. Physical selection handles, pinch gestures, visual styling and tap activation are user-reported acceptance, not automated touch tests. Full evidence: `evidence/m4-focus-coordination-runtime.json`.

### Configuration and keyboard qualification

The unchanged installed `6394106f…` APK passed a focused two-window qualification using `spec/fixtures/electromux/window-retention-app`. Floating bounds/order survived configuration replacement; minimized floating and tiled windows retained state across recreation and restored correctly. Lower-half tiling preserved exact bounds across light/dark recreation. All snapshots retained actual window/WebContents/main-frame identity, document nonce, Unicode text and real IPC.

The user physically tiled/untiled and opened/dismissed the keyboard. Tiled bounds recomputed into the remaining workspace and returned exactly after dismissal; dragging away restored the original floating dimensions. The original retention run also recorded a free-floating window staying at its keyboard-clamped position after dismissal. The workspace now keeps its requested position separate from its visible bounds. When the keyboard closes, a free-floating window returns to that position as far as the available workspace allows. A deliberate drag, resize, or programmatic bounds change establishes a new position. Typing and tapping the resize grip without moving it preserve the requested position.

The permanent demo and original application package were restored, system night mode returned to its original dark setting, and genuine demo IPC was verified. No runtime rebuild or implementation changes were needed. Full state comparisons and acceptance limits: `evidence/m4-window-retention-runtime.json`. Scope remains a single portrait Pixel/Android 17 and the tested IME. Broader detach/service/process-death work belongs to M4L.

### Taskbar activation versus background tap activation

A user-reported three-window case exposed a separate activation conflict: switching between the two secondary windows through the taskbar could immediately raise the main window. Each secondary retained independent WebContents and native Dialog resources; no overlap exclusion exists. The native capture showed the main window interposed between the two secondary tiles.

The taskbar click runs inside its containing Dialog's touch dispatch. After the button focused its target, generic short-tap activation could queue a raise for that containing window. Taskbar hit regions now bypass generic activation. Generic activation also records the stack sequence before dispatch and checks it again after delivery and before executing a queued raise, preserving any explicit window action that changed the order. The permanent demo's private inspection reply includes both secondary states for this case.

The prior configuration/IME acceptance remains evidence for that APK and scope; taskbar switching is a distinct physical input path. Replacement build/device acceptance is recorded separately in `evidence/m4-taskbar-focus-build.json`.

### Inactive editor caret

Independent Android Dialog windows retain their locally focused child View. The host previously forwarded `onFocusChanged` to AwContents but omitted `onWindowFocusChanged`; renderer input focus could therefore remain active in an inactive window. ChromiumView now forwards the native window-focus event to AwContents and updates WebContents input focus from `hasFocus() && hasWindowFocus()`, including after local view-focus changes. It leaves the Android child focus and DOM editor/selection intact, allowing the same insertion position to resume on activation. No page CSS or scripted `blur()` is used.

The focus fixture now checks active/inactive `document.hasFocus()` and editor/selection retention across switching as well as repeated active focus. Build/device qualification for this correction is separate from the earlier API results; visible caret blinking and selection-menu/IME interactions require device acceptance.

### Focus is not an animation lifetime boundary

The user observed visible thrashing while switching two presented windows. Focus reorder suppressed window animations only around `Dialog.dismiss()/show()` and immediately restored them, racing Android's asynchronous window attachment/first draw. Application Dialogs also retained implicit platform animation styles, as confirmed by the pre-fix window dump.

Application surfaces now keep native `windowAnimations=0` from configuration through attachment/reordering. Explicit non-system entrance effects use the existing live presentation animator only on first logical presentation; restoring or focusing an existing application window does not replay entry. System-default application surfaces have no implicit platform transition. Existing explicit close-image animations remain owned by logical destruction. Dialog-role first-presentation behavior remains unchanged. Focus reorders leave the native animation style disabled instead of restoring it in `finally`.

Private state exposes `everPresented` and `windowAnimations`; the updated focus fixture asserts zero native animation style after reorder. This is structural validation, not proof of visually smooth switching. New APK caret, menu, keyboard, animation and regression acceptance remains pending until tested.

## Persistent application workspace (candidate, device qualification pending)

Independent application windows now occupy persistent child containers in one
Activity workspace. Raising a window changes child order and renderer activation;
it does not dismiss/show an Android Dialog or reparent the live Chromium view.
The existing Electron objects, IPC, geometry, tile/free bounds and shell controls
continue to own application behavior. Dialog-role and owned/modal windows retain
the existing Dialog presenter. The application's unshown Dialog currently retains
only themed context and geometry attributes; it is not attached to WindowManager.

Workspace Chromium views use a TextureView-backed EGL surface with the existing
AW draw_fn/render thread/context. Browser pixels and Android chrome therefore
participate in the same View composition/order. SurfaceControl video overlays are
disabled for this path through the existing null-overlay-surface draw_fn behavior;
ordinary media must be composited by Chromium. Protected media, video behavior,
GPU cost, Vulkan, accessibility and IME behavior need new qualification; previous
SurfaceView results do not establish those properties for this candidate.

Activity configuration replacement still adopts the existing AwContents into a
new Java view/container. Hide/minimize and actual destruction remain distinct from
focus. Renderer recovery rebuilds the affected container; ordinary focus does not.
Logical activation gates renderer window focus independently of the shared Android
window. Back is routed through the existing cancellable Electron close callback.
Closing effects retain only inert pixels after logical teardown.

The focus fixture now creates two independent application windows and checks
workspace surface creation/destruction counters across repeated focus transfers,
alongside window/frame/DOM identity, focus events, editing, IPC, selection retention,
hidden focus and modal ownership. These new assertions are not yet device-tested.
Required acceptance: overlapping floating windows with no disappearing frame;
selection/caret/context menus; taskbar switching; drag/resize/fill/tile/minimize;
IME/Back; six existing dialogs; theme recreation and renderer recovery. Installation
is followed by user review before device tests, per the existing workflow.

First device startup found two independent blockers: the reinstalled package lacked
its externally deployed `resources/app`, selecting diagnostic Node mode instead of
Electron app bootstrap; restoring the unchanged session-bootstrap fixture enabled
the demo. The workspace then had a 0x0 Chromium viewport despite cached 1008x2003
window bounds: geometry was cached before the workspace frame existed. `position()`
now compares/applies the actual workspace layout independently of the cached Dialog
attributes. The failed APK and pre-fix screenshot are preserved externally.

Workspace tiling follow-up: user accepted the visible workspace behavior but found
that small movements canceled an armed tiling preview. Global layout now invalidates
the preview only when the Activity's visible screen area changes, not when a child
window moves. The 8dp pressure threshold starts the 300ms dwell; once a candidate is
armed, continued contact with that same top/bottom edge retains it. Pulling away
cancels it. IME/inset/configuration changes still invalidate preview geometry.
Physical acceptance of this follow-up is pending.

Floating workspace lifetime effects now default to a 180ms fade/scale from 96% to
100% on first presentation, and a 140ms fade/scale back to 96% on actual close.
These apply to host-default (`system`) floating presentations; explicit animation
or `none` hints retain authority. Filled windows remain immediate by default.
Focus, geometry changes and subsequent show/restore do not replay the entrance.
The native frame supplies the entrance transform, including chrome. Close captures
native chrome plus the texture buffer into inert pixels before tearing down the
live contents; unavailable captures fall back to immediate close. System-disabled
animations win. Existing explicit timing behavior remains in effect.

Future hints/master CSS will control this policy and its parameters; see PLAN's
floating lifetime transition section. Build/device acceptance is tracked separately;
this is not evidence of visible animation acceptance.

## Workspace regression qualification

The corrected workspace-selection APK passed all six Android suites: window-focus,
window-mode, window-shell-state, native-menu, browser-dialog and menu-icons. The
focus test confirms unchanged window/WebContents/frame/DOM and rendering-surface
lifetimes while switching independent windows, correct renderer activation, editor
selection retention, active-focus no-op behavior, hidden focus and modal ownership.

The initial run found selection collapse on workspace deactivation (2..8 became
8..8), reproduced on the same APK. The host now requests Chromium's existing
`setPreserveSelectionOnNextLossOfFocus(true)` before forwarding the deactivated
workspace view's focus loss. Chromium still hides selection UI and handles IME
focus; the document's selection remains intact. The original assertion was retained.

Four light/dark Activity recreations, including a minimized-window recreation and
restore, passed with unchanged Electron/WebContents/frame/document/text/IPC state
and restored bounds. Original application files were hash-verified after guarded
fixture cleanup, dark mode restored, and the normal demo reopened with a nonzero
viewport and working IPC. Evidence: workspace regression.
These checks do not add media/Vulkan/performance, process-death, physical keyboard/
IME or forced renderer-recovery qualification. Gesture/animation appearance remains
separate from API assertions.

### Taskbar while the keyboard is open

A docked input method switches the normal multiwindow taskbar into an Activity
overlay. The workspace releases the tiled strip's space immediately. After a
brief entrance into overlay mode, the bar slides down to a centered 48 × 4 DIP
handle above the keyboard. An upward swipe from its touch target reveals the
same window buttons; tapping the handle leaves it collapsed. The revealed bar
collapses three seconds after the last taskbar interaction. Keyboard dismissal
restores the normal tiled layout. A disabled or unnecessary taskbar has no
handle. Modal input ownership takes priority over the overlay.

### Rounded floating windows with child views

The outer frame supplies one rounded rectangle to the owner and each embedded Chromium surface, translated into that surface’s local coordinates at layout. A child that reaches a window corner is clipped along the same arc as the owner. A child entirely inside the frame keeps square corners. Moving or resizing a pane updates the clip, removing a pane clears it, and maximizing the window removes the floating-frame mask. The GLES path skips the mask draw for interior panes. [Pixel regression fixture](../../spec/fixtures/electromux/floating-pane-corners-app/README.md)
