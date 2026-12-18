# Native fallback UI foundation

The five presentation avenues and their order are specified in
[PLAN M4](PLAN.md#five-presentation-avenues-and-the-fallback-contract).
The system fallback precedes richer app-provided/native/hinted/web providers.

## Current slice: main title anchor and one IPC presentation

The bundled main demo opens automatically as a real BrowserWindow with its
existing sandboxed, isolated preload. There is no Enable IPC switch or reference
preview mode. The Activity keeps backing reference contents; the demo controls
are presented only by the genuine owner. A bounded readiness retry waits for
browser app readiness and a visible native surface attached to the current
Activity. A still-live Electron wrapper by itself does not acknowledge startup. External startup URLs still
use the reference navigation path; this change concerns the bundled demo entry.

A native 40dp, single-line title row sits above the owner's web content. The
Native title bar checkbox toggles its visibility through the owner's authenticated
preload/main-process IPC and a private native host binding. Its title and
visibility survive configuration adoption and renderer replacement in source.
The header consumes layout space rather than covering content. It has no default
window controls, title-bar hints or styling/prototype API. No web title-bar demo
is included. A future menu row can remain visible while the title row is hidden;
the menu implementation is the next slice.

The helper accepts a borrowed Android View and title/visibility only. It does not
own Chromium, Node, app commands or Electron window identity. The demo's private
binding is not a public BrowserWindow.setTitle/frame compatibility claim or a
finished loader-manifest/provider replacement API. User-supplied web anchors and
buttons remain a later provider integration path.

The native confirmation button now uses real owner ipcRenderer.invoke /
ipcMain.handle, then a private native host binding. Android reports OK/Cancel to
main, which returns and publishes the result over original Electron IPC. It is
plain AlertDialog presentation, separate from the custom BrowserWindow dialogs.
Callbacks are token-guarded, single completion, and only one native confirmation
may be outstanding. Surface teardown/configuration replacement dismisses it and
returns cancellation. It is not a public Electron dialog API implementation.

Both APK manifests use a host theme with platform light and night resource
variants. The title and confirmation inherit native system colors. The main
HTML page advertises light/dark color-scheme and styles its scroll samples for
prefers-color-scheme. This is system-following groundwork; Chromium prompt/select
and the Electron dialog/menu coverage matrix were still pending at this checkpoint. Existing custom dark dialog HTML is app content, not a system fallback.

## Validation results

Runtime regression evidence records
both the passing checks and an unresolved startup failure on the installed APK.
Build/Java/errorprone, script/XML syntax, ARM64/asset/theme resource checks passed;
build record.

Passed: automatic genuine owner entry after cold start, title hide/show with40CSSpx
viewport reflow, same window/contents IDs and DOM nonce through actual light/dark
Activity recreations, native title and web-page light/dark appearance, user-tapped
native OK and Cancel returning through IPC, and native dialog cancellation on
configuration change. Unicode/empty/cancel/oversized text IPC and per-window
overscroll metadata pass. All six custom dialog routes, TE2 picker browse/select/
cancel, packaged CLI/N-API/fork/fuses and nine-group filesystem regressions pass.
Physical native document-picker selection, forced renderer loss, the constructor
option matrix and fresh IME interaction were not rerun in this gate.

### Warm-reopen race: fixed

The first regression record preserves
the failing APK results. Terminal Activity finish/reopen in the same process
left only the blank backing view. A bounded startup trace on the same native
binary established the cause: the request saw the old Electron owner as live
and visible after Java had removed its physical surface. Startup returned true;
the real closed callback arrived6ms later, clearing the owner after Java had
stopped retrying. Node remained running. This was a readiness race, not an IPC
transport failure.

The private main binding now queries real native presentation state for the
actual BaseWindow. Java checks resumed/current Activity ownership, live Surface,
logical visibility, showing Dialog and attached View. The demo acknowledges only
that state; creation/loading or asynchronous retirement keeps the existing bounded
retry active. Existing Electron close events, native WebContents ownership,
configuration adoption and terminal window destruction are preserved. There is
no forced process restart or application-source workaround.

Fixed-build evidence verifies eight
terminal warm reopens across two cold process starts. Each warm reopen preserves
the browser PID and creates fresh window/contents/document identities. All six
dialog cases, TE2 picker, title reflow and light/dark configuration retention,
text IPC, native cancellation, CLI/N-API/fork/fuses and filesystem regressions pass
on the fixed APK. A final user-tapped native OK also returns correctly on this
exact build. Temporary startup instrumentation was removed from source and the
device.

Reproduce the cold/warm boundary without touch injection (this stops the selected
app before the cold launch; requires adb and Python websocket-client):

```sh
python3 script/electromux/test_android_demo_startup.py \
  --serial 192.0.2.10:5555 --reopens 5 \
  --output /tmp/electromux-demo-startup.json
```

The test uses and removes an automatically allocated ADB forward. It tests the
bundled IPC demo policy, not arbitrary application quit/process-death behavior.

The system-bar contrast follow-up now requests matching status/navigation icon
appearance on the Activity, managed windows and native presenters, with explicit
light/night theme defaults. Acceptance
includes actual Pixel screenshots and each app Window's appearance flags in both
modes, including managed/native dialogs, plus cold/two-warm startup smoke. Light
main-screen icons are now dark against the light background. The captured dimmed dialog
presentations also retain readable icons. Original dark mode was restored and the owner left visible. The
native DSO is byte-identical to the previous accepted runtime; no renderer/Node/IPC
code or dependency changes were needed.
No synthetic device touches or scroll gestures were injected. Native OK/Cancel
were tapped by the user; owned DOM actions exercised the other controls.

### Managed page backgrounds and status icons

The calculator exposed another case: a light page background painted behind the
status inset while Android remained in night mode. Theme-based white icons then
lost contrast. The host now remembers the managed backing color, composites any
transparency against the host theme background, and chooses black or white status
icons by contrast. Navigation icons retain their separate theme-based policy.
Dialog contexts resolve their owning HostActivity background, and managed dialogs
refresh appearance when gaining focus.

The user confirmed the calculator correction. A captured dark-host foreground
also retains readable white icons. This Java-only update compiled with Error Prone;
the installed APK was hash-verified and its native DSO matches the previously
qualified runtime exactly. No broader new theme/dialog lifecycle qualification is
claimed. Evidence.
