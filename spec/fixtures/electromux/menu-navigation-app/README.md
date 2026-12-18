# Native menu keyboard navigation

Android qualification fixture using actual BrowserWindow/Menu/MenuItem/preload/IPC.
Only the read-only presentation probe is Electromux-specific; commands activate
through Menu.popup and the original callback/check/radio machinery. The controller
is restricted to the fixture owner's current main frame.

Stage using the existing guarded fixture workflow; run
`script/electromux/test_android_menu_navigation.py --serial DEVICE --output FILE`
after explicit device-test authorization. It injects OS key events, never taps or
scroll gestures, and allocates/removes its own CDP forward. Tests cover wrapping,
skipping disabled/hidden/separators, three-level cascades, focus return,
Enter/numpad Enter/modifiers and exactly-once completion, long-menu scrolling,
disabled-only panes, live-model retirement and Android Back. The normal demo is
restored separately after the run. Failures preserve the current UI for diagnosis.

Full physical-keyboard/IME/accessibility/RTL, native top-bar keyboard entry and
selection-menu scroll/reanchor interactions require separate qualification.
