# Synchronous Android dialogs

Status: `dialog.showMessageBoxSync()` implemented and installed; integrated
Android repeated/nested calls, IPC cancellation, owner destruction and libuv
resumption pass. Broader regression results are recorded in the runtime evidence.
Synchronous open/save now pass automated API/lifetime and physical input checks.
Physical message buttons/Back and night-mode configuration while sync UI is open
also pass. Broader Activity loss and exhaustive lifecycle/error cases remain unqualified.

Build evidence and
runtime evidence identify the exact
Termux-signed ARM64 APK. Existing native/browser menus and dialogs, prompt
rejection, focus, all six presentation demos, TE2 picker select/cancel,
light/dark Activity retention, CLI/NAPI/fork/fuses/filesystem/ASAR, and cold plus
three warm starts pass. Original app staging is restored; no dependency patches
or pins changed. The broader suite does not substitute for configuration testing
while a synchronous dialog is open.

### Upstream-derived API checks

The fixture now adapts the six shared invalid-options cases from upstream
`spec/api-dialog.spec.ts` to the synchronous wrapper. It also exercises runtime
analogues of the parented/parentless valid and invalid enum calls in
`spec/ts-smoke/electron/main.ts`. All eight error records (TypeError plus exact
message) match stock Electron, and three parented/parentless info/error/none calls
return the same integer cancellation results. The expanded Android nested and
owner-destruction tests also pass on the unchanged APK.

Comparison evidence records
provenance and source hashes. These are adapted tests, not execution of upstream's
Vitest or TypeScript suites, and do not imply upstream has equivalent synchronous
runtime coverage.

## Implemented adapter

`shell/android/nested_message_pump.cc` supplies an Electron-owned UI pump through
Chromium's existing factory hook, installed before AW browser startup. The
upstream root Attach and terminal Quit remain intact. Native timer/event polling
queues an asynchronous Java Handler callback; that callback invokes delegate
work after polling has unwound. This applies at the root as well as inside a
nested loop, preventing application JS from starting a nested poll inside the
existing poll stack. It changes browser UI task dispatch and therefore needs
the wider regression suite, not only a dialog test.

Nested Run saves/restores delegate and quit state; nested Quit wakes Java without
terminating the root queue. The dispatcher uses the previously probed private
next/flags access, public Message.getTarget, and normal Handler dispatch. If
reflection discovery is unavailable, the synchronous API throws before starting
the loop; async presentation still works. Mid-dispatch failures remain fatal
invariants rather than silently continuing with a damaged queue. This is a
platform-dependent adapter, not a supported Android SDK guarantee.

`ScopedPauseUiNode` prevents uv_run entry while the synchronous call waits. A
pending libuv wake is retained without releasing the polling helper, then posted
when the outermost modal scope ends. An independent running-uv assertion detects
unexpected recursive entry. Chromium/Java tasks and real renderer IPC continue;
Node timers are not used to complete the synchronous test dialog.

The original Electron dialog module/binding reaches the shared message settings
and existing NativeApiDialogs presenter. A C++ callback stores the response and
quits its own RunLoop; it does not resolve a Promise or enter a new Node callback
scope. The existing asynchronous implementation remains separate. Owner removal
cancels the dialog before AW completes asynchronous WebContents teardown.

The [ordinary fixture](../../spec/fixtures/electromux/sync-message-app/README.md)
checks three sequential integer results, renderer-IPC AbortSignal cancellation,
nested calls on distinct owners with inner-before-outer return, owner destruction,
and timer progress after return. Stock Linux checks integer cancellation results
and identity/progress with native Escape instead: GTK did not service the proposed
IPC cancellation while modal. An initial mixed late-abort/native-dismiss experiment
crashed stock GTK; source suggests its stale synchronous abort-ID entry, with gdb
landing in g_type_check_instance_cast. This is not an Android runtime failure or
a fully symbolized upstream diagnosis. The failed attempts are retained externally.

## Initial investigation (historical)

## Established constraints

- `shell/browser/api/electron_api_dialog.cc` calls the platform synchronous
  implementation directly and returns its result on the same JavaScript stack.
- `shell/android/node_ui_runtime.cc` runs browser Node callbacks on Chromium's UI
  thread (`RunOnce` checks that thread). Existing native presenters operate on the
  Android UI thread (`NativeApiDialogs.open` asserts it).
- `shell/android/dialog_bridge.cc` posts both presentation and completion onto the
  current UI task runner. Waiting on a latch/condition variable there would prevent
  those tasks, Java input and dismissal from completing. This describes a rejected
  proposed implementation, not an observed ANR in the current rejecting code.
- Pinned Chromium `base/message_loop/message_pump_android.cc` implements `Run`
  with `NOTREACHED()`. Its `Attach` comment explicitly explains that a native run
  loop would prevent Java tasks from running. Copying the desktop nested
  `base::RunLoop` pattern is therefore not valid here.
- Android's public [Looper API](https://developer.android.com/reference/android/os/Looper)
  runs the thread's queue; its quit operation terminates that queue, rather than
  providing a scoped dialog-only exit. It does not offer a public bounded nested
  dispatch primitive suitable for this adapter.

## Design paths considered

User direction: selectively adopt desktop Chromium's event-loop capabilities.
The primary investigation is an Android implementation of the existing nested
RunLoop contract, preserving Java UI ownership, rather than moving Node by default.

### Desktop capabilities to carry over

- Reuse `base::RunLoop`'s active-loop stack and its innermost-loop Quit routing.
- Reuse `ThreadControllerWithMessagePumpImpl`'s run-level tracking and explicit
  `application_tasks_allowed` policy; avoid manually calling queued callbacks.
- Model pump-local run state on `MessagePumpGlib::RunState`: each invocation has
  its own stop flag and restores the previous state on return.
- Separate nested quit from Android's existing terminal `Quit`, which clears
  event/timer descriptors and tears down the attached root run-loop bookkeeping.
- Dispatch native UI work as well as Chromium tasks. GLib provides a bounded
  `g_main_context_iteration`; finding an Android equivalent is the unresolved
  platform part, not something desktop Chromium can supply unchanged.
- Guard browser Node/libuv against recursive execution while preserving required
  Chromium/native dialog completion; test callback/microtask ordering explicitly.

Android 16 [Looper source](https://android.googlesource.com/platform/frameworks/base/+/refs/heads/android16-release/core/java/android/os/Looper.java)
has a private `loopOnce` and public unbounded `loop`. Throwing a sentinel from a
Handler to leave public `loop` takes its exception-observer path and skips normal
post-dispatch processing. That is not yet a justified production exit mechanism.
The scoped Java dispatch/exit boundary is the first feasibility gate.

1. A tightly scoped nested dispatch mechanism: must dispatch Java UI and required
   Chromium work, exit only its own scope, preserve JNI exception handling and
   Chromium scheduling invariants, and control Node/V8/libuv reentry. Calling
   `ALooper_pollOnce` alone does not establish Java message delivery. Exception-based
   unwinding from `Looper.loop` and hidden queue APIs are not established solutions.
2. Separate browser/Node execution from Android UI dispatch: potentially permits
   waiting while Android remains responsive, but requires a broader investigation
   of Chromium/AW thread ownership and synchronous native Electron bindings. Moving
   Node alone to a worker is not a drop-in change.

The initial gate after the isolated Java probe was a bounded native integration
feasibility prototype with UI heartbeat/input, genuine synchronous return, repeat
calls, cancellation, Activity changes, safe exception propagation and no recursive
libuv execution. Keep it isolated from the accepted host until it passes. Then
implement the message-box adapter and compare ordinary API fixtures with stock
Electron before extending to file dialogs.

Required qualification also includes owner destruction, app backgrounding, nested
calls, outstanding IPC, renderer loss, and correct shutdown. Preserve the existing
asynchronous APIs and unchanged application source contract.

## Chromium test dispatcher candidate

User proposed two concrete options: port the test dispatcher, or separate the
Electron main runtime process from Android UI. Investigate the dispatcher first.

Pinned sources already provide the coupled implementation:

- `base/test/android/javatests/src/org/chromium/base/test/util/LooperUtils.java`
  reflects `MessageQueue.next()`, `Message.target` and `Message.flags`; dispatches
  via Handler, clears the in-use bit and recycles the message. `Message.getTarget()`
  can replace target-field reflection in an adaptation.
- `content/public/test/android/javatests/src/org/chromium/content_public/browser/test/NestedSystemMessageHandler.java`
  dispatches one message and posts a wakeup message for scoped exit.
- `content/public/test/nested_message_pump_android.cc` preserves delegate/quit
  state and defers Chromium work until native polling has unwound. Its comment
  explicitly warns that reentering native Looper polling can crash. Java dispatch
  alone is therefore not a sufficient port. Its `Attach` is a no-op for its
  test-owned top-level loop, which must not be copied into the attached production
  host without adapting root-loop ownership.

Google's [Android 16 hidden-API list](https://dl.google.com/developers/android/baklava/non-sdk/hiddenapi-flags.csv)
(verified SHA256 `9102af02fe6ab68b92464bdff5e5b09f3bd62c65d1130aaf85d3296f17d38074`)
marks all three reflected members `unsupported`, not blocked or max-target-limited.
This permits access on that baseline but does not establish future support or
production dispatcher correctness. [Restriction policy](https://developer.android.com/guide/app-compatibility/restrictions-non-sdk-interfaces)
applies to reflection and JNI alike.

Read-only device inspection reports API 37 and installed host targetSdk 37 with
DEBUGGABLE. Android 16's list is not proof for that device. Next experiment should
use an ordinary separately packaged app at the actual target SDK, without
instrumentation/root/hidden-API exemptions or policy changes, and test both
debuggable and non-debuggable variants. Check access, repeated dispatch, delayed
wakeups, scoped quit and UI responsiveness before integrating the native pump.
The isolated APK experiment described below has now passed on this device.

The process-split option remains a larger alternative: run-as-Node proves native
runtime loading/CLI behavior, not remote Electron object bindings. A real split
must locate Chromium browser ownership, BrowserWindow/WebContents/Session and
Node objects, define synchronous-call and callback ordering, and handle process
death and cross-process surface ownership. Retain actual Electron implementations;
a generic Node-over-RPC facade would not satisfy the compatibility contract.

## Isolated Java probe result

Both separately packaged debug and non-debuggable probes passed on Pixel API 37,
target SDK 37. They contain no Chromium/Node, shared UID, instrumentation,
permissions or hidden-API exemption calls. All three global hidden-API policy
settings read `null` (unset); none were changed. The debug process log explicitly
reports all three reflected members as `unsupported` and access `allowed`.

Each variant passed reflection, 25 repeated dispatch scopes, a nested scope with
independent exit, delayed wakeups, automatic native dialog completion and return
to the original outer loop. Debug recorded 103 heartbeat ticks / 127 frame
callbacks; non-debug recorded 103 / 128. These establish Java dispatch progress,
not frame smoothness or physical input acceptance.

[Source/build/runner](../../spec/fixtures/electromux/android-dispatch-probe/README.md)
and evidence preserve the experiment.
At that probe checkpoint the installed Electromux APK was unchanged. The coupled
native adaptation and genuine message-box test have since passed as described
above. No process split is selected.

## Synchronous file dialogs — bounded acceptance

`showOpenDialogSync()` and `showSaveDialogSync()` now share the same settings,
property validation and native filesystem presenter as their asynchronous forms.
They use the existing modal RunLoop and libuv pause scope. Open returns an array
of real paths, save returns a real path string, and cancellation returns
`undefined` through Electron's original binding. No picker UI or dependency
patch changes are included.

Build evidence identifies the new artifact.
The [fixture](../../spec/fixtures/electromux/sync-files-app/README.md) covers shared
upstream validation and owner-destruction cancellation; runtime execution passes. Physical single/multiple/folder selection, save/overwrite,
parentless cancellation, and message buttons/Back all pass on the same APK.
Night-mode Activity configuration while a synchronous dialog is open now passes;
broader Activity loss remains unqualified. Earlier message-box qualification
above describes the previous APK, not automatic qualification of this build.

Runtime evidence records all ten physical
checks and automated sync file/message, native-menu, browser-dialog and
async native-dialog regressions. An initial test failure compared Android path
alias spellings; resolving filesystem paths fixed the assertion without changing
the APK. Save-target checks resolve the parent and preserve the new filename.

## Night-mode configuration during synchronous UI

On the unchanged sync-files APK, all three standard sync dialogs were visibly
open before an external night-mode change. Each cancelled with its standard
result (message cancelId 1; open/save undefined), then returned to the same owner,
WebContents, primary frame and DOM nonce. Renderer theme changed and libuv resumed.
The manifest does not handle uiMode in place, so this exercises Activity
configuration replacement. Original dark mode and app staging were restored.

The initial run failed its pre-transition visibility check: the accessibility
dump showed the demo page. No cause was established. After reporting this and
receiving user approval, the unchanged APK/fixture/driver retry passed. Both
attempts are retained; no runtime fix is claimed.

[Fixture](../../spec/fixtures/electromux/sync-config-app/README.md),
evidence. This does not establish arbitrary
Activity-loss, background, process-death or exception resilience.
