# Android window ownership and presentation hints

Status: genuine BrowserWindow/preload/IPC, renderer-loss recovery and configuration
Activity retention are verified. The first opt-in Android BrowserWindow/BaseWindow
presentationHints extension now supports role dialog, placement presets, logical
pixel/percentage offsets, independent native enter/exit animation and Android-only
compact width/padding overrides.
[Current positioning contract and demo](ANDROID_PRESENTATION_POSITIONS.md).
Host-manifest mappings, other roles and the complete transition policy remain
planned. Historical ownership-spike notes below describe the original investigation.

## Product contract

Ordinary Electron applications retain BrowserWindow, WebContents, preload and
their own IPC. Android hosts the native surfaces. A shared HTML/JSX component
remains web content; no Electron import or Android API is required inside it.
The same component can be loaded in a desktop window or an Android-presented
dialog. Changing presentation must not move it into the owner's DOM, introduce a
second IPC transport, or substitute JavaScript for Electron's native APIs.

Each BrowserWindow has one logical identity and its own WebContents. Multiple
windows may share their selected session; surfaces do not invent new partitions.
An application-created secondary BrowserWindow can be presented as a document,
dialog or tool surface without rewriting its page or preload.

## Hint vocabulary and configuration

The [UI surface inventory](UI_SURFACE_INVENTORY.md) is the catalog of presentation
targets and their stable planning IDs. Future stylesheet rules may target surface
kinds, named classes and app-declared presentation IDs for bespoke windows.
No catalog selector, global merge implementation or provider schema exists yet;
the current constructor extension remains unchanged.

Planning clarification: master defaults will be porter-owned JSONC loaded once
per application startup, with global values, named style classes and presentation-ID
overrides. Static settings belong primarily there; optional in-code hints take
priority over all stylesheet-derived defaults. Web-defined identities can be
explicitly mapped through Electron IPC/main to the native surface; there is no
automatic DOM extraction today. Java widget IDs and exact schema remain undecided.
See the [TE2-style identity flow](UI_SURFACE_INVENTORY.md#web-defined-identity-and-the-te2-style-dialog-path). Native widget styling adapters
are not yet implemented; this does not add styling to existing Java controls.

Initial proposed hint object:

```js
presentationHints: {
  role: 'dialog',
  placement: 'center-owner',
  animation: 'pop-up-from-bottom',
  offset: { x: '0px', y: '-24px' }
}
```

The planned manifest implementation will read host-owned per-app deployment configuration. The
current implemented extension reads main-process constructor options instead.
This is separate from GN compiler flags and from application package.json; the
loader manifest and these field names are a proposed schema, not an existing API.
Rules may target the primary window, secondary windows or a particular trusted
application entry URL/path. Title text is not a stable identity or security key.
Any path matching must use the loader's canonical package paths, including ASAR
entries. Exact rule-selector syntax will be defined with the loader schema.

Resolution order is host defaults, per-app defaults, a matching per-window rule,
then an explicitly permitted main-process runtime hint. The host's constraints
remain authoritative. Hints cannot be requested directly by untrusted page data.
The Android main-process constructor extension now accepts the implemented subset
of this object. Upstream Electron does not supply these semantics; this is an
opt-in fork extension. Future manifest mappings will let unchanged apps select
presentation without adopting the extension.

| Hint | Initial values | Meaning |
| --- | --- | --- |
| role | document, dialog, tool, file-picker | Presentation intent; document is the default. |
| placement | auto, center-owner, center-screen, bottom | Requested final placement, constrained by screen and insets. |
| animation | system, none, pop-up-from-bottom | Transition preference; system is the default. |

`center-owner` falls back to center-screen if no live owner exists. Placement
describes the resting position, independently of animation: an animation from
the bottom may end at an owner-centered dialog. Geometry is clamped to available
space, including keyboard and system bars. Roles do not infer modality or grants.
Unknown enum values fall back with a host diagnostic; malformed structure is
reported as configuration error. Missing hints preserve ordinary host defaults.

Menu and title-bar configuration remains independent: toolbar hamburger, floating
hamburger, desktop-style menu bar, optional title bar, or no additional menu
chrome. A dialog role does not require a desktop title bar.

## Native presentation adapters

### Android Back policy

Back navigation must be optional per window. Exposing Electron navigationHistory
does not install Back UI or change Android Back handling. Chromium's existing
NavigationController remains the source of programmatic history state.

Managed dialog-backed windows currently route Android Back/cancel through the
normal cancellable close request. Preserve that default while history APIs are
ported. A later host-owned per-window presentation policy may choose close,
history-then-close, or app-controlled handling. Exact field names are not yet
defined or implemented. A dialog/tool role must not automatically force history
navigation. History retention policy is a separate question from Back input routing.

For opt-in history-then-close, navigate only when the actual controller can go
back; otherwise request normal close. App-controlled handling must use genuine
window/lifecycle/IPC integration. Test independent policies on owner/child windows,
including close cancellation and renderer/Activity transitions.

| Requested surface | Candidate Android container | Content |
| --- | --- | --- |
| document | Activity content or a managed document pane | Window's own Chromium web surface. |
| dialog | Native dialog container | Window's own HTML/JSX view and preload. |
| dialog with bottom placement | Bottom-sheet container | Same independent web surface. |
| tool | Anchored panel or native dialog | Same independent web surface. |
| file-picker | App web surface styled for picking | App-defined HTML picker; no new filesystem permissions. |

These are mappings to prototype, not commitments to a particular Jetpack or
Material dependency. Jetpack/native components supply container, transitions,
insets and accessibility. They do not render JSX or provide a replacement browser.
Start with platform-supported containers; add Jetpack components where their
behavior justifies the dependency. Do not use the system WebView as a fallback
for a surface that needs Electron's preload/IPC.

Android's system document picker is a different operation, reached by adapting
Electron's real dialog/file APIs and handling URI grants correctly. Merely setting
`role: 'file-picker'` must not launch it, claim filesystem access, or replace a
BrowserWindow's app-defined UI with a system picker.

## Core and presentation-library boundary

The core owns window IDs, WebContents, sessions, preload ordering, IPC routing,
parent/modal relationships and lifecycle decisions. The Android presentation
library owns container views, menu/title-bar widgets, layout and transitions.
It may pass user-action requests back to the core, but does not independently
close windows, reload renderers or create new app permissions.

Pass IDs and plain presentation descriptions across the boundary. Core-specific
WebContents/ChromiumView attachment stays in a host adapter: the independent
library accepts an Android View/container slot without linking Chromium, Node or
V8, and must not dispose that borrowed view. Do not expose C++ Chromium/V8 types
as the library's ABI. Keep any native portion behind a narrow versioned C boundary.
Java/Kotlin-only presentation changes should rebuild DEX/resources and packaging;
a separate native presentation library should rebuild its own DSO. Core ABI or
header changes can still require rebuilding/relinking the core.

This is the intended boundary for the independent, still-unnamed Maven
presentation-window artifact under `io.github.mrsurge`. The core runtime remains
a separate artifact. UI-library independence is to be verified with a minimal
Android consumer that has no Chromium/Node dependencies.

## Window and transition semantics

- Electron `parent`, `modal`, focus, show/hide and close semantics are
  authoritative. Role/placement/animation do not override them. Modality blocks
  the owner's input while leaving permitted sibling windows responsive.
- A surface registry relates logical window ID, WebContents identity, owner,
  session and current native attachment. Activity/View recreation reattaches
  surviving core windows; it must not rerun the app's main entrypoint.
- `ready-to-show` describes content readiness, not animation completion. Native
  transition completion is an internal presentation signal, not a fabricated
  Electron lifecycle event. Preload and IPC do not wait on an animation callback.
- Back, outside tap and drag-to-dismiss request normal window close. Honor
  cancellation and beforeunload before committing dismissal. Native containers
  must not destroy the window first and notify Electron afterwards.
- A committed close may animate an inert visual representation while releasing
  core resources normally. Animation cannot keep a destroyed WebContents alive,
  permit further IPC, or emit a second close/closed sequence. `destroy()` releases
  immediately; any remaining visual transition is disposable.
- Rapid show/hide/close and owner teardown cancel obsolete transitions using
  surface generation IDs. Late callbacks cannot act on a replacement view.
- Do not detach/reparent a live web surface during an animation without checking
  Chromium's rendering, input and accessibility requirements. Begin with movement
  and alpha of the containing view; verify hardware-surface composition on-device.
- Respect system animation/accessibility preferences. Fall back to system/no
  animation where appropriate, while preserving logical window state.

The verified [renderer-loss recovery](ANDROID_WINDOW_RECOVERY.md) now preserves
Electron identity while replacing AW contents, and [configuration Activity
retention](ANDROID_ACTIVITY_RETENTION.md) preserves live contents/documents through
Activity recreation. Other failure-mode and process-death restoration remain
outside those acceptance scopes.

## Original ownership investigation and constraints

The original host investigation inspected `shell/android/java/org/electromux/host/HostActivity.java` obtains
`AwBrowserContext.getDefault()` and creates an AwContents inside ChromiumView.
Upstream `android_webview/browser/aw_contents.cc`, `JNI_AwContents_Init`, creates
the native WebContents using the supplied AwBrowserContext and gives ownership
to AwContents. This is more than a view widget that can be handed an arbitrary
Electron WebContents unchanged.

Electron's `shell/browser/api/electron_api_web_contents.cc`,
`WebContents::GetBrowserContext`, currently static-casts its native context to
ElectronBrowserContext. Its BrowserWindow constructor in
`shell/browser/api/electron_api_browser_window.cc` creates WebContentsView and
associates the resulting WebContents with NativeWindow. `native_window.h` derives
NativeWindow from a desktop Views WidgetDelegate. These assumptions need real
Android adaptations before the wrappers can safely own an AW-backed surface.

One process must have one coherent ContentBrowserClient/main-parts path. Two
independent AwBrowserContext/ElectronBrowserContext objects do not represent the
same session merely because they use the same directory. Never reinterpret one
as the other or construct a duplicate WebContents for the same logical window.

Working direction: retain AW's Android embedder/rendering path, add an Android
window registry/presentation adapter, and adapt Electron services/session access
to the actual context in use. The concrete context integration (shared context
implementation versus extracted service interfaces) is an unresolved core spike,
not solved by presentation hints. That integration now has verified service seams
recorded in the current browser/preload/recovery contracts. Keep Chromium changes as Electron-maintained
patches against its pinned checkout.

## Implemented ownership seam

The first opt-in ownership spike is implemented. `AwBrowserContextStore` now has
a one-shot native embedder factory setter, installed before the store exists.
Without a factory it follows the original construction path. With a factory it
still owns the returned `unique_ptr<AwBrowserContext>` and applies its existing
profile lookup, storage, spare-renderer and deletion behavior. The hook is kept in
`patches/chromium/build_allow_webview_embedder_browser_context_factory.patch`, not
a dependency fork. A clean indexed replay matches the resulting Chromium tree.

`electromux_enable_context_bridge` defaults to false; the Node-enabled host
profile enables it. HostApplication installs the factory after native library
loading and before browser startup. The factory creates `HostBrowserContext`, an
actual AW subclass with a private identity marker. It does not construct a second
context or override AW services. The disabled native stub also compiles in the
ordinary host profile. CLI-only processes never call this Java startup path.

`BrowserContextBridge` records the real context and WebContents identities after
view creation. UserData belongs to the actual native objects; surface IDs are
diagnostic IDs, not Electron BrowserWindow/WebContents IDs. No context pointers
are exposed in the report. Run the device ownership probe from the build host:

```sh
python3 script/electromux/context_ownership_probe.py \
  --serial 192.0.2.10:5555 \
  --output /path/to/context-ownership-evidence
```

The test checks one default context across Activity recreation and renderer
recovery, with distinct replacement WebContents and unchanged browser PID/storage
path. It deliberately records `electronSessionImplemented: false`. Named-profile
creation, deletion, in-memory partitions, concurrent windows and final window
identity recovery are not established by this spike.

The next context change must audit services before linking Electron's wrapper:

| Service | Required integration |
| --- | --- |
| Profile identity and lifetime | Keep one store-owned instance; map Electron partitions explicitly. |
| Preferences | Register Electron preferences without creating a conflicting profile/pref service. |
| Network and cookies | Share the actual AW storage partition/network context with Electron session APIs. |
| Permissions and downloads | Select adapters/delegates explicitly; don't silently replace AW handlers. |
| Browser client and startup | Retain one AW startup path and insert Electron hooks; don't run two ContentMain instances. |
| Electron context type | Adapt the real Android Electron context to the AW base or service seam before any Electron downcast is reachable. |

The factory proves the construction/ownership seam, not any row's full Electron
API implementation. `HostBrowserContext` is not `ElectronBrowserContext`; the
existing static casts remain unsafe for it and must not be used. A later real
Electron context factory must replace this diagnostic subclass, preserving the
same store ownership rather than layering a second profile behind it.

## Ordered implementation and acceptance

1. Map context/client/main-parts and WebContents ownership. Prove a single
   browser/session/context identity with explicit ownership and destruction;
   identify the smallest pinned-Chromium patch seams before implementing them.
2. Run genuine Electron browser bootstrap through `app.whenReady()`. This must
   use actual APIs, not a stand-in Electron module.
3. Implement one Android BrowserWindow, original preload/contextBridge and real
   main/renderer IPC. Run a minimal unchanged Electron app without any hints.
4. Add a secondary BrowserWindow with parent/modal behavior and separate web
   context; verify isolation, session sharing and unchanged app IPC.
5. Read presentation hints from host configuration and present that secondary
   window as native dialog/bottom sheet/tool/document, with transition adapters.
   Load the same reusable JSX component under multiple presentations.
6. Verify close cancellation, focus/keyboard/Back, owner teardown, insets,
   reduced/system animations, rapid transition interruption, Activity recreation
   and per-window renderer failure. Repeat with menus/title-bar variants.
7. Extract/package the independent presentation library and validate a plain
   Android consumer before Maven publication. Continue the unchanged calculator
   trial and record app-specific compatibility gaps.

Tests must distinguish native transitions from content correctness: renderer
state and IPC remain valid across presentation-only changes. Record any view
recreation required by a container change; do not promise seamless live switching
until it is demonstrated. No new build or animation test is claimed by this design.

## Native reference demo and genuine browser-window fixture

The reference page's **Tap for native dialog** button supplies the proposed hint
object (`dialog`, `center-owner`, `pop-up-from-bottom`). For this host-only demo,
the trusted bundled page uses its existing native JS confirm callback. The host
parses the hints and delegates to `NativeDialogPresenter`, which contains no
Chromium/Node types. The dialog uses platform AlertDialog, native OK/Cancel and
window animation resources (240ms entry/180ms exit, subject to system settings).
Dismissal resolves cancellation once; Activity destruction and renderer failure
dismiss the owned dialog before tearing down its view. This is a native dialog
with native content, not an Electron window or HTML/JSX content surface.

The demo connector is deliberately limited to the bundled reference URL and a
specific demo message prefix. It is not a production presentation-hint API, a
manifest loader or Electron IPC. Supported dialog placement values are center-owner,
center-screen and bottom; animation values are system, none and pop-up-from-bottom.
Other roles are not implemented by this presenter. No Jetpack dependency was added.
User acceptance currently confirms the button/dialog path; complete transition and
both result-button acceptance should not be inferred.

For the second demo the user explicitly requires genuine Electron BrowserWindow
and IPC. `spec/fixtures/electromux/dialog-app` uses only ordinary Electron APIs:
app.whenReady, an owner BrowserWindow, parent/modal child BrowserWindows, separate
sandboxed preloads, contextBridge, ipcMain.handle/ipcRenderer.invoke and child
ipcRenderer.send. The child page's buttons return OK/Cancel to the owner. A
separate proposed host manifest illustrates presentation hints without adding
nonstandard options to BrowserWindow. The fixture passed on official Electron
v45.2.3 Linux under Xvfb (host-only --no-sandbox/--disable-gpu test flags), with
isolated renderer globals and distinct child WebContents sharing the owner session.
Desktop baseline.

This unchanged fixture now passes on Android, including real isolated preloads,
IPC and user-confirmed visible dialog output. See ANDROID_SANDBOXED_PRELOAD.md.
The new presentation-app uses the implemented Android extension to show the same
card under several native placements, independently of its HTML layout. Its
acceptance and remaining policy work are recorded in ANDROID_PRESENTATION_POSITIONS.md.

### Dialog gesture zoom

A window whose presentation hints resolve to `role: "dialog"` disables Android WebView gesture zoom at construction. This covers pinch and double-tap zoom for modal and nonmodal dialogs, including app-authored pages with a zoomable viewport. Renderer replacement reapplies the dialog setting. Document windows retain their viewport and gesture policy. Android accessibility magnification remains system-controlled.

AW stores the setting on the contents, while Chromium applies gesture support to the currently connected render widget. The host reapplies disabled gesture support before dispatching a new touch sequence. On the Pixel, an outward pinch on the same zoomable dialog page previously reached 5× and now stays at 1×. Physical regression evidence.

Positive dialog corner hints include a one-physical-pixel inward bias along the diagonal of the native arc. The live view and dismissal snapshot use the same resolved radius; the bundled TE2 pages back the antialiased card edge with its own color. Pixel comparison.
