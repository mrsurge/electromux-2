# Native fallback compatibility audit

Audit against published source `e41eb044c0`, installed ARM64 APK `05d6fbb9`, and
stock Electron 45.2.3. This reconciles older milestone checkboxes; a completed
implementation does not imply exhaustive physical/lifecycle qualification.

| Entry point | Established coverage | Remaining work |
| --- | --- | --- |
| Application menus and `Menu.popup` | Actual Menu/MenuItem model, native actions/cascades, [icons](ANDROID_MENU_ICONS.md), [keyboard accelerators](ANDROID_MENU_ACCELERATORS.md), [popup navigation](ANDROID_MENU_NAVIGATION.md), theme and bounded lifetime tests | Physical-keyboard/accessibility and top-bar entry qualification, remaining roles and exhaustive stale-action/renderer-loss cases |
| Native `webContents` context-menu event | Original event data, selection placement, scroll suspension/resume, viewport overlap fallback; user acceptance and bounded regressions | Subframes, exhaustive IME/every-edge/hardware-pointer and delayed callback cases |
| Editing roles | Copy, Cut, Paste, Select All, Undo, Redo pass explicit-owner role callbacks on both runtimes, including Unicode and read-only protection; user previously live validated menu taps and IPC readouts | Broader IME/editing-target matrix |
| `dialog.showMessageBox` | Async caller labels/options, AbortSignal result/checkbox completion; user acceptance and repeated API regression | Exhaustive physical button/Back/focus/lifetime matrix |
| `dialog.showOpenDialog` | Real filesystem paths, file/directory and multiple-file modes, user acceptance and Node read checks | Combined file/directory mode and broader permissions/lifetime cases |
| `dialog.showSaveDialog` | Async real-path result, filename/filter handling and explicit overwrite confirmation; accepted tests | Broader permission/IO/IME cases |
| `dialog.showErrorBox` | Synchronous ready-state native error UI, early/background logging fallback; stock/device validation and physical Unicode/empty acceptance | Forced presentation failure, hidden-API denial and early uncaught-exception integration; [contract](ANDROID_STANDARD_DIALOGS.md#error-box-startup-and-synchronous-presentation) |
| Synchronous message boxes | Integer result, nested scopes, renderer IPC cancellation, owner destruction and libuv resumption pass; [contract](ANDROID_SYNC_DIALOGS.md) | Physical buttons/Back and night-mode configuration pass; broader Activity loss and lifecycle/error matrix remain |
| Synchronous open/save dialogs | Implemented; bounded automated and physical acceptance | Standard path arrays/strings and cancellation; night-mode configuration during sync UI passes; broader lifecycle qualification remains. [Qualification](ANDROID_SYNC_DIALOGS.md) |
| Browser single/multiple selects | Original Chromium popups; user acceptance and actual IPC result readouts | Dedicated disabled/group/Back/theme/lifetime matrix |
| Browser alert/confirm | Original Electron policy and native presenter; physical acceptance and repeated policy-fixture passes | Dedicated physical cancellation/focus matrix and forced renderer-loss cases |
| Browser `prompt()` | Follow-up fix passes Android/stock exact Error comparison, first script/preload and reload/new window | Initial about:blank/subframes/recovery remain separately scoped; [contract](ANDROID_PROMPT_COMPATIBILITY.md) |
| Browser file input | Real Chromium File delivery, single/multiple/accept, byte comparisons and bounded lifetime tests | Folder upload/capture and broader qualification |
| `beforeunload` | Managed close veto/override, destroy bypass, activated navigation promise rejection pass stock/Android; physical Back veto/override passes | Subframes, renderer loss and broader lifecycle qualification; [contract](ANDROID_BEFOREUNLOAD.md) |
| `app.quit` / last-window close | Shared upstream cancellation and event ordering; stock/Android multi-window and default-handler fixtures match; natural exit and Activity finish verified | Reentrancy, shutdown persistence/exit hooks, active sync dialogs and wider lifecycle cases; [contract](ANDROID_APP_QUIT.md) |
| App-defined HTML dialogs | Existing BrowserWindow/preload/IPC, text values and Android container presentation demonstrated | Existing window/lifecycle qualification limits apply |

Implementation contracts and historical evidence remain linked from the
[UI surface inventory](UI_SURFACE_INVENTORY.md). The latest completed bounded
regression run is window focus acceptance.

## Editing-role qualification

The same [fixture](../../spec/fixtures/electromux/editing-menu-app/README.md) passes
on Android and stock Electron. It invokes actual MenuItem role callbacks with the
explicit owner and WebContents, the ownership route used by Android's native menu
presenter. It does not replace editing commands or inject Android taps/scrolls.
DOM focus/selection are automated test setup. Physical menu taps were already
live validated by the user, including the resulting IPC readouts. That acceptance
is retained; the automated checks supplement it rather than reopening it.

Initial setup exposed two compatibility gaps, now fixed and device-qualified in
the [window focus slice](ANDROID_WINDOW_FOCUS.md):

- Android BrowserWindow previously did not expose `focus()`.
- `BrowserWindow.getFocusedWindow()` previously could throw when it encounters an unfocused
  window and calls the missing `webContents.isDevToolsFocused()` method.

The fixture then used show()/isFocused(). A global `_activate` Select All probe
initially timed out because the automatic demo subsequently took native focus.
The diagnostic confirms demo window 2 focused, fixture window 1 unfocused; its
textarea selection stays empty. This is harness focus interference, not proof of
incorrect global command routing. Explicit-owner tests pass without depending on
that race. Stock has only the fixture window and global selection succeeds.

Evidence: editing/runtime comparison.
No runtime implementation or APK change was made. Temporary device app staging
is restored after each run; clipboard contains test text after Copy/Cut tests.

## Next compatibility fixes

Continue the remaining fallback entry-point and qualification gaps above before
   implementing the planned styling resolver. Keep larger lifecycle/provider work
   tracked explicitly rather than treating it as already covered by a native demo.
