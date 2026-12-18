# Electromux-owned Android host (M1)

The opt-in target `//electron/shell/android:electromux_apk` packages the pinned,
Electron-patched Chromium WebView engine directly, under `org.electromux.host`.
It does not use or replace the device's system WebView provider. This is an M1
host prototype, not an Electron application runtime: Node, Electron bootstrap,
BrowserWindow, preload and IPC are not integrated yet.

## Build

Use the existing Chromium workspace and already-applied Electron patch stack.
From `workspace/src`, set output `args.gn` to:

```gn
import("//electron/build/args/android_host.gn")
```

Then run:

```sh
buildtools/linux64/gn gen out/AndroidWebViewReference
ninja -C out/AndroidWebViewReference -j7 electron/shell/android:electromux_apk
```

The existing output directory reuses the verified reference engine's objects.
A fresh output directory with the same import also works, requiring a full build.
Output: `out/AndroidWebViewReference/apks/Electromux.apk`. This profile is ARM64
only, optimized with development assertions disabled; Android static analysis
remains enabled. `root_extra_deps` adds the target without changing Chromium's
root build file or loading Electron's desktop build.

## Initialization and ownership

`HostApplication` initializes Chromium context, persistent cached-flag preferences,
paths and locales for each Android process. On the UI thread it loads the native
library, installs the GL draw function table, then starts the browser exactly once.
Startup enables `--webview-sandboxed-renderer` and configures the upstream
child-process launcher for a directly embedded (non-provider) WebView. Isolated
processes skip browser-private preference initialization. The current direct
startup entry remains upstream `AwBrowserProcess.startForTesting()`;
this is a bootstrap convenience, not a dependency on the Java test runner. Replacing
it with a supported owned startup seam is future work when integrating Electron.

The Activity owns one `AwContents`, the upstream default browser context, navigation
controls, safe system-bar/cutout insets, pause/resume, history-state save/restore,
and view destruction. Its bundled page exercises JavaScript, storage, input and
scrolling. JavaScript and DOM storage are enabled. Cleartext HTTP is allowed for
local/Termux development. Remote debugging follows the APK debuggable flag.
The manifest declares one isolated renderer service and no privileged services.
This is not yet proof of renderer recreation or multi-window compatibility.

## Provenance and dependencies

The Java container/client/Activity/resource provider, ContextManager and native
`draw_fn` sources are adapted from the pinned Chromium standalone AW shell.
Original Chromium copyright/license notices are retained; Chromium's BSD license
is retained in `shell/android/LICENSE`. The EGL helper is adapted from
`android_webview/browser/gfx/test/fake_hwui_gl_context.{cc,h}`. Its name and optional
readback helpers remain inherited implementation details, not a test framework.
These sources implement Android surface embedding of WebView's existing draw_fn;
Blink, V8 and the WebView renderer remain Chromium's implementations.

The target owns JNI generation and links WebView's production entry point. It
uses production-style `remove_uncalled_jni` to omit bindings for Java classes not
packaged in this host. It does not depend on AW test support, JUnit, instrumentation
runners, mock services, test providers, or the original instrumentation library.
Some inherited surface/readback support can be reduced after lifecycle acceptance;
this first pass preserves the proven drawing behavior.

## Acceptance still required

Build/ABI/dependency evidence does not replace device checks. Verify the bundled
page, JS button, DOM storage, IME, external URL navigation, scroll, rotation,
background/resume, repeated Activity creation and renderer death/recovery.
The reference's user-confirmed scrolling fix must also hold in this host. Record
actual APK and installed size before claiming a product-size improvement.

## Verified prototype checkpoint (2026-11-08)

Build, native header check, Java dependencies/Error Prone and ARM64 ABI checks
pass. APK is 256,031,373 bytes (~244.2 MiB), without test-framework dependencies.
Installed alongside the reference on Pixel 9 Pro XL/API37. Cold launch and
clear-top Activity recreation in the same PID pass; CDP confirms the bundled
page completed JavaScript, produced 100 scroll items, and reports `Storage: ok`.
User subsequently confirms rendering, typing and scrolling work. User also reports completing rotation, background/reopen, lock/unlock and
Recents dismissal/relaunch without crashes. Controlled renderer failure/recovery
remains unverified; these lifecycle results are user reports, not agent traces.
See structured result.

## Isolated renderer recovery (2026-11-08)

Both APK targets now enable the sandboxed renderer. The browser retains its own
UID (Termux's shared UID in that variant), while the renderer receives a separate
isolated UID. The renderer-exit callback detaches the observer, removes/destroys
the failed AwContents, and posts Activity recreation after the callback returns.
The recreated page loads the last committed URL; Chromium's persistent profile
retains local storage, while transient JavaScript/DOM state is discarded.

Automatic recovery is limited to two exits per 60 seconds per browser process.
Further exits offer a native Reload/Close prompt rather than looping. The limit
exists in code; the prompt itself has not been exercised on device.

On the Pixel's updated Termux APK, `adb shell am crash --user 0 <renderer-pid>`
and native CDP `Page.crash` both passed: host PID28261 survived, renderer PIDs
28329 -> 28431 -> 28487 changed with distinct isolated UIDs, and the fresh page
completed JS/storage checks with a persisted marker intact. No touch injection
was used. The standalone APK also builds; its device installation was unchanged.
User confirms typing, scrolling and background/reopen work on the updated
sandboxed-renderer APK.
Recovery evidence.

A repeatable developer probe requires Python `websocket-client` and ADB. It
intentionally crashes only the selected app's isolated renderer and requires
the bundled host page to be open:

```sh
python3 script/electromux/renderer_recovery_probe.py \
  --serial DEVICE_SERIAL --package org.electromux.termux \
  --crash-mode adb --output /tmp/electromux-renderer-check
# Use --crash-mode cdp to exercise a native renderer crash instead.
```

The probe checks the browser PID remains alive, a replacement isolated renderer
appears, JS state is fresh, and local storage survives. It does not test unsaved
app-state restoration, multiple windows, arbitrary Electron apps, or low-memory
process death.
