# Managed BrowserWindow renderer-loss recovery

The opt-in Android Node host now keeps the same Electron BrowserWindow,
WebContents wrapper/ID, Session and parent relationship after a renderer crash.
AW still owns the physical contents: the host replaces those contents and their
view, transfers the existing Electron identity, and lets application code reload.
Acceptance.

## Ownership and navigation handoff

Previously WindowSurfaceManager posted destroy(id) after onRenderProcessGone.
The baseline test confirmed both managed windows were destroyed while browser
Node remained alive, and no Electron render-process-gone event was delivered.

The native primary-frame exit observer now aborts old loads and retires old frame
wrappers/remotes. The Java AW callback schedules replacement independently of
view attachment, so hidden windows can recover too. A generation check ignores
callbacks for a view that is no longer current. A live native window authorizes
the handoff only for its exact old contents, an unclaimed replacement and the
same BrowserContext.

The handoff copies NavigationController state with needs_reload=false, removes
the old contents' identity link, observes the replacement, and links it to the
same pinned Electron WebContents. NativeWindow also observes the replacement.
Session, preload path, JS listeners, immutable IDs, native window, parent, Dialog
and WindowList membership remain in place. No second WebContents JS _init runs.
Old native IPC receivers stay with the old contents until AW destroys them;
they cannot become receivers for the replacement.

Java publishes the new view into its existing Dialog, releases the old view even
if presentation setup fails, and respects the existing visible/resumed state.
Only after publication does a native task drain navigations queued by event
handlers. Original LoadURLPromises still settles loadFile/loadURL promises.
Original Reload and ReloadIgnoringCache bodies are shared with desktop; Android
additionally rejects metadata-only reference reloads and defers managed-window
reloads during replacement. Recovery does not automatically reload application
pages or restore their JavaScript heap.

## Electron event ordering and Android status

The original asynchronous, app-first then WebContents render-process-gone emit
body is shared with desktop. Android enters its stored browser V8 context around
that body. This preserves the original callback scope and saved-wrapper behavior
while keeping application handlers outside native process-exit notification.

Content's early Android exit notification reported clean-exit/0 for the deliberate
Page.crash test. AW's later didCrash classification is therefore used for managed
windows before posting the original emit. If content's status is otherwise
uninformative, didCrash maps to crashed or killed. The content exitCode is kept;
the tested Android callback supplied 0, not the signal seen in AW's native log.
No exit code is invented. Android OOM_PROTECTED is mapped to Electron's oom reason
by the shared status converter.

The root reference view previously recovered by recreating HostActivity, which
would destroy every managed surface. Root renderer recovery now replaces just
the root view in the same Activity, reinstalls its observer/navigation controls,
and restores its URL. Subsequent configuration-driven Activity recreation now
passes the [live-document retention gate](ANDROID_ACTIVITY_RETENTION.md). Normal
Activity finish and process death remain distinct from configuration retention.

## Acceptance and limits

The same ordinary window-recovery-app passes on official Electron45.2.3 Linux and
the Pixel in two modes: delayed reload, and reload called synchronously inside
the WebContents crash-event handler. The fixture verifies stable window/contents
lookups, parent and Session identity, history, fresh preload instance/renderer,
working original invoke/executeJavaScript, app-before-contents crash events, no
premature closed/destroyed events, and exactly one normal close/destruction per
window afterward. process.contextId alone is not a unique restart marker on stock
Electron; the test uses a preload instance nonce and records renderer PID too.
Reload naturally changes encoded page state, so the immediate-reload mode checks
history URL/title retention after reload; delayed mode compares full entries
before requesting reload.

The unchanged dialog fixture is also tested with an external public-API recovery
driver. It reloads the same owner and opens a fresh child after renderer loss;
Android screen capture checks the native output as well as IPC. The driver adds
test recovery policy; it does not establish that every unchanged app already
handles renderer loss. No automated touch/scroll input is used.

This is acceptance of the currently ported window/navigation/preload/IPC subset.
It is not full native-service migration, devtools/history/BFCache equivalence,
form/DOM restoration, crash-loop policy, background recovery, allocation-failure
coverage, or Activity recreation with live managed windows. Other services that
retain a physical WebContents must be reattached as they are ported. Raw reference
views are not rebound; their earlier content-level app notification can still
report clean-exit. The modified desktop binary and no-Node Android runtime were
not executed; their GN graphs and the original shared bodies were checked.

Configuration-driven Activity recreation now retains live windows, document state,
visibility and parent/modal order in the [retention gate](ANDROID_ACTIVITY_RETENTION.md).
Next: explicit presentationHints role/placement/animation policy on these stable
window objects.

## Shared-workspace recovery qualification

The workspace recovery follow-up exposed a host crash twice on the same APK:
root recovery temporarily removes its ChromiumView, while managed-window recovery
refreshes the shell backdrop and accessed that absent view. Shell updates now
retain the current backdrop during this gap; the replacement root applies its
visibility and a valid insertion index when attached.

On the corrected APK, standard native-dialog validation/abort/checkbox completion,
menu retirement across configuration/crash/reload/owner destruction, and both
existing delayed and immediate crash-handler reload fixtures pass. The latter
retain Electron window/WebContents/session/parent identities, recreate preload
and renderer state, restore real IPC and preserve exactly-once normal teardown.
The tests deliberately crash the shared renderer; they inject no touch gestures.
See workspace recovery evidence.
Process death, physical IME and exhaustive resource reclamation remain separate.
