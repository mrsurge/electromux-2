# Android browser-to-renderer Electron messages

The opt-in ARM64 Node host now supports original `webContents.send`,
`webFrameMain.send`, `webContents.sendToFrame` (routing ID or process/routing
pair), and `event.reply` for managed BrowserWindow primary frames. The same
ordinary preload fixture passes on official Electron 45.2.3 Linux and the Pixel.
Structured acceptance.

## Shared implementation and authorization

WebContents Send, SendInternal and SendImpl were moved verbatim to
shell/browser/api/electron_api_web_contents_ipc.cc, included in both desktop's
filenames.gni and the Android target. Android exposes these native bindings and
WebFrameMain.send. Original ReadIPCSendArguments, SerializedValue conversion,
DeliverMessage, renderer remote/binding, ElectronApiServiceImpl.Message and
ipc_native.EmitIPCEvent deliver to the original isolated ipcRenderer emitter.
Original JavaScript sendToFrame validates that a global frame ID belongs to the
calling WebContents; original event.reply uses that path. No new JS facade or
message transport was introduced.

Android checks native window ownership, window type, non-closed state and the
exact current primary frame before delivery and connection setup. The frame must
also be live. Frame replacement tears down the old remote; binding stays lazy on
Android. Metadata-only reference views and subframes remain ineligible. A denied
frame send warns using the existing warning path. sendToFrame retains upstream's
boolean lookup semantics; true is not a delivery acknowledgement.

The renderer drops messages when its selected context is empty. An isolated
context without ipcNative/listeners also drops messages through the existing
native dispatch path. Sending never creates a privileged realm.

## Preferences must survive WebView recomputation

Initial tests passed on the first document but timed out after file-to-HTTP
navigation. Temporary native diagnostics showed the new receiver did get the
message, with a valid context, but context_isolation had become false. GetContext
therefore selected the main world, which had no hidden ipcNative object; the
preload itself still ran in its isolated world.

Content/WebView recomputes WebPreferences beyond the initial owner assignment
and ReadyToCommitNavigation. The new optional upstream patch
build_allow_webview_embedder_web_preference_overrides.patch invokes a one-time
embedder hook after AW's normal preference overrides on every recomputation.
The host installs it before browser startup and applies its fixed policy only to
native managed windows: contextIsolation=true, nodeIntegration=false,
nodeIntegrationInSubFrames=false, webviewTag=false. Ordinary WebView remains
unchanged when the hook is absent, and raw reference views are not opted in.
AW still owns its original browser client, feature state and settings defaults.

The patch replays onto the previous Chromium patch HEAD using an isolated index
and produces the exact working checkout tree. Chromium's upstream DEPS pin is
unchanged; this is one more Electron-maintained dependency patch.

## Acceptance and remaining work

The extended spec/fixtures/electromux/preload-ipc-app runs without platform
branches or source rewrites on stock Electron and Android. It checks all four
public send/reply paths across file-to-HTTP and repeated same-origin navigation,
three distinct preload context IDs, cyclic objects/Map/BigInt/typed arrays,
foreign-window frame rejection, missing-channel validation, and safe sends to a
page without any registered preload. Prior preload ordering, isolation, frozen
contextBridge, send/invoke, error propagation and preload-error checks remain.

Transferable-port postMessage and MessageSync are not accepted by this slice.
The subsequent [pending-reply lifetime gate](ANDROID_IPC_LIFETIME.md) now verifies
late invoke results/rejections and pending script calls across navigation and
window destruction, using this same APK.
Subframe preload/IPC, full renderer-context release and pending-message lifetime
coverage and initial constructor about:blank preloads remain pending. Configuration
Activity recreation now retains live documents and pending IPC in the
[retention gate](ANDROID_ACTIVITY_RETENTION.md). Managed renderer-loss identity/reload now passes the
[recovery gate](ANDROID_WINDOW_RECOVERY.md). Desktop source bodies are preserved, but this fork's
modified desktop binary and no-Node Android runtime were not rebuilt/tested.
Current dialog animation remains the platform default; explicit presentationHints
role/placement/animation mapping is still a later slice.
