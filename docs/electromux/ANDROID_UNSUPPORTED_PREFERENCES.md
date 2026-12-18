# Android unsupported-preference policy

The Android BrowserWindow adapter defaults to strict unsupported-preference
handling. Set `--fail-unsupported=false` to warn and ignore optional unsupported
webPreferences instead of rejecting window construction.

`ELECTROMUX_FAIL_UNSUPPORTED=false` selects the same policy. An explicit command
line switch takes precedence over the environment. Accepted values are exactly
`true` and `false`; a bare `--fail-unsupported` means true. Invalid policy values
throw an argument error. The policy is read when each BrowserWindow is constructed,
so the original app.commandLine API and browser process.env can also configure it
before constructing windows.

## Android startup without modifying the app

The browser process reads its private command-line file once at process startup:

```
/data/data/org.electromux.termux/files/electromux-command-line
```

For a Termux shared-UID installation, write this file with:

```text
electromux --fail-unsupported=false
```

Use the matching package's private files directory for a non-Termux host. Restart
the host process after changing the file; Activity recreation alone does not reread
it. Removing the file restores the default on the next process start. Chromium's
existing command-line parser handles its contents. The host retains its mandatory
sandboxed-renderer default, and child services do not read this private file.
An environment set in a Termux shell is not automatically inherited by an APK
started with am start; the private file is the available pre-app startup path.

## Scope and boundaries

This first implementation covers optional unsupported BrowserWindow webPreferences,
not arbitrary missing methods or fabricated API return values. Relaxed mode emits
native warnings identifying ignored preference names. It does not implement the
requested feature. Unsupported values are not passed through into Chromium.

Existing argument validation remains. Relaxed mode still rejects requests for:

- Unsupported session/partition isolation, rather than silently sharing storage.
- Renderer/worker/subframe Node integration that the host does not implement.
- Disabling JavaScript or DevTools when that restriction cannot be honored.
- Offscreen rendering that the host cannot provide.

Implemented sandbox/contextIsolation/preload/dialog preferences retain their actual
behavior. Node-disabled workers and subframes, disabled webviewTag and offscreen,
and enabled JavaScript accept their supported defaults.

`experimentalFeatures:false` is accepted. True rejects in strict mode; in relaxed
mode it warns and does not add Chromium's experimental-web-platform-feature switch.
getLastWebPreferences reports its effective false value. This deliberately differs
from desktop Electron's forwarding of the broad experimental-feature switch.

The calculator also supplies webviewTag:true and devTools:true. Relaxed mode allows
those settings to stop blocking startup, without claiming a working Electron
webview tag or desktop DevTools window.

## Audit and qualification

Before this policy, one catch-all rejected 38 of the 47 webPreferences in this
checkout's Electron type declarations. This included optional settings such as
spellcheck, backgroundThrottling and devTools, as well as settings needing real
implementation. The policy separates optional fallback from required runtime and
isolation contracts; it is not a blanket conversion of all errors to success.

The experimental-preference-app fixture covers strict default, environment and
command-line precedence, invalid configuration, relaxed optional settings, retained
guards and the actual unsandboxed renderer switch across navigation. These checks
pass on the Pixel. The private startup file also selects relaxed mode before the
unchanged calculator's original main script runs; its three optional settings log
warnings and do not block construction.
Evidence.

The initial test that kept three unsandboxed windows open exceeded the initial
non-isolated service capacity. A sequential variant also timed out waiting for an
unsandboxed window's closed event. Service capacity and orderly unsandboxed
teardown need separate qualification; these failures are preserved, not counted
as successful preference tests.
