# Android beforeunload compatibility

Implemented and qualified on the ARM64 Termux APK; bounded checks pass on
the Pixel and stock Electron 45.2.3.

## Contract

Managed BrowserWindow.close() dispatches the existing renderer beforeunload
handler after the main-process close event has had the opportunity to cancel.
Returning false or an empty string vetoes closing. The original Electron
will-prevent-unload event allows main to override that veto with preventDefault().
Returning undefined allows closing. Repeated vetoes leave the window usable.
BrowserWindow.destroy() bypasses these cancellable events as upstream does.

Android system Back already routes through NativeWindow.close(); it therefore
uses the same dispatch. Physical Back veto and main override passed.
This does not change Activity terminal destruction, app.quit behavior, or the
planned runtime/presentation ownership split.

## Implementation boundary

AW remains the WebContents delegate and owner. Optional dependency patch hooks
forward beforeunload dialog policy, beforeunload completion, and accepted close
only for genuine live managed Electron windows. Ordinary AW keeps its existing
behavior. No second event loop or JavaScript Electron facade is introduced.

NotifyUserActivation, BeforeUnloadFired and RunBeforeUnloadDialog share the
existing upstream implementation bodies with desktop. Android callbacks enter
the browser Node/V8 context. Accepted close emits the existing WebContents close
event and uses the native owner's direct close path; AW still owns destruction.
The owner is weakly retained across application callbacks.

Browser-initiated navigation tracks the pending unload URL as upstream does,
so an activated navigation veto reports ERR_ABORTED through loadURL's existing
promise machinery. Main can override the veto to allow the navigation.

## Qualification

- [Ordinary API fixture](../../spec/fixtures/electromux/beforeunload-app/README.md):
  unchanged source on stock Electron 45.2.3 and Android; real DOM handlers and
  original events, including repeated close, cancellation, destroy, navigation.
- [Physical Back fixture](../../spec/fixtures/electromux/beforeunload-back-app/README.md):
  first Back vetoes, page button sends real IPC, second Back permits closing.
- Baseline Android APK closes despite the renderer veto, demonstrating the gap.
- Stock Electron 45.2.3 passes all six automated fixture groups, including
  navigation rejection and override. The navigation fixture supplies an explicit
  user gesture and lets cancellation settle before starting another navigation.
- The identical six groups pass on Android. Synchronous message/file, native
  menu, browser-dialog and native-dialog regression suites also pass.
- Physical Back: user confirmed initial veto, Allow via real IPC, then accepted
  close. The result records two attempts and allowReceived=true.

The first physical fixture opened before the bundled owner and was covered by
it; the same-APK retry reproduced this ordering. The fixture now waits for the
owner and creates a child. The user then pressed Back twice before Allow; the
runtime correctly vetoed both, but an exact-one-attempt fixture guard rejected
the later button. The guard now accepts any prior veto and acknowledges IPC in
the page. Final physical acceptance passed without rebuilding or changing the
runtime. Normal app staging was restored after testing.

Build record and
comparison record.

App.quit cancellation and ordering are now covered separately in
[Android app quit](ANDROID_APP_QUIT.md). Subframes, renderer-loss during dispatch, and general
Activity/process loss are not qualified by these bounded tests.
