# Electron Menu.popup on Android

Built, signed, installed and bounded qualification passed after user review.
Fingerprints and
runtime evidence record the final APK and scope.

Catalog target: `menu.context`, reusing `menu.submenu` presentation. No JSONC,
class/ID styling protocol or alternate Electron command implementation is added.

## Public API and presentation

Menu.popup uses the original shared option parsing, owning/focused-window fallback,
integer validation, menu-source converter and callback extraction. Android's former
not-implemented guard is removed. The existing Menu/MenuItem models still own
commands, enabled/visible state, checkbox/radio behavior and app callbacks.

Explicit x/y are logical pixels relative to the owning window's content, translated
to the Android content view's screen origin and density, then clamped to available
screen space. If either coordinate is -1, use the last native touch position for
that window, or the content center if none exists. This is the bounded Android
equivalent of desktop cursor placement; pointer/multi-display/zoom qualification
is not claimed. positioningItem has no Android row-alignment behavior, like the
current Linux presenter; sourceType parses normally but does not select a different
Android presentation. Explicit frame targets must be the owning managed primary
frame; subframe routing is outside the gate.

The Java presenter reuses NativeMenuBar's native popup rows, theme colors, disabled
states, check/radio indicators, separators, content-measured widths and cascading
submenus. A context popup does not attach a menu bar or replace its model. Opening
one closes a current bar popup; opening a bar popup closes the context popup.
Separate window registrations retain independent menu/model/session identity.

## Ownership, sessions and completion

Context registrations hold a weak actual BaseWindow, pinned actual Menu, model
revision, unique session and once-only close callback. MenuWillShow runs before
serialization, then owner/current registration/presentation are rechecked after
app callbacks. Selection uses the same path/enabled/visibility/current-revision
checks and original MenuItem::Activate as menu-bar selection.

Native selection and close delivery are posted out of Java callback stacks.
Selection is queued before ordinary close so a chosen command can run, followed
by MenuWillClose and the popup callback. Explicit closePopup, owner hide/pause,
configuration release, main-frame navigation and renderer replacement retire
context input; cancellation has a distinct native invalidation path so queued
input cannot be accepted just because a replacement is still visible.
Session removal makes duplicate/late close callbacks inert. Those are source
guards. Bounded callback/lifetime tests pass; direct stale-JNI and queued-selection
fault injection remain unqualified.

Model mutation closes an existing context popup when its snapshot revision changes,
rather than keeping stale rows live. closePopup(window) filters by actual window
ID; closePopup() targets that Menu's current popups. Replacement and no-presentation
paths retire the request and schedule its callback. Bounded callback reentrancy and foreign-window isolation pass; simultaneous
visible-window interaction and exhaustive resource reclamation remain unqualified.

## Permanent demo and acceptance gate

THE file:///android_asset/index.html now includes an Open context menu button,
Close context menu button, and long-press/right-click target. Renderer DOM
contextmenu/request coordinates pass through the existing isolated preload and
trusted owner IPC to the ordinary main-process Menu.popup API. The menu contains
Unicode, checkbox/radio items, a submenu and a disabled item. Main-process command
results and show/close/callback counts are reported over actual Electron IPC; the
last action remains visible after the close callback.

This explicitly requested web DOM contextmenu path is not an implementation of
WebContents' native context-menu event or automatic browser context-menu defaults.
Those remain separate compatibility work. No browser menu or JavaScript Electron
facade replaces the actual Menu.popup implementation.

Qualification passed on the final signed APK: 13 Android popup policy/lifetime
checks, existing menu/browser-dialog/native-dialog API suites, six Electron dialog
examples, TE2 picker, light/dark Activity retention, Node CLI/NAPI/fork/fuses,
nine filesystem groups, ASAR, and cold start plus three warm reopens.
No synthetic Android touch/scroll input was used.


## Trigger-selection polish during user review

The user reports that the long-press target opens the popup but also selects its
text and exposes Android selection handles. The demo target now has scoped
user-select:none/-webkit-user-select:none. Its contextmenu handler and tabindex
remain unchanged; selection elsewhere is not disabled. This is demo CSS only,
with the native DSO verified byte-identical to the preceding context-menu APK.
User review passed; captured selection is empty and computed user-select is none.
Native interactions remain user-driven.


## Off-screen nested-pane correction during review

User left a nested menu open for inspection. Android screenshot/WindowManager
show the child at x1008..1206 on a1008-pixel-wide display. A same-APK user-driven
retry reproduces [1008,1434]–[1206,1512], while the parent occupies
[714,1159]–[1008,1566]. The submenu is off-screen, not hidden under the parent.
No automated touch/dismissal was issued before capturing either state.

Popup windows report a LAYOUT_NO_LIMITS display frame of
[-100000,-100000]–[100000,100000]. The placement code used the submenu anchor row's
getWindowVisibleDisplayFrame, allowing popup-local bounds to influence side choice
and clamping. Every pane now obtains available bounds from the original owner
view (context host or attached menu bar), while retaining the row's actual screen
location for anchoring. The existing right/left/compact fallback heuristic stays.
This applies to context and menu-bar cascades. Physical acceptance passed: context child opens left within the screen, and
menu-bar child opens right in available space. Before-fix evidence.


## Qualification findings and limits

Foreign-window frame validation initially rejected presentation without delivering
its error to JavaScript. Throwing inside void platform PopupAt then constructing
a V8 return object lost the exception. Android validation now occurs in shared
Menu::Popup and returns immediately after throwing. The same-build unlocked retry
reproduced the original failure; the final APK passes all 13 Android checks.

Stock Electron 45.2.3 on Linux passes the 10 comparable checks. Its popup replacement
drops the first callback, and closing reentrantly from menu-will-show triggers a
native ObserverList failure. Android completes both replacement callbacks and
passes reentrant close; these differences are documented rather than claimed as
perfect parity. The stock reentrant failure log is preserved in runtime evidence.

User reported native checkbox/radio/disabled/submenu/dismiss interactions working;
the event watcher independently captured Nested and matching completion counts.
Outside versus Back was a combined physical check, not independent coverage of both.
No forced renderer crash/process death, exhaustive reclamation, hardware-pointer,
multidisplay, zoom-coordinate or compact-fallback matrix was run. Automatic native
WebContents context-menu events remain unimplemented. Normal demo, original app
files and dark mode are restored, CLI matches the APK, and owned forwards removed.

## Follow-on native event work

The next slice implements original WebContents context-menu event delivery; see
[status and contract](ANDROID_CONTEXT_MENU_EVENTS.md). Earlier acceptance above
covered the explicit DOM/IPC trigger only. Native event qualification is separate.

## Selection-menu settling after handle release

User reported a flash when releasing a dragged selection handle. The selection
presenter previously showed a new popup immediately, then hid/rebuilt it when the
final renderer bounds arrived. Its resume callback could also detect changed
bounds, schedule another 150ms quiet period, and nevertheless fall through to show
in the same callback. Automatic selection menus now use the quiet period on their
initial presentation too, and changed bounds always defer reopening. Ordinary
point-anchored menus remain immediate. Menu session/callback identity is preserved
while waiting; close/detach cancels pending work. User physically confirmed that handle-release flicker is fixed on the installed
selection-settle APK; build/sign/package checks passed. No broader regression
suite was repeated for this bounded follow-up.
