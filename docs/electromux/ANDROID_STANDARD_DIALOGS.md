# Standard Electron dialogs on Android — first gate

## Approved scope

Reuse the original `lib/browser/api/dialog.ts`, `electron_browser_dialog` binding,
settings converters and promise results. Native Android presenters supply the
platform UI. Application code uses ordinary Electron calls, with no Electromux
facade or private host API. Desktop sources and behavior stay unchanged.

`dialog.showMessageBox([window,] options)` supports title, message, detail,
arbitrary button labels/order, numeric response, cancel/default selection,
checkbox label/state and AbortSignal closure. Platform type icons use Android
resources; custom image icons explicitly throw in this gate. Platform-specific
noLink/textWidth presentation is not implemented. Native system light/night
resources determine appearance. Focused default buttons are set for keyboard use;
physical keyboard/default selection still needs qualification.

`dialog.showOpenDialog([window,] options)` opens a native Java filesystem browser,
not Android DocumentsUI. The caller receives the standard `{canceled,filePaths}`
result. It supports existing readable files or accessible directories, optional multiSelections, title/message/buttonLabel,
defaultPath (file paths open their containing directory), extension-filter choice
and showHiddenFiles. Selection is revalidated and canonicalized off the UI thread.
File listing is bounded to4096 scanned entries with an explicit truncation notice.
The picker is not a copy/import operation: Node receives a real path to the actual
selected file. Writable access still depends on ordinary filesystem permissions.

Home uses the accessible Termux private home when shared UID allows it; otherwise
it uses an app-owned `files/home` directory labelled Home. Home, Up, direct path
navigation and Shared storage bookmarks do not grant extra permissions. Denied
shared-storage navigation displays an error and leaves navigation controls usable.
No runtime storage permission request or broad storage permission was added.

## Lifetime and explicit boundaries

Requests have unique tokens and weak actual native owners. Completion is posted
out of the Java callback stack and enters the original Node context. Duplicate
and late results are ignored. Owner destruction/hiding and Activity configuration
replacement cancel displayed dialogs; no old Activity UI is retained. Startup
waits up to5 seconds for an actual presented owner/resumed Activity, rather than
blocking the UI/Node thread. AbortSignal can also retire a request before Java
presentation. Only one standard dialog per native owner is presented at a time.
Unavailable message UI returns its cancellation response; file UI errors reject.
These policies require device lifetime acceptance; source guards alone are not
runtime evidence.

Sync open/save calls use the same filesystem presenter and return standard path arrays/strings or undefined on cancellation. Sync message boxes now use the
[Android nested UI adapter](ANDROID_SYNC_DIALOGS.md) and return an integer through
the original binding. Async save uses the filesystem presenter described below.
Error-box presentation is synchronous when ready with usable native UI; early
startup/background calls emit stderr and Android logs. See current qualification below.

The existing Android content-provider picker remains separate: it imports a
provider stream into app storage. Its original URI/writeback policy is unchanged.
Managed browser alert/confirm/file-input callbacks and context menus remain
separate integration work at this checkpoint.

## Demo and qualification

The permanent bundled page's native fallback button now calls real
`dialog.showMessageBox` with caller content, two buttons and a checkbox. A new
Electron native filesystem picker button calls real `dialog.showOpenDialog`.
The separate provider-import and TE2 BrowserWindow pickers are preserved, along
with all six presentation examples and the protected first popup.

`spec/fixtures/electromux/native-dialog-app` is an ordinary Electron fixture for
public exports/validation and asynchronous message cancellation/checkbox results.
It runs unchanged on stock Electron45.2.3; Android additionally checks explicit
unsupported paths. Its deliberate app.exit ends the fixture session. Physical
file selection, button/checkbox input, actual Node read/write of selected paths,
themes, owner teardown/configuration and broad regressions need device acceptance.

Build/install evidence records native/
Java/ErrorProne, three header checks, ARM64/native/assets/DEX, stock fixture and
successful installation using the existing Termux signing key. The initial
unre-signed development APK was rejected; re-signing corrected that packaging
mistake without changing source, shared UID or app data. Assigned shared UID10364
matches Termux. The user subsequently manually tested the installed slice, reports that it works,
and authorized this commit. No agent-run Android regressions or detailed physical
case coverage is claimed. Android fixture/lifetime/theme qualification remains
pending. Future opt-in provider/descriptor support is scheduled after the default
layer in PLAN.md; it does not change this filesystem-picker implementation.


## Picker presentation follow-up

User requested a nearly full-screen native picker with small outer margins, a
flexible vertical file list and recognizable file/folder icons. The presenter
uses folder/document emoji as the initial icon baseline. Size and icon defaults
remain presentation concerns for future hint overrides; no hint API is added.

Electron openDirectory now enables selecting the currently displayed directory.
Folder taps navigate; Select this folder confirms the current path, including
Home/shared-storage roots when accessible. Combined openFile/openDirectory allows
either type. Directory selection is canonicalized and revalidated for read and
traversal access. A permanent folder-picker demo button uses the standard API.
This follow-up requires new device acceptance; earlier acceptance covers the
previous installed slice only.


## Long-press multiple selection

When the original Electron multiSelections property is set, long-pressing an
eligible row enters selection mode. Subsequent taps toggle eligible rows, which
are highlighted with a visible selection count. Open revalidates all selected
paths on the IO thread and returns the standard filePaths array. Canonical alias
paths are deduplicated; inaccessible selections reject the operation.

Back first leaves selection mode; ordinary Back can then dismiss the dialog.
Navigation and filter/hidden changes clear selection, so this first gate selects
within the currently displayed directory. File-only mode keeps folders for
navigation outside selection mode; directory/combined modes permit folder rows.
No multi-selection behavior is enabled for callers omitting multiSelections.
The permanent demo adds a multiple-file picker button. Physical selection/Back
and result-array acceptance are pending on the newly built APK.


## Native save dialog — Linux policy

Original dialog.showSaveDialog supports title/message/buttonLabel/defaultPath,
filters, showHiddenFiles and showOverwriteConfirmation. Filename-only defaultPath
resolves under Home; directory defaults start navigation there. A dedicated name
field preserves typed names, including absent extensions. Filters affect listing
without appending extensions. The standard result is canceled/filePath; cancellation
returns an undefined filePath.

The user explicitly selected Linux desktop policy. Pinned Electron's Linux
ApplySettings enables overwrite confirmation only for its explicit property and
passes an empty default extension; Chromium's GTK adapter ignores default_extension.
Consequently confirmation is opt-in, not always-on. The bundled demo opts in.

Destination validation runs off the UI thread. Empty/dot/separator-containing
names, unwritable parents and non-file existing targets are rejected in the UI.
Existing writable files show Replace/Cancel only when requested. Confirmation
cancellation leaves the original picker open. Owner/configuration cancellation
also disposes a nested replacement prompt. Selecting a path never creates or
truncates the destination; the app remains responsible for its eventual write
and errors if filesystem state changes. The host-owned Home directory may be
created by the existing browser foundation, separately from target selection.

Sync save has bounded physical and automated acceptance; see [sync qualification](ANDROID_SYNC_DIALOGS.md). createDirectory and platform-specific
save properties outside the first gate reject explicitly. No content-provider
writeback or permission grant is implied. Physical save/new/existing/empty-name/
Unicode/cancel/IME and lifetime acceptance remain pending after installation.


Save runtime acceptance: recorded results
verify exact extensionless/new/existing paths, replacement Cancel/Replace, empty
and invalid names, cancellation, absence of destination creation/truncation and
subsequent real Node write/read. Activity recreation with an open replacement
prompt returns cancellation while retaining the logical Electron owner. Public
API/message fixture, six dialogs/TE2 picker, CLI/NAPI/fork/fuses, filesystem,
light/dark adoption and cold/two-warm startup checks pass on this APK. Explicit
limits remain in the evidence; this is not exhaustive save compatibility.


## Compact navigation and IME layout

Shared file/folder/multiple/save presentation now starts with the path row hidden.
Top-right Go toggles the row; Enter/IME Go or its inline arrow navigates. Both path
and filename are single-line horizontal-scrolling fields. Show hidden moves to
the left side of the same footer as the original AlertDialog Cancel/positive
button objects; callbacks and enabled-state logic stay attached to those objects.

The first (physically rejected) approach used API30+ full-task WindowMetrics and system/cutout/IME insets to determine the
usable picker rectangle, anchored at its safe top-left with10dp margins. Explicit
inset geometry avoids applying both platform pan/resize and custom offsets.
Insets and layout changes recompute bounds, allowing the weighted file list to
absorb keyboard height. API29 retains adjustResize with compatibility insets.
Physical keyboard/show-hide, Enter/arrow navigation, footer and all picker modes
require acceptance on the new APK; very small/landscape and API29 geometry remain
unqualified. No hints API is introduced; sizing/control defaults remain native
presentation details that can be overridden by a later hint layer.


### Picker viewport correction after physical rejection

The first compact/IME APK was rejected by the user: native window overflow and
large blank space below actions. Same-build scrcpy-off screenshot and native
WindowManager frame evidence are retained externally as picker-ime-before* and
picker-ime-keyboard-before*. The second capture did not visibly contain the IME,
so it is not proof of keyboard-open geometry even though input focus is present.
Android CLI layout inspection was installed/applied; it injects no touch events.

The correction replaces only filesystem picker AlertDialog chrome with a plain
native Dialog containing a full-size FrameLayout and a vertical card: wrapping
header, exact remaining-height weighted ListView viewport, wrapping footer.
Message boxes and replacement confirmation retain AlertDialog. Original callback
tokens, result shapes and selection policy remain shared. The outer dialog uses
Activity window context; system/cutout/IME insets from its own root pad the card
once. No Activity WindowMetrics are substituted for the dialog's insets or used
to repeatedly reposition the dialog during layout. Footer buttons are explicit
native controls using the existing selection and cancellation handlers.

No Compose migration is required for this bounded correction; the user permits
it later if needed. Targeted physical acceptance now passes: Save fits with keyboard visible and hidden;
the user confirms all other picker modes and Go/Enter/arrow/horizontal scrolling.
Evidence. Broad result/lifetime
regressions on the replacement container remain pending.

## Error-box startup and synchronous presentation

The original `dialog.showErrorBox(title, content)` binding remains unchanged.
Android now uses the existing native error presenter synchronously when Electron
is ready and an Activity is resumed. Before readiness, without a usable Activity,
or if native presentation cannot start, the original title/content are written
to stderr and Android logging. This fallback policy was explicitly approved by
the user, following Linux's early-startup diagnostic precedent. No delayed dialog
is queued for later, and presentation failure does not replace the original error
with a JS exception. Other synchronous dialog APIs retain their throwing behavior.

This fixes the previous asynchronous implementation, which returned immediately
and could silently drop startup errors through an ignored callback. Native
message styling/theme, labels and rendering remain the existing presenter.

[Error-box fixture](../../spec/fixtures/electromux/error-box-app/README.md) passes
upstream-derived invalid-argument cases and pre-ready calls on stock Electron
45.2.3 and Android. Stock stderr and Android logcat preserve Unicode title/body.
User accepted both ready-state native dialogs (Unicode/multiline and empty body);
results establish undefined return, modal waiting, unchanged WebContents/frame/DOM
and Node timer resumption. Android stderr itself was not separately captured.

[Background fixture](../../spec/fixtures/electromux/error-box-background-app/README.md)
passes after a HOME intent and independent foreground-Activity verification:
ready-state reporting returns in 2 ms with verified log output. The first driver
used an obsolete dumpsys field name and timed out before sending the request;
correcting the driver passed without an APK change. Original app staging restored.

Sync message/file, native-menu, browser-dialog and asynchronous native-dialog
regressions pass on the same APK. Forced native presentation failures, hidden-API
denial, early uncaught-exception integration and process-death paths remain
unqualified. Build,
runtime evidence.
