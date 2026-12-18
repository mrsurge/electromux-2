# Android WebView renderer extension

The opt-in Node/UI/context host now uses an Electron-owned native entry point
that installs a subclass of Chromium's AwMainDelegate. Its renderer-client
virtual creates a subclass of AwContentRendererClient. This is an extension of
WebView's renderer, not a replacement renderer or a second JavaScript engine.

## Ownership and startup

`shell/android/renderer_entry_point.cc` retains the process-type handling from
upstream webview_entry_point.cc. For WebView browser/child initialization it runs
content::android::OnJNIOnLoadInit and installs HostMainDelegate, matching the
upstream WebView JNI helper except for the derived delegate type. Nonembedded
initialization and invalid process-type handling retain the original behavior.

AwMainDelegate's CreateContentRendererClient virtual is private, but C++ permits
an override in a subclass. Its renderer-client member is only used by that
factory in the pinned source. The derived delegate owns its renderer client and
inherits browser/GPU clients, feature initialization and all other AW behavior.
The renderer-client factory extension itself needs no Chromium patch or
dependency revision change. The later browser IPC hook is a separate patch.

The renderer subclass always calls the original AW RenderThreadStarted,
RenderFrameCreated and RunScriptsAtDocumentStart implementations. AW therefore
retains its content settings, render-frame/metrics/printing observers and document
script processing. Lifecycle logging records frame identity before AW
document-start processing can detach the frame. Subsequent gates add the real
ElectronFrame receiver and the test-only native IPC client described below;
no page API is injected.

## Build boundary

The separate host_renderer_client source set is selected only when Node,
UI-thread Node and the context bridge are all enabled. It is distinct from the
browser's Node/UI source set. Other profiles keep upstream webview_entry_point;
the no-Node graph was regenerated and checked for that selection.

`electromux_enable_renderer_probe` defaults false. The development
android_node_host.gn profile enables it for native lifecycle evidence; it can be
overridden false without disabling the renderer extension. The probe logs native
renderer PID at thread start, and PID/local frame token at frame creation and
document start. It also enables the fixed, URL-marked native IPC acceptance
probe described in [the browser IPC gate](ANDROID_PRELOAD_IPC.md). It exposes no
page API and initializes no Node VM inside the renderer.

## Acceptance boundary

`renderer-client-app` uses ordinary Electron BrowserWindow/default Session and
native WebFrameMain metadata, with normal page JavaScript in main and child
frames. It passes on official Electron45.2.3 Linux as a functional baseline.
Android's host probe additionally matches each exact frame token and renderer PID
to native renderer callbacks, then checks that an isolated replacement renderer
after the controlled crash also runs the extension. Browser/Node identity and
ordinary app continuity are checked through Activity/reference-renderer recovery.
Fixture windows close before recovery; logical window restoration is not claimed.

This establishes the real renderer insertion point. The subsequent
[ElectronFrame gate](ANDROID_ELECTRON_FRAME.md) now instantiates the real
ElectronApiServiceImpl associated-frame subset and verifies script requests and
results. The [browser IPC backend](ANDROID_PRELOAD_IPC.md) now verifies the
original exact-frame receiver/dispatcher using native Mojo requests.
The [sandboxed preload gate](ANDROID_SANDBOXED_PRELOAD.md) now composes the
original frame observer, startup delivery, isolated preload/contextBridge and
ipcRenderer JavaScript with retained AW behavior. Original browser sends/replies now pass the
[public message gate](ANDROID_BROWSER_MESSAGES.md); managed renderer loss now passes
the [identity/reload gate](ANDROID_WINDOW_RECOVERY.md). Configuration Activity
recreation retains live documents in the [retention gate](ANDROID_ACTIVITY_RETENTION.md).
RendererClientBase
uses its own registered instance pointer, so composition must preserve that
lifetime; do not cast the active AW content renderer client to RendererClientBase.
Only eligible Electron-created windows/documents may receive capabilities;
reference-page observation and default-profile membership are not authorization.

The final Pixel run uses browser PID3220 and verifies a fresh renderer PID3853
after recovery. Managed WebContents initialization regression PID4463, CLI/N-API/
fork/fuses and restored ordinary-app recovery PID5107 pass. Original manifest
bytes are restored, exact owned fixture files removed, and CLI launcher refreshed.
Normal build, renderer header checks and no-Node graph selection pass. The APK
contains ARM64 only and its packaged native hash matches the built DSO.
The modified desktop binary, no-Node runtime and ASAR were not retested here.
Structured evidence.
