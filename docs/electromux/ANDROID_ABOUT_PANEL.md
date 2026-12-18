# Android About panel

Android exposes the standard app.setAboutPanelOptions and app.showAboutPanel
bindings. The standard about menu role calls the same Browser implementation.
The native system-themed message dialog presents applicationName,
applicationVersion, copyright, website and string authors. Missing name/version
fall back to app.getName()/getVersion(); setAboutPanelOptions replaces prior
options. Website is text. Custom iconPath and macOS-specific metadata are not
implemented in this bounded fallback.

The panel uses the existing asynchronous native message-box adapter and its
Activity cancellation behavior. It does not block the Node event loop.
The role works without an explicit owner, like the app API.

spec/fixtures/electromux/about-panel-app provides default, custom Unicode and
menu-role cases through actual BrowserWindow/preload/IPC. Seven device checks pass: defaults/custom Unicode/menu-role in both themes and
Activity-recreation dismissal. Native UI metadata was inspected and dark default
and light custom screenshots reviewed. Back dismissal and repeated reopening pass;
physical OK is not qualified. See runtime evidence.
The locked-device startup retry and incorrect initial default-name assertion were
harness issues; no product source changed after installation.
