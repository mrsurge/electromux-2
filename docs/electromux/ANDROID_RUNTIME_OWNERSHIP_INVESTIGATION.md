# Runtime ownership and independent event-loop investigation

Source investigation, 2026-11-13. No runtime changes or device tests. Published
Electromux checkpoint: `382a116a2c`. This records alternatives, not a selected
architecture change.

## Reference checkouts

- Existing `/path/to/cefrium-reference`, origin
  `https://codeberg.org/cefrium/cef-android.git`, shallow, inspected at
  `6fd26c9b45b41b450e1dc29bd04a209e1041556c`. Existing checkout not updated.
- Newly shallow-cloned `/path/to/termux-app-reference`, origin
  `https://github.com/termux/termux-app.git`, inspected at
  `8629e632fcb95da272221be327db653fb24befe9`.

Neither checkout is a product dependency or submodule. No reference code copied.

## Cefrium: OSR is not independent browser-thread ownership

At the inspected revision:

- `libcef/browser/android/cefrium_sdk_jni.cc:4340` enables windowless rendering
  and explicitly sets `multi_threaded_message_loop = false`.
- `cefrium_sdk/java/src/com/cefrium/Cefrium.java:704` states integration with
  Android's Looper, with no manual pumping.
- `libcef/browser/context.cc:366` rejects multi-threaded message-loop mode on
  platforms other than Windows/Linux, including this Android build.
- `CefriumBrowser.java:9-23` distinguishes OSR RGBA callbacks from accelerated
  Surface rendering, but requires UI-thread calls in both cases.
- `Cefrium.java:709-724` flushes persistent profile data when backgrounded,
  explicitly anticipating Android process death. This is persistence, not live
  heap restoration.

Desktop CEF's separate UI-thread implementation exists in `main_runner.cc`, but
its presence does not establish that this Android SDK uses or supports it.
OSR changes frame delivery; it does not by itself relocate Chromium browser
objects, Java Views, input, lifecycle callbacks or the browser message pump.

## Termux: service-owned sessions, replaceable Activity clients

- `app/.../TermuxService.java:55-70`: foreground service owns session/task state;
  Activity uses a local binder in the same process.
- `TermuxActivity.java:348-365`: destruction releases Activity clients and unbinds.
  It does not destroy all terminal sessions.
- `TermuxActivity.java:387-428`: reconnects to the service and chooses an existing
  session when available.
- `TermuxService.java:745-775`: switches session callbacks between Activity and
  service clients so surviving sessions do not retain dead Activities.
- `terminal-emulator/.../TerminalSession.java:124-174`: JNI creates a subprocess
  and PTY; dedicated input, output and waiter threads move bytes and process-exit
  results. A Handler still updates emulator state (`:337-369`).
- `TermuxService.java:163-180`: START_NOT_STICKY; service destruction performs
  cleanup/command termination. Reattachment to living sessions must not be
  described as automatic restoration after service/process death.

The reusable lesson is lifetime ownership plus attachable presentation and
explicit callback retargeting. A terminal's PTY byte protocol is a substantially
simpler boundary than Electron's synchronous native objects and event callbacks.
A foreground service is a lifecycle component, not automatically a separate
thread or process, and does not guarantee immunity from process death.

## What moving the dispatcher would and would not solve

The Chromium test dispatcher has already been adapted into application code
(`NestedUiDispatcher.java` plus `nested_message_pump.cc`). Its private operations
are still calls into the real Android MessageQueue and Message implementation.
Moving these calls into another JNI library does not make that queue app-owned
or establish a supported public mechanism for consuming it.

An app-owned event loop on a dedicated runtime thread is a different design.
For a simple native sync dialog it could:

1. Post a presentation request to Android's UI thread.
2. Suspend the Electron runtime call on the runtime thread.
3. Keep Android's ordinary Looper processing input, drawing and lifecycle.
4. Deliver a native completion/cancellation signal back to the waiting call.

The completion must not require a JavaScript Promise continuation on the very
thread that is blocked waiting for it. The same V8 isolate is not concurrently
executed on two threads. A native completion channel or explicitly scoped
runtime pumping would need to preserve these rules.

Do not hold Android UI work while waiting for Electron: UI -> runtime -> UI
wait cycles deadlock. Queuing Electron-bound callbacks also needs a policy for
which callbacks must run to complete a request, ordering, nested calls, owner
loss, stale results and shutdown. Blocking all such callbacks is incompatible
with some synchronous waits; pumping them reintroduces controlled reentrancy.

Our current nested loop does not freeze the Android system. It suspends the
original application call while continuing Java/Chromium dispatch. It pauses
libuv, not every possible IPC-driven JS callback. This is why it requires
reentrancy qualification.

## Architectural choices to investigate separately

1. **Lifetime separation without thread relocation.** Give the runtime an
   explicit process/service-level lifecycle and let Activities attach/detach.
   Our process-owned Node already survives configuration replacement; ordinary
   Activity finish currently destroys managed windows. Define background work,
   window retention/closure, quit and process-death recovery separately.
2. **Dedicated Electron JS thread, Chromium remaining on Android UI.** Potentially
   removes Android nested dispatch for simple sync UI calls, but existing real
   Electron bindings directly access thread-affine Chromium browser objects.
   Audit constructors, synchronous getters/mutations, callbacks and teardown;
   this is not a Node startup-thread toggle or a Promise wrapper.
3. **Move the browser runtime with Node.** Requires investigating AW/Chromium
   initialization, Java UI-thread assumptions and presentation marshaling. The
   inspected Cefrium OSR implementation does not establish this is supported.
4. **Separate runtime process.** Adds process-level isolation but a larger object,
   callback and surface transport boundary. Does not alone solve lifecycle
   policy, guarantee survival, or restore a dead JS heap.

A bounded experiment could test option 2 for a native request/completion channel
without claiming general Electron compatibility. Before moving real bindings,
map at least BrowserWindow construction, WebContents getters, IPC replies,
cancellable close and nested sync calls to their owning threads and wait edges.
Preserve actual Electron/Chromium objects; do not replace the public API with a
JS facade or an external Node-over-RPC backend.

Recommendation: adopt Termux's lifetime/presentation separation as a design
reference, and evaluate thread separation as an independent execution-model
experiment. No architecture switch or runtime implementation is authorized by
this investigation alone.

## Follow-up: explicit surface detach/rejoin reference

User identified `libcef/browser/android/browser_surface_android.cc:59-103`.
Verified: SurfaceDestroyed clears the compositor surface, calls WasHidden and
sets MODERATE child importance without destroying WebContents. SurfaceChanged
installs the surface, updates bounds/backing size, calls WasShown, raises child
importance and requests composition. Comments explicitly describe pooled-browser
reattachment. This is relevant presentation-lifetime separation, independent of
OSR or moving the browser thread. The earlier OSR finding must not obscure it.

Qualification of reference wiring: at this checkout, SDK createWithSurface uses
ContentViewRenderView (`cefrium_sdk_jni.cc:5519-5563`). Legacy update/detach JNI
methods guard a surface_bridge pointer; the Java file declares those methods but
search found no Java calls or surface_bridge initialization in that SDK file.
The quoted implementation demonstrates the pattern; it does not by itself prove
the current SDK's full Activity-replacement path. No Cefrium runtime test done.

Electromux already parks/adopts retained AwContents into fresh application-context
containers in WindowSurfaceManager.suspend/attach, but only for configuration
replacement; normal detach destroys surfaces. The proposed extension is an
explicit Attached/Detached/Reattached presentation state, retaining logical
window/WebContents/runtime identities while releasing Activity resources.
Must distinguish detached from intentionally closed, retain logical visibility
and focus intent, retire old input/window tokens, settle pending native dialogs,
and handle renderer/process loss separately. Renderer importance is not host
process foreground-service policy, and retaining objects cannot guarantee the
renderer survives Android reclamation. No automatic reload in successful live
reattachment; renderer loss remains the existing recovery path.
