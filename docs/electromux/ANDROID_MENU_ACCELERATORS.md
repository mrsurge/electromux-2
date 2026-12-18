# Android menu keyboard accelerators

Implemented and qualified: identical 14-check stock/Android keyboard suites,
menu/icon/browser-dialog regressions and user visual acceptance pass.

Uses the original MenuItem accelerator parser and standard role defaults. Native
popup rows display the platform shortcut label in a separate right-hand column;
icons and check/radio indicators retain their own space. File's Hello demo uses
CommandOrControl+Shift+H; its nested action uses Alt+Shift+N.

The optional Chromium WebView delegate hooks preserve AW ownership and default
behavior for unmanaged contents. Managed contents invoke the original shared
Electron before-input-event body, including cancellation. The real
webContents.setIgnoreMenuShortcuts API controls menu dispatch. Recognized shortcuts
are offered to the renderer first; unhandled keydown events activate the original
MenuItem with the actual source window/WebContents and keyboard modifier flags.
Renderer preventDefault suppresses the fallback.

Lookup reads the current attached menu, matching desktop's last-duplicate-wins
policy, leaf enabled state and registerAccelerator. Hidden items/menu bars remain
registered; removing the menu removes its shortcuts. Traversal uses the existing
32-level/1024-item bounds. Dispatch requires a live, presented, focused managed
source owner. Context-popup-only items do not acquire application shortcuts merely
by being shown. This does not implement globalShortcut.

## Qualification

The unchanged [fixture](../../spec/fixtures/electromux/menu-accelerators-app/README.md)
passes 14 checks on stock Electron 45.2.3/Linux (X11 key injection) and Android 17
Pixel (Android key injection):
parsing/labels, callback owner/modifiers, disabled/unregistered items, hidden
items/bar, nested checkbox, duplicates, before-input cancellation, ignore/restore,
live disabling, menu removal and renderer cancellation.

The [driver](../../script/electromux/test_menu_accelerators.py) supports X11 and
Android key injection. CDP-injected keys intentionally skip browser fallback and
are unsuitable for accelerator qualification. The user accepted File/More/Edit shortcut labels and the existing icons/checkmarks.
The normal demo and original app staging were restored after tests. See
runtime evidence. No physical-keyboard, non-US-layout,
IME-composition, native-popup key-navigation, multiwindow or stale-key lifetime
coverage is claimed yet. Desktop source extraction has not had a full desktop
rebuild; the stock binary supplies the behavioral baseline.

## Resource packaging correction

The initial APK aborted before keyboard tests: the upstream WebView locale packs
omit ui_strings, so GetShortcutText could not find IDS_APP_CTRL_KEY (50437).
The same APK reproduced this on the normal demo with scrcpy off. Host-owned
locale repacking now merges upstream ui_strings with the normal AW packs, using
the same stored-locales asset paths. All 83 base locale packs contain all 30
compiled accelerator label IDs. Gender-specific packs retain base fallback.
The failed APK and both traces are preserved externally; no custom translation
or shortcut formatter replaces Chromium's implementation.

Android ImeAdapter delivers combined kKeyDown events, unlike desktop raw keydown.
The bridge normalizes a callback-only copy for Electron before-input-event and
accepts either keydown form for shortcut lookup; the renderer event is unchanged.
The fixture explicitly acquires/verifies its window focus before each request,
because the bundled demo can finish opening after the fixture window. Diagnostic
failures distinguished this focus race (no input) from the event-type mismatch
(key-up callbacks only); neither was a native crash.
