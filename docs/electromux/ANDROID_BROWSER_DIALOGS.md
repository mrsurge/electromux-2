# Renderer alert/confirm compatibility on Android

Implemented, packaged and installed; user physically tested the demo and reports
that it all works. Dedicated policy/lifetime/theme qualification remains pending. No styling protocol, JSONC resolver or class/ID transport is added.
Catalog targets are `browser.alert` and `browser.confirm`, presented through the
existing `dialog.message-box` adapter. [Inventory](UI_SURFACE_INVENTORY.md).

## Routing and original Electron policy

AW remains the native WebContents delegate. The optional Chromium patch
`feat_android_webview_optional_javascript_dialog_adapter.patch` adds a process-life
resolver to AwJavaScriptDialogManager for ordinary JS dialogs and cancellation.
No registered resolver or null resolution retains AW behavior. Before-unload
continues through the existing AW path, not the new adapter.

Electron resolves the adapter only for a live actual managed window wrapper.
RunJavaScriptDialog additionally checks initialization, live requesting frame and
the current primary-frame capability. Raw metadata/reference views do not gain
Electron dialog access, and subframes are not enabled by this bounded gate.
The callback enters the stored browser Node context through NodeEntryScope.

Original Electron WebContents::RunJavaScriptDialog and CancelDialogs bodies are
shared with desktop in electron_api_web_contents_dialog.cc. Outside Android-only
guards they are byte-equivalent to the preceding source bodies. The original
web-contents.ts -run-dialog handler remains unchanged: owner lookup, disableDialogs,
safeDialogs per-origin counts/checkbox suppression, AbortController and public
dialog.showMessageBox options/results are retained. No renderer JS alert/confirm
replacement or JS Electron facade is installed.

The Android BrowserWindow constructor now accepts disableDialogs/safeDialogs
booleans and safeDialogsMessage string along with its existing bounded preferences.
getLastWebPreferences returns a snapshot of supported Android settings used by
the original policy; it does not claim all desktop preferences are implemented.
The stored values survive physical renderer rebinding with the logical wrapper.

AW cancellation reaches original -cancel-dialogs handling. Wrapper detach and
renderer-recovery entry also abort outstanding policy dialogs before retiring
frames/identities. Standard message-box token/owner/dismissal handling remains
unchanged. Navigation, owner retirement, configuration cancellation, focus return,
late callbacks and renderer replacement need dedicated Android runtime evidence;
source checks alone do not establish those outcomes.

## Demo and verification boundaries

Permanent Browser alert and Browser confirm buttons are on THE existing
file:///android_asset/index.html beside the dropdown examples. They call ordinary
renderer alert/confirm with Unicode text. After return, the isolated preload sends
the actual result through trusted current-owner/main-frame IPC to a dedicated
readout. The alert's accepted=true means the synchronous call returned; it does
not prove an OK tap if a policy suppressed presentation.

The ordinary fixture spec/fixtures/electromux/browser-dialog-app runs on stock
Electron45.2.3 and is ready for Android. It stubs the public message-box method
only inside the test app, while exercising real renderer calls through the
original JS policy. Stock45.2.3 passes Unicode/options/owner, confirm true/false,
disableDialogs and safeDialogs suppression. This establishes policy behavior,
not native widget appearance or Android routing acceptance.

Native/GN build, JavaScript syntax, normal APK packaging, ARM64-only ABI and
matching Termux signing-certificate checks pass. The optional patch passes isolated
forward replay with exact source comparison and reverse check against the preceding
patched Chromium HEAD. Full-stack replay has not been rerun. Electron's upstream
dependency revisions remain unchanged; patched Chromium child HEAD is recorded
in build evidence.

Android checks pending: physical alert OK, confirm OK/Cancel/Back, Unicode,
post-dismissal keyboard/focus and actual result IPC; light/dark; policy fixture;
navigation/destruction/configuration cancellation and stale callback qualification.
Install then stand by until user authorizes tests. No synthetic touches/scrolls.

## Explicit gaps

Upstream Electron prompt rejection now passes the same API fixture on Android
and stock; see [follow-up qualification](ANDROID_PROMPT_COMPATIBILITY.md). Before-unload remains the existing documented lifecycle gap; HTML file
input still cancels. Sync Electron message/open/save dialogs, subframe dialog
capabilities and universal API parity are not claimed by this slice.


## User acceptance

User physically tested the installed candidate and reports that all demo behavior
works, then authorized commit/push. No additional Android fixture, screenshot,
Cancel/Back case matrix, theme switch or lifecycle regression was run by the agent.
The general acceptance does not claim each pending qualification above was tested.
Accepted APK SHA256:
`00b69fde9650ecd15c57cf5aa997b699aaaf84f7bcb0e7e036f7b0310013ffe4`.
