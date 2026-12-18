# Android window focus APIs

Source/build implementation of standard BaseWindow/BrowserWindow.focus() and
webContents.isDevToolsFocused(), fixing BrowserWindow.getFocusedWindow() queries
that previously hit a missing method on unfocused windows. Bounded Android runtime
qualification passes. No new public API or presentation hint is introduced.

## Ownership and native behavior

focus() requests Android presentation focus for a visible, live surface in the
resumed host Activity. Hidden windows remain hidden, matching the pinned Linux
NativeWindowViews::Focus behavior. The operation does not claim background Activity
activation, renderer replacement or a new logical window.

The current presentation is a Dialog window. To raise it, the host dismisses and
shows the same native Dialog with its destruction listener temporarily removed
and window animations disabled for that reorder. Its existing ChromiumView,
AwContents, WebContents, frame and Electron identities remain owned as before.
This reattaches the native view; it is not a renderer navigation or Electron
hide/show/close. The show order is updated for later Activity restoration.
See Android's [Dialog lifecycle and focus callbacks](https://developer.android.com/reference/android/app/Dialog).

Actual onWindowFocusChanged notifications remain the authority for isFocused and
Electron focus/blur events; calling focus does not fabricate successful focus.
Existing queued native event delivery remains. Active native dialog requests or
the older private confirmation prevent focus stealing. Requests targeting an
owner with a visible modal descendant raise the latest visible modal descendant
instead, preserving existing Android modal input ownership.

Native context-menu presentation, dragging and in-progress entrance are retired
before reorder. The window remains logically visible. Existing geometry, rounding,
menu/title content and DOM are retained. Device checks confirm frame/DOM identity;
frame-by-frame reattachment appearance and IME behavior remain unqualified.

Android has no InspectableWebContents/DevTools window. isDevToolsFocused returns
false, matching upstream's absent-inspector result. The original JavaScript
BrowserWindow.getFocusedWindow implementation can therefore query all windows
without throwing. No DevTools implementation is implied.

## Verification boundary

Native compile/link/package and Java/ErrorProne pass. Same ordinary
[fixture](../../spec/fixtures/electromux/window-focus-app/README.md) passes on stock
Electron 45.2.3 for focus transfers/query/events, globally targeted Select All,
preload IPC, frame/DOM retention, hidden-focus no-op and focus after modal closure.
Bare Xvfb permits a modal owner to take focus; that diagnostic is recorded rather
than treated as a cross-platform modal assertion. Android retains its modal policy.

Build evidence records the candidate APK.
Runtime evidence records the installed
APK passing the same focus/query/event/editing/IPC/identity checks, hidden no-op,
Android modal protection and owner focus after modal close. Reordering emits no
Electron hide/show/closed events.

Regressions pass for menus, native/browser dialogs, prompt rejection, all six
presentation demos, TE2 picker selection/cancel, light/dark configuration with
retained identities/DOM and menu completion, Node CLI/NAPI/fork/fuses/filesystem/ASAR,
and cold startup plus three warm reopens. Original app staging is restored.
Prior physical menu-tap acceptance remains valid.

Independent native-dialog focus-stealing protection, forced renderer loss, process
death, exhaustive modal chains and physical IME/reattachment visuals remain outside
this run. No runtime edits were needed during qualification.
