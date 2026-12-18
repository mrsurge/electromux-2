# Dialog and picker portability audit

Latest browser alert/confirm source/build integration and pending device acceptance:
[Android browser dialogs](ANDROID_BROWSER_DIALOGS.md). Earlier audit tables below
describe their stated checkpoints, not the new candidate's acceptance.

Source audit at c5ac818167. Subsequent standard API implementation scope is in
[ANDROID_STANDARD_DIALOGS.md](ANDROID_STANDARD_DIALOGS.md); the table below
records the pre-implementation baseline. No runtime or device changes in this audit.
Existing device acceptance remains tied to the artifacts in the linked evidence;
this review does not claim fresh physical picker acceptance on the menu APK.

## Existing paths and public API gaps

| Entry point | Current Android behavior | Portability boundary |
| --- | --- | --- |
| Demo native confirmation | Owner Electron IPC → private openNativeFallback → platform AlertDialog → boolean callback | Fixed title/message/OK/Cancel; not dialog.showMessageBox |
| Demo Android picker | Owner Electron IPC → private openNativePicker → ACTION_OPEN_DOCUMENT → imported copy | Single file, */*, read-only provider access; custom path/uri/imported/bytes result, not dialog.showOpenDialog |
| TE2 HTML picker | Genuine modal BrowserWindow/preload/IPC → main-process Node fs | App-specific demo, not public dialog API; Termux home is probed with Node home fallback |
| Public Electron dialog module | Original JS wrapper exists, but electron_browser_dialog is absent from Android bootstrap and build source list | Unchanged apps cannot yet rely on the standard native dialog binding |
| Managed renderer alert/confirm | HostContentsClient cancels both callbacks | Existing native confirmation demo does not cover these browser APIs |
| Managed renderer file input | HostContentsClient.showFileChooser returns null | Existing OS picker demo does not cover HTML file upload |
| Browser prompt | HostContentsClient cancels; Electron upstream does not provide window.prompt | Preserve upstream Electron rejection semantics |

The raw backing Activity overrides confirm with an AlertDialog. Managed Electron
windows use the shared HostContentsClient defaults, so that backing-view behavior
must not be mistaken for managed-renderer compatibility. Before-unload currently
confirms without presenting UI; existing lifecycle limitations still apply.

## Reusable pieces

Native confirmation already inherits system light/night resources and system-bar
appearance. Native fallback completion is token-guarded and single-shot; release
of its physical surface dismisses it as cancellation, including configuration
replacement. Existing physical OK/Cancel and configuration cancellation evidence:
[foundation](ANDROID_FALLBACK_UI.md).

NativeFilePicker tracks one outstanding OS request, retains it over Activity
configuration replacement, invalidates owner cancellation, and discards late
results. Provider stream copying runs off the Chromium UI/Node thread. Filenames
are sanitized, partial imports are cleaned on errors/cancellation, and a returned
filesystem path refers to a real copy. The original content URI is metadata,
without a persistent-access promise. Successful copies remain on disk; shared
Termux UID is development convenience, not necessary to read a copy from Node
inside the APK. Earlier physical selection/cancel and byte-identical readback:
[interaction contract](ANDROID_DIALOG_INTERACTION.md#android-document-picker).

## Required compatibility qualification

Reuse the presenters under the original Electron dialog wrapper/native binding.
Keep original validation, app readiness and owning-window behavior. Compare the
same ordinary Electron fixture on desktop and Android, separately from the demo:

- Message boxes: caller title/message/detail/button labels, numeric response,
  cancel/default selection, checkbox state, modal owner, AbortSignal and exactly
  one completion through owner destruction/configuration replacement.
- Open dialogs: standard canceled/filePaths result, filters and file-selection
  options, cancellation/errors, owner lifetime, provider stream errors and Node
  readback of the returned path. Multiple selection and directory access require
  explicit implementation or an explicit unsupported boundary.
- Imported-copy semantics: selecting a document does not grant direct filesystem
  access to its original location. Writes to the imported copy do not update the
  provider document. Decide/document writeback before claiming open-edit-save
  compatibility. Save dialogs and directory-tree permissions are separate work.
- Sync APIs: require a deliberate lifecycle/reentrancy design. Do not substitute
  a Promise or silently treat synchronous calls as asynchronous support.
- Browser alert/confirm and file-input chooser: wire their distinct Chromium
  callback paths and test cancellation/frame navigation independently of Node
  dialog calls. No prompt implementation implied.
- Theme/input: actual system light/dark, configuration replacement while open,
  background/foreground and focus restoration. Physical selection remains user
  driven; no synthetic touches.

No presenters need replacement merely to perform this work. Public entry-point
wiring, result/option mapping, lifetime qualification and URI policy are the gaps.

## Source map

- shell/android/assets/presentation_demo_main.cjs: authenticated demo IPC handlers.
- shell/android/window_surface_bridge.cc: private demo native callback bindings.
- shell/android/java/org/electromux/host/WindowSurfaceManager.java: fallback confirmation.
- shell/android/java/org/electromux/host/NativeFilePicker.java: OS request/import lifecycle.
- shell/android/java/org/electromux/host/HostContentsClient.java: managed browser callbacks.
- shell/android/browser_bootstrap.cc and shell/android/BUILD.gn: binding registration/build.
- lib/browser/api/dialog.ts and shell/browser/api/electron_api_dialog.cc: original public contracts.


## Browser fallback audit at 4b2cd2889e

Read-only source audit after the accepted IME fix. No fresh device interaction or
runtime acceptance is implied by this section.

| Entry point | Owning implementation | Current qualification / next step |
| --- | --- | --- |
| HTML single select | Chromium content/browser/android/select_popup.cc → content Java SelectPopup → phone AlertDialog or tablet anchored dropdown | Already implemented upstream; add permanent demo and physically qualify selected value, disabled/group rows, cancellation and light/dark. No replacement presenter justified yet. |
| HTML multiple select | Same Chromium path, selected-index array and native multi-choice list | Upstream implementation exists; qualify selection/cancel and DOM input/change events. An inline listbox is distinct from a native popup. |
| alert/confirm | AW delegate → AwJavaScriptDialogManager → HostContentsClient | Managed defaults cancel immediately; upstream Electron JS message-box policy is bypassed because AW retains the WebContents delegate. |
| prompt | Electron SetUpWindow normally installs throwing implementation | Android currently excludes SetUpWindow; AW prompt callback cancels. Thus Android does not yet match upstream's thrown error. |
| beforeunload | AW default confirms | Preserve documented existing gap for separate lifecycle work; do not silently add a generic confirmation as Electron behavior. |
| HTML file input | HostContentsClient.showFileChooser | Cancels; distinct from standard Electron filesystem dialogs and optional provider-import path. |

Upstream SelectPopup tracks the originating frame, hides on container or
WindowAndroid changes, and returns null selection on cancellation. Those are
source contracts, not device verification of Activity adoption or navigation.
The phone presenter uses the current WebContents Context and UiWidgetFactory;
actual system-theme compliance needs physical review in our Activity/managed
window setup. Multiple-select UI is not guaranteed for every size/listbox shape.

Electron's original WebContents::RunJavaScriptDialog emits -run-dialog. The
original web-contents.ts handler implements disableDialogs, safeDialogs suppression,
owner selection, AbortController cancellation and dialog.showMessageBox. A plain
Java AlertDialog callback would bypass those policies. A future bridge must reach
that original policy, preserve AW ownership, forward cancellation, and reject
stale frame/window requests. It must not replace the managed WebContents delegate
or introduce a JS compatibility facade.

Recommended next bounded slice: permanent single-select and popup-capable
multiple-select examples on the existing android_asset/index.html, with DOM
results reported through the genuine owner IPC; user-driven native selection,
Cancel/Back, disabled/group options, dark/light review and a bounded lifetime
check. Then wire alert/confirm through shared Electron policy as a separate slice.

Source pointers: content/public/android/java/src/org/chromium/content/browser/input/
SelectPopup.java and SelectPopupDialog.java in pinned Chromium; this fork's
shell/android/java/org/electromux/host/HostContentsClient.java,
shell/renderer/electron_render_frame_observer.cc, shell/renderer/window_setup.cc,
shell/browser/api/electron_api_web_contents.cc and lib/browser/api/web-contents.ts.


## Permanent dropdown qualification examples

The approved demo slice adds ordinary HTML single select and multiple size=1 to
THE bundled file:///android_asset/index.html. Blink's UpdateUsesMenuList explicitly
classifies multiple size=1 as popup, unlike an ordinary inline multiple listbox.
Both examples contain disabled options/groups and Unicode labels; multiple starts
with Alpha/Gamma. Native Chromium selection presentation is unmodified.

DOM input/change handlers snapshot selected values and invoke a narrow
presentationOwner preload capability. The main handler checks the existing
current-owner/main-frame/exact-URL capability plus kind/event/value bounds,
reports through the existing actual Electron result channel, and returns an
acknowledgment to the dedicated browser-select-result readout. Synthetic DOM
change events would only test that IPC route, not native selection behavior.

JavaScript syntax and normal APK build/sign/package checks pass. The native DSO is
byte-identical to the accepted IME APK. Native popup appearance, actual option
selection, multiple OK/Cancel/Back, disabled/group handling, system light/dark and
bounded lifetime behavior await user-driven review. No alert/confirm/prompt,
HTML file input or beforeunload implementation changed in this demo slice.
Build fingerprints.


### Bounded dropdown acceptance

User physically tested the installed dropdown slice and reports success including
Unicode. Read-only CDP inspection confirms single value unicode (label café 日本語),
multiple values alpha/beta/gamma/unicode and matching main-process IPC acknowledgment.
Android screenshot shows those closed controls/readout in dark mode. No selections,
synthetic touches or popup openings were issued by the agent. The owned random
CDP forward was removed. Fresh light-mode, Cancel/Back, disabled-row physical
verification and navigation/configuration/destruction qualification remain gaps;
user's general success report does not establish that full matrix.
Bounded runtime evidence.

## Prompt rejection follow-up

The prompt cancellation gap in the historical audit above is resolved for managed
Android main/isolated contexts. Exact Error name/message now matches stock on
first script/preload, reload and new-window tests. See
[implementation and qualification](ANDROID_PROMPT_COMPATIBILITY.md).
