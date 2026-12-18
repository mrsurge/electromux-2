# Electromux-2 tracker

Post-0.2 milestone: [0.2.1 native presentation DOM plan and acceptance criteria](PLAN_0_2_1.md). Implementation starts after the new TE2 Android ships and the 0.2 baseline is tagged.


## Native styling checkpoint — Frost and Slate accepted

- [x] Reconcile the UI surface inventory and immediate fallback blockers, then
      define the first bounded native CSS styling slice.
- [x] Select an optional package.json stylesheet entry and native Lexbor parser
      direction; `electromux.stylesheet` and Lexbor source revision are now pinned.
- [x] Approve automatic native surface types plus optional app classes/IDs,
      independent of HTML/React/Java identities. Type defaults rank below classes.
- [x] Qualify standalone Lexbor syntax parsing, then implement the first native
      message-box styling slice without changing Electron dialog results.
- [x] Standalone host parser feasibility: core/CSS-only compilation and structural
      rule/error-recovery smoke probe. Resolver tests and ASan/UBSan pass; Android
      compilation and five device API groups pass. Visual/user acceptance is separate. [Foundation findings](NATIVE_STYLING_FOUNDATION.md).
- [x] User accepted the installed native message-box styling proof of concept.
- [ ] Connect additional native presenters incrementally after the first slice is accepted.
- Renderer-worker Node integration is deferred; it is not a styling prerequisite.
  Keep the agreed GTK 4 subset reference, Chromium/native ownership boundary,
  and in-code-hints > ID > class > type > universal > built-in precedence.

## Workspace rendering policy

- [x] SurfaceView focus retention passes the same assertions as TextureView.
- [x] Android 16+ defaults to SurfaceView; older Android retains TextureView.
- [x] Private `--electromux-workspace-texture-view` diagnostic override retained.
- [ ] Deferred: older-Android SurfaceView ordering workaround and device qualification;
      retain TextureView meanwhile. [Plan](PLAN.md#deferred-surfaceview-support-on-older-android).

Details and acceptance: [rendering investigation](ANDROID_RENDERING_INVESTIGATION.md).

## Current fallback compatibility audit

[Consolidated coverage and next fixes](FALLBACK_COMPATIBILITY_AUDIT.md) reconciles
older milestone entries below. Editing-role callbacks pass on Android and stock;
prompt rejection and bounded focus/query compatibility now pass Android/stock checks; remaining gaps include
wider lifecycle qualification. Bounded beforeunload close/navigation and physical
Back checks now pass. Synchronous message/file dialogs
now pass bounded device checks; detailed qualifications remain separate.

## App quit lifecycle

- [x] Register Android Browser for the original WindowList and expose app.quit.
- [x] Share upstream quit/cancellation/event-ordering bodies with desktop.
- [x] Stock/Android cancellation and multi-window fixtures match exactly.
- [x] Default last-window quit passes without an application window-all-closed listener.
- [x] Accepted quit finishes HostActivity and ends the process before test cleanup.
- [ ] Wider reentrancy, shutdown persistence/exit hooks and active-sync-dialog cases.

[Contract and qualification](ANDROID_APP_QUIT.md).

## Beforeunload compatibility

- [x] Reproduce renderer-veto gap on the accepted Android APK; stock close cases pass.
- [x] Implement managed AW beforeunload/close forwarding using upstream event bodies.
- [x] Build/install and qualify close, veto/override, destroy and navigation promises.
- [x] Physical Android Back veto/override and bounded regressions.
- [x] Bounded app.quit cancellation and ordering qualification.
- [ ] Broader subframe, renderer-loss and Activity/process-loss cases.

[Contract, fixtures and bounded acceptance](ANDROID_BEFOREUNLOAD.md).

## Synchronous dialog design gate

- [x] Trace current UI-thread presentation/completion and pinned Android pump:
  blocking waits would deadlock delivery; desktop nested RunLoop is unsupported.
- [x] Select and prove an isolated dispatch approach before modifying
  the accepted host. [Investigation](ANDROID_SYNC_DIALOGS.md).
- [x] Isolated ordinary Java dispatcher APKs pass debug/non-debug API 37 at target
  37 with default hidden-API policy: reflection, repeated/nested scopes, delayed
  completion, heartbeat/frame progress, native dialog completion and outer-loop
  return. Evidence.
- [x] Adapt coupled native pump with production root Attach, scoped Quit and Java
  delegate relay; integrated nested calls and Node/libuv pause/resume pass.
- [x] Implement standard showMessageBoxSync integer result; sequential/nested
  calls, IPC cancel, owner destruction and original owner/contents/DOM pass.
- [x] Bounded API/dialog/focus/theme/Node/CLI and cold + three warm-start
  regressions pass on the same APK. Evidence.
- [x] Adapt upstream shared validation/type-smoke examples to synchronous runtime
  checks: eight identical errors plus parented/parentless results on stock and
  Android, without a rebuild. Comparison.
- [x] Physical sync message buttons/Back and synchronous open/save variants;
  automated and ten physical checks pass. Evidence.
- [x] Night-mode Activity replacement during sync message/open/save: cancellation, retained identities/DOM and libuv resumption. Evidence.
- [ ] Broader Activity loss and error/lifecycle/platform coverage.

## Web platform compatibility: navigator.vibrate()

- [x] Audit/reuse Chromium's existing vibration service and Android implementation;
  verify host linkage and manifest permission for shared-UID and standalone builds.
- [x] Implement missing host integration while preserving standard input, return,
  activation, visibility and frame/origin behavior.
- [x] Add permanent demo Pulse/Pattern/Stop controls; five-group stock/Android API checks pass.
- [x] Prove and fix Android platform cancellation: four-second baseline vs 148 ms cancelled request.
- [x] User physically confirms permanent demo pulse/pattern and Stop interruption.
- [ ] Verify wider replacement/cancel, multi-window ownership and lifecycle
  cancellation, system policy and absent hardware. Separate automated API checks
  from physical vibration acceptance.

See [scope and acceptance](PLAN.md#web-platform-compatibility--navigatorvibrate).
[Implementation and bounded qualification](ANDROID_VIBRATION.md). Wider lifecycle
and hardware/platform cases remain explicit follow-up gates.

## UI surface registry and hints policy

- [x] Dedicated [surface inventory](UI_SURFACE_INVENTORY.md) with stable planning IDs, API ownership, implementation boundaries and six existing demo IDs.
- [x] Record global defaults with more-specific surface/instance overrides; preserve host constraints, title-bar exclusion and desktop isolation.
- [x] Choose startup-loaded CSS as primary static presentation configuration: global → named class → bespoke presentation ID → optional in-code override (increasing priority).
- [x] Adopt a small useful subset of GTK 4 CSS as the styling reference, excluding GTK 3; preserve system-theme defaults and explicit Chromium-content/host-presentation/external-provider ownership boundaries. No GTK API/parser or quoted example schema adopted.
- [x] Record GTK 4.24.1 as the reference snapshot for the first message-box four-property subset; broader vocabulary remains incremental.
- [x] Record web-defined ID/class → genuine Electron IPC/main mapping → resolved native container settings; distinguish existing explicit demo mapping from unimplemented automatic propagation. Java child-widget IDs remain undecided.
- [x] Define the initial message-box applicability, selector precedence, supported values/diagnostics and provider boundary; further controls/reset semantics remain incremental.

This is documentation-only planning; catalog IDs are not runtime selectors yet.
Styling protocol implementation follows completion of native fallback surfaces.
Keep future class/ID mapping in mind when adding adapters; maintain the inventory
without implementing the resolver/transport ahead of that gate.

## Planned later: enforced page-zoom API (M4Z)

User requested an API to forcibly disable pinch-to-zoom and browser/page zoom,
while preserving Android accessibility magnification. Scheduled after the initial
BrowserWindow/IPC and unmodified-app gates; implementation has not started.
[Scope and acceptance criteria](PLAN.md#m4z--enforced-page-zoom-policy-api).

## Current status: native dialog placement and interactive examples

The Node-enabled Termux APK is installed and stays open. Node runs in the browser
process on Chromium's UI thread through Electron's JavascriptEnvironment;
filesystem I/O, timers, SHA-256 and the Termux-built Node-API addon pass.
Activity recreation and isolated-renderer crash recovery preserve the same Node
startup timestamp and continuing heartbeat. Latest ordinary-app recovery browser PID is 20275. The real browser bundle now
loads an unchanged windowless app with native App/default Session, protocol.handle
and Session/net fetch. BrowserWindow/navigation, native frame identity/events and
original managed WebContents JS initialization now pass. The opt-in native entry
point extends AW's renderer client through existing virtuals, preserving AW
callbacks without a new Chromium patch. Actual renderer PID/frame-token callback
matching and renderer replacement pass. The actual associated ElectronFrame
service now handles original WebContents script requests/results, including
isolated worlds and rejection after navigation/destruction. Raw/reference
execution is denied. The original browser IPC receiver/dispatcher now passes
actual native renderer Message/Invoke/reply tests, dispatch ordering, frame
replacement and denied subframe/reference binding. Original sandboxed preload/contextBridge
and ipcRenderer JS now pass the unchanged preload and dialog fixtures. The user
confirmed visible child buttons and animation after a host EGL-context fix.
Original browser sends/replies now pass the [public message gate](ANDROID_BROWSER_MESSAGES.md).
Managed renderer-loss recovery now preserves window/contents identities and supports
application-requested reload. Configuration Activity recreation now retains live
managed documents, pending IPC, visibility and parent/modal presentation. Process-death
restoration and full context-release coverage remain pending.

- Current device evidence.
- Current slice adds native dialog placement/offsets and opt-in Android constructor
  hints. [Current contract and demo](ANDROID_PRESENTATION_POSITIONS.md).
- Prior standalone presentation-app staging has been cleaned up. Current correction
  puts the controls permanently on file:///android_asset/index.html, with close X,
  independent enter/exit animations and Android-only 10px compact geometry.
  Build/device/stock-desktop checks pass.
- Profile: `build/args/android_node_host.gn`; output remains `out/AndroidNodeProbe`.
- Latest signed APK: workspace `evidence/m2/ElectromuxTermux-toolbarless.apk`.
- Normal Ninja build and Android browser/renderer header checks pass. The no-Node graph
  retains upstream webview_entry_point; no-Node runtime was not retested.
- Renderer probe logging is a separate GN flag, false by default and enabled by
  the development Node host profile. Native test requests inject no page API.
- No active build. Successful log: workspace `evidence/m2/toolbar-removal-build.log`.

Run-as-Node implementation step: a tiny packaged launcher loads the installed
APK library directly; real Node CLI dispatch, scripts/eval/stdin/stdio/exit,
NAPI addon, process.execPath, spawn/fork IPC and disabled-fuse checks pass in
Termux without GUI processes. GUI Node/recovery regression also passes.
See [usage and limitations](NODE_CLI.md) and evidence.
CLI checkpoint `81835dc09f` is committed and pushed. The subsequent real Electron
node_init/ASAR integration now passes packed files/modules, fork IPC, native
addons, both disabled fuse checks, shared unsupported-flag policy and GUI recovery.
See ASAR evidence. ASAR work is included in this checkpoint; desktop crash helpers and untested
CLI modes remain gaps under [M2N](PLAN.md#m2n--exposed-electron-run-as-node-compatibility).

Next runtime gate: genuine WebContents/BrowserWindow ownership, renderer preload
and Electron IPC. The combined App/Session/protocol bootstrap gate passes with an
ordinary windowless app. [Bootstrap scope and gaps](ANDROID_BOOTSTRAP.md).

Window ownership and Android `presentationHints`:
[ANDROID_PRESENTATION.md](ANDROID_PRESENTATION.md). The opt-in AW context factory
and ownership probe now pass on Pixel: one default profile context survives
Activity/renderer replacement, while each replacement WebContents has its own
identity. Ownership evidence. This does not
implement Electron Session or BrowserWindow yet; typed service integration remains.

Native presentation demo: bundled reference HTML has **Tap for native dialog**.
The structured hints select a native owner-centered dialog with a pop-up-from-bottom
window animation and OK/Cancel. Java presenter takes plain callbacks, with no
Chromium/Node imports. User confirms the button works. The connector is the
existing trusted-page JS confirm callback, explicitly not Electron IPC.
Demo evidence. Only Java/resources/packaging
changed for this demo; native library matches the ownership checkpoint.

The user explicitly selected genuine Electron BrowserWindow/IPC for the second
demo, rejecting a WebView messaging substitute. The unchanged app fixture at
`spec/fixtures/electromux/dialog-app` passes an official Electron45.2.3 Linux/Xvfb
baseline: real parent/modal child windows, sandboxed preloads/contextBridge,
invoke/reply plus child send, OK/Cancel and distinct WebContents. This is **not
Android acceptance**. Desktop evidence.
Android GUI bootstrap/Session/NativeWindow/preload/IPC still need implementation.
Ownership/native-demo/fixture checkpoint `b9ceedabe0` is committed and pushed.

Session-service continuation: Electron's actual CookieChangeNotifier now accepts
the base content::BrowserContext and is owned as a service on the AW profile.
Pixel set/delete-cookie testing receives two notifications and preserves the
service across Activity/renderer replacement. Node/browser/CLI/addon/ASAR
regressions pass. [Service details](ANDROID_SESSION_SERVICES.md) and
evidence. This new work is uncommitted;
JavaScript Session, GUI bootstrap and genuine Android BrowserWindow/IPC remain
pending.

ARM64 compile gate also passes for the actual Electron Cookies binding and
JavascriptEnvironment through `session_bindings_compile_probe`. The typed cookie
constructor checks profile/notifier identity and preserves the desktop entry.
Android header checks and desktop GN generation pass; host native bytes match
the already tested APK. This is compile-only: UI-thread Node/libuv ownership is
the prerequisite to executing the JavaScript Session binding.

UI-thread runtime gate now passes on Pixel. The host profile selects actual
Electron JavascriptEnvironment/Gin/MicrotasksRunner with an epoll/libuv UI pump;
the worker initializer is excluded in that configuration. Async FS/timers/N-API,
Chromium-task-to-Node-timer/promise/nextTick wakeup, and Activity/renderer recovery
pass. CLI/fork/fuse/ASAR regressions pass. Process-lifetime runtime only; orderly
app quit/restart is not implemented. JavaScript Session and BrowserWindow/IPC
still pending. Runtime evidence.

Session-service/UI runtime checkpoint committed and pushed as `b2bcf42c8b`.
Continuation now executes Electron's actual Cookies wrapper in the UI environment:
native set/get/remove/flushStore promises, invalid-URL rejection, and inserted/
deleted change events pass on Pixel. The diagnostic initializes the real Event
constructor as NodeBindings normally does; no JavaScript Session facade is used.
Activity/renderer recovery preserves the same context/environment. Full Session
lookup/preferences/permissions and GUI bootstrap/BrowserWindow/IPC remain pending.
This continuation is uncommitted. Binding evidence.

Cookies checkpoint committed and pushed as `980bc0cbc8`. New continuation moves
Session's preload registration/validation into original SessionPreferences and
uses it on AW through checked native service access. Pixel registry/filter/error/
origin-fallback/worker-scope tests pass, with native metadata retained across
Activity and renderer recovery. Repeated registry attachment preserves entries.
This is in-memory metadata, not renderer preload execution or persistent profile
preferences. Desktop Session delegates to the same helper; its binary has not
been rebuilt. This continuation is uncommitted.
Registry evidence.

Registry checkpoint committed and pushed as `b0dee85974`. New continuation shares
the initial three Electron profile preference registrations with AW's existing
PrefService using an opt-in constructor hook. Download-path persistence passes
across browser PID17141 -> 17293; the original user/default state is restored and
the test control removed. The same profile service backs the setting; no second
store. New Chromium patch plus prior factory patch clean-replay identically.
Android build/header checks and desktop GN generation pass; modified desktop
binary not rebuilt. Permission delegates, remaining feature preferences and full
Session/bootstrap are still pending. New work is uncommitted.
Persistence evidence.

Native permission-check continuation passes on Pixel PID20319. WebView owns an
AndroidPermissionManager subclass in its existing slot through an opt-in factory;
typed lookup validates the delegate without an Electron-manager cast. Shared
Electron check attribution is exercised by native fixtures and live renderer
queries: sensor allow/deny/reset, unchanged notification denial/audio prompt,
main-frame attribution and ordered mixed sensor/MIDI/notification requests with
one callback. Fixture handler and control files are cleared. CLI/fork/fuse/ASAR,
Cookies/preload/renderer recovery and full-process preference persistence pass;
latest regression PID21518. New factory patch clean-replays with the prior two.
JavaScript Session permission setters, request/device handlers and platform
permission UI remain pending. Shared callback helper compiled/executed on
Android; modified desktop manager not rebuilt. New work remains uncommitted.
Permission evidence.

Actual native Session core now runs on default AW context: same class/wrapper
tag, shared portable method source with desktop, Android-specific construction/
tracing and an internal default-profile host factory. Stable Session/Cookies
identity, constructor guard, storage path and real preload methods pass on Pixel
PID24107 and survive Activity/renderer replacement. The download-path persistence
regression now goes through Session's shared method; write/reload PID24724->24925
passes and restores the original setting. CLI/fork/fuse/ASAR regressions pass.
This does not register the full browser Session module or fake App/_init/session-
created lifecycle. Partitions, protocol/network services and WebContents/window
integration remain pending. Android build/headers and desktop GN generation pass;
modified desktop binary not rebuilt. Work remains uncommitted.
Session core evidence.


Updated 2026-11-08. Current stage: M0 reference APK built and Pixel verified,
including user-confirmed scrolling fix; M1 host built and basic startup verified.
Detailed findings: [INVESTIGATION.md](INVESTIGATION.md). Sequence: [PLAN.md](PLAN.md).

## Completed

- [x] Initialize Electron v45.2.3 baseline on `electromux/android` with shallow history.
- [x] Configure upstream and Android-enabled unmanaged gclient workspace.
- [x] Start shallow dependency sync; inspect Chromium, Node and V8 revisions locally.
- [x] Update shallow Electromux-1 reference to main `b62eb6c` and inspect embedded Node,
  Electron facade, calculator and recorded device/size evidence.
- [x] Shallow-clone Cefrium source reference and inspect native Android surface/UI seams.
- [x] Inspect Electron patch workflow, V8/Node linkage, AW startup and direct host path.
- [x] Identify content-client/main-parts and browser-context integration conflicts.
- [x] Write investigation, milestone plan and tracker; establish compact repository memory.

## Next gate: M0

- [x] Verify full no-hooks gclient sync completion; check all 186 Git pins/ancestry.
- [x] Record reproducible workspace config, tool versions and patch-target inventory.
- [x] Assess storage/toolchain readiness, record missing-host-package caveat and exact GN args.
- [x] Apply all 380 Electron patches to 17 repositories and verify identical trees on clean replay.
- [x] Run required version-generation hooks; GN generation and 50,013-action Ninja dry run pass.
- [x] Probe ARM64 C compile/link and pinned JDK Java-to-DEX toolchain on host.
- [ ] Run full Electron hooks/npm setup when preparing Electron integration (not the AW reference).
- [x] Explicit ARM64-only APK configuration (`enable_android_secondary_abi = false`).
- [x] Complete reference build-and-run gate: APK/hash/ABI and basic device rendering/input verified.
- [x] Complete reference APK build (exit 0); verify native ABI is exactly arm64-v8a.
- [x] Record 429,377,685-byte APK (409.49 MiB), SHA-256 and ZIP size breakdown.
- [x] Pixel 9 Pro XL/API 37 startup, rendering, touch/JS, URL entry and back/forward acceptance.

The original sync uncertainty is superseded by a successful verification sync.
The dependency trees are now patched. GN generation passed with the tracked
reference args; the full ARM64-only compile has completed; basic device acceptance passed.
See [BUILD_WORKSPACE.md](BUILD_WORKSPACE.md) and
readiness evidence for commands and exact scope.

## Implementation gates

Device checkpoint: structured Pixel results.
Initial APK hid the toolbar beneath system/title-bar chrome; repeated Activity
launches first asserted on cached flags and then native startup completion.
Two follow-up patches move flags/startup to process ownership and apply root
insets while hiding redundant platform chrome. Java builds/analysis passed;
updated APK installed and verified. Same PID retained through repeated launches,
external/local pages render, JS reacts to taps, URL/IME and history buttons work.
Current series: 390 patches, including DOM storage enabled for ordinary web apps.
User confirms scrolling fixed with native/Java assertions disabled; see
scrolling acceptance. Comprehensive lifecycle
coverage and matched post-fix timing remain pending.

| Gate | Status | Required evidence |
| --- | --- | --- |
| M1 owned AW APK | in progress: builds, startup/page/storage/recreation pass | Direct bundled engine, page/input/IME, lifecycle, baseline size |
| M2 Electron Node/V8 | pending | Shared linkage, real bootstrap, async loop and once-only startup |
| M3 BrowserWindow/preload/IPC | pending | Context ownership, original preload/isolation, native IPC |
| M4 original app trial | pending | Source integrity, calculator behavior, explicit API gaps, matched metrics |
| M5 Termux | pending | Signing/UID, filesystem, child I/O/readiness/exit/cancel, recovery |
| L dynamic deployment | pending, independent | On-device DEX/native build, immutable activation/restart/rollback |
| M6 wider compatibility | pending | Real-app API priorities, upstream/Android/desktop regressions |

## Open decisions and risks

Build follow-up (2026-11-07): the reference target stopped at
`content/public/test/fake_render_widget_host.cc`. Electron's pointer-lock patch
adds a `LocalFrameToken` parameter to the Mojo interface but omitted this test
fake. Added a follow-up patch in `patches/chromium/.patches`; the failed object
now compiles successfully. Full cached ARM64-only build resumed at `-j7`.
The initial 380-patch replay evidence predates this additional patch (381 total).
Full APK and device acceptance remain pending.

Second follow-up: Electron's full-params window-creation patch passed
`params.target_url.spec()` to `GURLAndroid::FromNativeGURL`, which requires a GURL.
Added `fix_pass_gurl_to_android_web_contents_creation_delegate.patch`; the exact
failed Android delegate object now compiles. Full cached build resumed at `-j7`.
Current patch total: 382; original replay evidence remains the 380-patch baseline.

Third follow-up: Electron's printing patch called `UpdatePrintSettings` without
the print-preview flag that gates the Mojo method. Added
`fix_guard_custom_print_settings_without_print_preview.patch`: preserve the default
settings path, guard the custom IPC, return false for custom settings when preview
support is absent. The exact failing ARM64 printing object compiles; full build
resumed at `-j7`. Current total: 383 patches. APK/device acceptance still pending.

Fourth follow-up: WebView's JS injection component had old script-context release
and script-execution signatures. Added
`fix_adapt_webview_js_injection_to_electron_renderer_interfaces.patch`: use the
supplied V8 isolate and an empty optional raw-result callback, retaining normal
converted results. Both failing objects compile; full cached build resumed at
`-j7`. Current total: 384 patches; APK/device acceptance pending.

Fifth follow-up: AW's `CanCreateWindow` override omitted Electron's raw-features
and request-body arguments, failing every includer of the browser-client header.
Added `fix_adapt_webview_window_creation_to_electron_browser_client.patch` without
changing AW popup policy. Browser client and main-parts objects compile; cached
full build resumed at `-j7`. Current total: 385 patches; APK acceptance pending.

Sixth follow-up: AW printing needed the new settings argument, and AW permission
switches omitted Electron's seven added enum values. Added
`fix_adapt_webview_printing_and_permissions_to_electron.patch`: empty print
settings preserve defaults; unsupported Electron permissions are denied, with
no cancellation work. Both failing objects compile; full cached build resumed
at `-j7`. Current total: 386 patches; APK/device acceptance pending.

Build launcher follow-up: direct Ninja lacked `AUTONINJA_BUILD_ID` for default
background Android analysis. Set `android_static_analysis = "on"` in reference
args so checks run synchronously. GN regeneration and failed dependency-analysis
target (including Error Prone) pass. Full cached `-j7` build resumed. No new patch;
current total remains 386. Analysis checks stay enabled.

Native-link follow-up: patched BoringSSL exposed RIPEMD-160 unconditionally while
its Chromium GN additions selected the implementation only for Electron builds.
Added `fix_link_ripemd_for_all_electron_patched_boringssl_consumers.patch` so the
implementation is included once for all consumers. The full standalone WebView
native library now links successfully; cached full APK build resumed at `-j7`.
Current total: 387 patches; APK/device acceptance pending.

- [ ] Select precise AW extension seams for Electron startup/browser/renderer hooks.
- [ ] Resolve AwBrowserContext versus ElectronBrowserContext/session ownership.
- [ ] Select Android NodeBindings loop strategy and shutdown/process restart policy.
- [ ] Define BrowserWindow presentation and later multi-window semantics.
- [ ] Establish release-like size/performance baseline before setting reduction targets.
- [ ] Specify loader ABI, target Android versions and dynamic-code/linker constraints.
- [ ] Configure fork `origin` when available; upstream URL currently identifies solution.

## Verification of the current checkpoint

Reference APK completed successfully after seven source follow-ups and foreground
analysis configuration. Result: APK evidence.
The large test-only APK includes uncompressed native libraries and test support;
it is not an optimized Electromux host or integrated Electron/Node runtime.

M0 preparation: successful gclient verification, 186 Git pins/ancestry, 380-patch
clean replay/tree comparison, generated-version hooks, GN generation, Ninja dry run,
ARM64 C shared-library probe and JDK/D8 probe. Full APK compile/link, ABI verification and basic device
acceptance pass. Electromux-1 device results are historical records.
Electron/Node Android integration remains pending; the reference APK has been installed
and exercised on the Pixel.

## M1 host prototype (2026-11-08)

Reference checkpoint committed as `19c3c53`. Added opt-in
`//electron/shell/android:electromux_apk` and `build/args/android_host.gn`.
Standalone package `org.electromux.host` builds and installs alongside the reference
APK. ARM64-only APK: 256,031,373 bytes (~244.2 MiB). Native header dependency
check, Java dependency checks and Error Prone pass. Dependency graph excludes
AW test targets, JUnit and base/content Java test support.

Pixel cold launch, bundled page JavaScript/DOM storage, and clear-top Activity
recreation in the same native process pass. User confirms rendering, typing and scrolling work, plus rotation,
background/reopen, lock/unlock and Recents dismissal/relaunch without crashes.
Controlled renderer-death/recovery acceptance remains pending. The host
retains the upstream direct `startForTesting` bootstrap helper and standalone
surface bridge; it does not integrate Electron/Node yet.
[Host design/build](ANDROID_HOST.md), evidence.

## Early Termux shared-UID variant (2026-11-08)

User requested a Termux shared-UID version and authorized SSH access. Added
separate `org.electromux.termux` target/manifest; signed externally with the
certificate verified against installed Termux. Install/cold launch, actual shared
UID10364, matching SELinux context, direct SSH read/write of host data and a
non-terminating process-signal permission probe pass. Bundled page JS/storage
pass. Standalone host preserved. Java-launched tool execution, Node integration,
renderer isolation/recovery and dynamic artifact loading remain pending.
[Build/signing details](TERMUX_HOST.md), evidence.

## M1 controlled renderer recovery (2026-11-08)

Sandboxed renderer enabled in both host targets. Recovery destroys the failed
page and recreates the Activity in the same browser process, loading the last
committed URL. Automatic retries are bounded to two per minute. Both APKs build
with Java validation/Error Prone enabled. Updated Termux variant installed;
ADB VM crash and native CDP crash each replaced the isolated renderer while
retaining host PID28261 and local storage.

Controlled recovery gate passes for the bundled page in the Termux variant.
Retry-limit prompt, low-memory kill, multi-window behavior and transient app-state
restoration are not verified. User confirms typing, scrolling and background/reopen smoke checks pass
after this switch to multiprocess mode. Standalone variant not updated on
device. Evidence.

User approved committing/pushing this checkpoint and starting M2 Node/V8 integration.

## M2 started: build and startup seams

M1 Termux/recovery checkpoint committed and pushed as `b1c375e9bd`; user confirms
post-sandbox typing/scrolling/background-reopen acceptance. M2's isolated GN probe
uses pinned Node plus Chromium V8/BoringSSL. It currently fails before compilation
because Node's Electron JS2C dependency loads desktop Views targets. The working
host output/device APK are preserved. First implementation gate is an Android-safe
entry to the real Electron JS bootstrap/typecheck targets; then Node compilation
and browser-only V8 platform ownership. No Node runtime execution claimed.
[Investigation and sequence](NODE_ANDROID.md).

M2 build-graph gate now passes: shared real bootstrap/typecheck template with
unchanged desktop labels, Android-safe entry, optional Node JS2C target and GN
libuv Android branch matching upstream GYP. Android and desktop GN generation
pass; desktop/Android browser-bundle source inputs/script/normalized args match.
Both new Node patches clean-replay to identical trees. Pinned immutable Yarn
setup completed. ARM64 native Node build resumed at `-j7` in its separate output
after applying the libuv branch; compilation, final linkage and runtime gates
remain in progress. See workspace `evidence/m2/build-node.log`.

M2 ARM64 Node compile gate passed: `libnode` source_set exited0; AArch64 Node
objects and real bootstrap/builtin objects verified. All five M2 Node patches
clean-replay to identical final trees. Final host/probe linkage and Node runtime
startup remain pending; this success does not produce a linked APK.
Evidence.

M2 link/startup diagnostic passes on Pixel through shared-UID Termux deployment:
AArch64 executable with Chromium V8/BoringSSL, no separate Node/V8 DSO; Node FS,
async I/O, timers, SHA-256 and URL parsing pass. A Node-API10 C addon compiled
on-device with Termux Clang loads successfully (`napi-ok`). Node24.22.2 /
V8 15.6.75.27-electron.0 / module ABI150 verified. Probe header checks and the
opt-in BoringSSL GN patch replay pass. This is a separate diagnostic process;
browser-process/APK Node integration and real Electron bootstrap remain pending.
Runtime evidence.


## Native Session cache/connection continuation (2026-11-09)

Session/profile checkpoint `4504b1077a` is committed and pushed. Shared original
native Session `getCacheSize`, `clearCache`, `flushStorageData` and
`closeAllConnections` now work on the default AW context. Pixel PID27054 clears
11,565,824 bytes of HTTP cache to zero and resolves the close promise; both
operations require an explicit one-shot diagnostic marker. Normal launches do
not clear/close. Native Session/Cookies/preloads/UI Node and recovery checks,
Node CLI regression, normal APK build, Android header checks and desktop GN
generation pass. No modified desktop binary or established-socket teardown test.
Continuation remains uncommitted. Full Session protocol/bootstrap and genuine
WebContents/window/preload/IPC integration remain pending.
Evidence.


## Combined native protocol and browser bootstrap (2026-11-09)

Continuation on pushed `798c4732f1`, currently uncommitted. An unchanged CJS app
passes on official Electron 45.2.3 Linux and Pixel using the real browser_init,
App readiness, public default Session, original `_init`/session-created, modern
protocol.handle and Session/net fetch. Direct HTTP and Chromium Session cookies
pass. PID5604 and the application heartbeat survive Activity/renderer replacement.
Native string/buffer/file/stream handlers, Session/Cookies/preloads/UI Node/NAPI,
CLI/fork/fuses and ASAR regressions pass. Build/header checks/desktop GN gen pass;
modified desktop binary not rebuilt. JavaScript app updates now use shared-UID
SSH plus process restart without APK reinstall.

HTTP protocol delegation returns ERR_UNEXPECTED on both desktop and Android and
remains an explicit gap. Default persistent profile only; other partitions,
privileged/renderer schemes, interception, client certificates, remaining App and
Session APIs, graceful shutdown and genuine BrowserWindow/preload/IPC remain.
[Design, deployment and evidence](ANDROID_BOOTSTRAP.md).


## Borrowed native WebContents core (2026-11-09)

Bootstrap checkpoint `c3e24bb2b0` and WebContents checkpoint `3da5c6c731` are now
committed and pushed. Actual native WebContents metadata,
Session identity, GC pinning and destruction invalidation pass on AW-owned
surfaces. PID9458 retains the browser/profile while wrappers1->2->3 are created
and old wrappers invalidated across Activity/renderer replacement; native delegate
checks pass. Temporary internal probe removed; ordinary app/recovery regression
passes at PID10339. CLI/NAPI/fork/fuses and ASAR pass; build, Android headers and
desktop GN gen pass. No modified desktop binary or orderly isolate shutdown test.

One new Chromium patch centralizes existing legacy Gin null-field safety and
removes the duplicate Electron override; clean indexed replay matches. Chromium
256 patches, total400, pinned upstream dependency bases unchanged. Public
WebContents JS initialization, AW window-surface creation, renderer preload and
real IPC remain next. [Ownership contract and sequence](ANDROID_WEB_CONTENTS.md).

## Native Android window surface factory (2026-11-09)

Factory checkpoint `6ac3d9fd54` committed and pushed; acceptance evidence refreshed
in the following uncommitted continuation. Pixel PID18297 passes real renderer
JavaScript/title, distinct actual WebContents/shared Session, stable show/hide,
owner cascade, exactly-once asynchronous destruction, Activity ownership transfer
and a fresh usable factory. Browser/Node/profile survive renderer recovery.
Temporary test entries removed and original manifest restored. CLI/NAPI,
fork/fuses, ASAR and ordinary-app recovery regressions pass. Normal APK build,
Android headers, desktop GN generation and no-Node JNI object build pass;
no modified desktop binary or visual animation-quality test.
This is an internal resource factory; public BrowserWindow, normal WebContents
JavaScript initialization and renderer IPC remain pending.
[Contract and diagnostic](ANDROID_WINDOW_SURFACES.md).
Acceptance evidence.

## Native Electron window lifecycle (2026-11-09)

Uncommitted continuation on pushed `6ac3d9fd54`: Android NativeWindow now uses
Electron's original WindowList and NativeWindowObserver. Five unchanged lifecycle
methods are shared with desktop. Pixel PID20225 passes cancellation through Android
Dialog.cancel, accepted close, force-close bypass, duplicate-close suppression,
show/hide notifications, parent links and Activity teardown/recreation. AW retains
native WebContents ownership/delegate. Ordinary-app/recovery, CLI/NAPI/fork/fuses
and ASAR regressions pass after restoring the original manifest and removing
owned diagnostic entries. Build, Android headers, desktop GN generation and
no-Node JNI object checks pass; modified desktop binary not built.

Native BaseWindow/BrowserWindow wrappers and normal JS initialization remain
next, followed by actual frame/preload/Mojo IPC. App window-all-closed/quit,
renderer beforeunload and Android focus/presentation policy remain pending.
[Contract and test](ANDROID_WINDOW_SURFACES.md#native-electron-window-lifecycle).
Evidence.

## Public native BaseWindow subset (2026-11-09)

Native-lifecycle checkpoint `f6d82e081f` committed and pushed. New continuation is
uncommitted: the original public BaseWindow module loads the real Android native
TrackableObject-based wrapper, with original IDs/fromId/list lookup, parent/child
relationships and real EventEmitter close/closed/show/hide events. Pixel PID31369
passes event.preventDefault cancellation, accepted and forced close, exactly one
closed event for all seven windows, dropped-app-reference GC retention, Activity
teardown/recreation and reference renderer recovery. A duplicate destroy-handler
regression found after GC is fixed and covered by the stricter assertions.

Temporary diagnostic entries removed; original manifest and ordinary app restored.
CLI/NAPI/fork/fuses, ASAR and ordinary-app recovery pass on the final installed APK.
Normal build/typecheck/bundle, Android headers and desktop GN generation pass;
no modified desktop binary or new no-Node runtime test. Desktop TouchBar import
remains unchanged with one Android-only unsupported-operation guard.

The subset uses a blank AW resource for BaseWindow and asynchronous native destroy
completion. View composition, remaining window options/APIs and App
window-all-closed/quit remain gaps. Next: actual BrowserWindow with normal
WebContents/frame services, then isolated preload/contextBridge/Mojo IPC.
[API subset, limits and diagnostic](ANDROID_BASE_WINDOW.md).
Evidence.

## Public native BrowserWindow core (2026-11-09)

BaseWindow checkpoint `a4d39a1b3e` committed and pushed. This checkpoint adds
real native BrowserWindow extending BaseWindow and running the unchanged
original JS `_init`. Each window exposes its own AW-owned native WebContents,
real default Session, owner/type metadata and original window ID/static lookups.
Pixel PID8670 passes actual page JavaScript/title, success/invalid/same-document
navigation promises, rejected unsupported options, destruction during a pending
HTTP response, close veto/force, GC retention and Activity recreation. All eight
windows and their WebContents emit exactly one destruction notification.
Reference-renderer recovery retains browser/Node/profile.

BaseWindow regression PID4974 and ordinary-app recovery PID9348 pass. Original
manifest restored and owned diagnostic entries removed. CLI/NAPI/fork/fuses and
ASAR regressions pass after launcher refresh. Build, Android headers and desktop
GN generation pass; modified desktop binary/no-Node runtime not retested.
No new dependency patches or base-pin changes.

This is a core subset, not completion of M3. loadFile, normal WebContents JS/frame
services, renderer preload/contextBridge/Mojo IPC, View composition, beforeunload,
remaining options and App window-all-closed/quit remain pending. Unsupported
webPreferences (including preload/privileges/partitions) reject before allocation.
[Contract, limits and diagnostic](ANDROID_BROWSER_WINDOW.md).
Evidence.

## Shared upstream loadFile (2026-11-09)

BrowserWindow checkpoint `86624f3dba` is committed and pushed. New continuation
is included in this checkpoint: desktop and Android share the original loadFile helper body,
with Android installing it on the actual native WebContents constructor. Original
BrowserWindow `_init` and forwarding methods remain unchanged. The ordinary-API
fixture passes on official Electron45.2.3 Linux and Pixel 16136: app-relative
and absolute paths, spaces/Unicode/#, query arrays/search/hash, actual relative
JS/CSS/SVG, missing-file rejection and recovery. Checked-in names remain compatible
with Windows checkout; question-mark encoding is exercised in query values.

BrowserWindow lifecycle regression PID14481, CLI/NAPI/fork/fuses and ASAR pass.
Owned fixture files removed and original manifest restored; ordinary-app recovery
PID16720 passes. Build/typecheck/bundle, final Android header checks and
desktop GN generation pass. Modified desktop binary/no-Node runtime not retested.
Renderer ASAR/custom protocols and full M3 remain incomplete.

Navigation-history methods now pass the same ordinary fixture on official
Electron45.2.3 and Pixel PID20014, including serialized PageState restore and
Activity/reference-renderer recovery. Shared upstream native/JS implementations
are used; Android retains AW user-agent metadata during restore to prevent a
reentrant reload. Android Back behavior remains unchanged.

BrowserWindow regression first failed same-document load with ERR_FAILED
(PID20364), then passed on a fresh launch (PID21126). The navigation-order
follow-up below resolves that timing issue. CLI/N-API/fork/fuses,
ASAR and restored ordinary-app recovery pass. No modified desktop binary or
no-Node runtime retest. History evidence.

Follow-up: the same navigation-order failure reproduces on official desktop
Electron45.2.3 (iteration3) and Android (iteration58). The shared LoadURLPromises
fix ignores the previous page's loading stop for queued unstarted navigation;
destruction and renderer loss still abort unstarted promises. The fixed Pixel
passes 100 repetitions, unsupported-scheme/immediate-destruction rejection,
Activity/reference-renderer recovery, BrowserWindow regression and CLI/N-API.
History and ordinary-app regressions are recorded in the
navigation-order evidence.
Modified desktop fix acceptance remains untested. No Android Back policy changes.

Native WebFrameMain identity/lifetime now passes the same public fixture on
official Electron45.2.3 Linux and Pixel25534. Android compiles the original class
and converters; mainFrame/native lookups/tree metadata, stable identity through
cross-origin token swaps, child disposal and destruction of retained wrappers
are verified. AW retains ownership/delegate; its observer forwards lifecycle.
Renderer-dependent methods and the JS frame ipc getter remain absent on Android;
no unbound endpoints or no-op methods are presented as IPC. Normal WebContents
InitializeJS is covered by the later managed-window gate below. Build/typecheck/bundle,
Android headers and desktop GN generation pass; modified desktop/no-Node runtime
not retested. Frame evidence.

Next: real associated Mojo startup/preload/contextBridge/IPC and remaining native
WebContents services. Source audit and
ordering are recorded without adding no-op API bindings.
[Navigation and next initialization gates](ANDROID_WEB_CONTENTS_INITIALIZATION.md).
Evidence.

Native frame event follow-up: frame-created now forwards the original lazy frame
accessor and speculative-frame filter. The same fixture passes official
Electron45.2.3 Linux and Pixel27767: child-created before child dom-ready,
main-frame dom-ready, exactly-once events, and safe stale accessor/lookup after
deletion. No Electron renderer service/preload/IPC is enabled by this change.
The initialization guide records the real renderer/bootstrap/associated-IPC
boundaries. Generated-bundle inspection confirms dialog and BrowserWindow access
remain lazy; the desktop dialog binding is not a WebContents module-load blocker.
Frame event evidence.

Managed WebContents initialization: Android now loads the original WebContents
module and runs the shared native InitializeJS body for each managed BrowserWindow
before its window creation event. Original JS `_init` and BrowserWindow `_init`
bodies run; temporary Android history/loadFile initialization is removed.
Native ID/frame/DevTools-target/list lookups share the original desktop functions.
Identical public fixture passes official Electron45.2.3 Linux1902748 and
Pixel30792, checking actual initialized JS handler objects, immutable IDs/history,
exactly-once contents-before-window ordering and lookup invalidation after destroy.
This initializes the real IPC handler container, not renderer IPC transport.
Reference/diagnostic wrappers remain metadata-only; preload/privileged options
are still rejected. Console observation/dialog/focus/window.open and other
unported methods remain incomplete. Evidence.

AW renderer extension: the opt-in Electron-owned NativeInitializationHook installs
AW-derived main/renderer clients and preserves original AW thread/frame/document
callbacks. Exact Pixel main/child frame tokens and renderer PIDs match native
callbacks; a replacement renderer also runs them. This is a composition point,
not preload or IPC. Default no-Node entry selection is unchanged, and no Chromium
patch is needed. [Contract and acceptance](ANDROID_RENDERER_CLIENT.md).

Associated frame control: the real ElectronApiServiceImpl now hosts the original
ElectronFrame interface on Android. Original browser request/loading methods,
renderer script execution/result callback, structured serializer and browser
reply handling are used. Official45.2.3 Linux1911862 +Pixel7257 pass round trips,
cyclic/typed/BigInt/Map values, large payload, promises/errors, isolated worlds,
activation and navigation/destruction rejection. Android reference execution is
denied by a native live-owner/current-primary-frame check. Application messaging
and preload remain pending, with no ordinary ElectronRenderer receiver registered.
Init regression8296, CLI/N-API/fork/fuses and restored ordinary8902 recovery pass.
The recovery harness now waits for a unique localStorage backend acknowledgement
before crashing the renderer; it previously could kill an in-flight cache write.
The same APK passes the stronger check. [Scope and evidence](ANDROID_ELECTRON_FRAME.md).

Browser IPC backend: a single optional AW post-registration binder hook preserves
the original browser client and feature state. Original Electron frame receiver,
event, reply channel, native dispatcher and JS setup now run in the browser. A
native renderer probe verifies exact sender identities, original dispatch order,
async structured invoke values and errors, and reconnecting after a frame-token
swap. Exact PID/token logs prove subframe/reference disconnects; no unauthorized
messages arrive. Probe is development-only/default off; no ipcRenderer facade,
preload or renderer Node VM is installed. Existing frame/init/CLI/ordinary recovery
regressions pass. New Chromium patch clean replay, header checks and desktop/
no-Node GN generation pass; modified desktop/no-Node runtime are not retested.
[Scope, remaining gates and evidence](ANDROID_PRELOAD_IPC.md).

Sandboxed preload and unchanged dialog gate: actual ElectronSandboxedRendererClient,
frame observer, contextBridge and ipcRenderer now run on AW's renderer, with no
renderer Node VM. Original Session filtering/order and per-window preload startup
are delivered before commit to authorized managed primary frames. Identical preload
fixture passes official45.2.3 Linux and Pixel; unchanged dialog app passes actual
owner invoke / child send / OK+Cancel / distinct contents / default Session and
page isolation. The initial Android output had black/red-yellow surfaces despite
correct compositor captures. User-requested same-build retry preceded any fix.
A host-only shared render-thread EGL context with per-window surfaces fixes the
visual path; user confirms visible child controls and clean native animation.
[Current scope, limitations and evidence](ANDROID_SANDBOXED_PRELOAD.md).

## Public browser message gate

- [x] Share original WebContents native Send/SendInternal/SendImpl with Android.
- [x] Enable original WebFrameMain.send, public sendToFrame and event.reply.
- [x] Keep native owner/type/current-primary authorization; reject foreign-window IDs.
- [x] Preserve fixed isolation/Node-off prefs after AW/content recomputation using
  one optional hook patch (402 total patches, 258 Chromium).
- [x] Same ordinary fixture passes official45.2.3 Linux and Pixel across three
  document loads, including structured clones and no-preload safe drop.
- [x] Unchanged dialog OK/Cancel, CLI/NAPI/fork/fuses, Activity/root-renderer recovery.
- [x] Original manifest/main restored; exact owned staging removed; CLI refreshed.
- [ ] Full context release/pending-message and managed-window restoration coverage.
- [x] Pending invoke results/rejections and script calls across navigation and
  destruction; peer and replacement isolation (same APK, stock desktop baseline).
- [ ] Explicit presentationHints native role/placement/transition adapter.

Acceptance: m3-browser-messages-runtime.json.

## Pending IPC lifetime gate

Same ordinary ipc-lifetime-app passes official Electron45.2.3 Linux and Pixel.
Two delayed invokes per teardown exercise late resolve/reject after cross-origin
navigation, same-origin document replacement and destruction. Pending script
calls reject; fresh document IPC works; disposed-frame sends warn and destroyed
event.reply is a no-op. Peer and replacement windows are unaffected. Android's
same-origin RFH reuse is covered. No native/APK changes or rebuild were needed.
Original manifest/main restored and exact owned staging removed.

[Scope and next recovery boundary](ANDROID_IPC_LIFETIME.md).
Acceptance.
Managed-window renderer-loss/Activity recovery and exhaustive context-release/GC
coverage remain pending; existing root-reference recovery is a separate result.

## Managed renderer-loss recovery gate

- [x] Baseline: renderer loss destroyed managed windows while Node survived.
- [x] Preserve native window, Electron WebContents/IDs, Session, preload and parent;
  rebind only authorized replacements in the same native BrowserContext.
- [x] Copy controller state, retire old frames/IPC and queue handler navigations.
- [x] Original shared asynchronous app-first/WC crash event emit; AW classification
  for managed Android crashes; original reload APIs shared with desktop.
- [x] Root renderer recovery replaces only its view, avoiding Activity recreation.
- [x] Identical stock desktop/Pixel fixture: delayed and immediate handler reload,
  fresh isolated preloads/IPC, history and normal close after recovery.
- [x] Visible unchanged dialog content/OK reply after owner recovery; original
  dialog, pending IPC, CLI/NAPI/fork/fuses and ordinary root recovery regressions.
- [x] Original app restored; owned staging removed; CLI refreshed.
- [x] Configuration Activity recreation with live managed windows (retention gate).
- [ ] Broader native-service migration/background/failure-mode qualification.

[Contract and limits](ANDROID_WINDOW_RECOVERY.md).
Evidence.

## Configuration Activity retention gate

- [x] Separate configuration retention from normal Activity finish/clear-top.
- [x] Live managed AW contents adopt into detached application-context containers,
  then fresh Activity containers; no document reload or Electron wrapper replacement.
- [x] Rebuild Dialog geometry/modal/animation configuration, restore show order,
  preserve hidden windows and reject stale Activity/renderer-view callbacks.
- [x] Same physical contents/frame/preload/DOM/input state and pending IPC survive
  two genuine night-mode configuration recreations on the Pixel.
- [x] Hidden surface reuse and exactly-once normal closure afterward.
- [x] Android screenshot verifies retained modal child above owner/root.
- [x] Renderer crash/reload after adoption, terminal clear-top/core window tests,
  CLI/NAPI/fork/fuses and final ordinary Activity/root-renderer recovery regressions.
- [x] Original night setting/app manifest/main restored; exact owned staging removed.
- [x] First Android constructor presentationHints subset: dialog placements/offsets/native animation.
- [ ] Full transition policy, other roles and host-manifest mappings.
- [ ] Process-death/background/failure-mode and native resource reclamation qualification.

[Contract and limits](ANDROID_ACTIVITY_RETENTION.md).
Evidence.

## Dialog positioning and demo gate

- [x] User confirmed placement presets plus offsets rather than CSS positioning.
- [x] Android BrowserWindow/BaseWindow presentationHints role dialog, anchor presets,
  finite numeric/px/% offsets, system/none/pop-up-from-bottom and strict validation.
- [x] Native placement in available Activity bounds, owner centering and final clamp;
  offsets remain stored through configuration reattachment.
- [x] Five real BrowserWindow/IPC examples with TE2-style reusable HTML card.
- [x] Native frame/screenshot acceptance: bottom edge/center,24px lift,16px corner,
  percentage offsets; original IPC OK/Cancel and isolated page globals.
- [x] Same raised dialog survives two configuration recreations; retained-window,
  CLI/NAPI/fork/fuses and ordinary Activity/root-renderer recovery regressions pass.
- [x] Corrected permanent examples on file:///android_asset/index.html; no staged owner.
- [x] Close X, centered fade in/out, bottom pop-up/down, independent exit or none.
- [x] Android compact width with10 logical-pixel edge padding; stock desktop keeps500px.
- [x] Corrected demo Pixel/desktop choices, native frame/resource selection, two Activity
  recreations and CLI regressions pass; original package/main unchanged.
- [ ] Complete manifest policy/type declarations, roles, interruption/IME/accessibility
  qualification and independent presentation artifact extraction.

[Contract](ANDROID_PRESENTATION_POSITIONS.md).
Evidence.

Corrected bundled demo acceptance: evidence.

## Dismissal and Android-only rounding follow-up

- [x] User-reported missing exits: inert native image after actual Electron teardown.
- [x] Android cornerRadius0..256, default0; final GPU mask independent of page CSS.
- [x] Translucent main/backing surfaces prevent opaque black cut corners.
- [x] Faster native ImageView exits, pop160ms/fade120ms; effective system scale reset1x.
- [x] Pixel five choices/configuration retention, native-only square-CSS test,
  radius validation/close cancellation, stock desktop and CLI regressions.
- [x] User-confirmed CSS-like animationTiming: x multiplier, ms/bare number duration,
  default1x/system policy; six mixed12px/24px cases, protected first unchanged.

Evidence. Current Git HEAD identifies the source checkpoint.

Six-case timing/scaling/validation and final APK acceptance: evidence.

## Reference host chrome removal

- [x] Remove native URL/back/forward toolbar and its widget/keyboard handlers.
- [x] Root web content fills the inset-safe Activity area; no replacement HTML chrome.
- [x] Six dialog results/configuration retention and native bounds remain valid.
- [x] Controlled root renderer recovery restores the same page and viewport in the
  same browser process; CLI regression passes. Native DSO unchanged.

Evidence.

## Bundled dialog interactions and pickers (verified)

Contract: [ANDROID_DIALOG_INTERACTION.md](ANDROID_DIALOG_INTERACTION.md).

- [x] Same bundled page in a genuine Electron owner; background IPC dismissal.
- [x] Native focus events and TE2 policy inspected; app switch retains the dialog. Android outside taps keep child focus, so background page clicks use actual IPC.
- [x] Modal input blocking and restored interaction after Cancel, verified with physical user input.
- [x] Actual TE2 picker with Node fs browsing, hidden entries/symlinks, IPC-selected real path and cancellation.
- [x] Native Android picker with copied fs path plus original URI over IPC; physical selection/cancel and Termux byte readback verified.
- [x] After those pass: [draggable title-bar feasibility investigation](ANDROID_DRAGGABLE_DIALOGS.md), no implementation.

The picker exposed an Android Node directory-scan allocator mismatch, fixed with
an Electron-owned Node patch; see [ANDROID_NODE_FS.md](ANDROID_NODE_FS.md).

Policy-label follow-up: first-popup dismissal opt-out is explicit; eligible
examples are marked Background dismiss, centered fade is LOCKOUT DEMO, and the
IPC-dismiss button is disabled with a live explanation when inapplicable.
UI-only acceptance; native DSO
is byte-identical to the interaction gate.

## Opt-in native window dragging (bounded gate verified)

Contract: [ANDROID_WINDOW_DRAGGING.md](ANDROID_WINDOW_DRAGGING.md).

- [x] Strict android.draggable boolean and default opt-out; first popup preserved.
- [x] Genuine CSS region route through optional AW delegate hook and original ordered region conversion.
- [x] Physical native drag/clamping with no-drag controls and modal/IPC preservation.
- [x] User position retained across hide/show and Activity adoption, with reclamping.
- [x] Navigation/fresh-document reload retirement/restoration and normal close/regressions; recorded evidence.
- [ ] Destructive shared-renderer-loss qualification for this adapter; owner/child share an isolate, so no forced crash was issued in this gate.

## Dialog text entry and per-window overscroll (user accepted)

- [x] First bottom dialog text field and validated real child -> main -> owner IPC result.
- [x] Android overscroll auto/none hint, default unchanged; demo dialog/picker opt-out and retention paths.
- [x] ARM64 APK build, Java/errorprone and local asset/syntax checks pass.
- [x] APK installed successfully, followed by requested standby with no agent post-install launch/tests.
- [x] User reports multiple manual tests and confirms working; commit/push authorized.
- [ ] Recorded per-case IME/edge feedback/lifetime/regression matrix (not claimed by general manual confirmation).

Contract: [ANDROID_DIALOG_INTERACTION.md](ANDROID_DIALOG_INTERACTION.md#text-entry-and-per-window-overscroll).

## Next: native menus and title bars

Preserve actual Electron Menu/MenuItem command/state behavior with an Android
presentation adapter. Start with menu model/bindings and native action dispatch,
then configurable toolbar/floating hamburger or desktop-style menu bar. Keep
title-bar presentation independently configurable and preserve custom/frameless
apps. Host-manifest schema/defaults remain to be chosen. See PLAN M4 Android menu
and window presentation; this checkpoint adds no menu implementation.

## Fallback-first UI foundation (approved direction)

See PLAN M4: five avenues are system fallback, entirely-web app, user framework,
hint/native prototypes, hint/web surfaces. Rich menu/dropdown designs deferred.

- [x] Source: minimal native fallback title on genuine main demo, hideable; no window-control buttons or title-bar hints/web demo.
- [x] Source: automatic genuine IPC owner; remove Enable IPC/preview, native confirmation on same page/IPC path.
- [x] Source: light/night host themes and system-following demo CSS.
- [x] Build/Java/errorprone and local APK asset/ARM64/light-night resource checks for [fallback title anchor](ANDROID_FALLBACK_UI.md).
- [x] Installed; user then authorized regressions. Cold entry, title toggle/reflow and light/dark Activity adoption pass.
- [x] Native physical OK/Cancel IPC, config cancellation, all6 dialogs/TE2 picker/CLI/NAPI/fork/fuses/fs pass; runtime evidence.
- [x] Fix terminal warm-reopen readiness race: stale Electron wrapper outlived Java surface; wait for current native presentation. Eight warm reopens/two cold starts and broad regressions pass; fixed evidence, reproducible script in script/electromux.
- [x] Fix system-bar icon contrast: explicit per-Window appearance and light/night defaults; actual screenshots and Window flags pass both modes, with warm-reopen smoke. Evidence.
- [x] Match status icons to managed page backing color independently of navigation
  bar theme; calculator light-background correction confirmed by user, dark-host
  capture retained, Java-only/native-identical artifact verified.
  Evidence.
- [ ] Qualify renderer-loss path for title wrapper; not destructively tested in this run.
- [x] Basic desktop-looking native menu bar using actual Menu/MenuItem semantics, independent of title visibility; see verified native-menu gate below.
- [x] System light/dark native fallback foundation and demo-page compliance, including bounded recreation tests; per-entry-point limits remain in the audit.
- [x] Consolidated browser/dialog/Menu entry-point coverage matrix; [audit](FALLBACK_COMPATIBILITY_AUDIT.md).
- [ ] Generic dropdown/menu fallback, then hint/native prototypes and web-surface adapters.

The accepted HTML text dialog uses standard BrowserWindow/preload/IPC.

## Native menu bar (bounded runtime gate verified)

Contract: [ANDROID_NATIVE_MENUS.md](ANDROID_NATIVE_MENUS.md).

- [x] Original Menu/MenuItem/template/model sources and original default-menu launch body shared with desktop.
- [x] Android native menu presenter, actual command activation, weak window/menu-session lifetime and stale-input guards.
- [x] Standard per-window/application menu APIs; title/menu visibility independent; six dialogs preserved.
- [x] Bundled File/Edit/View/Help demo; original callback/checkbox/radio/property updates.
- [x] Same ordinary model fixture passes stock Electron45.2.3 Linux.
- [x] Final native/Java/errorprone build, three header checks and local APK ABI/assets/DEX verification pass.
- [x] Installed; user accepted appearance and authorized regressions.
- [x] Android model parity, physical native input/updates/disabled items/hide-restore, title/theme adoption, three warm reopens and broad regressions; runtime evidence.
- [x] Explicit-owner editing-role callbacks: Unicode copy/paste, cut, select-all, undo/redo and readonly protection pass Android/stock; evidence.
- [x] User live validated menu taps and resulting IPC readouts; retain this earlier physical acceptance alongside automated editing-role checks.
- [ ] Dedicated stale-action rejection and renderer replacement qualification.
- [x] Context Menu.popup and native event delivery; see later verified gates.
- [x] Standard MenuItem icons: NativeImage/path, replacement/removal, check/radio coexistence, stock/Android API parity, regressions and user physical/IPC acceptance. Evidence.
- [x] Standard keyboard accelerators: identical 14-check stock/Android OS-key suites, menu/icon/browser-dialog regressions, and user File/More/Edit visual acceptance. Before-input/renderer cancellation and ignore/restore pass. [Contract](ANDROID_MENU_ACCELERATORS.md).
- [x] Native popup keyboard navigation: 11 OS-key groups cover wrapping/skipping, three-level focus return, Enter/numpad/modifiers, 45-row scrolling, model retirement and Back. Menu/icon/browser-dialog and 14 accelerator regressions pass; user touch review reports no apparent issue. Evidence.
- [ ] Physical-keyboard/accessibility/top-bar entry qualification, full nested lifecycle and remaining roles/providers.


## Standard dialog APIs — implementation gate

Contract: [ANDROID_STANDARD_DIALOGS.md](ANDROID_STANDARD_DIALOGS.md).

- [x] Original Electron dialog JS/native binding and settings converters registered in Android build.
- [x] Native caller-defined message boxes, standard results, checkbox and AbortSignal path.
- [x] Native filesystem picker returning actual paths, Home/Shared/Up/path navigation, filters/hidden files; existing provider-import picker remains separate.
- [x] Sync/save/directory/multiple selection explicitly unsupported for first gate.
- [x] Same ordinary API validation/message cancellation fixture passes stock Electron45.2.3 Linux.
- [x] Final native/Java/ErrorProne build, three header checks, ARM64/native/assets/DEX and stock fixture checks; signed with existing matching Termux key, installed successfully (shared UID10364 confirmed). Build evidence.
- [x] User manually tested the installed slice and reports it works; authorized commit. No agent-run Android regressions or detailed physical case matrix claimed.
- [x] Bounded Android API fixture, physical file/directory acceptance and theme/lifetime regressions; evidence. Broader case matrix remains in the audit.


## Opt-in document-provider path (first storage integration after the permissions inventory)

- [ ] Exercise system picker navigation, single and multiple opens, save, and cancellation. Verify unchanged Electron result shapes, independent Node reads and provider-visible writes after close.
- [x] Single-document opt-in: Pixel DocumentsUI selection, two callback fs.readFile opens with matching SHA-256, and cancellation passed. See [acceptance and limits](ANDROID_CAPABILITY_INVENTORY.md#pixel-acceptance--single-document).
- [x] Provider multi-open and single save tested on Pixel. Downloads bytes and fresh-selection Node reads match after fs.writeFile; Back cancels save. [Provider save scope](ANDROID_CAPABILITY_INVENTORY.md#saving-a-provider-document).
- [ ] Hint/config/env selector, capability/error/grant/close policy and read/write/save qualification against unchanged app code.
- [ ] First-class Electromux document/provider API alternative with explicit capabilities.
- [ ] Broader virtual-tree/atomic-save/native-addon/subprocess scope only after bounded acceptance.


## Native filesystem picker presentation and directory selection

- [x] Folder/document emoji replace textual folder tags.
- [x] Nearly full-screen presenter defaults, small margins and flexible file list; future hint overrides remain planned.
- [x] Standard openDirectory and combined file/directory single-selection support; navigate folders then select current directory, canonicalize/revalidate access.
- [x] Permanent directory demo through original Electron dialog API.
- [x] Native/Java/ErrorProne build and signed ARM64/native/asset checks.
- [x] Physical enlarged-layout/file/directory selection acceptance and packaged Node path read/write; runtime evidence.
- [ ] Combined selection and exhaustive picker lifecycle qualification.


## Native picker multiple selection

- [x] Original multiSelections property forwarded to native picker.
- [x] Long press enters mode; tap toggles highlighted eligible rows and count; Back exits mode before dismissing picker.
- [x] Current-directory selections revalidated, canonical aliases deduplicated and standard filePaths array returned.
- [x] Permanent multiple-file demo; selection cleared on navigation/filter change.
- [x] Physical long-press/toggle/count/Back and actual two-path IPC + Node reads; API/dialog/TE2picker/CLI/fs/theme/startup regressions pass. Evidence.
- [ ] Combined directory selection, alias/permission races and exhaustive selection lifetime qualification.


## Standard async save dialog

- [x] Original public save API and result structure; native browser/name field.
- [x] Linux policy: preserve filename, filters, overwrite prompt only when requested.
- [x] IO-thread destination validation; no target creation/truncation in picker.
- [x] Permanent save demo explicitly opts into overwrite confirmation.
- [x] Native/Java/ErrorProne, syntax, stock public API validation fixture, signed ARM64/native/assets checks; installed with existing Termux key. Evidence.
- [x] Physical new/existing/replace-cancel/empty/invalid/cancel paths, no-target-write proof, packaged Node write, replacement-prompt configuration cancellation and broad regressions. Evidence.
- [ ] Unicode/IME, no-confirm-property physical path and exhaustive IO/permission lifetime qualification.


## Compact picker and virtual keyboard

- [x] Hidden path row; top-right Go toggles; Enter/inline arrow navigates.
- [x] Single-line horizontally scrolling path and filename fields.
- [x] Show hidden checkbox in shared footer with existing Cancel/Open/Save buttons.
- [x] Shared IME-aware bounds across file/folder/multi/save modes; Java/ErrorProne/package checks.
- [x] First IME layout physically rejected; native Dialog viewport correction accepted in all four modes with keyboard plus navigation. Evidence.
- [ ] Broader result/lifecycle regressions on corrected container; small/landscape/API29 coverage.


## Native menu cascade placement

- [x] Public native PopupWindow panes replace framework screen-size submenu heuristic.
- [x] Measured row/right/left placement, vertical clamping and compact Back fallback.
- [x] Preserve original Electron snapshots/session/selection bridge; root closes stack once.
- [x] Java/ErrorProne/DEX/ARM64/assets/sign checks; no native command code changes.
- [x] User accepts File/More cascade, nested IPC and final widest-row menu widths; bounded evidence. No broad lifecycle suite requested.


## Main-window IME rendering

- [x] Capture original large flash and remaining keyboard-sized white strip; separate drawable resize from exposed backing Activity.
- [x] Refresh EGL drawable on changed dimensions while preserving shared GL context/resources.
- [x] Restore preferred existing keyboard/window motion; remove animation-sizing and ineffective GL-clear experiments.
- [x] Track managed main-page background and apply to otherwise blank Activity backing; user physically accepts final signed APK.
- [ ] Broader IME-provider, cancellation, transparent-page and recovery qualification; no exhaustive regression claim.

[Investigation and bounded acceptance](ANDROID_IME_RENDERING.md).


## Browser dropdown/dialog fallback audit

- [x] Trace pinned Chromium select popup and managed AW alert/confirm/prompt paths; compare upstream Electron policy. [Audit](ANDROID_DIALOG_PORTABILITY.md#browser-fallback-audit-at-4b2cd2889e).
- [x] Permanent HTML single/multiple popup demos and actual owner IPC results; user accepts including Unicode, read-only DOM/screenshot confirms current selections and acknowledgment. Evidence.
- [ ] Dedicated physical disabled/group/Cancel/Back, light-mode and bounded lifetime qualification; not inferred from general acceptance.
- [x] Source/build: bridge managed alert/confirm to shared original Electron message-box policy, with supported preferences and cancellation hooks. [Contract](ANDROID_BROWSER_DIALOGS.md).
- [x] Same ordinary policy fixture passes stock Electron45.2.3; optional Chromium patch isolated forward/exact-source/reverse replay passes, pins unchanged.
- [x] Installed; user physically tested alert/confirm demo and reports it all works, authorizes publication.
- [x] Android browser-dialog policy fixture passes, including latest regression run.
- [ ] Dedicated physical results/focus/theme/cancellation/lifetime matrix beyond recorded acceptance.
- [x] Source/build: reuse original renderer prompt rejection for managed Android frames; [contract](ANDROID_PROMPT_COMPATIBILITY.md).
- [x] Installed prompt-fix Android API fixture matches stock exact Error in first page script/isolated preload, with/without preload and reload/new window. [Contract](ANDROID_PROMPT_COMPATIBILITY.md).
- [x] Bounded HTML file-input implementation and qualification; see Browser file inputs below.
- [ ] Beforeunload lifecycle parity remains separate work.

## Electron context menus

- [x] Source: shared Menu.popup option parsing/converter, actual Menu/MenuItem activation, independent context sessions and native cascades.
- [x] Source: owner-relative coordinates, closePopup callback, model/state and lifecycle invalidation paths, permanent same-page demo.
- [x] Native/GN/Java/ErrorProne build, syntax, ARM64 package and matching Termux signing; installed successfully. Evidence.
- [x] User review of installed context demo. [Contract](ANDROID_CONTEXT_MENUS.md).
- [x] Bounded qualification: 13 Android popup checks, existing API/dialog/picker/theme/Activity/Node/fs/ASAR/startup regressions. Runtime evidence.
- [x] Automatic native WebContents context-menu event; see native event/selection gates below.
- [ ] Direct stale-input injection, forced renderer/process loss, hardware-pointer and exhaustive resource qualification.

## Browser file inputs

- [x] Source: managed AW chooser callback to existing native filesystem picker; original Chromium File delivery, single/multiple and accept filtering.
- [x] Permanent demo reads real File metadata/bytes; browser request completion shares owner cancellation, distinct from standard Electron dialog results.
- [x] Build/Java/ErrorProne/sign/install pass; native library unchanged. User review completed. Evidence.
- [x] User selection/cancel review, four real File byte comparisons, theme cancellation/identity and reload/reopen; existing API/dialog/picker regressions pass. Evidence.
- [ ] Dedicated Unicode physical selection and forced renderer/process-loss/exhaustive callback qualification.
- [ ] Folder upload, capture providers and writable/File System Access modes.

[Contract](ANDROID_FILE_INPUT.md).

- [ ] Investigate user-observed visual page scale0.25 after file-input qualification; reset/retry stays1x, cause unresolved. Evidence.

## Native context-menu event delivery

- [x] Source: optional AW delegate handler, shared original Electron event/parameter converters, managed primary-frame authorization and weak-document lifetime guard.
- [x] Permanent native-event target/link and ordinary Electron fixture; explicit IPC Open menu button retained.
- [x] Chromium optional patch isolated apply/exact-source/reverse checks pass; upstream pins unchanged.
- [x] Native build/link/package, Termux signature/ARM64/source checks and install pass.
- [x] User review and bounded native API/dialog/Node/lifecycle regression checks passed on final APK. Evidence.
- [ ] Physical long-press/link/selection/editable behavior and stock/lifetime/regression qualification.

[Contract](ANDROID_CONTEXT_MENU_EVENTS.md).

## Selection context-menu placement

- [x] Record user direction: clear selection/handles, hide during scrolling and reanchor after settling, nearest viewport edge for off-screen selections, same logical menu session.
- [x] Source: automatic selection placement, Chromium bounds accessor, gesture/pre-draw tracking, pane suspension and cleanup; explicit coordinates remain authoritative.
- [x] Java/ErrorProne/build/sign/install passed; native library unchanged; exported patch git-am replay passes. Evidence.
- [x] Correct toolbar-state gate and initial notification ordering: event-scoped selection intent waits for independent bounds. APK `9fb21fca` installed; user reports fixed. Read-only inspection confirms anchored visible menu and suspension/resume. Evidence.
- [x] User selection/scroll/overlap acceptance; captured anchored menu and retained callback counts; theme and warm-reopen lifecycle regressions pass.
- [ ] Exhaustive every-edge/IME/Back, forced renderer/process-loss and fresh stock comparison.

[Contract](ANDROID_CONTEXT_MENU_EVENTS.md#selection-placement-and-scrolling--current-follow-on).

Selection-menu follow-on: user approved above-first, below-if-fit, then viewport-contained overlap when neither side fits; preserve menu height instead of shrinking to the unselected strip. Java implementation built and installed as `05d6fbb9`; native library unchanged. User confirms edge case; bounded regression suite passes. Evidence.

## Window focus compatibility

- [x] Source/build: standard focus() to Android native presentation; hidden no-op, modal protection, retained contents and real focus callbacks.
- [x] Expose isDevToolsFocused() absent-inspector false result; preserve original getFocusedWindow().
- [x] Stock focus/query/event/editing/IPC/frame/DOM fixture passes; headless modal behavior recorded separately.
- [x] Android focus transfer/query/events, global editing target/IPC, frame/DOM retention, hidden no-op, modal owner protection and owner focus after close. Evidence.
- [x] Bounded regression: six dialogs/TE2 picker, native/browser APIs/prompt, theme/config retention, CLI/NAPI/fork/fuses/fs/ASAR, cold + three warm starts.
- [ ] Independent native-dialog focus-stealing guard, physical IME/reattachment visuals and exhaustive recovery/lifetime qualification.

[Contract](ANDROID_WINDOW_FOCUS.md).

## Synchronous filesystem dialogs

- [x] Standard sync open/save use existing filesystem presenter and shared nested loop.
- [x] Automated validation, owner-destruction cancellation and libuv resumption.
- [x] Physical message buttons/Back, single/multiple/folder paths, save/overwrite and parentless cancellation.
- [x] Sync-message, native-menu, browser-dialog and async native-dialog regressions.
- [x] Night-mode Activity configuration while synchronous UI is open. Evidence.
- [ ] Broader lifecycle/error qualification.

[Contract](ANDROID_SYNC_DIALOGS.md), evidence.

## M4L — Runtime retention after UI work

Deferred until the UI/presentation/styling work is complete; no runtime changes yet.

- [ ] Define Attached/Detached/Reattached states and explicit close/quit boundaries.
- [ ] Define background/service ownership and Back/task-removal policy.
- [ ] Generalize configuration-only retention; release Activity resources and reattach live contents without reload.
- [ ] Preserve window identity, visibility, parent/modal state, geometry, focus and real IPC; reject stale callbacks.
- [ ] Qualify async/sync modal completion on detach, nested calls and pending IPC using the existing dispatcher.
- [ ] Test repeated reattachment, renderer loss, background execution and separate process-death recovery limits.

[Plan](PLAN.md#m4l--runtime-retention-and-presentation-reattachment-after-ui-work),
[investigation](ANDROID_RUNTIME_OWNERSHIP_INVESTIGATION.md). Thread/process relocation
remains a separate investigation.

## Deferred shared workspace

- [ ] After runtime retention and reattachment, qualify a Termux-launched workspace with an independent Electron calculator and a PTY-backed terminal. Verify guest quit and relaunch, continuous terminal output, focus and IPC ownership. [Milestone](PLAN.md#later-milestone--shared-electromux-workspace)

## Error-box compatibility

- [x] Fix async fire-and-forget behavior: ready native error boxes wait for dismissal.
- [x] User-approved stderr/logcat fallback before app.ready or without usable Activity; original error retained on presentation failure.
- [x] Upstream-derived argument checks, pre-ready result and ready-state modal checks on stock/Android.
- [x] Physical Unicode/multiline and empty-content error boxes; retained identity/DOM and libuv resumption.
- [x] Background Activity fallback returns promptly with verified logcat; original demo restored.
- [x] Sync message/files, native menus and browser/async native dialog regressions.
- [ ] Forced presentation failures, hidden-API denial, early uncaught-exception integration and wider lifecycle cases.

Evidence.

## Bounded menu lifetime qualification

- [x] Model retirement, duplicate close, popup replacement isolation, Activity recreation, renderer crash/reload and owner destruction pass on the installed APK without product changes.
- [ ] Direct stale JNI token replay, queued-input races, nested lifecycle/focus matrix and process-death qualification.

[Contract and limits](ANDROID_MENU_LIFETIME.md).

## Standard menu roles audit

- [x] Record 42 role defaults on stock45.2.3/Android; reload/force-reload owner isolation, cancellable close and parentless quit veto pass.
- [x] Enable and dispatch quit through original Browser::Quit; existing original app lifecycle retained.
- [ ] About, zoom, minimize/fullscreen, local DevTools and spellchecker backend work; platform-specific roles need separate applicability review.

[Audit and qualifications](ANDROID_MENU_ROLES.md).

## About fallback implementation

- [x] Implement standard app About bindings and menu role using native message-box adapter.
- [x] Build/install; seven defaults/custom metadata/menu-role light/dark and Activity-cancel checks pass. OS Back/repeated open qualified; physical OK remains unqualified.

[Scope and current limits](ANDROID_ABOUT_PANEL.md).

## Standard WebContents zoom APIs

- [x] Android level/factor methods and properties, original three zoom menu roles.
- [x] Identical stock45.2.3/Android five-group fixture passes; menu/icon/browser-dialog regressions pass.
- [x] Permanent demo button IPC/readouts and light/dark Activity recreation retain document/process/scale; reset restored.
- [ ] Renderer/process-loss, extreme inputs, zoom modes and renderer webFrame API qualification.

[Contract/evidence](ANDROID_ZOOM_API.md). Automatic OS font scaling remains deferred.

## Minimal Android application-window shell

- [x] Record single-window/no-shell and multi-application-window/minimal-switcher policy, optional disablement and later CSS integration.
- [x] Select bottom strip and initial parentless/non-modal/no-hints classification; explicit override remains later work.
- [ ] Implement two-window switching with retained state/IPC and correct focus/modal ownership.
- [ ] Qualify close veto/return, app show/hide, Activity recreation and disabled-shell behavior.
- [x] Add bounded minimize/restore with persistent shell restore entries; retain documented unsupported cases.

[Design](ANDROID_WINDOW_SHELL.md).

Window-shell basic device checks and four regression fixtures pass. Strip theme correction passes light/dark screenshots and retained-state checks. Shell-specific qualification remains partial; see current evidence.

- [x] Agree document/floating hint, both permanent demos, native title controls, existing ordering and themed background policy.
- [x] Bounded floating title/menu controls, minimize/restore and three-window all-minimized recovery pass; title-paint/backdrop defects fixed.
- [ ] Qualify floating stack, configuration retention, modal ownership and IME.

- [x] Agree separate mode/minimize controls, standard resize/maximize capabilities and main-demo allowFloating opt-out.
- [x] Qualify live fill/float mode switching, preserved floating geometry and corner-grip resizing (user manual checks plus window-mode fixture).
- [ ] Qualify capability guards, mode/resize events, configuration/IME and regressions.

### Bounded gesture tiling

- [x] Implement upper/lower half preview during continued vertical title drag; filled mode stays on button.
- [ ] Physically qualify preview, release, cancellation, drag-away restoration and lifecycle cleanup on installed APK.

### Window activation and selection

- [x] Avoid reattaching an already-active raised window; track managed focus owner across native menu subwindows.
- [x] Raise exposed windows after completed touch/drag and add theme-accent selected taskbar state.
- [x] User extensive physical acceptance of current modifications; six API suites pass including repeated focus/DOM selection/native order and modal protection. Physical gesture and visual checks remain user-reported. See evidence/m4-focus-coordination-runtime.json.

### Bounded window configuration/IME qualification

- [x] Filled/floating active ordering and free geometry across Activity configuration replacement.
- [x] Minimized floating/tiled state across replacement and restored geometry.
- [x] Physical lower-half tiling, theme recreation, drag-away restoration and tiled/floating keyboard open/close.
- [x] Same actual window/contents/frame/document/Unicode text and IPC throughout; original app/demo and dark system theme restored.
- [ ] Broader orientation/device/IME, terminal detach/service/process-death qualification remains separate.

Evidence: window retention. The subsequent floating IME position correction keeps passive layout clamps separate from deliberate bounds changes. See [floating position fixture](../../spec/fixtures/electromux/floating-ime-position-app).

### Three-window taskbar focus correction

- [x] Diagnose main-window late raise after secondary taskbar activation; preserve independent surfaces and overlap behavior.
- [x] Exclude taskbar hit regions from automatic raising and reject queued raises after another stack action.
- [x] User physically confirmed switching between both secondary windows fixed on taskbar-focus APK.
- [ ] Rerun focused API regressions on the subsequent caret-focus replacement.

### Inactive editor caret focus

- [x] Forward native window-focus events to AwContents; renderer input focus requires both local and window focus.
- [ ] Qualify inactive caret, retained editor/selection, context-menu and IME behavior plus updated focus fixture on device.

### Focus animation lifetime correction

- [x] Remove native animation-style restoration after reorder; keep application native styles disabled and explicit entry limited to first presentation.
- [ ] Physically verify no focus-animation thrash with two visible windows, retained birth/close effects, and current caret/menu/IME behavior.
- [ ] Run updated focus/API fixtures on final replacement APK.

### Persistent application workspace candidate

- Replaced independent application-window Dialog focus reattachment with attached
  Activity child ordering and explicit renderer activation.
- Texture-backed AW composition keeps native chrome and browser content in one
  stacking hierarchy; existing modal/owned Dialog presenters remain.
- Focus fixture adds independent-window surface lifetime assertions. Device
  regression, visual acceptance, IME/lifecycle/recovery and media qualification
  remain pending. Do not carry forward prior APK acceptance to this presenter.

- Workspace manual review: user reports earlier issues resolved, identifies tiling
  preview cancellation on small movements. Fixed global-layout invalidation to
  depend on viewport changes; retain armed top/bottom candidate while edge contact
  continues. Build checks passed; new physical gesture acceptance pending.

- User accepted tiling follow-up. Floating lifetime transition candidate adds
  whole-window fade/scale (180ms entrance, 140ms exit), with explicit hints and
  disabled system animation respected. Future hints/CSS controls recorded in PLAN.
  Physical animation acceptance and broader workspace regression remain pending.

- Workspace regression qualification passed on APK edf928cca188: all six API
  suites plus four theme Activity recreations with minimize/recreate/restore.
  Reproducible inactive editor-selection collapse corrected through Chromium's
  existing preserve-on-next-focus-loss hook; original assertion now passes.
  Guarded cleanup and original app hashes verified; dark mode and demo restored.
  Evidence: `evidence/m4-workspace-regression-runtime.json`. Ready for commit;
  no publication performed during qualification.

## Shared-workspace renderer recovery

- [x] Reproduce and fix absent backing-view access during shared renderer recovery.
- [x] Standard native-dialog abort/result/checkbox and menu lifetime across Activity
  replacement, deliberate renderer crash/reload and owner destruction.
- [x] Existing delayed and immediate crash-handler reload fixtures: retained
  Electron identities/session/parent, fresh preload/IPC, exactly-once close.
- Evidence: `evidence/m4-workspace-recovery-runtime.json`. No process-death or
  fresh physical IME qualification implied.

## Android Notification adapter (planned)

- [ ] Original Electron Notification binding/object lifetime and Android presenter.
- [ ] Title/body/icon, show/close/click events, channels and permission handling.
- [ ] Permission denial, replacement/dismissal and stale-callback qualification.
- [ ] Document supported options and distinction from web Notification APIs.

Calculator checkpoint: nativeTheme binding and Android system-theme forwarding pass
cold-start light/dark/override probes; bounded shell adapter passes export and
negative-result checks. External launch/beep and live theme events remain pending.
Command-line, contextIsolation:false and unsandboxed Node preload foundations pass
their bounded checks. The calculator now reaches initial visible rendering with
the explicit relaxed optional-preference policy and managed local-file defaults.
Manual application qualification and unsandboxed orderly-close/capacity work remain.

## Node integration in renderer workers (deferred)

User prioritized native styling first. TE2 does not currently need this setting;
Calculator explicitly sets it false. Native codec use remains a future possibility.
No worker implementation changes have been made.

Before the worker slice, after unsandboxed renderer support works:

- [x] Investigate scrolling/rendering stutter on the physical device.
- [x] Investigate drop-down menus immediately dismissing; trace focus, input,
  lifecycle and rendering events. Compare the earlier Dialog-based presentation
  with persistent workspace presenters without assuming the transition caused it.
- [x] Preserve source/APK references and qualify with user-driven input;
  follow-up focus tests pass on both rendering paths. See ANDROID_RENDERING_INVESTIGATION.md.

- [ ] After unsandboxed frame/preload foundation, propagate standard worker option.
- [ ] Reuse Electron worker Node bootstrap, environment ownership and cleanup.
- [ ] Stock/Android parity for module loading, async work and supported worker types.
- [ ] Concurrent workers, termination, navigation/window teardown and renderer loss.
- [ ] Preserve Node-disabled web-worker defaults and document upstream limitations.

- Explicit contextIsolation:false sandboxed main-world preloads: source/build and
  false/true/default navigation/IPC/prefs plus focus tests pass. Node globals stay
  absent. Fresh sandboxed false-mode recovery/configuration qualification remains
  pending.

- [x] Unsandboxed original Electron Node preload with app UID in a separate child
  service; false/true isolation, navigation, local require/fs and Unicode IPC.
- [x] Stock Electron fixture comparison and sandboxed/unsandboxed coexistence.
- [x] Unsandboxed renderer recovery preserves identities and peer process/state.
- [x] Eight final API regression groups and installed artifact hash verification.
- [x] Electron-owned Chromium patch export and forward/reverse/git-am replay checks;
  pinned dependency revisions unchanged.
- [x] Configurable strict/relaxed optional preferences (flag > environment > true),
  retained isolation/argument guards and private pre-app startup-file selection.
- [x] Managed local-file fetch matches fuse-controlled Electron behavior; opaque
  origin negative case and stock/Android sandbox-mode fixture pass.
- [x] Original calculator manifest/main/preload/HTML/scripts verified, visible UI
  confirmed and initial original-model 2+3 smoke test passes in relaxed mode.
- [x] Final ten fixture groups and CLI/NAPI/fork/fuses/filesystem/ASAR checks pass.
- [ ] Calculator manual arithmetic/input/menu/lifecycle and remote API qualification.
- [ ] Unsandboxed orderly-close wait and service-capacity qualification; preserve
  initial three-window and sequential close-wait timeout evidence.
- [ ] Broader process/resource/environment propagation and native-addon coverage.

See [unsandboxed contract](ANDROID_UNSANDBOXED_RENDERER.md) for verified scope and
the initial four-service/cross-window process-reuse limits.

## Planned styling qualification and Android application integration

- [x] Frost and Slate demonstrate the requested range across native and web surfaces.
- Deferred: Neo brutalism and Synth wave, including their hamburger variants.
- [x] Establish the stock Electron 45.2.3 child-view contract for bounds, ordering, detach/reattach, cross-window moves and retained document state with the child-view-composition-app fixture.
- [x] Build the default-profile Android child-view adapter. Host-side layer ordering (125 configurations) and stock Electron 45.2.3 composition/IPC regression passed. See the [fixture and unit test](../../spec/fixtures/electromux/child-view-composition-app/README.md).
- [x] Pixel default-profile composition: adjacent pane pixels, two targeted taps, focused text delivery, IPC sender/frame identity and cross-window moves passed.
- [ ] Qualify [single-window child views](PLAN.md#te2-compatibility--multiple-webcontentsviews-in-one-window)
      with TE2's extension sidebar, pop-out reattachment and frameless title-bar input.
- [x] Bounded TE2 0.2.356 source audit after child-view qualification (main entry, sidebar and secondary-editor registries; no TE2 launch). Follow up in startup order:
  1. The main module calls `protocol.registerSchemesAsPrivileged` for `te2-desktop` before `app.whenReady()` (index.ts:102). An opt-in pre-WebView declaration and managed navigation/subresource factories are built and installed. Stock Electron and Pixel passed with the real TE2 handler and page assets, matching on navigation, stylesheet, module request, fetch and error responses. [Contract and fixture](ANDROID_APP_SCHEMES.md)
  2. The main runtime calls `session.fromPartition("persist:te2-framework")` before creating its main window (index.ts:1249); the app and extension views request that same partition. Android now selects a persistent WebView profile for the Electron Session, BrowserWindow and WebContentsView. The [two-launch fixture](../../spec/fixtures/electromux/persistent-partition-app/main.cjs) passed on stock Electron 45.2.3 and the Pixel, including same-origin cookie isolation, sharing across the named view/window, and persistence through a cold restart. In-memory partitions, custom session options and direct webPreferences.session remain outside this slice.
     - TE2 Desktop 0.2.356 on Pixel now reaches framework permission policy installation. Its run-profile constructor registers both `session.webRequest.onBeforeSendHeaders` and `onHeadersReceived`. The [header fixture](../../spec/fixtures/electromux/web-request-headers-app/main.cjs) and stock/Pixel results verify real HTTP header mutation, profile isolation and listener removal. The subsequent permission-handler startup failure is resolved. The [clipboard fixture](../../spec/fixtures/electromux/session-permission-app/main.cjs) passed on stock and Pixel. Unmodified TE2 Desktop 0.2.356 cold-started with the existing backend, and the user confirmed the running shell. Qualification
     - Standard window title methods and property passed on stock Electron and Pixel. Native title and taskbar labels followed the individual window, and TE2’s `set_window_title` IPC completed. Retrying built-in file editor navigation reached the content-size getter below. Window title qualification
  3. TE2 derives child bounds from `BrowserWindow.getContentSize()` (index.ts:282 and sidebar-surface-registry.ts:58). Android now returns the measured owner content area; stock Electron and Pixel passed the child viewport fixture. The Pixel returned 527 × 987 DIP for the owner and 527 × 939 for the child below a 48-DIP header. Detached editor placement also uses `window.getBounds()` and `screen.getDisplayMatching()`; both methods now use host window geometry and Chromium display data. Stock and Pixel passed hidden and partial bounds checks.
  4. TE2 calls `webContents.focus()` (index.ts:698) and `insertCSS(..., {cssOrigin:"user"})` on DOM readiness (index.ts:745). Android now routes focus to the owning content view. CSS insertion remains a separate gap.
  5. A managed sandboxed WebContentsView can open TE2’s named blank portal as a parented BrowserWindow using Electron’s window-open handler. Stock and Pixel passed denial, DOM adoption and restoration, and guest retirement on opener teardown. The popup uses the app’s existing options without presentation hints.
- The unchanged TE2 desktop input presenter opened a focused child over Code TE2, returned edited Unicode text and restored editor focus. A parented hidden modal can render its first animation frame before Electron shows it. Stock, Pixel and live dialog results
- [TE2 upstream fixes and regression checks](TE2_UPSTREAM_FIXES.md) tracks the shared dialog sizing and popup viewport changes.
- User review confirms sidebar and extension windows open. TE2 owns their fullscreen-return controls.
- On the shared-UID variant, Node can launch bash and Python by name. The framework launched from TE2 also inherited the Termux executable directory.
- Frameless floating-window hit tests passed with Blink drag/no-drag regions, offset child panes, pane occlusion, and return to fill. Physical dragging and end-to-end checks in the installed editor remain open. A direct editor navigation attempt returned ERR_FAILED through the shell relay. Fixture results and limits
- [x] [Local runtime AAR build](guides/AAR.md): publish the ARM64 GN payload and assemble a clean Gradle consumer with its own launcher, application ID, resources and TE2 shell ASAR. Host verification covers 353 runtime assets, one native library and 3,127 resource symbols.
- [x] Standalone calculator AAR consumer cold-started on the Pixel with its own UID and signer. Calculator arithmetic, demo IPC and Chromium UA were verified.
- [x] Cold-start the TE2 shell AAR consumer on the Pixel and verify shell navigation, module execution, preload IPC, CSS and fetch. Device result
- [ ] Run the full TE2 startup and extension-view flow through the consumer. [Acceptance sequence](PLAN.md#prototype-runtime-aar-for-the-te2-android-alpha)
- [x] Audit host notifications, document grants, shared paths and wake locks. See the [capability inventory and first read acceptance test](ANDROID_CAPABILITY_INVENTORY.md).
- [x] Pixel: app.checkAndroidPermissions returned declared and effective UID grants, denied custom and platform permissions, and an unknown name. All six rows matched Android package records. Empty, duplicate, concurrent and invalid inputs checked.
- [x] Notification delivery awareness: Pixel app-level, missing channel and same-process enabled/blocked/restored channel settings passed.
- [x] Query battery optimization exemption: same-process Pixel allowlist toggle and restoration verified independently of WAKE_LOCK.
- [x] Check filesystem targets and process-local picker grants with `app.checkAndroidStorageAccess(path)`. Pixel acceptance
- [x] Open app details, notification settings and battery optimization settings from Electron JS. Pixel launch and return checks
- [ ] Design the settings and permission UX and porter-facing Android settings/integration API: preferences,
      app identity/icon, permission awareness and user approval/settings flows
      for notifications, wake locks/power, shared storage and other app needs.
- [ ] Define build/install-time versus runtime configuration, reuse existing
      Electron adapters, and qualify denial/revocation/cancellation/lifecycle.
      [Scope and sequencing](PLAN.md#porter-facing-android-application-settings-and-integration-api).
- [x] Electron notification delivery with omitted, local-path and NativeImage content icons. Verified the separate packaged small-icon resource, shade delivery, physical click and programmatic close on Pixel. Acceptance
- [x] User-started Android foreground session with independent CPU-awake toggle, Home/return and two Stop paths. [API](../../README.md#keep-an-android-session-running) · Pixel results
- [x] Java-owned partial wake locks paired with ongoing work notifications. Concurrent ownership, normal completion, timeout and the physical Stop action verified on Pixel. Acceptance
- [ ] After Android integration, run the [ARM64 ThinLTO build](PLAN.md#arm64-android-thinlto-build). Bring it forward on the user’s explicit request.


## Native message-box buttons

- [x] User selected message-box buttons first; shadows follow separately.
- [x] Indexed `presentationHints.buttons` preserves Electron label/result order.
- [x] Resolve `button`, `.default`/`.cancel` and active/focus/disabled states.
- [x] Add border width/color/style alongside per-button colors/radius/padding.
- [x] Host state/specificity tests and ASan/UBSan pass; Android build passes.
- [x] Five device API groups pass with styles; light/dark captures recorded; Calculator/theme restored.
- [ ] User physical button press/ripple acceptance.
- [ ] Box-shadow semantics and rendering (following slice).

## Native CSS outer shadows

- [x] User approved a single outer `box-shadow` and explicit `none` for message boxes/buttons.
- [x] Parse bounded signed offsets/spread, nonnegative blur, color/currentColor;
      reject inset/multiple/invalid declarations; sanitizer tests pass.
- [x] Cached rounded-mask shadow drawable, stable state padding, native button input.
- [x] Android compilation/Java checks pass.
- [x] Final corrected APK light/dark captures inspected; five dialog API groups pass; Calculator/theme restored.
- [ ] User visual/physical interaction acceptance.

## Native message-box template parts

- [x] User approved six semantic parts plus named `presentationHints.parts` metadata.
- [x] Separate styled title/message/detail/checkbox/content/actions; native control/results retained.
- [x] Add font-size/font-weight/margin parsing and typed descriptors; host sanitizer tests pass.
- [x] Android build and Java/type checks pass; styled demo updated.
- [x] Five API groups pass; final light/dark captures inspected after fixture contrast correction; Calculator/theme restored.
- [ ] User visual/physical acceptance; wider accessibility/font-scale qualification.


## Native menu styling

- [x] User approved menu-bar/panel/item/separator types and existing MenuItem.id mapping.
- [x] Constructor classes/style hints and typed snapshot descriptors; no presentation getters during dispatch.
- [x] Checked-state selectors and active/focus/disabled native row appearance; layout frozen from normal state.
- [x] Fonts/colors/padding/borders/corners; native commands/indicators/icons retained.
- [x] Host sanitizer tests and Android/Java build checks pass.
- [x] Correct lifetime driver handshake passes on initial unchanged APK.
- [x] Final theme-corrected APK: light/dark navigation and typed colors, model/icon/role/lifetime qualification; captures inspected.
- [x] User visually accepted held light-mode menu demo.
- [ ] Menu shadows and state layout changes deferred.

Contract: [native menu styling](ANDROID_MENU_STYLING.md).

## Later native-window styling

- [ ] Extend the shared GTK 4-referenced CSS subset to host-owned full-size,
  floating and dialog-window containers, title/control chrome and shell/taskbar.
- [ ] Inventory window types/parts and classes/IDs; reconcile existing in-code
  hints, appearance states and transitions with the shared precedence.
- [ ] Qualify appearance changes without changing Electron window behavior,
  Chromium content rendering, accessibility or surface/input lifecycle.

Scope: [later native-window styling](PLAN.md#later-native-window-styling).

## Native filesystem-picker styling

- [x] User approved shared named parts, mode classes and bounded styling scope.
- [x] Standard open/save hints, typed resolver and native root/part/row adapters.
- [x] Permanent demo checkbox for styled/default picker comparison.
- [x] Final build/typecheck/Java and sanitizer checks.
- [x] Installed Termux-signed ARM64 update; standing by without launch/tests (user gate).
- [x] Light/dark styled picker cancellation/captures, metadata validation and sync-file owner/IPC/libuv tests.
- [x] User physically validated single/multiple/folder selection, save/overwrite confirm/cancel and path/filename IME resizing.
- [x] Follow-up source adapters: filter-panel/filter-row parts; overwrite via existing message-box types + overwrite class; managed Chromium chooser via native style transport.
- [x] Follow-up build, sanitizer checks and Termux-signed ARM64 installation; standing by without launch/tests.
- [x] Follow-up light/dark filter selection/reload, overwrite Back/Replace, and browser single/multiple cancellation qualify on final installed APK.
- [ ] Browser successful file delivery remains a separate follow-up acceptance check.

Contract: [native filesystem-picker styling](ANDROID_PICKER_STYLING.md).

### Picker top-row demo and interactive tests

- [x] Permanent demo includes outlined Home/Shared/Up and blue Go/path arrow.
- [x] User authorized keyboard/API interaction tests, excluding taps/scroll gestures.
- [x] Navigation-demo APK built/signed/installed; matching CLI refreshed.
- [x] Final installed-APK six-group picker/filter/overwrite/browser-input cancellation qualification; original app/theme restored.

## Common native styling baseline gate

- [x] User selected solid backgrounds, typography/spacing, borders/corners, outer shadows and CSS state transitions; no gradients/images/keyframe expansion yet.
- [x] Coverage matrix and staged shadow-first/transition-next order recorded.
- [x] Picker-button and menu bar/popup shadow source adapters; uniform shadow groups and bounded menu envelopes.
- [x] Final shadow build/host checks and Termux-signed ARM64 installation; standing by without launch/tests.
- [ ] Shadow physical/input/IME/model-refresh qualification.
- [ ] Remaining control/container shadows, margins and native-select style adapter.
- [ ] Shared CSS state transitions and full baseline reconciliation before expanding surfaces.

Contract: [common native styling baseline](NATIVE_STYLING_BASELINE.md).

### Picker path-row geometry correction

- [x] User capture/native geometry proved field/button height/center mismatch and shadow width loss.
- [x] Matched native border boxes, centered path text, full-width icon action plus shadow space.
- [x] Bundled vector/PNG-replaceable resource Button and list-frame demo styling.
- [x] Final installed APK passes light/dark IME geometry checks; user physically confirms fixed; app/theme restored.

- [x] Permanent styled picker demo uses the test dark palette; build/sign/install and source palette checks pass.
- [ ] Revisit native picker physical layout later (user deferred 2026-11-16); continue shared CSS state-transition styling next.

### Native CSS color-state transitions

- [x] User selected colors first and following Android animation scale/disabled animations.
- [x] Bounded CSS transition shorthand, typed descriptor and shared native button/menu/picker state controller.
- [x] Host parser/resolver ASan/UBSan checks; Android build/Java/ErrorProne checks.
- [x] Termux-signed ARM64 APK installed; initial stand-by gate subsequently lifted for the recorded regression runs.
- [x] Production controller on real Android Views: 42 timing/easing/retarget/lifetime/scale checks pass; full adapter-to-screen qualification remains separate.
- [ ] Shape/shadow transitions and remaining adapter coverage.

Contract: [native color transitions](ANDROID_STYLE_TRANSITIONS.md).

- [x] Native ripple regression: zero-layer access reproduced in Android test; guarded non-mask shape extraction passes empty/mask/content/direct/null cases.
- [x] User confirms styled picker correction; final APK picker and broader native styling regressions pass.

- [x] Final menu-radius-corrected APK: 15 menu/message/picker API/style regression groups pass; original app/theme restored. See evidence.

- [x] Disposable timing APK removed, animator scale restored, staged nested-menu fixture and Calculator backup unchanged; timing evidence.

### Menu shadow clearance, margins and floating backing

- [x] User selected bar and popup-panel margins; install then stand by.
- [x] Per-edge cached native blur-mask extent; separate shadow border box and CSS margin/padding.
- [x] Nonnegative bar/panel margin adapters, normal-state freeze and bounded popup placement.
- [x] Owner-themed opaque menu slot behind margin/shadow clearance; no web-content backdrop change.
- [x] Host parser ASan/UBSan, Android native/Java/ErrorProne build and new drawable check compilation.
- [x] Device shadow pixel comparisons, eight light/dark geometry profiles, context/native-bar anchoring, model refresh and floating backing checks; physical under-shadow IPC input passes.
- [ ] Fresh selection-menu/handle touch regression and supplemental native File Tab traversal qualification.

- [x] Termux-signed ARM64 menu-spacing APK installed successfully; standing by without launch or device tests. Build evidence.

- [x] User-corrected anchored bar shadows to paint overflow over content; no shadow-induced layout padding/height or hit region. Popup allowances retained; visual/input acceptance pending.

- [x] Corrected paint-overflow APK installed successfully; no launch/tests per review gate. Build evidence.

- [x] User visually accepts installed menu-shadow overflow correction and authorizes commit/push. Expanded automated device checks remain pending.

- [x] Menu shadow regression acceptance recorded; explicit keep-open File retry retains process/document and leaves the test menu active. Runtime evidence.


### Chromium HTML select styling

- [x] Optional Chromium appearance hook, absent by default; original native selection/lifetime retained.
- [x] Shared typed light/dark descriptors for phone dialog and tablet anchored list; rows, groups and multiple-choice buttons.
- [x] Actual Electron IPC reference fixture: Unicode, disabled/groups, checked options and long list.
- [x] Subsequent authorized Pixel phone keyboard/physical and widened tablet-branch physical checks, light/dark pixels, long-list and popup navigation/destruction pass; tablet keyboard route remains inconclusive. Runtime evidence.
- [x] Select outer shadows/margins have bounded device qualification below.
- [ ] Static panel transition coverage remains part of the wider baseline reconciliation.

Contract: [select styling](ANDROID_SELECT_STYLING.md).

- [x] Select APK native/Java/ErrorProne build, host CSS contracts, patch reverse-check and Termux-signed ARM64 packaging pass; installed successfully, standing by without launch/tests. Build evidence.

- [x] Same select APK passes all six existing menu regression groups and an unstyled native-select fallback check; prior app/two backups, theme, display size and density restored. Tablet keyboard-only selection remains explicitly inconclusive.


### Native select panel shadows and margins

- [x] User approved per-edge viewport clearance, phone centering within the remainder, and facing-margin tablet anchor gap.
- [x] Panel-only normal-state shadows/margins; cached per-edge shadow envelopes separate from CSS padding.
- [x] Optional Chromium anchored-popup geometry hook; margin-only styles retain platform background/elevation.
- [x] Native phone geometry retains original padding/measurement without cumulative layout changes; shadow-area input routes to cancellation.
- [x] Native/Java/ErrorProne build, host CSS contracts, patch reverse check, original Termux-signature/ARM64 packaging and installation pass; standing by without launch/device tests. Build evidence.
- [x] Bounded device geometry/input qualification below; exhaustive lifecycle/accessibility/other-platform qualification remains separate.

Contract: [select panel geometry](ANDROID_SELECT_STYLING.md).

- [x] User-reported delayed paint shift isolated to post-attach elevation removal; native/pixel mismatch exactly62px on both axes. Moved elevation setup to pre-show hook; corrected APK installed and focused two-capture pixel/layout regression passes with zero offset. Evidence.
- [x] Corrected panel shadow/margin geometry and bounded physical acceptance pass in the constraints slice below.

- [x] Follow-up18px opening snap reproduced on single/multiple; startup-video regression rejects previous APK. Moved appearance/natural measurement/shadow/window geometry before show; retained native preferred width. Final video checks pass both cases and settled pixel/layout offsets are zero. Startup evidence.
- [x] Strict 28-case phone/simulated-tablet matrix passes across no shadow, margin-only, asymmetric shadows, large spacing and supported maxima. Native measured option/footer minimums prevent extreme-margin collapse; nonempty tablet anchor bounds prevent extreme-shadow displacement. Final settled paint/native edges match and both startup-video regressions pass. Original combined app, three backups, display and theme restored. Qualification evidence.
- [x] Physical shadow-envelope tap dismisses without selection events; user scroll reaches Extra79 with unchanged native OK/Cancel bounds, then Cancel preserves Alpha/Gamma without events. Temporary marker/options removed; no automated touch/swipe input.

### Picker container and field decoration

- [x] Reconcile the common baseline matrix against current select, menu and color-transition evidence.
- [x] User selected staged container/field decoration first; row/toggle/filter-popup coverage follows separately.
- [x] Source adapters retain native controls, layout weights, fixed template content and safe/IME frame; normal-state margins/shadows surround the border box.
- [x] Native/Java/ErrorProne and host ASan/UBSan checks, Termux-signed ARM64 package verification and installation pass. Build evidence.
- [ ] User visual review; installed without post-install launch/device tests.
- [ ] Light/dark geometry, IME, long-list, input/owner cancellation and extreme-spacing qualification.
- [ ] Follow-up row/toggle/filter-popup decoration and remaining button margins.
- [x] Initial decoration APK passes six main regression groups; dedicated IME check reproduces a 2px field/arrow offset on two same-APK runs, reported before source correction.
- [x] Native PathRow correction builds/Java ErrorProne passes; original Termux-signed ARM64 package verified.
- [x] Corrected APK installed and held; user subsequently authorized continuing. Both final light/dark IME geometry/cancel groups pass: matching field/arrow borders, footer above keyboard; original app/theme restored.
- [ ] Broader narrow/extreme-spacing/long-list decoration qualification and investigation of the separately observed warm-start self-exit.

### Picker row, checkbox, filter-popup and button margins

- [x] User authorized second-stage completion and selected native filter-popup placement with background margin/shadow allowances.
- [x] Source adapters retain real labels/checkmarks, native checked/pressed/enabled states, style-identity recycling and native item hit testing; checkbox focus/callbacks remain on CheckBox.
- [x] Normal margins cover all picker parts; row/toggle state shadows reserve a fixed maximum envelope, and button margins retain shared shadow hosts/parent weights.
- [x] Filter popup keeps native Spinner/ListPopupWindow positioning; explicit CSS shadows suppress native elevation via a popup-only public theme overlay.
- [x] Dedicated fixture and permanent styled-picker checkbox exercise the new decoration.
- [x] Final native/Java/ErrorProne, host sanitizer and real-View test compilation pass; original Termux-signed ARM64 package installed via streamed install. No post-install launch/device tests. Build evidence.
- [x] Fifteen real-View checks pass; disposable test package removed. Six main integration/API groups and both light/dark IME groups pass on the exact row APK; app/theme restored before manual review.
- [x] Physical long-press/multi-select, 80-row scroll/recycle, stable footer and real two-path IPC completion pass. Separate Show hidden physical check and unstyled native fallback/cancellation pass. Runtime evidence.
- [ ] Additional user review: the row-stage picker was retained until the user subsequently authorized the details APK replacement. Keep the sample folder; current install/standby gate is recorded below. Popup shadow-area physical behavior, stress/RTL/TalkBack remain separate.

### Picker details and undeclared host accent defaults

- [x] Preserve exact pre-change demo hints and regression stylesheet in the slate-picker reference for a future framework/windowing project.
- [x] User selected blue by theme, small tintable Codicons subset with declarative mappings, and immediate child counts without recursive sizes.
- [x] Source shared day/night accent resources and contrast-derived selected taskbar text; preserve explicit presentation styles.
- [x] Source vendored/pinned/licensed eight-icon subset, deterministic native vector conversion, current-text tint and startup filename/extension/directory mapping metadata.
- [x] Source demo checkbox `padding: 4px 8px` using the existing adapter.
- [x] Source off-UI file sizes and bounded/deduplicated/cancellable directory counts with in-place label publication and unchanged adapter/selection ownership.
- [x] Native/Java/ErrorProne build, host ASan/UBSan, pinned icon/vector checks, frozen-style hashes, extended real-View compilation and original Termux-signed ARM64 package pass. Build evidence.
- [x] User selected install then stand by, explicitly authorizing replacement of the preserved scene. Streamed install succeeded; no post-install launch/tests/CLI refresh. Saved style and sample files retained.
- [x] User manually accepts picker UI; 41 real-View checks, six main groups and both light/dark IME groups pass on the details APK. App/theme restored; transport/lockscreen interruptions recorded independently. Runtime evidence.

Contract: [picker details and defaults](ANDROID_PICKER_DETAILS.md).

### Message template-part decoration and button margins

- [x] User selected parts first; outer-window margin geometry remains separate.
- [x] Shared bounded decoration host preserves original controls, layout parameters and weights; explicit margins replace native part margins.
- [x] Six message parts support normal shadows/margins; normal-state button margins share the picker path, with state-margin diagnostics.
- [x] Message and overwrite hierarchies are styled before first show. Permanent styled-message demo and fixture updated.
- [x] Native/Java/ErrorProne build, host parser/resolver checks and 46 native-View checks pass.
- [x] Original Termux-signed ARM64 candidate installed; six picker integration/API groups and five message styling/API/sync/browser groups pass. Original app/theme restored; no new physical acceptance claim. Runtime evidence.

### Outer message window margins

- [x] Measure the finished native dialog before show, constrain margins to preserve content, and center within the remaining visible frame. The permanent demo exercises asymmetric clearance.
- [x] Pixel native View checks and all five message styling/API groups passed. Original app and theme restored. Qualification.

### Menu entry decorations

- [x] Add normal margins and bounded state shadows to bar labels and popup rows, including accelerator rows, and normal decorations to separators.
- [x] Pixel light/dark navigation, default model, icons, Activity lifetime and roles passed. Build and runtime checks.

### Native control radius transitions

- [x] Uniform radii interpolate on existing control drawables using the shared state transition controller.
- [x] Host parser, Pixel timing at 0×/1×/2× and installed light/dark menu integration pass. Qualification. Shadow interpolation remains open.

### Native control shadow transitions

- [x] Animate single outer shadow lengths and color through native control state changes. Final Pixel controller checks at 0×/1×/2× and installed light/dark menu navigation passed. Qualification.

### Native Electron window chrome palette

- [x] Startup CSS styles taskbar, active window button, title row, controls and the outer border of floating document windows.
- [x] Pixel light/dark captures verify the task indicator moves with Electron focus and both active and inactive borders paint on overlapping floating windows. Pre-test app and theme restored. Evidence.

- [x] Independent strip and button radii, including zero and active-window overrides, verified by painted corner pixels in light/dark modes and a negative check against previous APK captures. Evidence.

- [x] Explicit modal-backdrop tint/blur for owner-backed Electron dialog windows. Pixel compared declared and undeclared styles, nonmodal sibling, native title and Chromium stripes, modal sharpness and hide/reshow/close restoration. Evidence.

- [x] Permanent demo blur button, black tint via the native dim layer, explicit blur teardown on close/hide, and role-based AW gesture lock verified on Pixel. Evidence.
