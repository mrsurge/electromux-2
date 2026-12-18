# Native WebContents context-menu events

Built and installed with the matching Termux key. User physical acceptance and
bounded regression checks pass on final APK `05d6fbb9`.
Runtime evidence.

An optional process-lifetime AW WebContentsDelegate hook passes native Chromium
context-menu requests to managed Electron WebContents wrappers. AW keeps delegate
ownership. Unhandled/raw requests preserve the existing AW fallback. Managed live
primary-frame requests use Electron's original HandleContextMenu clipboard-type
lookup, OnReadAvailableTypes event emission and context-parameter converters.
The shared bodies are extracted into files built by desktop and Android; desktop
DevTools handling stays under its existing desktop-only dependencies.

Android checks that the requesting frame is live and active in the managed
WebContents’ current primary frame tree before handling and again before emission. The asynchronous clipboard callback also retains a
WeakDocumentPtr, dropping results after document replacement even if frame identity
is reused. Node context/callback scope surrounds original Emit. Embedded documents can originate menu events. Renderer IPC retains its separate
frame authorization.

Original event data includes coordinates, links, media, selection, edit flags,
source type and frame getter. Android clipboard availability remains governed by
platform behavior. Emitting edit flags is not proof every editing command works.

The permanent demo long-press target no longer uses a DOM contextmenu/IPC request;
its main process listens to webContents context-menu and opens the existing real
Menu. The explicit Open menu button keeps its separate IPC demonstration. A link
target and ordinary context-menu-event-app fixture provide native event cases.

User reviewed native event delivery and selection behavior. Exhaustive link/editable,
stock comparison and delayed stale-document callback qualification remain open.
No synthetic Android touch/scroll input, default browser menu or universal
context-menu compatibility claim.


## Selection placement and scrolling — current follow-on

User review confirms native event delivery, but captured the menu overlapping
selected text and handles. The automatic no-coordinate popup path now follows an
active Chromium touch selection. Explicit x/y requests retain their meaning;
the demo and ordinary fixture omit x/y for selection requests. This behavior is
not a new CSS protocol or app API.

A small upstream patch exposes Chromium's existing copied selection rectangle in
containing-view physical pixels. The presenter intersects the owner content view
with Android's visible display frame. Placement prefers above with 8dp clearance,
then below with 32dp handle clearance if the viewport-limited menu fits there.
When neither side fits, preserve that menu height and allow selection overlap
from the viewport edge with more free space (ties prefer above). This includes
Select All: do not shrink the menu to the narrow unselected strip. Only the usable
viewport limits height, with oversized menus scrolling internally. Off-screen
selection bounds still anchor at the corresponding viewport edge.

Gesture listeners suspend popup panes during scrolling/flinging. Pre-draw checks
local selection/viewport bounds without script evaluation or polling IPC, and a
150ms settle delay restores root presentation. The Menu/session/model remain live;
no repeated MenuWillShow, MenuWillClose, or completion callback is caused by
suspension. Nested panes return to the root on resume. Outside taps flow to the
page and dismiss through single-tap/selection loss, while scrolling preserves the
session. Pane-generation guards reject retired row callbacks. Listeners and
pending resume tasks detach on real close. An owner Back callback closes the
logical menu even while its panes are suspended; existing owner/navigation/configuration
retirement still closes the session normally.

The earlier candidates and their failures below are historical. Final user review
and regression results are recorded in the acceptance section below. Exhaustive
every-edge, IME, Back and nested-pane interaction coverage remains open.


## Selection-state gate correction after user review

The first selection-placement candidate (9187e39c) failed physical review: overlap,
handle-trigger placement at an old touch point, and scroll dismissal persisted.
Same-APK retry reproduced it. WindowManager still showed WATCH_OUTSIDE_TOUCH,
which the selection-following path disables; the intended mode had not activated.

The gate used SelectionPopupController.hasSelection(), but that flag is initialized
by Chromium's own showSelectionMenu path. Electron's handled native context menu
bypasses that path. Renderer notifications independently update selected text and
handle bounds, so the corrected gate uses nonempty getSelectedText() plus nonempty
selection bounds for entry and lifetime checks. It does not force Chromium's
selection-toolbar state or display a second toolbar. Private existing surface
inspection now reports selectionAnchored, bounds/viewport, pane count, suspension
and resume counts to distinguish actual activation from visual inference.

The independent-state correction built and installed as 8aa4fe9c. User confirms
selection positioning/scroll-hide/edge behavior works when activated, but initial
long-press still sometimes uses ordinary placement; handle taps activate correctly.
Read-only capture shows native selectionText=Electromux while the live popup
reports selectionAnchored=false. Preserve the failed
APK and external selection-menu-failure screenshot/JSON/WindowManager dump.


### Initial selection notification ordering

A synchronous native context-menu event may reach app Menu.popup before Java's
selected-text/handle-bounds notifications. Checking only those live values once
at popup creation leaves the request permanently on ordinary touch placement.
The native event now scopes a private selection-intent marker to the actual
WebContents during original Emit; automatic popup creation for that same owner
carries selectionExpected in its internal native snapshot. Explicit coordinates
remain authoritative, and unrelated windows cannot inherit the marker.

Java waits for independent selection text/bounds when this marker is set, instead
of displaying a touch-position fallback. The existing logical session stays live;
no second app event or callback is fabricated. Pending initialization is bounded
to one second, and ordinary close/owner retirement cancels it. Async popups after
the event continue to use available live selection state. This is not a new
public hint or CSS setting. Corrected APK `9fb21fca` built, signed and installed.
User reports the issue fixed. Read-only capture of their open menu confirms
selectionAnchored=true, waitingForSelection=false, one visible pane and one
suspension/resume; screenshot places the menu above the selection and handles.
Current request is touchHandle; initial-long-press acceptance is user-reported.
Counts are 13 shows, 12 closes and 12 callbacks while the last menu remains open.
Broader stock/lifetime/regression qualification remains pending.
Evidence.

## Final acceptance

APK `05d6fbb9` retains above-first placement, below-if-fit and full-height overlap
when neither side fits. User confirms the edge case works. Read-only capture shows
a 726-character selection spanning almost the whole viewport, one anchored visible
menu, three suspension/resume cycles and counts of two shows/one close/one callback
while the last menu remains active. Screenshot confirms the menu stays within the
viewport while overlapping selected text.

On that exact installed APK, theme/configuration cancellation and identity/DOM
retention, all six BrowserWindow examples, TE2 picker browse/select/cancel, native
menu/browser-dialog/Electron-dialog fixtures, Node CLI/NAPI/fork/fuses/ASAR and
nine filesystem groups pass. Cold start plus three warm Activity reopens pass.
Original app package restored, temporary fixtures removed and owned forwards
removed. No fresh desktop build, forced renderer/process-loss or exhaustive IME
matrix was run. Evidence.

## Selection handle magnification

For Android's system magnifier, the host supplies the current window's browser
SurfaceView as the pixel source. Its full-size child shares the container's
viewport origin. The TextureView and software paths continue to sample the
container. Chromium retains ownership of selection coordinates, handle input,
animation and dismissal. The fork patch replays against the pinned Chromium
checkout. On the Android 17 Pixel, a physical handle drag on the default
SurfaceView path showed magnified letters tracking the handle. The fallback
renderers and other Android versions were not retested for this change.

## Holding a selection handle

For an automatically anchored selection menu, the presenter observes the
Chromium selection controller's handle-drag state on the owning WebContents.
Grabbing a handle suspends the popup and cancels its pending resume. A stationary
finger retains capture; selection geometry alone cannot reopen the menu. Release
allows the existing 150 ms settling timer to position the popup at the final
selection. Closing the menu unregisters the observer. Scroll/fling suspension
and explicit-coordinate popup placement retain their existing behavior.

Pixel acceptance: during a physical drag and hold, the sampled native state
showed active handle capture with zero menu panes for about 2.5 seconds. The
first sampled released state still had zero panes; the next visible menu was
observed about 0.19 seconds later. The user confirmed the lens remained readable
and the menu returned only after lifting. These intervals are sampled observations.

### Android text selection in TE2

A managed WebContents with no app listener for Electron's `context-menu`
event lets Chromium's Android view process the request. Its
`SelectionPopupController` determines whether to show the platform floating
selection toolbar for selected text or insertion actions in an editable
field. A blank, noneditable area has neither. TE2 opts into the platform toolbar on Electromux Android by skipping its
desktop text-menu listener, including in frameless dialogs and child views. Windows
that deliberately subscribe to Electron context menus, including the
Electromux menu demo, keep their existing event and popup behavior.

### Waiting for selection bounds across an async menu handler

TE2 checks its terminal frames before opening the Electron popup. During that
await Chromium may have selected a word while its compositor still has no
selection rectangle. A confirmed selection request carries a weak reference to
the originating document and the Android surface ID through the next popup.
A newer request supersedes it. An automatic popup checks the current focused
frame, the exact chosen view in the owner window, and the live selection text.
When these match, the existing selection presenter waits for usable bounds
before showing a non-focusable pane. Explicit coordinates retain their point
placement. See the paired reproduction.
