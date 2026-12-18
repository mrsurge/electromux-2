# Android native menu bar — first implementation gate

Context-menu source implementation now reuses this presenter/model infrastructure:
[Menu.popup contract and bounded qualification](ANDROID_CONTEXT_MENUS.md).
Earlier scope/gaps below describe the menu-bar gate.

## Scope and acceptance boundary

The source implements a basic native horizontal menu bar with native popup
submenus. It uses the original Electron Menu, MenuItem, template ordering,
ElectronMenuModel, radio grouping and click activation. It is not a JavaScript
facade. The Android presenter receives snapshots and returns selections; Node
and the native Electron objects retain application behavior and state.

The ARM64 build and local checks are
recorded separately from device acceptance.
The user accepted the appearance and authorized device tests. The same model
fixture passes Android and stock Electron45.2.3. Physical native actions, radio
selection, label/visibility mutation, disabled items and hide/restore pass. Title
independence, light/dark Activity recreation, cold start plus three warm reopens,
all six dialogs, TE2 picker and CLI/NAPI/fork/fuse/filesystem regressions pass on
the installed APK. See runtime evidence.
Explicit-owner editing-role callbacks now pass the same Android/stock fixture;
see the [coverage audit](FALLBACK_COMPATIBILITY_AUDIT.md). User live validation
already covers menu taps and resulting IPC readouts. Dedicated stale-command
and renderer replacement checks remain separate qualification gaps.

## Original model and native attachment

`electron_browser_menu` exports the actual Menu and MenuItem constructors through
the existing Electron module loaders. Shared sources own buildFromTemplate,
ordering, IDs, item properties, submenus, checkbox/radio behavior and callbacks.
The original App::OnWillFinishLaunching body is shared with desktop: default
application-menu installation precedes will-finish-launching, and an app's
explicit application menu or null setting remains authoritative.

Android BaseWindow exposes the existing setMenu, removeMenu,
setMenuBarVisibility and isMenuBarVisible APIs. Menu.setApplicationMenu updates
existing live windows; new windows inherit the current application menu. Per-window
menu attachment pins the actual Menu, and removing/closing the window releases
that registration. Menu visibility preference survives replacement/removal of its
model. Menu rows are independent of the title label and its visibility.

The demo uses its own per-window Menu without overwriting the user's application
menu. File/Edit/View/Help exercise normal actions, nested submenus, disabled and
hidden entries, checkbox/radio items, property mutation and title/menu visibility.
Normal main-process handlers publish results through the existing isolated owner
preload and real Electron IPC. Page checkboxes restore a hidden menu and stay in
sync with native menu actions. The six custom dialogs and TE2 picker explicitly
remove inherited menus before showing, preserving their existing content geometry.
The protected first popup effects/hints remain unchanged.

## Presentation, updates and command lifetime

NativeMenuBar borrows model JSON and plain callback IDs; it owns no Chromium,
Node, WebContents or Electron command implementation. Its native horizontal row
and popup hierarchy follow the host light/dark theme. Separators use Android
menu groups/dividers; checkbox/radio presentation reads actual model state.
Mnemonic markers are removed from displayed labels. Hardware accelerator
registration/dispatch was added after this initial gate; see
[the qualified keyboard path](ANDROID_MENU_ACCELERATORS.md).

Property setters and insertion queue a coalesced Android presentation refresh.
Unchanged snapshots do not rebuild the bar. A changed snapshot, menu replacement
or hiding the bar dismisses any open popup and retires its old input. Reopening
reflects the current model. Keeping a popup open while live-changing its structure
is not promised in this gate.

Each window registration uses a weak actual BaseWindow, a pinned Menu and a
revision. Each popup has a distinct session pin and a command path. Main-thread
selection delivery checks the live/current registration, revision, native surface,
visibility, parent path and current enabled/visible item state before calling
original MenuItem::Activate with the actual owning window. Retired windows,
replaced/hidden menus, foreign paths and stale view callbacks cannot select a new
window's command. Close callbacks are delivered once, while the model remains
pinned; delivery is posted out of the Android popup callback stack. Renderer
reference/metadata views do not become Electron frame capabilities.

Configuration adoption and physical renderer replacement reconstruct the native
bar from retained menu data. The current-bar instance check rejects callbacks
from the retired Android view. Title visibility updates change only the title
label; they do not reparent the Chromium content or remove the menu row.
Activity configuration adoption and warm reopening pass; forced renderer replacement
and stale callback rejection still require dedicated runtime qualification.

## Supported roles and explicit gaps

The shared original role registry/labels/default submenu construction are retained.
The Android execution adapter enables ordinary cancellable close, reload/force
reload and browser editing commands (undo/redo/cut/copy/paste/plain paste/delete/
select-all) on an actual owned BrowserWindow. It does not cast AwBrowserContext to
ElectronBrowserContext. Unsupported desktop actions are disabled in the presenter;
full app quit, minimize/fullscreen, zoom, DevTools and spellchecker role completion
are not claimed. Existing application/lifecycle gaps remain independent of menus.

Public context-menu Menu.popup and custom menu highlight colors explicitly throw
on Android for this gate. Menu.closePopup has no public context popup to close.
Accelerators, macOS-specific features, header/palette items, exhaustive
nested submenu show/close event timing and nested default-radio initialization
are not qualified; header/palette rows are disabled. Standard top-level popup
show/close uses the original model events. Serialization is bounded to32 submenu
levels and1024 entries; graphs beyond that scope are not supported by this gate.
This is not a completed general browser-dropdown/context-menu or hinted/web-menu
provider implementation. Those remain in PLAN M4.

## Reproducible model fixture

`spec/fixtures/electromux/native-menu-app` is an ordinary Electron application.
It verifies actual model types, nested lookup, state, original internal activation
and radio preparation, mutable object identity, append/template ordering,
application/per-window menu attachment, visibility, removal and validation. Its
private activation hooks are test instrumentation, not replacement app APIs.

The same fixture passes stock Electron45.2.3 on Linux. Run it unchanged in an
isolated Android fixture session after the user authorizes device tests; do not
replace or modify the installed user's application source. Native selection,
callback owning-window identity, stale input, theme, title independence and
lifetime regressions remain separate device checks.


## Space-aware cascading presentation

The presenter now uses public native PopupWindow/scrolling View panes rather
than PopupMenu's screen-size choice of cascading/replacement behavior. Submenus
open to the right of their parent row when their measured width fits, otherwise
to the left. Their vertical bounds are clamped to the visible display area.
When neither side fits, a compact overlapping pane provides a Back row. System
Back also dismisses a focused child pane while leaving its parent available.

All panes share the original prepared Electron session and complete command
path. Leaf selection still calls the original native select bridge before closing
the stack. Changed models, detachment or root dismissal close all panes and retire
the root session once. Disabled/visible/checkbox/radio state comes from the same
borrowed snapshot; native check indicators retain system theme styling. No
Chromium/Node/native command implementation changes are made.

This follow-up uses the user-requested bounded acceptance: build/package checks,
physical side-by-side submenu appearance and actual IPC readout. Exhaustive
popup lifetime, small-screen fallback, deep nesting, keyboard and accessibility
qualification remain separate work; no broad lifecycle suite is implied.


Pane widths measure individual rows unconstrained before applying the shared
column width: widest visible row plus16dp side padding and an extra10dp
check/radio gap, bounded by available space/280dp maximum and64dp touch floor.
The initial over-wide measurement is preserved in external width-before capture.
The user accepted the final widths, cascade and IPC behavior and requested
commit. Build and
bounded acceptance distinguish
physical user acceptance from unqualified lifecycle/edge cases.

Standard menu icons are qualified separately: [contract and acceptance](ANDROID_MENU_ICONS.md).

Keyboard accelerator implementation and its bounded Android acceptance are tracked
in [ANDROID_MENU_ACCELERATORS.md](ANDROID_MENU_ACCELERATORS.md).

Native popup directional navigation and bounded focus/activation checks are
covered in [ANDROID_MENU_NAVIGATION.md](ANDROID_MENU_NAVIGATION.md).
