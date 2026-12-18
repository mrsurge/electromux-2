# Android runtime investigation

Source inspection: 2026-11-06. No Android build, patch application, device run,
or performance experiment was performed in this investigation.

## Goal and acceptance boundary

Load an existing Electron application package without editing its main, preload,
renderer, or dependencies to accommodate Electromux. Exercise it and implement
missing Android support case by case. Record unsupported behavior and required
edits as compatibility gaps. Normal dependency installation is allowed; native
add-ons require Android/ABI-compatible builds and cannot reuse desktop binaries.

Maintain only the Electron fork. Dependencies stay at Electron's pinned upstream
revisions; dependency modifications live in this fork's existing patch system.
Use Chromium's Android WebView embedder, real Electron/Node bindings and Chromium
rendering. Do not substitute a JS Electron facade, Node-over-RPC backend, separate
JS engine, or replacement renderer. Android owns lifecycle and presentation.

## Inspected revisions and workspace

| Source | Revision | Local location |
| --- | --- | --- |
| Electron | v45.2.3 / `d0a18d02058b21ff292e25d5f53f00bd120f2f61` | workspace `src/electron` |
| Chromium | 156.0.8078.80 / `fb096c0011f9d50f0a264a9376420cdea9c421e3` | workspace `src` |
| Electron-managed Node | v24.22.2 / `f7f273a9bb6445f6f7fb6349105e7532972045fb` | `src/third_party/electron_node` |
| V8 | `c9b3cfcab30ace06c21f9b48a0f0a34805e81e9d` | `src/v8` |
| Electromux-1 | main / `b62eb6c25f58fe2223bd3955ae9d46e01f2b7204` | `/path/to/electromux-1` |
| Cefrium source reference | `6fd26c9b45b41b450e1dc29bd04a209e1041556c` | `/path/to/cefrium-reference` |

Workspace: `/path/to/workspace`. Original `/path/to/electromux-2`
is a symlink to `src/electron`. `.gclient` leaves Electron unmanaged, uses its
upstream URL until a fork remote exists, sets Android checkout variables and
`target_os = ['android']`. Dependency sync was launched with
`--no-history --nohooks --noprehooks --jobs=4`; its process is no longer running.
Core checkouts, Android SDK directories and clang are present. The original sync
exit result was not recovered: do not equate this with a verified complete sync
or a build-ready workspace. About 113 GiB was available on this disk at inspection;
measure build-space requirements before beginning a large build.

## 1. Existing patch and build infrastructure

[`DEPS`](../../DEPS) pins Chromium and Node and declares patch, mtime, npm and
toolchain/sysroot hooks. [`patches/config.json`](../../patches/config.json) maps
patch directories to upstream checkouts, including Chromium, V8 and Node.
[`script/apply_all_patches.py`](../../script/apply_all_patches.py) imports patches
through `script/lib/git.py`; missing repositories can be warned about and skipped.
A command returning successfully alone is insufficient evidence that every patch
target existed. See [upstream patch workflow](../development/patches.md).

[`build/args/all.gn`](../../build/args/all.gn#L8) already points Node at Chromium's
BoringSSL and V8 and disables Node-owned V8 platform initialization. Node's
`unofficial.gni:145` defines `libnode` as a source set with dependencies on the
selected V8. This supports a single linked runtime rather than packaging the
nodejs-mobile binary used by Electromux-1. It is not proof that all Node/Chromium
third-party code is deduplicated or that Android compilation works unchanged.

Electron's `BUILD.gn`, `filenames.gni:25` and `shell/browser/native_window.cc:35`
still select desktop platform implementations. Android is a distinct GN/platform
case, not Linux with GTK turned off. A separate opt-in Android target must avoid
pulling desktop Views/Aura, GTK, D-Bus and platform services into the initial APK.
Do not import all desktop Electron args indiscriminately into a WebView build.

## 2. Android WebView initialization and a standalone host

At this Chromium revision:

- `android_webview/lib/webview_jni_onload.cc:13` installs `AwMainDelegate`.
- `android_webview/lib/aw_main_delegate.cc:368` creates `AwContentBrowserClient`.
- `android_webview/browser/aw_content_browser_client.cc:369` creates
  `AwBrowserMainParts`.
- `android_webview/test/shell/.../AwShellApplication.java:22` configures context,
  paths, command line and locale resources.
- `android_webview/test/shell/.../AwShellActivity.java:76` loads the native library;
  its `createAwTestContainerView` constructs `AwBrowserContext` and `AwContents`
  around line 237, then loads a URL.

The concrete build reference is
`//android_webview/test:webview_instrumentation_apk`. Its template in
`android_webview/test/shared.gni:22` packages
`//android_webview/test:libstandalonelibwebviewchromium`, defined at
`android_webview/test/BUILD.gn:236`. This is a direct embedder path with its own
native library. It does not require changing the installed WebView provider.
It includes substantial test support and is **not** a production-minimal APK.

Do not confuse it with `SystemWebViewShell`, which exercises the framework WebView
API and selected provider. Follow the direct Aw shell first for a reference run,
then own the APK, Java host, resources, JNI and child-service manifest under
Electron. Minimize test dependencies once initialization and rendering work.
The exact smallest production target remains an implementation task.

## 3. The central integration conflict

Electron's `shell/app/electron_main_delegate.cc:408` selects Electron content
clients; `shell/browser/electron_browser_client.cc:1090` creates
`ElectronBrowserMainParts`. That class creates the main V8/Node environment in
`PostEarlyInitialization` (`shell/browser/electron_browser_main_parts.cc:297`),
binds Electron APIs and later integrates libuv with Chromium's loop.

WebView owns equivalent clients and main parts. These are alternative embedder
implementations, not two independent libraries whose normal startup can both run
in the same browser process. **Proposed:** keep AW initialization and Android
presentation as the starting owner; extract/reuse Electron initialization and
bindings through explicit Android extension points. Prototype those points before
committing to inheritance or composition. `AwMainDelegate`'s overrides are private,
and widespread AW-specific assumptions make a trivial subclass insufficient.

There is also a browser-context conflict. Electron's session and WebContents APIs
expect `ElectronBrowserContext` (`electron_api_session.cc:1736`,
`electron_api_web_contents.cc:896`), while AW contents uses `AwBrowserContext`
(`android_webview/browser/aw_contents.cc:521`). Do not cast one to the other or
create unrelated WebContents behind the same BrowserWindow. Decide ownership,
profile storage, sessions and factory contracts as part of the first integrated
window. This may require more adaptation than Node startup itself.

Renderer integration is a separate prerequisite. Electron preload, contextBridge
and ipcRenderer depend on native bindings and renderer callbacks, not an Android
`evaluateJavascript` bridge. Inspect `shell/renderer/electron_render_frame_observer.cc`,
`lib/renderer/init.ts:145`, `lib/renderer/api/ipc-renderer.ts:1`, and
`lib/browser/init.ts:59`. Preserve document-start ordering, isolated worlds,
navigation invalidation and existing IPC semantics while composing AW renderer
behavior with Electron's required hooks.

## 4. Cefrium lessons and Electromux-1 baseline

The newly shallow-cloned Cefrium HEAD is newer than Electromux-1's reference pin
`0ccfc227e32acd4e78aa735c696983e65013d13b` / SDK 0.9.0. It is an implementation
reference, not evidence of what that older packaged binary contains.

At reference HEAD, `cefrium_sdk/java/src/com/cefrium/CefriumBrowser.java:3103`
creates `CefWindowAndroid`, an intent tracker, `ContentViewRenderView`, a surface
container and a native browser. It forwards focus and registers native callbacks.
`libcef/browser/native/browser_platform_delegate_native_android.cc` explicitly
has no desktop Views/Aura widget and delegates sizing to Android. These are useful
patterns for input, IME, pickers, dialogs, configuration and surface lifetime.
They do not make those components JavaScript implementations: Electron's JS APIs
must call native Android adapters. Consult Cefrium's per-file licensing before
copying implementation; this investigation copies none of its code.

Electromux-1 main has embedded ARM64 nodejs-mobile via `node::Start`, a dedicated
service process, Binder/private-FD transport, a scoped Electron module facade,
native effect acknowledgements and an unrelated calculator consumer. It is
strong lifecycle/behavior evidence, but its Electron API facade is not the new
runtime architecture. Refer to its `runtime/README.md`,
`runtime/src/electron-{compat,main,loader,channel}.ts`, Android node-runtime sources
and `docs/ELECTRON_CALCULATOR_POC.md`.

That document records staging APK 184,420,778 bytes (175.88 MiB), versus 224.52 MiB
debug; DEX 43.95 MiB and packed native libraries 112.98 MiB. It records unchanged
main/preload execution and device arithmetic/lifecycle checks, alongside explicit
dependency adaptations and deferred features. These are prior recorded results,
not tests rerun here or complete Electron compatibility acceptance.

## 5. Size, performance and Termux hypotheses

Shared Chromium V8/BoringSSL linkage and a narrower Android Java dependency graph
are plausible savings. Establish release-like, arm64-only baselines; record ZIP
bytes, installed bytes, compressed/uncompressed native and DEX sizes, symbols,
resources/locales and runtime memory separately. Do not compare a debug APK to an
optimized release or promise a size threshold before measurement. A small loader
that downloads a large runtime reduces bootstrap size, not total runtime cost.

Both Cefrium Surface mode and AW use native Chromium rendering infrastructure;
there is no measured evidence here that switching embedder improves frame time.
Compare identical app/device/content with startup, frame misses, input latency,
memory and repeated reload/recreation scenarios.

Termux shared UID/signature behavior is recorded in Electromux-1, but must be
revalidated for this APK, signing family and Android/target SDK. Shared UID does
not by itself establish SELinux, linker, executable-path or child-process behavior.
Keep the renderer sandbox and Node authority boundaries intact.

Independent loader work can precede Electron compatibility: fixed APK bootstrap,
versioned manifest, immutable hashed DEX/native artifacts and explicit activation.
On-device Kotlin/Java-to-DEX and NDK shared-library builds need a documented
toolchain and device tests. Native libraries cannot generally be safely unloaded
and reloaded in a live Node/Chromium process; use a fresh process for native/runtime
replacement. DEX class identity, Android dynamic-code restrictions, linker namespaces,
resource loading and rollback remain unverified design gates. Ordinary JS/UI reload
must not silently restart or replay main-process side effects.

## Recommendation

Proceed with the direct AW host as a feasibility spike, followed by Electron's
Node environment against the same V8 and then one integrated window/preload/IPC
path. Stop and resolve embedder/context ownership before widening APIs. Keep the
unmodified-app trial as the product acceptance gate, and the loader as an
independent capability. See [PLAN.md](PLAN.md) and [TRACKER.md](TRACKER.md).
