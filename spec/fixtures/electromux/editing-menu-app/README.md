# Editing-menu compatibility fixture

Run with stock Electron 45.2.3 or the Android host's app staging workflow.
The same source loads ordinary textarea elements and invokes real MenuItem role
callbacks with the explicit owning BrowserWindow/WebContents, matching Android's
native menu dispatch ownership. No runtime shim or new API is installed.

Checks Select All, Unicode Copy/Paste, Cut, Undo/Redo, replacement selection and
read-only protection. Clipboard contents are replaced with test text. DOM focus
and selection are arranged through executeJavaScript; this is command-path
qualification, not physical native-menu tap, IME or clipboard-provider coverage.

A separate `_activate` diagnostic records global-focus selection routing without
making it a success condition for explicit-owner tests. This internal test hook
is not a proposed app API. The fixture also records prompt() return/exception for
comparison, without treating Android cancellation as equivalent to rejection.
Results are written to userData/electromux-editing-menu-test/result.json.

The test deliberately uses show()/isFocused(); the audit separately records
missing Android focus() and the getFocusedWindow()/isDevToolsFocused() failure.
