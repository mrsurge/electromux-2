# Menu keyboard accelerator qualification

Ordinary Electron fixture; identical source runs on stock Electron and Android.
An external OS keyboard driver reads `request.json` under
`app.getPath('userData')/electromux-menu-accelerators-test`, sends the requested
Control + Shift key combination to the window titled
`Electromux accelerator qualification`, then writes `ack.json` with the same id.
Each request has a 30-second deadline. Final `result.json` contains checks and
callback/input evidence; use a fresh result directory for each run.

Covers original parsing/labels, actual keyboard callbacks and owner, disabled and
unregistered items, hidden items/bar, nested checkbox, duplicate precedence,
before-input cancellation, ignore/restore shortcuts, live disabling, removal,
and renderer cancellation. No Android touch/scroll injection. Device execution
requires the user's post-install test authorization. Physical hardware keyboards,
non-US layouts, IME composition, and focused native popup key navigation need
separate qualification.

Driver: `script/electromux/test_menu_accelerators.py`. Use a fresh profile.
CDP keyboard injection is unsuitable because Chromium skips browser shortcuts
without trusted native-event dispatch; use X11 or authorized Android key events.
