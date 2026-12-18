# Android native menu keyboard navigation

Implemented, installed and verified with 11 Android navigation checks and
menu/icon/browser-dialog plus 14 accelerator regressions. The user reports that
touch actions appear correct; this is a general review rather than a separate
explicit confirmation of every IPC readout.

Native popup panes support Up/Down wrapping across enabled action rows, Home/End,
Right to enter a submenu, Left to return, Enter/numpad Enter/D-pad center to
activate, and Escape to dismiss one level. Root Escape restores the opening
menu-bar anchor or context-menu host; child dismissal restores its parent row.
Android Back retains native PopupWindow dismissal and returns focus to the parent.
Disabled/hidden/separator/header/palette rows are excluded. Focus scrolls into view.
Menu-bar buttons can open their pane using Enter or Up/Down when already focused.

The original Electron session, command path, revision checks, click/checkbox/radio
logic and exactly-once close callback remain authoritative. Keyboard selection
carries Android modifier metadata through JNI and Chromium's existing flag
converter, so original callback event fields identify keyboard activation.
Pointer selection retains the original mouse flags. No new global shortcuts or
window lifecycle policy is introduced.

Pane keyboard state is retired with each popup. Delayed initial-focus work checks
session, presentation generation and pane identity. Model updates, owner teardown
and selection-menu suspension use the existing retirement path. Keyboard state
is read through the existing private presentation probe, not a public API.

## Qualification

The [fixture](../../spec/fixtures/electromux/menu-navigation-app/README.md) uses real
Menu.popup and original callbacks with a read-only native presentation probe.
The [driver](../../script/electromux/test_android_menu_navigation.py) uses Android
OS keys and a temporary CDP connection, never injected touches or scroll gestures.
Screenshots confirm visible three-level focus highlights and the fully visible
last item in a 45-row menu. Runtime evidence
records OS-key checks, original callback owner/modifiers, exactly-once completion,
model retirement and owner-focus restoration. No product changes were needed
after the first installed build; test-harness readiness/baseline/scroll assertions
were corrected. Physical
keyboards, IME, accessibility, RTL, native top-bar keyboard entry and selection-menu
reanchor interactions remain separate qualification boundaries.
