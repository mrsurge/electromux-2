# Electromux-2 implementation plan

Post-0.2 milestone: [0.2.1 native presentation DOM plan and acceptance criteria](PLAN_0_2_1.md). Implementation starts after the new TE2 Android ships and the 0.2 baseline is tagged.


Status: M0/M1 device-verified; M2 browser-process Node and native-addon gate verified.
Architecture follows the [2026-11-06 investigation](INVESTIGATION.md).
The opt-in host runs the real browser bootstrap, managed BrowserWindow/navigation
and associated ElectronFrame script control. Genuine sandboxed preload,
contextBridge and ipcRenderer now pass an unchanged preload fixture and the
unchanged dialog app on Android, including user-confirmed visual output.
Managed windows now retain Electron identities through renderer loss and support
application-requested reload. Configuration-driven Activity recreation now retains
live managed documents and pending IPC. Broader API compatibility remains pending.
Managed beforeunload close/veto/override, destroy bypass and activated navigation
promise rejection now pass stock/Android checks, with physical Android Back
acceptance. [Scope and remaining lifecycle gates](ANDROID_BEFOREUNLOAD.md).
App quit cancellation/event ordering and default last-window behavior now match
stock fixtures; Android Activity finish and natural process exit are verified.
[Shutdown scope and remaining gates](ANDROID_APP_QUIT.md).

## Product contract

Input: an ordinary Electron application's package, with its original main,
preload, renderer and dependencies. The host selects its path; applications do
not adopt an Electromux SDK or rewrite themselves around a bridge. Host-only
deployment metadata may select paths/versions, but must not disguise source
rewrites or dependency substitutions. Record all required app changes as gaps.

Use real Electron/Node APIs and Chromium's Android WebView embedder. Android owns
Activity lifecycle, native UI and surfaces. Keep only the Electron fork and its
dependency patch stack. Preserve desktop behavior through isolated Android code.

## M0 — Reproducible workspace and reference build

Verify complete pinned checkout/CIPD state; capture revisions, platform and tool
versions. Preserve the Electron working tree. Inventory every patch target before
running normal Electron patch/setup hooks, then verify application and clean
reapplication from upstream pins. Do not manually maintain dependency forks.

Establish reviewed Android GN args without blindly importing desktop args.
Build/run `//android_webview/test:webview_instrumentation_apk` as a reference,
using the exact pinned checkout and recording stock versus Electron-patched
configuration. Record all failures; do not quietly omit incompatible patches.

Exit: repeatable commands, logs, APK hash, launch/render evidence and patch status.
Budget disk space first; the current disk has about 113 GiB free, not a confirmed
full build capacity. No provider replacement or existing-app overwrite is needed.

## M1 — Electromux-owned Android host

Create an opt-in target under `electron/` following AW's standalone shell path.
Own its manifest, JNI registration, resources, child services and Activity.
Remove test support incrementally, preserving direct AW initialization and drawing.
Load a bundled page, then exercise input, IME, rotation, background/resume and
renderer death. Use a separate application ID.

Exit: standalone APK renders and accepts input without changing system WebView.
Capture native/DEX dependency graph and release-like baseline sizes.

## M2 — Real Electron Node/V8 startup

Resolve the main delegate/browser client/main-parts extension seams first. Build
Electron-managed Node against the same Chromium V8/BoringSSL. Adapt Electron's
JavascriptEnvironment/NodeBindings startup, platform selection, libuv scheduling,
bootstrap resources and shutdown. Do not introduce nodejs-mobile or a replacement
Electron module facade. A narrowly scoped startup probe may precede full API binding.

Exit: real Node built-ins plus Electron bootstrap run, async timers and filesystem
work without UI starvation, and initialization occurs exactly once per process.
Provide symbol/link evidence for the intended V8 linkage and restart behavior.

## M2N — Exposed Electron run-as-Node compatibility

Implementation checkpoint: [Node CLI](NODE_CLI.md) now passes device script, stdio,
addon, spawn/fork IPC and fuse checks using the APK library. The original Electron
node_init bundle and ASAR native bindings now pass packed package/module/FS/fork
tests too; shared unsupported flags match desktop. Full desktop crash-helper
parity and untested CLI modes remain documented gaps. See ASAR evidence.

Required product capability: expose the runtime as a Termux-invocable Node CLI,
using the APK's same pinned Node/Chromium V8 implementation. Preserve Electron's
`ELECTRON_RUN_AS_NODE` dispatch and `runAsNode` fuse behavior. The pinned Linux
entrypoint selects `electron::NodeMain()` before `ContentMain`; this is distinct
from running a persistent diagnostic Node environment inside the GUI browser.
The user also wants an explicit argument selector; its spelling/Android launcher
mapping must be documented as an extension, since the pinned upstream entrypoint
uses the environment variable rather than a `--run-as-node` selector.

Reuse Electron's Node-mode bootstrap (`shell/app/node_main.cc`, `lib/node/init.ts`)
where Android permits, including ASAR and `child_process.fork()` behavior. Design
an Android-compatible executable/launcher path from Termux; do not route CLI
execution through UI intents or a Node-over-RPC backend. Resolve `process.execPath`,
child re-execution, native-library/resource discovery and platform limitations
explicitly before claiming CLI compatibility. The current startup probe is not
this product interface.

Exit: device tests for script execution, `-e`, stdin and stdout/stderr, working
directory/environment/argv, exit codes, native addons, and `child_process.fork()`
using the same packaged runtime. Verify Node-only execution needs no Activity or
renderer, ordinary GUI launches still work, and the fuse controls this entrypoint.

## M3 — One BrowserWindow with real preload and IPC

Ownership constraints and the Android presentation-hints contract are in
[ANDROID_PRESENTATION.md](ANDROID_PRESENTATION.md). Implement the unchanged
single-window path before secondary windows, dialogs and transition adapters.
The first native session service now reuses Electron's cookie notifier on the
existing AW context; see [service integration](ANDROID_SESSION_SERVICES.md).
This is a service-level proof, not a completed JavaScript Session/window binding.
The UI-thread Node prerequisite now passes using the real JavascriptEnvironment
and MicrotasksRunner with an Android epoll/libuv pump. The actual Cookies wrapper
also passes promises/events against those services. Checked Session integration
and full GUI bootstrap remain prerequisites for the ordinary app entrypoint.
Session preload validation now shares the original SessionPreferences registry
with the Android host; registry/filter/recovery checks pass. Permission delegates,
renderer preload execution and contextBridge still need integration.
Initial persistent profile keys now share AW's PrefService through a patched,
opt-in constructor registration hook; the download-path setting survives a full
process restart and is restored by the test. Remaining feature preferences and
permission delegates are pending; download routing is not covered by this gate.
The first typed AW permission adapter now passes native check-handler and live
renderer query/batch-request tests. It preserves platform results, shares the
actual Electron callback attribution helper and retains AW manager ownership.
JavaScript Session/WebContents handler conversion, request/device handlers and
platform permission UI remain pending.
The original native Session class now runs a shared portable core on AW's default
profile, with stable Session/Cookies identity across view/renderer replacement.
The subsequent combined protocol/bootstrap gate now runs an ordinary windowless
Electron app using the real public App/default Session, shared `_init` and
session-created, modern protocol.handle and Session/net fetch. Direct HTTP with
Chromium Session cookies passes; HTTP protocol delegation has the same
ERR_UNEXPECTED gap on desktop and Android. Public default-profile bootstrap is
verified; named/deletable/in-memory partitions, remaining Session services and
WebContents/window/preload/IPC integration remain pending.
[Scope and acceptance evidence](ANDROID_BOOTSTRAP.md).
The native borrowed WebContents ownership gate now passes on existing AW surfaces:
stable identity/Session, GC pinning and destruction invalidation with AW's delegate
preserved. The next raw AW surface factory now builds independent views in native
Android windows and coordinates Activity readiness. Device rendering, show/hide,
owner teardown and Activity/renderer recovery now pass, alongside CLI/ASAR. The
public window and managed WebContents JS gates are described below.
[Ownership and renderer sequence](ANDROID_WEB_CONTENTS.md).
[Surface resource contract](ANDROID_WINDOW_SURFACES.md).
The Android native window lifecycle now uses the original WindowList and shared
NativeWindow close/cancellation notifications. Device cancellation, accepted and
forced close, observer lifetime and Activity transfer pass. The public native
BaseWindow subset now adds original tracked IDs, parent/child relationships and
real JavaScript close cancellation/destruction events. The native BrowserWindow
core now runs the original JS `_init`, owns a distinct AW-backed WebContents and
loads real pages with Electron navigation promises. The original shared loadFile
helper now passes unpacked local HTML, JS/CSS/image resources, query/hash and
missing-file recovery checks on Android and the official desktop baseline.
Native frame identity/lifetime and creation/DOM events now pass. Managed windows
run the original WebContents JS `_init` and shared native InitializeJS with
contents-before-window creation ordering and native public lookups. The original
IPC handler object is initialized, but renderer transport remains pending.
Reference/diagnostic wrappers remain metadata-only. View composition,
remaining WebContents/renderer frame services, renderer beforeunload, App
window-all-closed/quit and preload/IPC services remain pending.
Native lifecycle evidence.
[BaseWindow subset and limits](ANDROID_BASE_WINDOW.md).
[BrowserWindow core and remaining M3 gates](ANDROID_BROWSER_WINDOW.md).
[Ordered WebContents/frame initialization prerequisites](ANDROID_WEB_CONTENTS_INITIALIZATION.md).
The opt-in native entry point now extends AwMainDelegate/AwContentRendererClient
using existing virtuals within this fork, with original AW callbacks retained.
Native renderer PID/frame-token callbacks and renderer replacement are verified;
no new Chromium patch is needed. The associated ElectronFrame service now supports
original WebContents script execution/results with structured cloning, isolated
worlds and lifetime rejection. Raw/reference frames are denied. Original browser
IPC receive/dispatch now passes native renderer Message/Invoke/reply probes,
including frame replacement and denied subframe/reference binding. Original sandboxed
renderer context/startup data, isolated preload/contextBridge and ipcRenderer JS
now pass the [unchanged dialog gate](ANDROID_SANDBOXED_PRELOAD.md). Original public send/event.reply/sendToFrame now pass the
[browser message gate](ANDROID_BROWSER_MESSAGES.md). Managed renderer-loss recovery
now passes its [identity and reload gate](ANDROID_WINDOW_RECOVERY.md). Actual
configuration recreation now passes the [live-document retention gate](ANDROID_ACTIVITY_RETENTION.md).
Process-death restoration and full context-release coverage remain pending. The
[pending-reply lifetime gate](ANDROID_IPC_LIFETIME.md) now passes late results and
rejections across cross-origin/same-origin navigation and window destruction,
including same-RFH document replacement on Android.
[Renderer composition boundary](ANDROID_RENDERER_CLIENT.md).
[Associated frame API boundary](ANDROID_ELECTRON_FRAME.md).
[Next preload/IPC integration sequence and source constraints](ANDROID_PRELOAD_IPC.md).

Resolve AwBrowserContext/ElectronBrowserContext and WebContents factory ownership
in a small written design before adapting window APIs. Preserve session/profile
identity. Wire an Android NativeWindow/presentation adapter to the existing JS
bindings; adapt renderer clients, document-start preload, contextBridge and IPC.
Reuse Electron app package/ASAR resolution and its normal entrypoint semantics.

Exit: minimal ordinary Electron package executes `app.whenReady()`, creates a
BrowserWindow, loads local content, runs its original preload and completes a
renderer/main request/event round trip. Prove document ordering/isolation and
navigation/renderer-recreation behavior. Successful HTML display alone does not pass.

M1–M3 form the first Android-hosted Electron proof of concept: pinned upstream
checkouts plus patches reproducibly maintained in this Electron repository.

## M4 — Unmodified application trial and measured compatibility

Pin the calculator source used by Electromux-1 as an initial unrelated app;
verify original package files/hashes and use its actual dependencies. Run through
Electron's loader rather than the Electromux-1 scoped module facade. Record API
failures and Android mappings one at a time: menus, dialogs, navigation, theme,
close/quit, extra windows and dependency/native-addon requirements. Implement
supported behavior; expose unsupported operations explicitly.

Android optional unsupported BrowserWindow preferences use strict handling by
default. The user-selected `--fail-unsupported=false` /
`ELECTROMUX_FAIL_UNSUPPORTED=false` policy permits warning-and-ignore fallback;
explicit command-line values override the environment. Preserve malformed-input,
required-runtime and storage-isolation errors. The private host command-line file
allows selection before unchanged app code runs. See
[policy and boundaries](ANDROID_UNSUPPORTED_PREFERENCES.md).

Exit: original app starts and arithmetic/menu/lifecycle checks pass to a recorded
scope; all edits, deferred features and platform differences are listed. Compare
matched device/app/build-mode size, startup, frame timing and memory with the
Electromux-1 baseline. No preset APK saving is asserted.

### Android menu and window presentation

Current priority: proceed toward native styling next. Reconcile the existing
surface inventory and any immediate fallback blockers, then define a bounded
first CSS styling slice using the contracts below. Renderer-worker Node support
and its native-addon qualification are deferred; they do not gate styling.

Use the [UI surface inventory](UI_SURFACE_INVENTORY.md) as the registry of stable
planning IDs, entry points, ownership and implementation status before adding UI
hint adapters. Missing properties inherit; explicit supported values override.
Exact schema/merge/reset rules remain undecided. The user has now authorized the
native styling kickoff: an optional package.json stylesheet entry, native Lexbor
parser investigation, and automatic surface types plus optional classes/IDs.
Start with a bounded native message-box slice; qualify the parser and property
contract before wiring presentation changes.

Keep each native adapter's logical surface identity and presentation boundary
compatible with class/ID mapping, and update the inventory as adapters gain
styling support. Remaining wider compatibility work does not require delaying
the bounded styling slice or replacing existing API/lifecycle adapters.

The porter-owned master stylesheet format is CSS, read once at application
startup with an existing CSS syntax parser and a bounded Electromux resolver.
No browser layout engine or full CSS cascade is planned. It is the primary
home for static native presentation, including bespoke web-window containers.
Use a small, useful subset of **GTK 4's CSS subset** as the reference for supported
styling properties and values; GTK 3 compatibility is not a target. This adopts
the precedent and defined semantics, not GTK's API, parser or entire styling
system. The first message-box property subset and GTK 4.24.1 reference are specified in
[NATIVE_STYLING_FOUNDATION.md](NATIVE_STYLING_FOUNDATION.md); broader coverage
remains incremental.
Keep ownership explicit: Chromium renders app HTML/CSS; Electromux styles the
host-owned widgets and outer presentation containers its adapters control.
System theme values remain defaults wherever no supported override is supplied.
This boundary should allow a future GTK 4 backend to reuse the styling policy
without requiring GTK adoption or a Linux implementation now.
Priority is explicit in-code UI hints over CSS presentation-ID overrides over
named-class defaults over native surface-type defaults over universal defaults
over built-in defaults, with host
constraints always enforced. Web/component code can declare stable presentation
IDs/classes and map requests through existing genuine Electron preload/IPC/main
to native adapters. Current demo uses explicit DOM/example-to-main definitions;
automatic DOM identity extraction and generic stylesheet resolution do not exist.
Java child-widget IDs, selector tie-breaking, property units and exact subset
remain undecided. In-code hints are optional for prototypes/dynamic values. Parsing
once must not freeze system theme or repeat on Activity recreation. See the
[policy detail](UI_SURFACE_INVENTORY.md#global-defaults-and-individual-overrides--agreed-direction).

Implementation gates are tracked in [ANDROID_NATIVE_MENUS.md](ANDROID_NATIVE_MENUS.md);
the first native bar is a source/build gate until explicit device acceptance.

#### Common native styling baseline gate

Before expanding the surface feature set, close the existing adapters' common
styling gaps: solid backgrounds, typography/spacing, borders/corners, outer box
shadows and CSS state transitions. The user selected shadows first, transitions
next; images/gradients and keyframes remain later work. Use the explicit
[baseline coverage matrix](NATIVE_STYLING_BASELINE.md), including the remaining
control/container adapter gaps, rather than treating one styled demonstration as full coverage.
Native window/shell styling remains the later track below. First shadow expansion
covers picker buttons and menu bar/popup panels; review layout/input before
expanding to the remaining containers/controls. Install the next slice and wait
for user review before device testing.

#### Later native-window styling

Extend the same startup stylesheet and resolver to Electromux-owned native window
presentations after the basic native-widget styling coverage. Include full-size
and floating outer containers, dialog-window containers, host-owned title/control
chrome, active/inactive accents, borders/corners, supported shadows and shell/taskbar
appearance. Reconcile existing window presentation hints and transition settings
with the same per-property precedence; define supported types/parts and optional
presentation classes/IDs in the surface inventory before wiring adapters.

Continue using a small useful subset of GTK 4's CSS vocabulary. Keep platform
constraints and native layout authoritative, with unsupported properties diagnosed.
Chromium continues to render app HTML/CSS; these rules style host-owned window
surfaces and chrome. Window identity, IPC, focus/stacking, modality, bounds,
minimize/maximize/tiling and lifecycle retain their existing Electron contracts.
Appearance settings must not silently change those behaviors. Preserve system
light/dark defaults, accessibility scaling, surface composition and input regions.
Qualify styled full-size/floating/dialog windows, active/inactive transitions,
overlap, resize/tiling, IME and Activity recreation before claiming coverage.
Exact selectors, property coverage and timing are deferred to that slice.

#### Five presentation avenues and the fallback contract

1. **System fallback (foundation).** Plain native Android controls following the
   system light/dark preference. Every supported interaction without an app
   presentation override uses this baseline. Preserve each upstream API's result,
   cancellation, ownership and lifecycle contract. Unsupported APIs remain explicit
   compatibility gaps; a generic visual fallback cannot fabricate their semantics.
2. **Entirely web-based app.** The developer/porter implements its interface in
   one application window; supported OS interactions without custom presentation
   still use the system fallback.
3. **User framework.** App-supplied Android XML/Java, Compose, React Native, Lynx or
   other framework implements presentation through a defined adapter boundary.
   Electromux retains real Electron runtime/window/IPC/API ownership; do not force
   the provider to adopt the built-in UI framework or duplicate application logic.
4. **UI hints/native surfaces.** Declarative primitives and user-defined prototypes
   select basic native surfaces: background/colors/fonts/borders/corners/animations.
   Defaults remain usable with no theme or provider installed. Prototype schema,
   provider registration and supported primitives require separate implementation.
5. **UI hints/web surfaces.** Electromux-specific HTML/CSS surfaces reuse real
   BrowserWindow/preload/IPC plus native placement/lifetime/transitions. Extend the
   existing dialog work to menu/dropdown surfaces; bespoke web menu designs remain
   deferred until the user supplies them.

These are presentation choices around the same API semantics. Source edits to
ordinary apps are still compatibility gaps. Keep browser HTML select popups,
Chromium alert/confirm/prompt, Electron dialog, context Menu and application Menu
entry points distinct, including their results and cancellation behavior.
Upstream Electron's window.prompt rejection now passes the same managed-renderer
API fixture on Android and stock Electron; see [qualification](ANDROID_PROMPT_COMPATIBILITY.md). App-defined HTML dialogs
use standard BrowserWindow, preload and Electron IPC, as demonstrated by the
existing dialog and text-field examples.

The bundled demo must open directly in a genuine IPC-enabled main BrowserWindow.
Remove the manual Enable IPC/preview mode; native fallback and custom-window
buttons live on the same demo page and use its real preload/main-process IPC.
The Activity's backing reference contents are not an alternate UI/capability path.
Automatic startup must acknowledge a live native surface on the current Activity,
not a stale Electron wrapper during asynchronous destruction. The bounded demo
warm-start regression is documented in [ANDROID_FALLBACK_UI.md](ANDROID_FALLBACK_UI.md#warm-reopen-race-fixed).

#### Fallback-first sequence

- Minimal fallback title bar on the demo main surface: title only, hideable, a
  native anchor for the menu bar. No close/minimize/maximize/fullscreen buttons,
  no title-bar presentationHints or styling primitive system. A developer can
  replace the anchor with its own web title bar/buttons; no web title-bar demo
  is requested. Menu visibility remains independent of title-bar visibility.
- Basic desktop-looking native menu bar anchored beneath/alongside that chrome,
  backed by actual Electron Menu/MenuItem state/actions. First establish the
  generic native presentation; richer native, hinted and web menu designs follow.
- System light/dark compliant native fallback dialogs and demo page. Test both
  modes and configuration changes, not merely a forced dark theme. The existing
  demo/native theme and system-bar foundation is verified; public dialog entry
  points need their own acceptance.
- Generic browser dropdowns and context/system menu fallbacks, then hint/native
  prototypes and web-surface adapters for those same interactions. Test disabled,
  checked/radio, submenus, focus/dismissal, placement and selection callbacks.
- Standard dialog first gate: [original APIs and native filesystem presenter](ANDROID_STANDARD_DIALOGS.md); use real accessible paths rather than imported copies for showOpenDialog.
- Synchronous message boxes: [Android nested dispatch adapter](ANDROID_SYNC_DIALOGS.md)
  retains UI ownership and real Electron return semantics. Extend to synchronous
  open/save after message-box qualification; keep lifecycle/platform limits explicit.
- [Dialog/picker source audit](ANDROID_DIALOG_PORTABILITY.md): existing native
  presenters are reusable, but demo private bindings do not implement the public
  Electron dialog entry points; managed browser callbacks are separate gaps.
- After the current TE2 built-in app opening issue, audit the public Electron
  API against the pinned Electron 45.2.3 implementation and specs. Cover modules,
  inherited methods, properties and events across processes. Record missing bindings,
  partial behavior and tested parity separately, including APIs TE2 never calls.
- API coverage matrix and per-entry-point regressions before rich providers:
  no implicit claim that a native demo proves Electron dialog/Menu compatibility.
- Browser alert/confirm source/build integration now shares original Electron
  policy through an optional AW hook; [contract and pending Android acceptance](ANDROID_BROWSER_DIALOGS.md).


#### Opt-in Android document-provider compatibility (after fallback/default layer)

The default layer first targets unchanged Electron application calls and real
filesystem paths. After that foundation, add an explicitly opt-in provider mode
behind the same `dialog.showOpenDialog` / `dialog.showSaveDialog` interfaces.
A host hint/configuration or environment selector may choose it; names and
precedence remain undecided. No JavaScript monkey patching.

This is the first storage integration after the [Android capability inventory](ANDROID_CAPABILITY_INVENTORY.md). Android DocumentsUI owns browsing, provider navigation
and selection. Node only needs access to the individual documents the user chose.
The current provider demo imports a copy. Use a separate opt-in Electron adapter
for direct access to the provider document.

- Open with ACTION_OPEN_DOCUMENT, including EXTRA_ALLOW_MULTIPLE for Electron
  multiSelections. Handle a single result URI or multiple ClipData entries.
  Save with ACTION_CREATE_DOCUMENT. The provider may create the destination
  during selection. Qualify this difference from a filesystem save dialog.
- Keep Electron's filePaths/filePath strings and cancellation result shapes.
  Map each returned path independently. A presentation hint is the candidate
  picker selector; leave its spelling open until the prototype.

- Await the system picker asynchronously, register a virtual-path-to-URI mapping,
  then resolve the standard Electron dialog result. Do not block the shared
  Chromium UI/Node thread waiting for selection.
- At a subsequent native Node filesystem open, use ContentResolver and transfer
  an owned file descriptor into the native runtime via ParcelFileDescriptor.detachFd(). Respect requested access,
  truncation/append flags, cancellation and close ownership. Save selection alone
  must not truncate a document; writes begin when the app opens/writes it.
- Establish explicit capabilities and failures for streaming versus seekable
  descriptors, revoked grants, offline/provider errors, reopening/stat, temporary
  file plus rename/atomic-save patterns, and persistence across process restart.
  Native addons and subprocesses that bypass Node's filesystem routing remain a
  separate compatibility boundary. No silent copy-only fallback or universal
  filesystem/drop-in claim without qualification against unchanged apps.
- Offer a first-class Electromux document/provider API as an alternative for apps
  that want explicit URI/grant/capability/error handling rather than transparent
  path compatibility. Its naming/schema and interaction with hints remain planned.

The acceptance goal is drop-in behavior within a measured supported scope.
Prototype and test read/write/close of one selected document before expanding
into directory/tree mappings. Keep the default native filesystem picker available
when provider semantics cannot satisfy the application's expected operations.


Use [the presentation contract](ANDROID_PRESENTATION.md) for optional per-window
role/placement/animation hints, native containers, stable identities and transition
semantics. The first Android-only constructor extension now supports dialog placement
and offsets with native animations; [current scope and demo](ANDROID_PRESENTATION_POSITIONS.md).
Manifest rules, other roles and full interruption/accessibility qualification remain planned.

Include optional per-window Android Back routing in this later presentation stage:
close (current managed-window behavior), opt-in history-then-close, or app-controlled.
Adding standard Electron navigationHistory APIs must not enable automatic Back
navigation for every surface. History retention is a separate policy; exact API
and manifest fields remain to be designed.

Use host-owned per-application manifest/build configuration to select Android
presentation without requiring edits to the Electron app. The loader manifest
is planned; its UI schema and implementation are not established yet. This
configuration describes presentation, not substitute application logic.

Required presentation choices:

- Native toolbar hamburger menu exposing the Electron application menu hierarchy.
- App-owned floating HTML hamburger for the four-theme demo, using the existing per-window menu-bar removal.
- Desktop-style menu bar and optional title bar for apps needing closer desktop
  presentation. Menu and title-bar choices should be independently configurable.
- No additional host application-menu chrome when the app does not need it;
  existing app-provided context menus continue to work through their normal API.

Use the actual Electron Menu/MenuItem model for actions, roles, submenus,
checked/enabled/visible state and dynamic updates. Presentation must not duplicate
command logic or infer that context menus contain every application-menu action.
Standard MenuItem icons now pass bounded stock/Android API, native presentation
and physical IPC acceptance; see [menu icons](ANDROID_MENU_ICONS.md). Standard
[keyboard accelerators](ANDROID_MENU_ACCELERATORS.md) also pass stock/Android
OS-key parity, cancellation and ignore policy, regressions and visual acceptance.
[Native popup keyboard navigation](ANDROID_MENU_NAVIGATION.md) now passes bounded
OS-key navigation/focus/activation and regression checks. Physical keyboard and
accessibility matrices, top-bar entry, remaining role/provider coverage and wider
lifetime qualification remain separate follow-up work.
Keep context-menu positioning/selection distinct from the application menu.
For automatic Android selection menus, anchor outside the live selection with
clearance for text handles, preferring above then below when it fits. If neither
side fits, retain usable menu height and allow viewport-contained selection overlap;
only the viewport limits height and oversized menus scroll. Suspend only native
presentation during scroll/fling;
retain the logical Electron session and finish callback. When motion settles,
reanchor to current selection bounds, or the nearest visible viewport edge for
off-screen selections, accounting for content chrome and IME bounds. Clear or
retired selections/owners must not resurrect a menu. Explicit popup coordinates
remain authoritative. Initial implementation uses no-coordinate popup requests
with an active touch selection; it does not redesign the global CSS policy.

Respect frameless/custom-title-bar app behavior through documented mappings and
explicit host overrides. Test layout/insets, touch access, keyboard accelerators
where available, and menu updates against the original app. Desktop-style chrome
provides a presentation fallback; it does not by itself implement desktop window
management semantics. Defaults and exact manifest field names remain to be chosen
against real app trials. Title-bar scope is constrained by the fallback-first
sequence above; do not introduce title-bar hints or default desktop controls.

The bundled dialog interaction gate is verified: a genuine Electron owner uses
real IPC for background dismissal; physical modal input blocking and restoration
pass; the actual TE2 picker browses through browser Node fs and returns a
selected path; Android's document picker imports a file and returns its path and
original URI, including cancellation and Termux readback. See
[interaction contract](ANDROID_DIALOG_INTERACTION.md) and
acceptance evidence. The discovered
Android Node directory-scan allocator mismatch is fixed in the normal Electron
Node patch stack; [regression scope](ANDROID_NODE_FS.md).

The requested [draggable title-bar investigation](ANDROID_DRAGGABLE_DIALOGS.md)
finds the existing Electron/TE2 CSS drag-region contract feasible with AW region
forwarding and native Android gesture/position handling. The user approved a bounded opt-in native implementation, with its bounded Pixel gate now verified in [ANDROID_WINDOW_DRAGGING.md](ANDROID_WINDOW_DRAGGING.md): reuse
CSS regions, clamp native movement and retain position across window lifetime.
Snapping, resizing and inertia remain future work. This does not defer the larger unchanged-application trial or turn
these demo checks into a full Electron compatibility claim.

### M4Z — Enforced page-zoom policy API

Later in development, after genuine BrowserWindow/preload/IPC and the initial
unmodified-app trial, expose an Android API to forcibly disable pinch-to-zoom
and browser/page zoom for application windows. Preserve Android accessibility
magnification. This is planned work; API names and defaults remain to be designed.

Enforce the policy in the native embedder rather than relying on viewport metadata
or JavaScript gesture cancellation. Cover pinch gestures, double-tap zoom, browser
zoom controls/shortcuts and conflicting programmatic zoom requests. Define how
the policy interacts with Electron's existing zoom APIs, including restoring a
fixed page scale when locking an already zoomed window. Document scope and
inheritance for child windows and embedded views.

Exit: API tests prove the zoom lock survives navigation, reload, Activity
replacement and renderer recovery; scrolling and touch input still work, and
Android accessibility magnification remains usable. Verify both pinch/visual
viewport scale and browser/page zoom independently on a real device.

### Web platform compatibility — navigator.vibrate()

Implement and qualify standard `navigator.vibrate()` for application renderers.
Reuse the pinned Chromium Blink/device-service/Android vibration path, auditing
what is already linked and enabled in the host before adding adaptations. Keep
the standard web API and Chromium validation/security policy; any required
dependency changes belong in Electromux's patch stack.

- Audit Android `VIBRATE` manifest permission, service bindings and hardware
  availability, including the Termux shared-UID build and standalone host.
- Preserve standard numeric and pattern inputs, normalization/limits, replacement
  and cancellation (`0`/empty pattern), and return-value semantics. A successful
  API return alone is not evidence of physical vibration.
- Qualify user activation, document visibility and frame/origin restrictions
  against the pinned Chromium implementation. Check navigation, window closure,
  Activity backgrounding/recreation and renderer loss for stale vibration work;
  verify cancellation ownership across multiple windows.
- Respect applicable Android system policy and handle absent hardware gracefully.
  Record physical device acceptance for pulse/pattern/cancel separately from
  automated API/lifecycle tests, including unsupported-device behavior.

The existing native/Java service path is linked. Both host manifests now declare
VIBRATE, and the permanent demo has Pulse/Pattern/Stop controls. An Android-only
dependency patch repairs platform cancellation; the Pixel service records confirm
the fix. Five API groups pass on stock Electron and Android; the user physically
confirmed Pulse/Pattern/Stop. Wider lifecycle/hardware qualification remains.
[Implementation and evidence](ANDROID_VIBRATION.md).

## M4L — Runtime retention and presentation reattachment (after UI work)

Scheduled after the UI work, including the planned presentation/styling work;
this does not interrupt the current UI sequence. Extend existing configuration
retention into an explicit runtime/presentation lifecycle, informed by Termux's
service-owned sessions and Cefrium's surface detach/rejoin pattern. Preserve the
existing tested nested dispatcher and synchronous modal behavior. Thread/process
separation is a distinct future investigation, not a prerequisite for this slice.

- **Attached:** Activity and drawing Surface are available; existing WebContents
  renders and receives input with appropriate visibility/renderer importance.
- **Detached:** release Activity-owned windows, surfaces and callbacks while
  retaining logical Electron windows, WebContents and Node/application state
  within the surviving process. Suppress rendering as appropriate. Retention
  must not keep references to a destroyed Activity.
- **Reattached:** create fresh presentation containers and reconnect retained
  contents, update dimensions/insets, restore eligible visibility/focus and
  resume rendering without page reload or new Electron identities.

Distinguish presentation detachment from explicit BrowserWindow close/destroy,
application quit, renderer loss and host process death. Define normal Back/task
removal behavior and background-execution/service policy before implementation;
renderer importance is not host-process priority or a guarantee of survival.
Retain hidden-window state and parent/modal relationships. Invalidate stale
Activity callbacks/input tokens; define exactly-once cancellation/completion for
native async and sync dialogs when their presentation disappears.

Acceptance: repeated detach/reattach with stable Electron/WebContents identities,
DOM/JS state and IPC; fresh Activity resources; correct size/focus/input restoration;
hidden and modal windows; pending IPC and synchronous-dialog edge cases; explicit
close/quit; renderer-loss recovery; background execution and process-death limits.
Successful live reattachment must not reload; process-death recovery is separately
specified and cannot promise preservation of a dead JavaScript heap.

[Source investigation](ANDROID_RUNTIME_OWNERSHIP_INVESTIGATION.md),
[existing configuration retention](ANDROID_ACTIVITY_RETENTION.md),
[synchronous dialog qualification](ANDROID_SYNC_DIALOGS.md).

## Later milestone — Shared Electromux workspace

After runtime retention and presentation reattachment, explore a Termux-launchable workspace for independently launched Electron apps and non-Electron tools. Keep the dedicated single-app APK as a deployment option, under its own Android UID or the Termux shared UID. The workspace shell may itself be an Electron app. It owns placement, focus, input routing and task switching. Each guest Electron app owns its main process, IPC registrations and quit lifecycle. A terminal pane can present a Termux program through a PTY. Native tools that supply an embeddable surface are a further integration case.

### Installing and launching guest apps

Provide a Termux CLI installer and a graphical installer backed by the same install operation. A guest bundle carries its ordinary Electron `package.json`, built output (often `dist/`), runtime dependencies, preloads, assets and any launch arguments. Preserve argument boundaries in the manifest. Give each guest a stable app ID, display name, icon and version so the launcher can discover installed apps without starting them.

Stage and validate the bundle under a designated directory in host app data, then activate the complete version and update the install registry. Keep writable guest data separate from versioned code. For an independent-UID host, the CLI hands the bundle to the host for import. Test installation from Termux, discovery after a launcher restart, launch from the UI, and an interrupted update that leaves the previous version launchable.

Use the existing window workspace and taskbar for guest presentation. Qualify two Electron guests that register the same IPC channel, maintain separate app data, and can quit independently. TE2's live extension-view reparenting is the in-process precedent. Embedding an independently running Electron guest still needs a surface and input transport.

Leave a native-view provider slot in the guest presentation design. A future experiment should take an Android library supplied as an AAR, prepare its code, resources and dependencies for runtime loading from private app data, and mount one XML or Jetpack Compose view beside web content. Qualify attach, detach, input and disposal before promising general AAR compatibility. The existing runtime AAR is linked by Gradle at APK build time.

The first acceptance test uses separate shell commands to launch a calculator and a terminal into the same workspace. Start a command that produces output, quit the calculator via its own `app.quit()`, and relaunch it. Verify that the workspace stays available, the terminal keeps its process and output, and the relaunched calculator receives focus and handles IPC independently. Choose the surface transport and supervision model during this milestone.

## M5 — Termux integration

Use a separate signed target/configuration. Verify actual UID, certificate and
filesystem/SELinux behavior; then Node filesystem, direct child execution,
environment, stdout/stderr, readiness, exit and owned cancellation. Reuse
Electromux-1 tests/behavior expectations where applicable, not its Node RPC host.
Do not alter/uninstall an existing Termux installation to make identity match.

Exit: device evidence for direct Termux access and process ownership, plus
background/reopen/recovery limitations. Renderer reload must not repeat launches.

## L — Independent install-once deployment host

Can proceed independently of M2–M4. Specify bootstrap ABI, loader manifest and
immutable artifact layout. Demonstrate on-device Java/Kotlin compilation to DEX
and C/C++ compilation to Android shared libraries. Verify hashes before activating
a version; atomically switch active version, retain rollback and serialize deploys.

Separate JS/UI reload from process replacement. Native/runtime changes require
new processes; validate DEX/classloader/resource behavior rather than promising
arbitrary in-process replacement. Test missing/corrupt artifacts, failed startup,
rollback and app data retention. Measure total deployed bytes as well as APK bytes.

## M6 — Compatibility expansion and maintenance

Prioritize APIs required by real unmodified apps. Add relevant upstream Electron
regressions, Android instrumentation and desktop regression checks. Unsupported
desktop concepts get documented Android mappings or explicit errors. Preserve
patch import/export, pinned dependencies and repeatable clean builds across rebases.

## P — Maven distribution

Publish consumable artifacts for both Electromux-2 and the independently useful
Termux native application presentation window under the user's existing verified
Maven Central namespace `io.github.mrsurge` (confirmed by the user). The second
component's public name and artifactIds remain undecided. Publication credentials
are not provisioned yet.

First define library boundaries and supported Android embedding entrypoints;
the current GN APK target is not already a reusable AAR. Keep GN/Ninja as the
native build authority, with a publication layer consuming versioned outputs.
Evaluate AAR packaging for Android APIs/resources/native libraries, and separate
versioned runtime payloads only where required by the loader architecture. Keep
the presentation-window library usable without Chromium/Node when its API permits;
do not make every consumer download the Electromux runtime. ARM64-only policy
continues to apply to native payloads. An APK remains the installable host product.

### Prototype runtime AAR for the TE2 Android alpha

[TE2 replacement APK, mobile client work and release qualification](TE2_ANDROID_RELEASE.md).

Use TE2 as the first consumer of an Electromux runtime AAR. Package one versioned set of matching GN outputs for ARM64: the Java host and JNI bindings, Android resources and manifest contributions, `libelectromux.so`, and the Chromium/V8 runtime assets. Record the source revision and build profile so the consumer can reproduce the combination. The TE2 Gradle app owns its application ID, signing, launcher, Electron app package and early `te2-desktop` declaration.

1. Publish the prototype to a local Maven repository and assemble the TE2 alpha APK from a clean consumer checkout. Verify that Gradle resolves the AAR and its dependencies and that the final APK contains one copy of the runtime and its required assets.
2. Install the consumer APK on the Pixel and cold-start the TE2 shell. Repeat the qualified `te2-desktop://shell/index.html` navigation, stylesheet, module and fetch checks through the AAR. This first test isolates packaging problems from remaining TE2 API gaps.
3. As persistent partitions and child-view compatibility land, run the real TE2 main entry and extension-view flow through the same consumer. Record the exact AAR version and device results used for the alpha.

The [local Maven build and consumer guide](guides/AAR.md) records the first build-only prototype. The standalone calculator subsequently qualified the AAR on the Pixel, including Electron startup, demo IPC and the pinned Chromium UA. The TE2 shell cold-start gate passed on the Pixel. The full TE2 client also connected to a live framework and retained a Terminal document through detach and reattach. Android settings integration and installed-extension interaction remain release gates. [Calculator consumer](../../spec/fixtures/electromux/calculator-aar/README.md)

### Shared dependency qualification

The packager embeds consumer R8 rules and offers a separate `--maven-dependencies` profile for apps that already use Kotlin or AndroidX. Run the [four consumer builds](guides/AAR.md#check-dependency-compatibility) after Chromium or dependency updates. Keep the bundled profile available until a signed shared-dependency consumer passes device startup, AndroidX initialization, JNI calls, native picker, embedded views and TE2 extension detach/reattach. Check for resource and manifest changes when Gradle selects different versions. Include the Chromium-sourced interpolator and its renamed helper in the attribution audit.

### Developer guides for the alpha

Maintain the [shell APK guide](guides/SHELL_APK.md), [window and API walkthrough](guides/WINDOWS.md), [native CSS and Android UI hints guide](guides/STYLING.md), [AAR consumer guide](guides/AAR.md), and [Java host guide](guides/JAVA_HOST.md) alongside the runtime. For the little-to-no-Java route, deliver a reusable shell plus a documented packaging command that takes an Electron app and produces a signed, installable app APK. Qualify this separately from staging JS into the development host. For the Gradle route, replace the prototype placeholders with the tested Maven coordinates, asset layout, manifest merge and signing steps. Run each quickstart from a clean checkout and install its output before tagging 0.2.

### Standalone shell release demo

Ship the [Frost and Slate demo](../../spec/fixtures/electromux/theme-demo-app/README.md) as the standalone Electromux shell’s first-launch window. Include the little-to-no-Java guide in the APK and make it reachable offline from the demo. Each theme covers the same page, native controls and secondary windows, and each follows system light/dark mode independently of the selected style.

Qualify the signed release APK from a clean install. Switch Frost → Slate → Frost from inside the demo, verify the selection survives a cold launch, and exercise both styles in light and dark mode. Check a native picker, a menu and a secondary window alongside the page. The development fixture currently writes its selection into a writable staged app and uses an ADB shell watcher to restart. The standalone release must complete the switch with only the installed app. Finally, follow the embedded guide to replace the demo with an Electron app, re-sign and verify that only the replacement app opens. The dedicated TE2 APK continues to launch TE2 directly.

### Public artifact publication

Provide version/ABI compatibility metadata, POM/dependency metadata, appropriate
source/documentation artifacts, license notices and PGP signatures. Validate a
local Maven repository and minimal consumer build before Central deployment.
Prepare Central staging/publishing separately from source builds; credentials and
signing keys stay outside the repository. Account/namespace exists per user; artifactIds, authentication setup and actual
publication remain pending.

Publishing requirements: https://central.sonatype.org/publish/requirements/
Android library publication: https://developer.android.com/build/publish-library/upload-library

## Evidence policy

Keep task status in [TRACKER.md](TRACKER.md), compact decisions/resume pointers in
root `.repo_memory.md`, and logs/artifact metadata in a dedicated evidence directory
when experiments begin. Every build/run records source+patch identity, GN args,
toolchain, device/OS, APK hash and exact acceptance scope. Do not commit generated
SDKs, browser binaries, APKs or credentials. No build or test result is inferred
from documentation or a prior version's device acceptance.

The current presentation demo is permanently bundled at
`file:///android_asset/index.html`, with close X, centered fade entry/exit,
bottom pop-up/down, independent dismissal selection and Android-only compact
width/padding. Stock desktop ignores these hints and retains normal geometry.
See corrected acceptance.

Native-only outer radius and actual animated dismissal now have separate
acceptance, including the earlier
failed square-CSS and opaque-backing tests. Per-window animation speed defaults
to system in the proposed API; override form awaits user preference. Keep that
setting separate from native placement, page CSS and Electron lifecycle.

Animation timing now has the user-confirmed multiplier/ms convention, default1x
and explicitsystem policy. See [contract and six demos](ANDROID_ANIMATION_TIMING.md).


## Development-only API inspection hooks (planned)

Explore an explicitly flagged debug controller with per-adapter trigger/inspect/
observe capabilities. Calls must exercise real Electron API implementations and
emit presentation/result events suitable for external screenshots and tests.
Default-off production behavior, controlled connection and destructive-action
policy must be designed before implementation. No transport/schema/flag name is
chosen. The test harness must remain independent of shipped app behavior.

## Minimal Android application-window shell

Before minimize/restore, implement a compact optional switcher for multiple
independent application windows. A single application window has no shell chrome;
ordinary dialog/tool/modal surfaces retain existing policies. Preserve Electron
identity, focus, IPC and cancellable close. Future CSS supplies resolved native
presentation settings, including shell visibility, without owning lifecycle.
[Design and acceptance](ANDROID_WINDOW_SHELL.md).

### Floating application-window shell

Extend the existing window/surface records and show-order state with document
fill/floating presentation and minimize/restore. User selected
`presentationHints: {role:'document', presentation:'floating'}` and separate
permanent fill/floating demo buttons. Native title controls: floating close and
minimize; fill close only with multiple app windows. A system-themed native
backdrop retains restore access when all windows are minimized; later CSS may
override appearance. Keep Electron lifecycle/identity, cancellable close, menus
and modal ownership authoritative. Qualify all-minimized, stacking, config,
IME and modal paths before completion. Runtime presentation switching is separate.

### Live window sizing and presentation

Add a bottom-right floating resize grip and a separate square fill/float title
control, retaining minus for minimize. Keep geometry in existing surface state
and retain WC/IPC across transitions. User selected standard resizable/maximizable
options with Android allowFloating hint; main demo fill-only, secondaries exercise
both modes. Preserve native modal guards and available-area clamping. Qualify
gesture bounds/resize events, state preservation, configuration/IME and regression
behavior before moving to the user's next customization.

Bounded gesture tiling extends the floating shell: top/bottom push-and-hold previews upper/lower workspace halves, release applies, pull-away cancels, and dragging a tiled window restores free geometry. Full sizing remains button-only. Physical acceptance is required before publication; see ANDROID_WINDOW_SHELL.md.

### Floating application-window lifetime transitions

Provide a subtle host-default whole-window fade/scale on first presentation of a
new floating application window and on its actual close. Include native title/menu
chrome. Keep focus/stacking, drag, resize, tiling, fill/float and minimize/restore
free of these lifetime effects; filled windows have no default effect. Explicit
animation hints override the fallback, including `none`; respect disabled system
animations. Close effects retain only inert pixels after Electron teardown.

Later expose this host policy through the existing hints and planned master CSS
resolver: enable/disable, effect, per-phase duration and scale amount. Use the
shared precedence (in-script hints above matching stylesheet rules/defaults),
without letting styling drive Electron identity or lifecycle. No new CSS syntax or
public animation hint names are introduced in this initial default implementation.

## Android notifications — bounded Electron API adapter

Add standard Electron Notification support through Android's notification manager:
title/body/icon, show/close, click/close events, supported-state reporting, channels,
and runtime notification permission. Keep original Electron object/event ownership;
map only supported platform capabilities and document remaining desktop-specific
options. Qualify permission denial, replacement, dismissal, click delivery, owner/
runtime lifetime and stale callbacks. Notification is separate from shell and web
Notification permission APIs; define their relationship before claiming parity.
Keep JavaScript on the standard Electron main-process API: `new Notification({ title, body, icon }).show()`. Accept the upstream optional local file path or `NativeImage` for Android’s large content icon. For the required small status-bar icon, provide a bundled monochrome default and let the porter select a packaged drawable at build time. Keep the adaptive launcher icon a separate package resource. Qualify notifications with no content icon, a local path, and a NativeImage; verify the small icon remains legible in the status bar and notification shade. Schedule delivery after the settings UX and document-provider prototype.

## Rendering and drop-down stability follow-up

Schedule immediately after real unsandboxed renderer support is working. Investigate
the user-observed scrolling stutter and drop-down menus closing immediately.
Compare the persistent workspace presentation with the earlier Dialog-based
presentation where useful; that transition is a suspected comparison point, not
an established cause. Capture frame timing and menu dismissal/focus/lifecycle
events to distinguish rendering stalls from input or presentation changes.
Preserve matched APK/source references and qualify the correction on the device
with user-driven scrolling and menu interaction before broader UI work.

### Deferred SurfaceView support on older Android

Keep SurfaceView as the workspace default on Android 16/API 36 and later,
with TextureView as the fallback on older Android versions. Retain the private
TextureView diagnostic override. This is the accepted current policy; broader
SurfaceView support is deferred and does not block the app-compatibility work.

Later, investigate an owned-child SurfaceControl approach for Android 10/API 29
through Android 15, or another supported ordering strategy. Preserve persistent
window attachment, native chrome, clipping, input routing and Electron identity;
focus changes must not require hiding/recreating surfaces. Qualify overlap,
resize/tiling, transitions, keyboard behavior, Activity recovery and frame pacing
on representative older devices before replacing their TextureView fallback.
The API 36 cutoff is a dependency of our current ordering implementation, not a
general SurfaceView stability requirement. Keep TextureView if the workaround
adds disproportionate complexity. Research: [rendering investigation](ANDROID_RENDERING_INVESTIGATION.md#older-android-composition-alternatives).

## Renderer worker Node integration (deferred)

Deferred by user priority in favor of native styling. TE2 does not currently use
this setting, and the Calculator explicitly disables it. Retain this compatibility
work for a later slice or a concrete app requirement. Native transport-codec
addons are a possible future use case and require separate worker/addon lifetime
qualification. Initial inspection only was performed; no implementation began.

After unsandboxed renderer/frame preload integration, implement the existing
Electron `webPreferences.nodeIntegrationInWorker:true` capability on Android.
Reuse Electron's worker lifecycle hooks and Node environments on Chromium's V8;
retain normal web workers with Node disabled by default. Carry the requested
preference through the actual renderer configuration rather than accepting an
option whose behavior is absent.

Qualify worker require/module resolution, Node built-ins and asynchronous work,
worker-local environment/isolate ownership, concurrent workers, termination during
pending work, repeated creation/destruction, navigation/window teardown and renderer
loss. Match upstream Electron's supported worker types and limitations; explicitly
identify unsupported worker types. Keep frame/nodeIntegration/contextIsolation and
worker settings distinct. API compatibility tests should compare the same app with
stock Electron; do not add a separate engine or external Node service.

## Native styling qualification — four light/dark demo themes

Before the next broad styling expansion, complete the current picker-details
slice: blue light/dark undeclared host accents (including native handles/controls
and selected taskbar defaults), tintable pinned Codicons with declarative app
filename/extension/directory mappings, explicit demo checkbox padding, regular-file
sizes and bounded asynchronous immediate directory counts. Keep filesystem IO off
the UI thread and retain Electron picker/selection/lifetime semantics. See
[picker details](ANDROID_PICKER_DETAILS.md). Runtime accent stylesheet syntax and
full native-window/taskbar CSS remain separate, explicit coverage decisions.

Preserve the [slate picker reference](themes/slate-picker/README.md) for the user's
later purpose-built app using the framework and windowing APIs. Record future
project scope when supplied; saving the reference does not create the app now.

Frost and Slate complete the requested styling demonstration. Further CSS work is paused. Neo brutalism and Synth wave are deferred references. Use the same demo, controls and interactions if those themes resume. Each loader
selects one startup stylesheet and links to the other loaders. Each stylesheet
has light and dark variants selected by the effective color scheme. Keep theme
selection independent of light/dark preference.

| Theme, in perceived difficulty order | Visual direction | Qualification target |
|---|---|---|
| Frost | White or charcoal frosted surfaces, restrained blur and subtly raised edges for a simple Aero-like finish. | Start with the declared modal backdrop blur. Treat translucent title bars, menus and taskbar as a separate challenge. Put contrasting content behind each surface to distinguish visible content, tint and actual blur. Keep controls legible when blur is unavailable. |
| Neo brutalism | Flat fills, strong outlines, blunt corners and hard offset shadows. | Keep the raised edge visible in both palettes and distinguish pressed, focused and disabled controls. |
| Synth wave | Violet, cyan and magenta accents on a dark base or a pale light-mode base. | Try a single colored outer shadow on selected controls. Keep labels readable and the active window recognizable in daylight colors. |
| Flat minimalist | Slate palette, quiet borders and restrained elevation, drawing on GNOME and Material 3. | Use as the low-effects reference. Compare scrolling and window switching under the same workload when qualifying the high-frame-rate goal. |

Frost follows a Catalina-era frosted window treatment. Flat minimalist follows
GTK 4/libadwaita with a slate palette. Each demo has one active theme across the
whole host and its Chromium documents. A shared palette and corner scale cover
window chrome, every menu, alerts, pickers, fields and checkable controls.
Qualify related surfaces side by side in light and dark.

In the shared theme example, remove the native menu bar from the demo window.
Use an HTML hamburger button and a CSS-positioned panel anchored to it inside
the page. All four themes style this same markup in light and dark. Use a
single-column Miller menu: opening a branch replaces the visible list in the
same panel. Back restores its parent list and returns focus to the branch that
opened it. Exercise two nested levels and a leaf that updates a local readout.
Chromium owns drawing, input and focus for the example; ordinary page JS handles
navigation. Existing native menu fixtures cover native menu styling.

Map each example to supported properties, selectors, widget states and owned
surfaces; record any gaps, implement the agreed missing capabilities, and compare
rendered results against the supplied intent. Verify that native interaction,
Electron API results, light/dark behavior and accessibility remain usable across
the themes. Retain reproducible fixtures and visual/behavioral evidence. Schedule
this after substantial widget styling coverage rather than limiting it to the
initial message-box proof of concept.

## TE2 compatibility — multiple WebContentsViews in one window

Child-view composition is the current implementation priority. Follow it with a short audit of the essential Electron APIs used by TE2, then resume Android settings, permission awareness, document selection and notifications.

Use the upstream Electron view API. TE2 0.2.356 attaches its app view with
`mainWindow.contentView.addChildView(appView)`. Its sidebar registry creates
extension views, changes their bounds and removes and reattaches them, including
moving a view between the main window and a pop-out. Qualify the frameless
window option and TE2's own title-bar area alongside this composition.

In the live Code TE2 VSIX UI, the user observed that a tiled extension pane can detach into a framed floating window and reattach with its UI state intact. A menu painted inside the editor document is clipped to that presentation surface. Use Electron's native context menu when the menu must overlap the embedded child. For a combined regression, change visible extension state, detach and reattach, open a menu across the editor/pane boundary, and verify both the retained state and which owner receives the command.

Start with one owner, an app pane and an extension pane. Resize them, move the
extension into a second window and return it. Verify stable WebContents and
document identity, preload/IPC sender identity, focus and IME routing, clipping,
and input at the pane/title-bar boundary. Confirm the shell counts top-level
windows and that detach, explicit close and owner teardown follow upstream
ownership semantics.

## Porter-facing Android application settings and integration API

Plan a dedicated API/configuration track giving porters and applications access
to the Android preferences and integration needed to behave as normal Android
apps. Inventory and define the boundary before selecting names or a schema:

- Application preferences and Android-specific configuration, including app icon
  and other application identity/presentation metadata.
- Permission and capability awareness: current grant/denial state, availability,
  and relevant Android-version or device restrictions.
- User approval/request flows and settings entry points for notifications, shared
  storage access, wake locks/power behavior and other required app integrations.
- Clear separation between build/install-time manifest, resources and icon
  configuration, runtime settings, runtime permission requests, and special-access
  or system-settings approvals. Report which changes require rebuilding the APK.

Reuse actual Electron APIs where their contracts fit, and provide explicit
Android extensions for porter-specific capabilities. Use Android's real consent
and capability mechanisms; permission awareness is not a grant. Define ownership,
Activity availability, cancellation, denial, revoked permissions and return-from-
settings behavior. Audit existing notification, power and storage adapters before
adding duplicate APIs. Keep application configuration separate from CSS appearance
rules while allowing both to be supplied by the same porter-owned package.

Include the [required-set permission and capability query](ANDROID_CAPABILITY_INVENTORY.md#permission-awareness) in the first settings API design.

Schedule the settings and permissions APIs and their user-facing UX after the
accepted Frost and Slate checkpoint. Follow the permission inventory with the opt-in
Android document picker and Node descriptor prototype described above. Then tackle the Android extras: notification delivery first,
followed by an opt-in wake lock associated with ongoing notification-backed
work. Define who acquires and releases the lock and verify cleanup when the
work ends or is stopped. Posting a notification alone must not acquire a lock.

## ARM64 Android ThinLTO build

Schedule a ThinLTO build after the Android document, settings, notification and
wake-lock work. The user may request it earlier for an overnight build window.
Use a separate GN output directory to preserve the incremental development build.
Record the source revision and effective GN arguments, verify ThinLTO is active
for the native runtime, and compare the stripped library and signed APK sizes
with a matching non-LTO build.

## Long-term contingency if Android drops shared UID support

Park this experiment behind the existing roadmap. When revisited, use a separate
prototype branch. Keep the companion APK responsible for Electron main, windows,
preloads and renderers. Run the backend under the Termux UID so ordinary Node
filesystem, networking and subprocess calls retain Termux permissions. First
prove that a command in stock Termux can establish an authenticated connection
to the APK through Binder and a passed socket descriptor. Then test delivery of
a versioned UI bundle, a request and reply, and independent exit and relaunch
of either side. Start with an app that already separates UI and backend work.
Release this fallback only if Android drops shared UID support.
