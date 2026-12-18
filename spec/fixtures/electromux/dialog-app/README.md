# Genuine Electron dialog acceptance app

Run with an upstream Electron binary: `electron .` or `electron . --smoke-test`.
No npm installation or custom runtime module is required. The owner creates a
modal child BrowserWindow with its own WebContents and sandboxed preload.
Owner invoke/reply and child send use genuine Electron IPC. OK/Cancel close the
child and return a result to the owner. The HTML component imports no Electron;
its narrow platform connector is provided by the preload.

This is the unchanged test app for Android BrowserWindow/preload/IPC integration.
It does not run in the current WebView-only APK. The native Android dialog button
in that APK is a different host presentation demo, not this Electron window.

`electromux-host.proposed.json` illustrates separate host-owned presentation
configuration. Its schema/loader integration are not implemented yet; upstream
Electron ignores this file. No nonstandard BrowserWindow option is required.

The smoke mode drives actual renderer controls/APIs, validates both results,
distinct child WebContents, session sharing and isolated renderer globals, then
prints `ELECTROMUX_DIALOG_SMOKE` plus JSON and exits. This is baseline acceptance,
not evidence of Android support until run on the actual Android runtime.
