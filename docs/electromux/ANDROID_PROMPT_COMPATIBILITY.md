# Upstream prompt rejection on Android

Verified fix for the audit's confirmed difference: stock Electron 45.2.3
throws `Error: prompt() is not supported.`, while the previous Android APK returned
null through Chromium's browser-dialog cancellation path.

The Android renderer now compiles the original `window_setup.cc` and invokes
SetUpWindow at the existing Electron context-creation point. It shares the original
Prompt callback, function installation and internal-scheme exclusions. Android
build guards leave window.close and guest-focus integration with the existing
desktop lifecycle implementation; their Android compatibility is separate work.
Desktop executable behavior is unchanged outside build/include guards.

Android setup requires the original main/isolated-world and ShouldLoadPreload
checks plus browser-provided RendererStartupData. Managed windows receive that
data even when they have no preload. Raw reference views do not receive this
setup. This marker selects the existing managed initialization path; it grants
no additional frame IPC capabilities. Existing browser-side ownership checks remain.

The replacement is installed during context creation, before ordinary page code
and the isolated preload execute. Rejection is synchronous and uses the original
Error name/message. It does not open or cancel a native dialog to emulate failure.
The browser dialog policy's defensive cancellation branch remains unchanged.

## Verification

The same [fixture](../../spec/fixtures/electromux/prompt-compat-app/README.md)
passes stock Electron 45.2.3 for first-page-script rejection, isolated preload,
with/without preload, reload and a new BrowserWindow. Renderer Node stays absent.
Android native compile/link/package passed. Final APK signing/install status is
recorded in build evidence.

The exact same four-combination fixture passes on installed APK `5f811c60`;
Android check results match stock byte-for-byte as JSON values. Native menu,
browser-dialog and Electron-dialog API fixtures, six dialog/preload/IPC examples,
TE2 picker, light/dark Activity adoption/menu lifetime, CLI/NAPI/fork/fuses/ASAR,
nine filesystem groups and cold plus three warm reopens pass. Original app files
are restored, staging is empty and owned forwards are removed.

Runtime evidence. This API-only change
is validated automatically; it does not require a manual prompt UI interaction.
Earlier user live menu-tap/IPC acceptance remains recorded. Initial about:blank,
subframes, raw-view negative checks and renderer-loss recovery are outside the
current verified scope. No dependency patches or pins change.
