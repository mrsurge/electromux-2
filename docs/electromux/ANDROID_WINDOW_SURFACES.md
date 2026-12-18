# Android native window surfaces

This prerequisite supplies independently owned Chromium AW views in Android
Dialog windows. It is an internal native factory beneath the future Electron
window adapter. Public BrowserWindow, normal WebContents JavaScript initialization,
renderer preload/contextBridge and Electron IPC remain pending.

## Ownership and readiness

`AwSurfaceFactory` shares the reference host's direct AW initialization. Every
additional view uses the default AW profile, its own native WebContents, and the
existing hardware-accelerated ChromiumView. AW retains ownership and its delegate;
the existing borrowed Electron WebContents wrapper supplies identity and Session.

`WindowSurfaceManager` owns Android Dialog/view resources on the browser UI thread.
Its JNI backend is independent of Node and remains buildable in the no-Node host.
The optional Node/UI bridge exposes an internal diagnostic binding. Actual App
readiness now waits for a resumed host Activity and rechecks readiness when the
posted callback runs. A later Activity replacement does not emit App ready again.

Android may create a replacement Activity before destroying its predecessor.
Attaching the new owner releases the old owner's surfaces; later lifecycle
callbacks from the predecessor are ignored. Surfaces are not transferred between
Activities. AW native destruction is asynchronous: callers must wait for the real
WebContents destroyed event rather than delete the borrowed native object.

## Resource operations and limits

The internal factory creates hidden views, loads validated URLs, shows/hides
without replacing their WebContents, and destroys owner/child trees. Dismissal
and renderer loss release the associated resources. Activity teardown releases all
resources. Creation/show require a resumed Activity; detached/background window
queuing and logical BrowserWindow restoration remain future adapter work.

Dimensions are DIP, clamped to the display. Modal windows dim their surroundings;
nonmodal windows allow outside touches. Native popup-from-bottom animation uses
the existing Android resource. `center-owner` currently centers in the Activity,
as does `center-screen`; full parent-window geometry is not implemented. The owner
ID currently supplies a destruction relationship, not complete desktop modality.
The native lifecycle layer below adds close cancellation. Renderer beforeunload,
public presentationHints, dialogs styled like TE2, and normal Electron window JS
events still need integration.

Local files are readable with ordinary AW restrictions. No universal file access,
injected Electron renderer capability or substitute IPC transport is added.

## Diagnostic

Stage the unchanged `session-bootstrap-app/main.cjs` with a temporary entry that
requires it and `window-surfaces-probe.cjs`. The latter uses the internal binding,
not BrowserWindow. Run:

```bash
python3 script/electromux/context_ownership_probe.py \
  --serial 192.0.2.10:5555 --window-surfaces-test \
  --output /path/outside/repo/window-surfaces-device
```

The fixture checks pre-ready rejection, real renderer JavaScript/title, distinct
actual WebContents with a shared Session, stable show/hide identity, owner cascade
and exactly-once destruction. The host runner replaces the Activity, checks old
surface destruction and a new usable factory, then recovers the reference renderer
while retaining the browser process and ordinary app environment. Keep the device
unlocked during presentation checks. Restore the original manifest and remove
only owned temporary test entries afterwards.

## Native Electron window lifecycle

The Android `electron::NativeWindow` backend now associates each managed surface
with Electron's existing `WindowList` and `NativeWindowObserver` contracts. Five
original methods (closed state, close request/cancellation, closed notification,
show and hide notification) are extracted unchanged into
`native_window_lifecycle.cc`, shared with desktop. The desktop Views backend
otherwise retains its existing implementation.

Android Dialog cancellation routes to the native window's cancellable close
request. A veto leaves the same AW/WebContents alive. Accepted close and forced
destruction release the Java resource and await AW's real asynchronous native
destruction before the window closes. Repeated requests during that interval
cannot emit duplicate close notifications. Forced owner/Activity teardown and
renderer loss invalidate the native window even if a normal close would be vetoed.
AW still owns WebContents and its delegate.

The internal lifecycle probe adopts surfaces into actual NativeWindow instances,
uses native observers to test veto/allow decisions and inspects the real global
WindowList. Set `ELECTROMUX_WINDOW_LIFECYCLE_TEST=1` in the temporary diagnostic
entry before requiring the ordinary main/probe, then run the host command above
with `--window-lifecycle-test`. This includes the surface and recovery checks.
The flag enables test instrumentation; it is not an application-facing window API.

Pixel PID20225 passes close cancellation through Dialog.cancel, accepted close,
forced destruction, live-window registration/removal, show/hide notifications,
parent links, duplicate-close suppression and Activity teardown/recreation.
The temporary entry is removed and ordinary manifest restored after testing.

The [public native BaseWindow subset](ANDROID_BASE_WINDOW.md) now builds on this
layer, followed by the [native BrowserWindow core](ANDROID_BROWSER_WINDOW.md).
Normal WebContents/frame and preload/IPC services remain pending.
Browser/App window-all-closed and
graceful quit are not connected to this list yet. Close observers here exercise
native cancellation, not renderer beforeunload. Android focus/window policy,
logical-window restoration and native animation visual quality remain unverified.
Lifecycle evidence.

Build/header/desktop GN generation and no-Node JNI object checks pass. CLI/NAPI,
fork/fuses, ASAR and ordinary-app Activity/renderer recovery pass on the installed
APK. Pixel PID18297 passes the additional-window Activity-transfer check, including
old-wrapper destruction and a fresh usable surface factory. Browser/Node/profile
survive renderer recovery. Temporary test entries have been removed and the
ordinary manifest restored. Native animation resources were selected; animation
visual quality was not asserted.
Acceptance evidence.

Next: extend the native BrowserWindow core with normal WebContents/frame services
and integrate Electron's
frame-associated Mojo transport and isolated preload before running the unchanged
dialog-app fixture on Android.
