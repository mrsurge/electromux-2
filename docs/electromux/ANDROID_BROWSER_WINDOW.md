# Android BrowserWindow core

The public BrowserWindow module now loads the real Android
`electron::api::BrowserWindow` binding, derived from the existing Android
BaseWindow backend. Its original JavaScript `_init` and forwarding methods remain
unchanged, establishing the immutable ID, browser-window-created event and
WebContents subscriptions. Managed windows now run the original WebContents JS
initializer and shared native InitializeJS before browser-window-created; normal
WebContents setup installs the shared loadFile helper and navigation history.

## Ownership and navigation

Each window has its own AW-created WebContents and borrowed native Electron
WebContents wrapper. AW retains native ownership and its delegate. The wrapper
stores a weak native-window link, reports its actual window type and returns the
same BrowserWindow through `getOwnerBrowserWindow()` and
`BrowserWindow.fromWebContents()`. All windows currently share the real default
persistent Session/profile.

BaseWindow's factory and wrapper initialization are separated so BrowserWindow
can attach WebContents before the original JavaScript `_init` runs. Constructor
initialization errors request forced resource cleanup rather than leaving a
self-retained window behind. Existing BaseWindow ID tracking, close cancellation,
owner cleanup and Activity lifecycle apply to BrowserWindow too.

`loadURL()` uses the existing Android AW navigation entry and Electron's original
`LoadURLPromises` implementation. Real content observers drive promise settlement,
same-document completion and loading/DOM-ready/finish/failure notifications. Frame
finish notifications use the actual native frame/process IDs. Native callbacks
enter the stored Node context. Pending loads are rejected during destruction;
attempts to navigate inside renderer teardown are rejected. Observing an arbitrary
reference-page WebContents does not grant it window ownership or renderer APIs.

## Current subset and limits

The subset supports construction after App/Activity readiness, inherited window
identity/show/hide/close/destroy/parent APIs, `webContents`, `getURL()`, `loadURL()`,
`loadFile()` for unpacked local pages,
native title/Session/type/owner getters and original static window lookups.
Only empty/default loadURL options are implemented; nonempty options reject with
ERR_NOT_IMPLEMENTED. Window geometry/presentation retains the earlier limited
Android surface mapping.

Supported webPreferences are the secure defaults `sandbox:true`,
`contextIsolation:true`, `nodeIntegration:false`, and an absolute `preload` path.
Other keys/values reject before allocating a window. The original isolated
sandboxed preload/contextBridge/ipcRenderer path now runs on AW; ordinary page
globals retain no Node privileges. [Current preload contract](ANDROID_SANDBOXED_PRELOAD.md).

Normal WebContents JS `_init` and web-contents-created ordering now pass for
managed windows, alongside native frame metadata/lifetime and frame events.
The original WebContents executeJavaScript APIs now use the real associated
ElectronFrame service for owned main frames, including isolated-world execution
and lifetime-safe replies. Genuine sandboxed preload send/invoke now pass;
original browser sends and replies now pass the
[public message gate](ANDROID_BROWSER_MESSAGES.md).
[Frame control boundary](ANDROID_ELECTRON_FRAME.md).
View/WebContentsView composition, the
remaining navigation/window options, renderer custom-protocol/ASAR URL routing,
focus APIs, renderer beforeunload and
App window-all-closed/graceful quit are also pending. Forced destroy completion
remains asynchronous with AW. Full Android parent/modality policy and logical
process-death restoration remain pending. Configuration Activity recreation now
passes the [live-document retention gate](ANDROID_ACTIVITY_RETENTION.md). Managed
renderer-loss replacement and reload pass the [recovery gate](ANDROID_WINDOW_RECOVERY.md).

The unchanged dialog-app fixture now passes real preload/contextBridge and
frame-associated Electron Mojo IPC on Android, with visible separate windows
and user-confirmed controls/animation. The broader pending services above are
not covered by that minimal app gate.

## Diagnostic

`spec/fixtures/electromux/browser-window-probe.cjs` uses public BrowserWindow,
BaseWindow, App and Session APIs. Stage it alongside the unchanged ordinary main
through a temporary entry requiring both, then run:

```bash
python3 script/electromux/context_ownership_probe.py \
  --serial 192.0.2.10:5555 --browser-window-test \
  --output /path/outside/repo/browser-window-device
```

It checks the original `_init` effects, identity/owner/Session, distinct native
contents, actual page JavaScript/title, load promises, invalid URLs, same-document
navigation, unsupported options and destruction during a pending HTTP response.
It also checks close veto/force paths, dropped-reference GC retention, exactly-once
window/content destruction and Activity replacement followed by a fresh loaded
window. The host runner recovers the reference renderer while preserving the
browser/Node environment. It uses no touch/scroll automation. Restore the original
manifest and remove only the owned temporary entry/probe files afterwards.

## Acceptance

Pixel browser PID8670 passes the public fixture, with exactly-once window/content
destruction for all eight windows, original JS initializer effects, distinct native
contents/shared Session and real page JavaScript. Activity replacement creates a
fresh usable loaded window; reference-renderer recovery retains browser/Node/profile.
BaseWindow regression PID4974 and ordinary-app recovery PID9348 pass after restoring
the original manifest and removing owned test entries. CLI/NAPI/fork/fuses and ASAR
pass on the installed APK after launcher refresh. Build, Android header checks and
desktop GN generation pass; no modified desktop binary or no-Node runtime retest.
Structured evidence.

The subsequent shared loadFile gate passes local HTML and relative JS/CSS/image
resources on Android and official Electron45.2.3 Linux. See
[navigation and remaining initialization gates](ANDROID_WEB_CONTENTS_INITIALIZATION.md)
and file-loading evidence.
