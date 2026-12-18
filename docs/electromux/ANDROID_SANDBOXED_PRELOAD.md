# Android sandboxed preload and unchanged dialog gate

The opt-in Android host now runs genuine Electron sandboxed preloads,
contextBridge and ipcRenderer.send/invoke. The same preload fixture passes on
official Electron45.2.3 Linux and the Pixel. The existing dialog app also runs
unchanged: its owner invokes main, main creates a separate BrowserWindow, the
child sends OK/Cancel, and the result returns to the owner. User confirmed the
child is visible and works, and that its current animation looks clean.

This passes the minimal unchanged window/preload/IPC dialog gate. It does not
establish general Electron API compatibility or managed-window crash restoration.
Structured acceptance.

## Original renderer integration

HostRendererClient still inherits AwContentRendererClient and calls AW's thread,
frame and document callbacks. It composes the actual ElectronSandboxedRendererClient,
whose RenderFrameCreated installs the original ElectronRenderFrameObserver and
one ElectronApiServiceImpl. The previous standalone service installation is
removed, preventing duplicate observers/trackers. The service now retains its
original ElectronRenderer interface as well as associated ElectronFrame. The subsequent [public browser message gate](ANDROID_BROWSER_MESSAGES.md) enables
original send/event.reply/sendToFrame for authorized managed main frames. Android
textures still reject explicitly.

Original context creation, isolated-world selection, contextBridge proxy/freeze
logic, preload module creation, compilation, process events and renderer IPC
transport are used. The renderer has no Node Environment or second engine. Its
Android native binding table selects original context_bridge, ipc and native_image
modules; unavailable bindings throw rather than supply replacement objects.
Desktop's full registration remains unchanged.

AW retains content settings, printing, resource providers and window globals.
Android does not add competing Electron platform observers or desktop window
setup. Worker preload realms remain excluded. Internal Blink headers require
INSIDE_BLINK in this source set, with Android URL metadata conversions adjusted
accordingly. Electron's version comes from the same GN override as the browser;
Chromium's generated version header supplies Chrome's version.

The original GetRenderFrame, CloneableMessage converter bodies and browser
SendRendererStartupData body are moved verbatim into shared translation units,
listed in filenames.gni and the Android target. This avoids copies of the core
frame lookup, structured-clone and ordered-startup behavior.

## Browser ownership and startup ordering

BrowserWindow accepts an absolute webPreferences.preload path together with the
fixed secure preferences sandbox=true, contextIsolation=true, nodeIntegration=false.
Other renderer options remain rejected. Android stores the validated per-window
path natively on its borrowed WebContents wrapper. Relative preload paths are
rejected explicitly; this is stricter than desktop's log-and-ignore behavior.
The full desktop WebContentsPreferences service has not been ported.

Managed windows receive actual Blink isolation/Node-off preferences, now preserved
through WebView recomputations by the [message gate](ANDROID_BROWSER_MESSAGES.md). Before a
primary navigation commits, the observer verifies its live native owner/window,
window type, live target RFH and exact WebContents association. A cross-process
committing RFH may still be speculative, so this check does not require equality
to the old committed primary frame. Subframes and metadata-only reference views
do not receive Electron preload startup data.

The shared original SendRendererStartupData and BuildForFrame send the session
preloads in registration order, then the window preload, before CommitNavigation
on its associated channel. Original URL/origin filters, ASAR-aware source reads,
source hashes, cache lookup/served records and browser environment snapshot remain.
Android's validated sandbox-only process policy replaces the desktop browser-client
lookup; no AwBrowserContext/ElectronBrowserContext cast is introduced.

The original preload-error RPC handler now runs on Android. The other original
RPC handler references native process-memory APIs not yet ported. Cache ship-back
uses ElectronWebContentsUtility, whose Android receiver remains pending; cold
preload compilation works but persistent writeback is not verified. Initial
constructor-created about:blank preload delivery, service workers, renderer
context-release/pending-call coverage and logical window recovery remain gaps.

## Multi-window graphics correction

Before correction, IPC and hidden HTML buttons worked while Android showed a
black child window or red/yellow regions; the owner could also obscure the root
with black. Chromium's Page.captureScreenshot returned correctly rendered white
HTML with text/buttons, while the Android screen capture was black. This localized
the defect to host presentation rather than preload execution or DOM content.
The user requested reporting unexpected display/exit/FC problems before changes
and a same-build retry with scrcpy off. That retry still reproduced black output;
no rendering source was changed until after reporting and diagnosis.

The host's copied FakeHWUIGLContext created a separate unshared EGL context for
each view on the common ElectromuxRender thread. AW's output-surface provider
caches SharedContextState across views. The bridge now retains one EGL context
per render thread, reference-counted across view instances, while every instance
keeps its own EGL surface. The context is released when the last instance drops
it. Individual functor teardown and surface destruction remain in place.

Only this host helper changed for the graphics correction. The previous signed
APK is preserved outside Git. After rebuilding/installing, the same unchanged
dialog test still passes, Android screenshots show root/owner/child simultaneously,
and user confirmed the visible buttons and current native animation. This is a
Pixel acceptance result, not a device-wide graphics compatibility claim.

## Acceptance and reproduction

spec/fixtures/electromux/preload-ipc-app runs unchanged on desktop and Android.
It verifies Session-before-window order, preload before first inline page script,
no main-world Node/secret globals, frozen contextBridge API, actual send/invoke,
cycles/Map/BigInt/typed-array replies, async rejection, expected missing-preload
error events and new context/frame identity after file-to-HTTP navigation.

The fixture writes under app.getPath('userData')/electromux-preload-ipc-test;
ELECTROMUX_EVIDENCE_DIR overrides the desktop evidence destination and
ELECTROMUX_PRELOAD_EXIT=1 exits after the test. The Android host stages the same
files alongside the original bootstrap entry, then restores the original manifest
and removes only the exact owned fixture bytes/tree. No app source is rewritten.

spec/fixtures/electromux/dialog-app remains byte-for-byte unchanged. The Android
external driver runs its public owner API and child HTML buttons, verifies distinct
child WebContents, shared default Session and isolated page globals, and leaves
the owner open for manual inspection. Its existing --smoke-test mode and recorded
official desktop baseline remain available. Native animation is currently the
platform/default presentation; bespoke BrowserWindow presentationHints and the
specific pop-up-from-bottom mapping remain a subsequent integration task.

APK identity, actual process/frame IDs, regressions, source fingerprints and the
precise limits are recorded in the structured evidence. APKs, screenshots, signing
material and raw logs stay in the external workspace evidence directory.
