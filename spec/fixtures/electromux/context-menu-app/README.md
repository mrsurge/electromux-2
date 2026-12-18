# Context-menu qualification

Ordinary public Electron Menu.popup/closePopup calls, with automatic programmatic
closure rather than native input injection. Run on stock45.2.3 and Android.
Checks validation, event/callback ordering and counts, hide, navigation, model
mutation retirement, same-window replacement, owner destruction and reentrant
close. Android intentionally retires a popup on model mutation; desktop is
explicitly closed in that case. No native selection/disabled-row/stale-input,
theme, pointer or visual-position evidence is implied by this fixture.

Output: userData/electromux-context-menu-test/result.json and console marker.
App exit is intentional. Physical selection and geometry use the permanent demo.

Final Android run passes 13 checks, including foreign-frame rejection and callback
getter owner retirement. Stock Electron 45.2.3 Linux passes 10 comparable checks:
replacement drops its first callback, and reentrant menu-will-show closure crashes
the stock presenter, so that stress case is excluded only from the stock rerun.
See docs/electromux/evidence/m4-context-menu-runtime.json for exact scope and logs.
