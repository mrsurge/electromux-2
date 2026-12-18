# Android WebContents initialization gates

The native borrowed WebContents wrapper and BrowserWindow core are verified.
The shared upstream `loadFile` helper now supplies unpacked local-page loading.
Managed BrowserWindows now run normal WebContents JavaScript initialization.
The subsequent [sandboxed preload gate](ANDROID_SANDBOXED_PRELOAD.md) now verifies
original startup/preload/contextBridge/ipcRenderer and the unchanged dialog app.
The sections below retain the scope/history of each prerequisite gate.

## Portable navigation boundary

`lib/browser/api/web-contents-navigation.ts` contains the original loadFile body,
with TypeScript parameter annotations. Desktop's normal WebContents module assigns
that function to its prototype. Android's BrowserWindow module assigns the same
function to the real constructor exported by `electron_browser_web_contents`.
BrowserWindow's forwarding and `_init` bodies are unchanged. The original normal
WebContents module now installs loadFile and initializes navigationHistory;
Android's temporary BrowserWindow-side helper setup has been removed.

Paths resolve against the actual `app.getAppPath()`, independently of cwd; the
helper retains original URL formatting, query/search precedence, hash and type
validation. Loading and promise settlement still run through the real AW native
navigation and Electron LoadURLPromises. No page script is injected to emulate
loading or to add Electron renderer capabilities.

`spec/fixtures/electromux/load-file-app` runs unchanged on official Electron45.2.3
Linux and Android. It exercises relative/absolute filenames with spaces, Unicode,
`#`, query arrays/search precedence/hash (including `?`), external JS/CSS/SVG, missing-file
rejection and recovery. Its relative-path assertion canonicalizes only the test
inputs to account for Android's `/data/user/0` and `/data/data` aliases; production
path handling remains the upstream helper. It also verifies that ordinary page
JavaScript has no Node `require` with the secure default preferences.

Desktop runs the fixture as a package; Android loads the identical main/assets
from a temporary entry alongside the ordinary bootstrap main. The reports retain
the actual app paths. This is the file-loading gate, not the unchanged dialog-app
acceptance required to complete M3.

The Android host runner's `--load-file-test` validates that app and checks browser,
profile and Node continuity through reference Activity/renderer replacement.
The file window has already closed at that point; this gate does not claim
logical file-window restoration across Activity loss. The existing BrowserWindow
regression separately exercises window destruction and fresh creation on recovery.

Local directory packages are covered. Renderer loading from ASAR/custom protocols
remains pending; the existing Node/CLI ASAR acceptance is a separate capability.

## Next: actual native prerequisites

The following order comes from the current owning sources, not from a proposed
replacement JavaScript implementation:

1. Verify the native navigation-history methods required unconditionally by
   `lib/browser/api/web-contents.ts::_init`, including the original restore/load
   promise semantics. Bind them to the actual AW WebContents NavigationController.
   Missing methods must not be replaced by no-op bind targets just to pass `_init`.
2. Verify and extend the real `api::WebFrameMain` identity and lifetime contracts.
   `electron_api_web_frame_main.cc` uses weak cppgc indices by FrameTreeNodeId and
   exact global frame token. It preserves logical frame identity across RFH swaps,
   separately handles detached/unloading hosts, invalidates old connections and
   disposes all frames when their WebContents goes away. Add observer forwarding
   from AW-owned contents without taking its delegate or ownership.
3. Extend the normal WebContents JS module's actual native exports and
   services. Reuse `WebContents::InitializeJS` semantics: immutable ID, real `_init`
   under Node CallbackScope, destruction-safe weak check and real
   web-contents-created event. Preserve its ordering before browser-window-created
   and initialize each wrapper once. This now runs for managed BrowserWindows;
   raw diagnostic/reference wrappers remain metadata/lifetime-only.
4. Connect Electron's actual renderer/browser endpoints. WebFrameMain's renderer
   remote and associated ElectronFrame channel require corresponding AW renderer
   integration; `ReadyToCommitNavigation`/startup-data ordering must reach the
   isolated preload world at the correct document stage. Merely registering a
   JS `ipc` EventEmitter or obtaining an unbound Mojo remote is not working IPC.
5. Enable original preload/contextBridge/IPC paths and run the unchanged dialog-app
   fixture against its desktop baseline, including isolated worlds, sender/frame
   attribution, navigation swaps and stale request rejection.

Only explicitly eligible Electron-created surfaces/documents may receive renderer
capabilities. Native wrapper observation of the reference AW page does not make
it eligible. Default-profile identity alone is not authorization. Retain exact
frame/document lifetime checks so a late request cannot attach to a replacement
document or a reused routing ID. Keep Chromium changes in the fork's exported
patch stack and preserve upstream embedder behavior when disabled.

## File-loading acceptance

Official Electron45.2.3 Linux and Pixel 16136 pass the same main/assets fixture.
BrowserWindow regression PID14481, CLI/NAPI/fork/fuses and ASAR pass. The original
manifest and ordinary app are restored; owned fixture files are removed, and
ordinary-app recovery PID16720 passes. Normal build/typecheck/bundle,
Android header checks and desktop GN generation pass. The modified desktop binary
and no-Node runtime were not retested; no touch/scroll automation was used.
Structured evidence.

## Navigation history implementation

The original native controller methods and NavigationEntry converter are shared
between desktop and Android. The original navigationHistory initialization block
is extracted to `lib/browser/api/web-contents-history.ts`; the normal WebContents
`_init` now calls it on both platforms. These history methods do not themselves
enable frame, preload or IPC services, nor change Android Back input handling.

Android restore retains the complete AW-owned user-agent override, including
client-hints metadata. Desktop retains its original string-only behavior. Dropping
AW metadata caused AwSettings to restore it during RenderViewHostChanged and
reenter pending navigation through a user-agent-triggered reload. The adaptation
keeps AW's settings authoritative without modifying Chromium.

The ordinary `history-app` fixture exercises back/forward/index/offset, native
entry removal/clear, serialized PageState, restore selection/defaults/promises and
invalid-input handling. The identical fixture passes on official Electron45.2.3
Linux and Pixel PID20014, including Activity/reference-renderer recovery with the
same browser/Node process. Build and Android header checks pass; desktop GN
generation passes, but the modified desktop binary was not tested.

BrowserWindow regression initially failed a same-document load with ERR_FAILED
(PID20364); a fresh launch passed the complete regression (PID21126). The follow-up
investigation reproduced this ordering bug in official Electron45.2.3 as well as
Android; see the navigation-order fix below. CLI/N-API/fork/fuses and ASAR pass. Owned fixtures are
removed, the original app manifest bytes restored, and ordinary-app recovery
passes. Evidence.

## Queued navigation versus the previous loading stop

`navigation-order-app` creates two real hidden BrowserWindows, awaits their
loadURL promises, checks invalid-URL rejection, then immediately requests a hash
navigation. Repeating this sequence reproduced ERR_FAILED in official Linux
Electron45.2.3 (PID1895689, iteration3) and Android before the fix (PID22046,
iteration58). Both traces show the previous page's did-stop-loading arriving
after the next loadURL promise is registered but before its navigation starts.
The shared LoadURLPromises implementation rejected that unstarted load.

Normal DidStopLoading now leaves unstarted promises pending. WebContents
destruction and renderer teardown explicitly abort unstarted promises as well,
preserving failure settlement when no future navigation can complete. This is a
deliberate shared Electron behavior fix; no Chromium changes or app delays are
used to avoid the race. The fixture also checks unsupported-scheme rejection and
immediate destruction, with bounded waits for those failure cases.

The fixed Android build passes 100 repetitions (PID22733), both failure cases,
and Activity/reference-renderer recovery; the complete BrowserWindow regression
passes (PID23315), as do CLI/N-API/fork/fuses checks. The modified desktop binary
has not been built or tested; the official binary run establishes the negative
baseline, not desktop fix acceptance. The later gates below cover frame identity
and managed JS initialization; renderer preload/IPC remains pending.
Final history and ordinary-app regression results
are recorded in the navigation-order evidence.

## Native frame identity and lifetime

Android now compiles the original `api::WebFrameMain` class and frame converters.
The borrowed WebContents exposes `mainFrame`; the ordinary `webFrameMain` module
exposes the original native fromId/fromFrameToken lookups. Metadata, tree
relationships, reload, isDestroyed and frame dom-ready events use real native
frames. FrameTreeNodeId and exact global frame-token indices, cppgc weak handles
and SelfKeepAlive retain the original identity/lifetime implementation.

The AW observer forwards RenderFrameHostChanged, RenderFrameDeleted and
FrameDeleted. Detaching the borrowed WebContents disposes all its frame wrappers.
These callbacks do not replace AW's delegate. Android lookup creates wrappers
only for a WebContents already observed by Electron, so there is an owner to
forward disposal. Cross-origin swaps re-key the existing logical frame; deleting
an old RFH cannot dispose the wrapper after it has adopted a new token.

Android omits WebFrameMain's renderer-dependent methods (send/postMessage/executeJavaScript,
printing, shared textures and document stack collection) and the JS `ipc` getter.
It also avoids opening Electron Mojo connections during a frame swap. There are
no no-op bindings: renderer endpoint integration must precede those APIs. Wrapper
observation, including the reference AW page, is not renderer authorization.
The normal WebContents initialization gate below now runs for managed windows.
The event follow-up below adds
frame-created notifications to this native identity/lifetime subset.

The identical public `frame-lifetime-app` fixture passes on official Linux
Electron45.2.3 (PID1898396) and Pixel (PID25534): initial/main-frame identity,
native lookups, frame tree/parent/name, child removal/stale access, cross-origin
token replacement with stable wrapper/node identity, and window destruction.
The fixture waits for disposal after closed; even desktop disposal can complete
later. The frame windows close before the host recovery test, which checks the
reference Activity/renderer and Node environment rather than claiming logical
frame restoration. Build/typecheck/bundle, Android headers and desktop GN
generation pass; the modified desktop binary and no-Node runtime were not tested.
BrowserWindow regression PID26328, CLI/N-API/fork/fuses and restored ordinary-app
recovery PID26686 pass. Owned fixture files are removed and the original manifest
bytes restored; the CLI installer is refreshed. The APK's packaged native-library
hash matches the built DSO. Evidence.

## Native frame event ordering

The Android AW observer now forwards `frame-created` with the original native
lazy `details.frame` accessor. It retains Electron's speculative-RFH filter before
querying public lifecycle state and emits only for active frames. This is the
notification portion of the desktop observer; it does not run desktop
HandleNewRenderFrame, replace AW setup or connect Electron renderer services.
The existing per-frame DOMContentLoaded forwarding delivers frame `dom-ready`
before the top-level WebContents notification.

The identical public `frame-events-app` fixture passes on official
Electron45.2.3 Linux (PID1900349) and Pixel (PID27767). A child frame-created
listener resolves the actual wrapper, subscribes before its dom-ready, and sees
each event once. The main frame also receives dom-ready. After child deletion,
the retained lazy accessor returns null with the normal Electron warning; the
old routing lookup returns undefined. Retained wrappers reject access after
window destruction. Host recovery checks continue the ordinary Node environment
after those fixture windows close, rather than claim logical window restoration.
The frame lifetime regression (PID28758), CLI/N-API/fork/fuses, and restored
ordinary-app recovery (PID29520) pass. Owned fixtures are removed, original
manifest bytes restored and the CLI launcher refreshed. Normal build and Android
header checks pass; the packaged native hash matches the built DSO. The modified
desktop binary, no-Node runtime and ASAR were not retested for this slice.
Evidence.

## Next initialization and renderer integration boundaries

The owning sources and generated browser bundle identify the remaining boundaries
before enabling normal WebContents JS initialization:

- `lib/browser/api/web-contents.ts` imports dialog from electron/main, but the
  generated browser bundle retains a lazy property access inside the dialog
  callback. init_web_contents does not call init_dialog. The missing native
  dialog binding is therefore not itself a module-load blocker; no fake dialog
  export or import refactor is needed just to load WebContents. Actual dialog
  calls still require the real Android adapter. Guest-window-manager likewise
  keeps BrowserWindow access lazy; preserve that module-cycle behavior.
- The original `_init` installs the WebContents IPC handler object. Its existence
  alone is not working IPC. The managed-window initialization gate below runs
  this original initializer, without claiming renderer transport. Preserve
  original native InitializeJS CallbackScope, immutable ID, destruction checks,
  exactly-once initialization, and web-contents-created before
  browser-window-created. Replace the partial Android history setup at that
  point, avoiding a second definition of its immutable navigationHistory object.

## Managed-window WebContents initialization

Android browser_init now loads the original WebContents and WebFrameMain modules
before app code. Only service-worker initialization stays desktop-only. The
original WebContents `_init` body is unchanged; BrowserWindow's temporary history
and loadFile setup is removed, restoring its original `_init` body as well.

`electron_api_web_contents_initialization.cc` shares the original native
InitializeJS body with desktop. Android adds an exactly-once guard, and calls it
after the managed window's WebContents/owner are attached but before
BrowserWindow FinishInit emits browser-window-created. It retains the original
Node CallbackScope, immutable own ID, weak destruction check, native event sender
and web-contents-created emission. The fallback/reference borrowed-wrapper path
continues to expose metadata/lifetime only; it is not silently initialized or
given renderer privileges by this change.

The original native ID/frame/DevTools-target/list lookup functions are shared in
`electron_api_web_contents_lookup.cc` and exported on Android's actual native
binding. IDs and exact frame pointers resolve to existing wrappers. They do not
create a second owner or wrap an unrelated WebContents. A disposed WebFrameMain
resolves through Chromium's null-safe RFH lookup and does not revive contents.

The same public `web-contents-init-app` fixture passes official Electron45.2.3
Linux (PID1902748) and Pixel (PID30792): each managed WebContents is initialized
before its exactly-once app creation event, that event precedes its window event,
and ID/frame/list lookups preserve identity and stop resolving after destruction.
The fixture checks the real original IPC handler container but does not emit fake
IPC messages or claim renderer connectivity. Its report keeps rendererIpc=false.

Normal JS initialization is not full WebContents API compatibility. Renderer
send/invoke, preload/contextBridge, console-observer services, native dialog and
window.open integration, focus and other unported native methods remain separate
gates. Preload and privileged webPreferences are still rejected by the Android
BrowserWindow constructor. No replacement API facade, no-op native methods or
Electron Mojo endpoints are introduced to make `_init` run.
BrowserWindow lifecycle regression PID31469, normal-module loadFile regression
PID32003, CLI/N-API/fork/fuses and restored ordinary-app recovery PID32431 pass.
Owned fixture files are removed, original manifest bytes restored and CLI
launcher refreshed. Build/typecheck/bundle, Android headers and desktop GN
generation pass. The packaged ARM64 native hash matches the built DSO; modified
desktop binary, no-Node runtime and ASAR were not retested for this slice.
Evidence.

Renderer composition must preserve AW's implementation. Upstream Chromium's
`AwMainDelegate::CreateContentRendererClient` constructs AwContentRendererClient
directly. Its RenderFrameCreated creates AW content
settings, printing and AW render-frame observers; ExposeInterfacesToBrowser
delegates to the AW renderer-interface registration helper. The host extension
must preserve those paths and add the actual Electron sandboxed renderer/service
code, rather than replace the WebView renderer. The opt-in host now overrides the
existing virtual from an AW-derived main delegate and renderer client, entirely
inside the Electron fork. Native thread/frame/document-start callbacks are
verified against actual renderer PID/frame tokens, including replacement after
a controlled crash. No Chromium hook patch was needed. The subsequent
associated-frame control gate uses this insertion point; the later sandboxed
preload gate now also verifies actual renderer messaging/preload. [Renderer extension](ANDROID_RENDERER_CLIENT.md).

Electron's RendererClientBase creates ElectronApiServiceImpl at frame creation.
WebContents SendRendererStartupData sends the original ElectronFrame payload on
the associated navigation channel, with ReadyToCommitNavigation refreshing it
before document commit. ElectronSandboxedRendererClient then runs original
isolated preload bootstrap when its script context is created. The browser-side
counterpart is ElectronApiIPCHandlerImpl registered for an exact RenderFrameHost.
These owning sources now back the verified sandboxed gate; merely binding an
unimplemented Mojo remote remains insufficient acceptance. Restrict startup and IPC capabilities
to eligible Electron-created windows/documents, with token/lifetime checks for
navigation and stale requests. Default Session identity or wrapper observation
must not authorize the reference page or arbitrary child frames.
