# Android BaseWindow binding

The Android backend now implements the native `electron::api::BaseWindow`
wrapper and loads it through Electron's original public BaseWindow module and
`electron_browser_base_window` binding. It uses the original
`TrackableObject<BaseWindow>`, weak ID map, constructor machinery, EventEmitter,
native Event and deferred native-object cleanup. It does not register a substitute
JavaScript Electron module.

## Current API subset

Supported constructor options are `show`, `width`, `height`, `parent` and `modal`.
The window requires actual App readiness and a resumed Activity. Options are
copied into the native resource factory without mutating the caller's object.
The public subset includes:

- `id`, `BaseWindow.fromId()` and `BaseWindow.getAllWindows()`.
- `show()`, `hide()`, `isVisible()` and real show/hide notifications.
- `close()` and the real cancellable close Event.
- `destroy()`, `isDestroyed()` and exactly-once closed notification.
- `getParentWindow()` and `getChildWindows()`.

A strong wrapper reference keeps an open window alive across collection. Native
observer callbacks explicitly enter the window's stored Node context, including
callbacks from Activity teardown. On native closure, the wrapper leaves the
original ID map, its pointer is invalidated before closed listeners run, and native
cleanup is posted using the original tracked-object destruction closure.

Touch Bar access reports an explicit unsupported error on Android. The desktop
path retains its original import and implementation.

## Remaining compatibility work

`destroy()` currently requests forced AW resource cleanup asynchronously. The
wrapper becomes destroyed when AW reports native destruction; desktop's immediate
synchronous destruction semantics are not yet implemented. Close/forced teardown
must not install two prototype handlers for `destroy`: the generic native-delete
handler bypasses the required asynchronous close notification path.

The current factory allocates a blank AW-backed surface even for BaseWindow.
No application HTML is loaded into it; a blank window during the diagnostic is
expected. Empty native containers and normal View/contentView/WebContentsView
composition remain future work. This intermediate allocation is not a claim of
minimal per-window memory usage.

Other constructor options and window APIs are not implemented by this subset.
Android focus, full parent/modal policy, geometry persistence, App
window-all-closed/graceful quit and logical-window restoration are pending.
The [native BrowserWindow core](ANDROID_BROWSER_WINDOW.md) now extends this
wrapper with the original window JS initializer and real WebContents navigation.
Normal WebContents JS initialization, renderer beforeunload, isolated
preload/contextBridge and real Electron renderer IPC remain separate gates.

## Diagnostic

The public-API fixture is
`spec/fixtures/electromux/base-window-probe.cjs`. Stage it alongside the unchanged
ordinary bootstrap main through a temporary entry requiring both, then run:

```bash
python3 script/electromux/context_ownership_probe.py \
  --serial 192.0.2.10:5555 --base-window-test \
  --output /path/outside/repo/base-window-device
```

The fixture checks construction guards, foreign receivers/invalid parents,
original wrapper/ID identity, real Event.preventDefault cancellation, accepted
and forced closes, parent/child cleanup, show/hide counts and GC retention.
It requires exactly one closed event for every destroyed test window, including
a window created and immediately destroyed after collection and Activity
replacement. The host runner also exercises reference-renderer recovery while
retaining the browser/Node environment. Restore the ordinary manifest and remove
only the owned temporary entry/probe files afterwards.

## Acceptance

Pixel browser PID31369 passes the public fixture, including exactly one closed
notification for all seven windows, a dropped application reference across GC,
and fresh window creation/destruction after Activity replacement. The browser,
Node environment and profile remain stable through reference-renderer recovery.
The ordinary app is restored; CLI/NAPI/fork/fuse, ASAR and ordinary-app recovery
regressions pass. Normal APK/typecheck/bundle, Android header checks and desktop
GN generation pass. The modified desktop binary and no-Node runtime were not
retested for this slice. No touch/scroll automation was used.
Structured evidence.
