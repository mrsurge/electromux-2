# M2: Electron-managed Node on Android

Status: Android and desktop GN generation pass after bootstrap extraction;
ARM64 native Node compile and standalone on-device startup/Node-API probe pass. Accepted M1 checkpoint: `b1c375e9bd`.
Node is not yet built into or initialized by the Android host.

## Verified build probe

`build/args/android_node_probe.gn` uses the ARM64 assertion-free reference profile,
pinned Node with Chromium's V8/BoringSSL, and Electron module version 150. It
matches Electron's promise-field/hooks/embedder settings without importing the
desktop `all.gn`. Extensions/PDF viewer are off in this compile probe; these flags
are not a product compatibility decision. The accepted host output is unchanged.

```sh
# workspace/src/out/AndroidNodeProbe/args.gn:
# import("//electron/build/args/android_node_probe.gn")
buildtools/linux64/gn gen out/AndroidNodeProbe
```

The initial graph failed because Node's hardcoded `//electron:electron_js2c`
dependency loaded desktop Views. Shared target definitions now live in
`build/runtime_bootstrap.gni`; desktop keeps the original root target labels,
while Android selects `//electron/build/runtime:electron_js2c` through an optional
Node GN argument. All real bootstrap bundles, generated API definitions and
TypeScript checking remain enabled. The bundle template accepts the corresponding
typecheck label and resolves buildflags at their canonical output path.

Two Node patches are maintained in `patches/node`: configurable Electron JS2C
label (desktop default unchanged), and Android libuv sources/defines/libdl matching
the existing `uv.gyp` Android branch. Both were replayed from their pre-change
baseline with identical resulting trees. Current Node working tree is clean.

Validation: Android GN generation passes; Linux desktop Electron GN generation
passes using its normal argument profile (with explicit version). Desktop and
Android browser-bundle actions have identical source inputs, script and normalized
arguments. Desktop native compilation was not run. The Android Node dry run had
8,604 actions before the additional libuv branch. An initial native build was
interrupted intentionally to apply that branch, then resumed from cached objects.

Pinned `node .yarn/releases/yarn-4.18.0.cjs install --immutable` completed with
warnings. The native build completed successfully at `-j7`. Raw evidence under workspace
`evidence/m2/`: `build-node.log`, `build-node.pid`, `build-node.exit` (only present
when the current run finishes), `yarn-install.log`, `gn-bootstrap.log`,
`desktop-gn.log`, and `node-patch-replay.json`. Do not launch another Ninja in this
output directory while it runs. No runtime or final link acceptance is inferred
from successful GN generation or individual object compilation.

## Implementation sequence

1. Completed build-graph gate: extract/reuse Electron's actual JS bootstrap, type-check and generated-definition
   build targets through an Android-safe GN entry. Keep desktop target names and
   behavior stable. The existing bundle template also depends on the root
   `electron_lib_typecheck` target, so both are now supplied by the shared template.
   Node GN customization remains in the Electron patch stack.
2. Generate and compile pinned `libnode` with shared Chromium V8/BoringSSL. Keep
   Node features unless a specific Android incompatibility is demonstrated. Run
   full Electron npm setup using its pinned workflow when the actual bundles are
   reachable. A library compile is evidence of build feasibility, not a working
   Android Node runtime or Electron compatibility.
3. Resolve browser-only V8 platform initialization before adding Node startup.
   Electron `shell/browser/javascript_environment.cc` creates a Node
   `MultiIsolatePlatform` and calls `v8::V8::InitializePlatform`; it cannot simply
   run after another process-wide platform is initialized. Inspect AW/Content/gin
   startup to select a pre-V8 hook while keeping isolated renderers on their
   normal Chromium startup. No second V8 implementation or second global platform.
4. Adapt the existing Electron NodeBindings initialization and Linux epoll/libuv
   integration for Android ownership, rather than introduce a remote Node backend.
   Preserve once-only process setup, signal/stdin ownership, teardown and browser
   responsiveness. Node's process-init flags already include NoInitializeV8,
   NoInitializeNodeV8Platform and NoInitializeCppgc in Electron; these are useful
   existing seams, not evidence that Android integration is complete.
5. Add a browser-process startup probe with Node built-ins, filesystem operations,
   timers and async I/O. Verify native linkage uses the intended shared V8, then
   real Electron bootstrap and owned shutdown/restart. BrowserWindow/preload/IPC
   remain M3 gates; a successful Node probe does not pass those gates.

The separately accepted Termux shared-UID APK supplies direct deployment/process
access for this work. Its working source/output must remain available while the
Node probe is developed in its own output directory.

## ARM64 compile gate passed

`//third_party/electron_node:libnode` completed with `BUILD_EXIT_CODE=0`. Node
objects are ELF64/AArch64; real Electron bootstrap and Node builtins were
generated and compiled. All five M2 Node follow-up patches clean-replay from
their pre-M2 baseline to the identical final tree. Later follow-ups selected
c-ares' Android config and supplied missing standard includes in Ada/simdjson.
The config generator also requires pinned GN first on PATH and explicit
`/usr/bin/ninja` in this workspace; depot_tools wrappers lack their Python bootstrap.

This target is a GN `source_set`: success produces native objects, not a final
`libnode.so`, a linked Android host, or a running Node environment. Next gate:
link an Android startup probe against these objects/shared V8, then verify real
Node execution and asynchronous filesystem/timer behavior before host integration.
Compile/replay evidence.

## On-device link/startup/Node-API gate passed

Diagnostic target `//electron/shell/android/node_probe:node_probe` links Node's
native implementation and the same pinned Chromium V8/BoringSSL source used by
the Android integration. It is an AArch64 PIE, with dynamic dependencies limited
to Android `libc`, `libdl`, `libm` and `liblog`; no separate `libnode.so` or V8
shared library. The external Chromium `snapshot_blob.bin` and `icudtl.dat` are
deployed beside it. GN header-dependency checks pass.

Final linkage exposed two dependencies not checked by the source_set compile:
Zstandard compression (now an explicit consumer dependency), and legacy BoringSSL
ciphers/enumeration required by Node. A Chromium GN follow-up adds opt-in
`enable_electron_boringssl_legacy`, defaulting to the existing `is_electron_build`
condition. The Node probe enables it without enabling desktop Electron globally;
ordinary host defaults are preserved. That patch clean-replays to the identical
Chromium tree using an isolated index. Current patch series: 396 total.

On the Pixel, the executable ran through Termux SSH from the shared-UID host's
data directory, exited0, and reported Node24.22.2, V8 15.6.75.27-electron.0,
Node module ABI150 and Node-API10. It verified synchronous file writes, async file
reads/writes, a 25ms timer (observed ~26.9ms), SHA-256 and URL parsing.

Termux Clang also compiled the small C Node-API addon in `napi_probe.c`, using the
four public Node-API headers and `-DNAPI_VERSION=10`. The executable loaded it
through Node's real native module loader, and its Node-API-created export
returned `napi-ok`. This tests a minimal addon, not every native module/API.
The deployed executable hash matches the local build.
Runtime/link evidence.

Build with the probe argument profile and pinned tools:

```sh
# workspace/src
PATH="$PWD/buildtools/linux64:$PATH" /usr/bin/ninja \
  -C out/AndroidNodeProbe -j7 electron/shell/android/node_probe:node_probe
```

Deploy `node_probe`, `snapshot_blob.bin` and `icudtl.dat` into a dedicated device
directory accessible to Termux. Invoke `node_probe OUTPUT_DIRECTORY`, optionally
adding an absolute `.node` addon path. To build the sample addon on device, copy
`node_api.h`, `node_api_types.h`, `js_native_api.h`, `js_native_api_types.h` and
`napi_probe.c` into an `include` folder, then run:

```sh
clang -shared -fPIC -DNAPI_VERSION=10 -Iinclude \
  include/napi_probe.c -o napi_probe.node
./node_probe ./results "$PWD/napi_probe.node"
```

This is a feasibility diagnostic in its own process, not a Node-over-RPC backend
or a shipped replacement runtime. Browser-process integration is now verified
separately below; actual Electron bootstrap and BrowserWindow/preload/IPC remain
future work.

## Opt-in browser-process integration: device verified

`build/args/android_node_host.gn` enables `electromux_enable_node` and builds the
Termux APK from the existing Node-profile output. `node_runtime.cc` is compiled
into `libelectromux.so`; NodeRuntime JNI schedules once-only browser startup after
AW startup. It refuses an already initialized gin V8 platform and otherwise
installs the Node platform with Chromium's allocator/initialization helpers.
The ordinary host profile keeps a disabled stub and does not link Node.

The first native event-loop diagnostic ran on a process-lifetime worker thread.
The host profile now selects `electromux_enable_ui_node=true`: real Electron
JavascriptEnvironment/Gin/MicrotasksRunner on Chromium's browser UI thread, with
an epoll helper waking UI tasks for libuv. The worker remains the fallback when
that argument is false; the two initializers never run together. The ordinary
no-Node host remains independent. [UI runtime details and tests](ANDROID_SESSION_SERVICES.md#ui-thread-runtime-gate).
Neither mode restarts with an Activity/renderer. A bounded startup
probe writes filesystem/timer/version results and a continuing heartbeat under
`files/node-runtime`, optionally loading a staged `napi_probe.node`. Process
replacement currently owns native shutdown; explicit Electron app shutdown and
actual application entrypoint loading remain future work. This is not yet a
complete Electron main process or API bootstrap.

Current UI-thread evidence verifies native
UI-task-to-Node timer/promise/nextTick wakeup, FS/addon execution and continuity
through Activity and renderer replacement. The evidence below records the earlier
worker checkpoint.

The Node-enabled library exposes the C Node-API symbols plus JNI. The opt-in
profile selects LLD and passes `-Wl,-z,global`; the ELF now has `DF_1_GLOBAL`.
Chromium's default mold ignored that option, and runtime `dlopen` promotion did
not make the symbols available to Android's addon loader. LLD resolves the actual
`napi_create_string_utf8` lookup failure; the same staged addon returns `napi-ok`.

The native target also needs `//v8:external_startup_data` so the snapshot loader
is compiled in before isolate creation. Without it, the first APK crashed with
"Failed to deserialize snapshot". Android Node upstream excludes `process.getuid`;
the diagnostic records file-directory ownership and the missing API explicitly.

Device evidence verifies Node24.22.2,
Chromium V8 15.6.75.27-electron.0, ABI150 and Node-API10 inside browser PID9335.
Sync/async filesystem, timers, SHA-256 and the Termux-compiled C addon pass.
Activity recreation preserves the Node startup timestamp. Killing the isolated
renderer replaces it while the browser/Node PID survives and heartbeat advances
from tick1 to tick4. The recovered page retains storage and has no renderer-global
`require` or `process` injected. This does not yet implement Electron app APIs.

The original full APK build (`evidence/m2/host-node-build.log`) exited0. Switching
the final profile to LLD invalidated host/module dependencies and scheduled15,692
actions; that run was deliberately interrupted after239 actions. For the verified
device diagnostic, the generated LLD solink command was executed using all13,392
existing ARM64 inputs, with the exact whole-archive/library response-file layout,
then the generated apkbuilder command was executed and the APK signed externally.
Raw commands/logs are in workspace `evidence/m2/lld-{link,package}-command.txt` and
`lld-cached-{link,package}.log`. This is cached-object runtime evidence; a complete
normal graph build with the final linker profile remains pending. No active build.

### Normal build and repeat device acceptance

The resumed normal Ninja build completed with exit0, including the final
`libelectromux.so` SOLINK and APK creation. The externally signed result is
265,460,934 bytes, SHA-256
`f6afb9b4bd4bcb29a58367d2f3ea22f33f6ab27f580ba0bb12a294002d76399b`:
byte-for-byte identical to the cached-object diagnostic APK. This supersedes the
pending complete-graph build caveat above; no manual link/package invocation was
needed for this run. ThinLTO remains disabled.

Installed this normal-build APK on the Pixel and repeated the runtime checks:
Node filesystem/timers/native addon pass in browser PID9335; Activity recreation
preserves startup identity; renderer9371 is replaced by9542 while the browser and
Node survive and heartbeat advances1->4. The bundled page recovers with storage
retained. Updated device evidence.
No build remains active; Verified Node checkpoint committed and pushed as `425c9ada2f`.
