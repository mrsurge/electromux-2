# Bundled dialog interaction and picker slice

## Scope and entry

The same `file:///android_asset/index.html` demo now opens automatically in a
real Electron BrowserWindow with its isolated, sandboxed preload. The Enable IPC
switch and preview mode are removed. Native fallback and custom-window buttons
share this owner and its genuine IPC. User application package/main/preload files
are not changed. [Current fallback UI slice](ANDROID_FALLBACK_UI.md) records the
new automatic entry/title anchor and its runtime acceptance boundary.

The owner uses `ipcRenderer.invoke` / `ipcMain.handle` to open and dismiss the
actual child BrowserWindows. Child choices return through their original real
Electron IPC. Results are delivered to the owner with `webContents.send`.
Handlers authorize the exact live window, its current main frame and, for owner
and picker capabilities, the exact expected URL. No Node require/eval API is
exposed to a renderer.

| Existing example | Interaction in IPC mode |
| --- | --- |
| First bottom popup | Original effects, timing and geometry; explicit child controls |
| Raised, 150ms entrance, system timing | Background IPC dismissal and TE2 focus-handoff dismissal |
| Center 2x, instant | Modal child: native Android input blocking; child controls close it |

The background counter remains active JavaScript; native modality blocks user
input, not the owner's JS execution or IPC. Programmatic DOM clicks cannot prove
native input blocking. Physical tap acceptance is a separate user-driven check.

## Text entry and per-window overscroll

The first bottom popup now includes a labeled text input. Its effects, timing,
placement and geometry remain unchanged. OK sends the text (up to4096 UTF-16
code units) through the isolated dialog preload and actual ipcRenderer.send.
The main handler validates the exact child/current main frame/expected URL,
choice and text type/length. After normal window close, its report includes
`text` only for this example's OK choice. The owner receives that result through
webContents.send and displays it with textContent/JSON, without interpreting HTML.
Cancel, X and other close paths do not submit text. This is a demo application
contract, not a new Electron text-field API. No automatic input focus is set;
the user opens the virtual keyboard by tapping the field.

Android native edge effects can be selected per window:

```js
presentationHints: {android: {overscroll: 'none'}}
```

`auto` is the default and allows WebView edge feedback when the document can scroll (OVER_SCROLL_IF_CONTENT_SCROLLS);
`none` selects OVER_SCROLL_NEVER on both the container and AW overscroll helper.
For inner scrolling elements, the Android renderer enables Blink’s compositor
stretch independently of root bounce. An axis becomes eligible after the
latched scroller consumes movement on that axis during the current gesture.
The Pixel grid fixture confirmed local stretch on arrival, stationary window
edges, and no stretch on a fresh outward drag or in the no-overflow pane.

Other values reject before allocation. Normal document/element scrolling is
preserved; this option controls native edge feedback and does not override page
CSS scroll chaining or page-authored effects. The six demo dialogs and the TE2
picker opt out; the root and genuine owner retain the default. The Surface stores
the policy for physical renderer replacement; Activity adoption copies the
container mode before AW adopts it. This is Android-only and leaves shared
page CSS and desktop Electron behavior unchanged.

Source/syntax, Java/errorprone and ARM64 APK build checks pass. Installation was
followed by standby as requested; the agent did not launch or run post-install
device tests. The user subsequently reported performing multiple manual tests
and confirmed it works, then authorized commit/push. This is user-reported manual
acceptance, without a recorded per-case matrix or new automated lifetime/regression
results. Build/install and acceptance record.

## Focus contract

Android Dialog `onWindowFocusChanged` events feed the real NativeWindow observer,
BaseWindow `focus`/`blur` events and Electron's existing browser-window focus
forwarding. `isFocused()` reflects the native event state, not DOM focus.
Retired Activity/Dialog callbacks are excluded by current surface/dialog identity.
Queued JS delivery uses a weak window and enters its retained browser context.

TE2's inspected `focus-handoff-close-policy.ts` supplied the behavior: arm after
the dialog has focus, record its blur, and close only when another Electron
window gains focus. App switching/OS-picker blur alone is insufficient. This is
a demo main-process policy, not a forced dismissal rule for all Electron apps. Physical testing established that
Android can deliver outside taps to the owner while keeping the child Window
focused (counter incremented, native child focus unchanged). The bundled owner
therefore also sends an ordinary page-click dismissal request through its narrow
preload/real IPC. Dialog-opening and picker controls are excluded to avoid
immediately dismissing the window they create. Modal surfaces block physical
owner clicks; the main-process demo policy also declines their dismiss requests.
Android Back continues the existing normal cancellable close policy.

## TE2 picker

The actual TE2 picker component, separately licensed under PolyForm Noncommercial 1.0.0, is described
in [its notice](TE2_PICKER_NOTICE.md). It runs in another genuine modal
BrowserWindow. Its narrow preload invokes main-process Node `fs.readdir`,
`realpath` and `stat`, including hidden-file and symlink handling. Home prefers
Termux's existing home directory, otherwise Node's home directory. The selected
regular file is revalidated and its absolute real path is sent to the owner over
Electron IPC. Cancellation closes the child without a selected path.

The host page alone fills the Android window; the shared picker's desktop CSS
retains its own geometry. This demo does not implement TE2 HTTP services,
bookmarks/git/save/mkdir or a public Electron file-dialog compatibility API.

## Android document picker

A private host native-UI demo binding launches ACTION_OPEN_DOCUMENT with a read
grant. The selected provider stream is copied off the UI thread into an owned
UUID directory under `files/node-runtime/host-demo/imports`, then renamed from a
partial file. Display names are sanitized. The result contains the actual copied
`path`, original `uri`, `bytes` and `imported:true`, delivered through actual
owner Electron IPC. A content URI is never fabricated into a filesystem path.
The URI is metadata; this demo does not promise persistent URI access.

Only one OS picker may await a result. Cancelling an owner invalidates its token;
a late OS result cannot be attributed to a new request. Import cancellation
removes its owned partial/completed file. Activity configuration replacement
retains the outstanding request; actual finish cancels it. Imported successful
files remain available to the user/Termux and are not automatically deleted.

## Acceptance status

Recorded acceptance contains the
source/artifact fingerprints and checks. All six original dialog cases pass
actual IPC/native-focus/parent checks.
Physical user tests confirm app switching retains the raised dialog, background
page taps dismiss it through real IPC, modal background input is blocked, and
input returns after Cancel. The actual TE2 picker browses, selects and cancels;
the Android picker physically selects and cancels, with its imported44-byte
sample read back byte-for-byte from Termux. User confirms the populated TE2 UI.

The original desktop-only focus-handoff behavior was insufficient on Android:
physical background clicks incremented the counter without changing native
window focus. The page-click IPC connector is the verified Android behavior.
Programmatic clicks were used for owned web controls only, never as evidence of
native input blocking. No synthetic touch/scroll gestures were injected.

[Node directory-scan correction](ANDROID_NODE_FS.md) records the reported,
same-APK-reproduced crash and its dependency patch. [Draggable feasibility](ANDROID_DRAGGABLE_DIALOGS.md)
is now investigated; no dragging code is implemented. Picker-owner destruction,
provider failure/large-copy interruption and configuration replacement while an
OS selection is outstanding are guarded in source but not fully qualified by
these normal selection/cancel tests.

Demo labels explicitly distinguish background-dismiss and modal-lockout cases.
The protected first popup says background dismissal is off. The IPC-dismiss
button is enabled only for an active eligible dialog; its adjacent live status
explains the current policy. The centered fade case is marked LOCKOUT DEMO.
The unprivileged reference page is clearly marked preview-only until IPC mode
is enabled.

Policy-label UI acceptance
records the latest installed page update and its unchanged native library.
