# Android associated ElectronFrame service

The Android renderer extension now creates the actual ElectronApiServiceImpl for
each AW RenderFrame. This document records the earlier associated-frame-only
gate. The later [sandboxed preload gate](ANDROID_SANDBOXED_PRELOAD.md) now composes
the actual renderer client and original ElectronRenderer receiver as well.
The script request/result behavior and ownership policy below remain in use.

## Original control path

The unchanged WebContents JS wrappers call the native `_executeJavaScript`
method. Shared `electron_api_web_contents_frame.cc` preserves the original
MainFrameRenderer, ExecuteJavaScriptInRenderer and IsLoadingMainFrame bodies.
WebFrameMain opens the actual associated ElectronFrame remote on the frame's
navigation channel. The renderer runs the original ExecuteJavaScript method and
ReplyWithScriptResult callback, using Chromium's WebLocalFrame RequestExecuteScript
and Electron's serializer. The browser runs the original BindPromiseToReply.
No JavaScript, Java WebView messaging, DevTools or external Node transport replaces
this request/result path.

Android adds a native permission check before opening that remote: the wrapper
must represent a live managed BrowserWindow, retain a live native owner, and
address the current primary main frame of its own WebContents. The reference
page and raw observed surfaces do not acquire this capability from their profile
or wrapper identity. WebFrameMain's public per-frame execute/send methods remain
unavailable on Android; no subframe capability is implicitly granted.

Frame swaps/deletion retain the existing token-map updates and remote teardown.
The original drop handler rejects pending replies when the old endpoint goes
away. Browser-side user activation follows the original implementation when the
caller requests it. Ordinary main-world and explicitly requested isolated-world
script execution are supported; these worlds do not contain Node or Electron
preload APIs in this stage.

## Renderer subset and common serialization

Android's ElectronApiServiceImpl exposes the associated frame interface only.
The original associated frame implementations and startup-data cache are retained;
there is no ordinary ElectronRenderer receiver without its real renderer context.
Shared-texture requests return an explicit unsupported-service error. The
browser-side shared-texture/ordinary-message APIs are not enabled by this change.
Desktop retains the full original service code after platform preprocessing.

The original V8 serializer/deserializer, serialized-value converter, NativeImage
serialization dependencies and object-builder helpers are linked. No JSON-only
substitute is used. Android omits the thumbnail binding that has no platform
implementation; no public NativeImage module expansion is claimed here. Existing
AW renderer callbacks and observer ownership continue to run.

## Acceptance boundary

The identical public `electron-frame-app` fixture passes official Electron45.2.3
Linux and Pixel: real execution/results, cyclic objects, BigInt, typed arrays,
Map, a 200000-byte result, awaited promises, promise rejection values, isolated
world separation, user activation, and rejection of replies after navigation or
destruction. The large result checks payload correctness, not a measurement of
copy count or which BigBuffer allocation backend was used. Synchronous thrown
exceptions produce the upstream generic script-failure error; rejected promises
can retain their rejection value. Tests follow the official desktop baseline.

On Android the same fixture also verifies that reference-page execution is denied.
Its rendererIpc=false field means application ipcRenderer/ipcMain transport is
still absent; the browser-to-renderer ElectronFrame control channel is real.
Fixture windows close before the host recovery tests, which verify reference
Activity/renderer replacement and the continuing browser Node environment.
Logical window/frame restoration is not claimed.

Next: actual sandboxed renderer client/context setup, isolated preload and
contextBridge, and the exact-frame browser ElectronApiIPC binder. Reuse or migrate
the current frame-service installation when doing that work rather than create
a duplicate observer/service for a RenderFrame. Only then enable application
messaging and the unchanged BrowserWindow/preload/IPC dialog fixture. Preload and
privileged webPreferences remain rejected until that connection is working.

Final acceptance: official Linux Electron45.2.3 PID1911862 and Pixel PID7257 pass
the fixture; managed initialization regression PID8296 and CLI/N-API/fork/fuses
pass. The ordinary app is restored and recovery passes in the same browser
PID8902. Original manifest bytes are restored, exact owned fixtures removed and
the CLI launcher refreshed. Build, browser/renderer headers, desktop/no-Node GN
generation, syntax/whitespace and original-code comparisons pass. The packaged
ARM64 native library matches the built DSO. Modified desktop binary, no-Node
runtime and ASAR were not retested.
Evidence.

The first ordinary recovery probe lost its marker and timed out while the
replacement page and browser were alive. Chromium CachedStorageArea::SetItem
updates the renderer cache before asynchronous backend Put; reading that cache
was not a write acknowledgement. The harness now uses a unique marker and a
hidden same-origin peer's localStorage event, which arrives through backend
KeyChanged, before triggering the crash. The same APK passes with that barrier.
It also bounds evaluation/recovery waits so failures retain diagnostic results.
This is a test-harness change, not a storage implementation change. DevTools is
used for this external recovery test, never for the application's ElectronFrame
control path.
