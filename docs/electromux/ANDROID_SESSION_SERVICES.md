# Android session-service integration

Status: the real public default Session module now runs in an ordinary windowless
Electron app through the real browser bootstrap. App readiness, Session `_init`
and session-created, protocol.handle, Session/net fetch and Chromium cookies pass.
BrowserWindow, preload execution and renderer IPC remain pending. See
[application startup and limits](ANDROID_BOOTSTRAP.md).

## Existing context, actual Electron components

The AW store owns the real native context and its storage partition. Services
attach to that context through UserData; they do not create an Electron context
with a second cookie store or reuse its directory behind a different context.
The private `AndroidSessionServices` holder is a native lifetime boundary, not a
replacement JavaScript Session module.

The first reused component is Electron's original `CookieChangeNotifier`. Its
constructor and stored pointer now accept `content::BrowserContext*` instead of
`ElectronBrowserContext*`: the implementation only needs the native default
storage partition's CookieManager. Electron's desktop context remains a valid
caller through normal C++ base conversion; notification/reconnection behavior is
unchanged. No unchecked AW-to-Electron cast is introduced.

The Android holder creates that notifier and keeps its callback subscription.
The subscription is destroyed before the notifier. HostBrowserContext explicitly
removes the holder before running AW's base destructor, so networking receivers
do not outlive the profile services they observe. Named-profile destruction is
not yet device-tested.

The ownership diagnostic records only a change count. It does not record cookie
names, values or browsing data. `electronCookieNotifier: true` identifies this
specific component; `electronSessionImplemented: false` remains explicit.

## Device proof

```sh
python3 script/electromux/context_ownership_probe.py \
  --serial 192.0.2.10:5555 --cookie-test \
  --output /path/to/session-services-evidence
```

The test sets/deletes its own unique diagnostic cookie under a reserved `.test`
origin through the app's DevTools connection, cleans up the cookie and temporary
port forward, then recreates the Activity and forces renderer recovery. The
actual Electron notifier receives two changes on the AW profile; its count
survives view replacement with the same context and browser PID. This verifies
the shared storage/notification path, not the JavaScript `session.cookies` API.

Structured evidence also records the normal
APK build, Android header check, desktop GN generation and browser Node/CLI/addon/
ASAR regression results. The desktop binary has not been rebuilt for this change.

## Binding compile gate

`session_bindings_compile_probe` compiles the original Electron Cookies binding
and `JavascriptEnvironment` for ARM64. Cookies has an additional typed constructor
accepting `content::BrowserContext*` and its actual `CookieChangeNotifier`;
the original desktop constructor delegates to it. A checked identity comparison
rejects a notifier from another profile. Both services must outlive the wrapper.

This target is compile-only. The later runtime gate below separately links the
Cookies binding into the UI-thread host. Android GN header checks and desktop GN
generation pass. At the initial compile checkpoint the host native library matched
the device-tested session-service APK byte for byte, so this gate introduces no
new installed runtime behavior. JavaScript cookie operations remain unverified.

## UI-thread runtime gate

The Node host profile now selects `electromux_enable_ui_node=true`. The older
worker remains available when that argument is false; exactly one initializer
runs. The new path uses Electron's original `JavascriptEnvironment`, Gin isolate
data and `MicrotasksRunner`, plus Node's actual environment on the browser UI
thread. An Android-specific epoll helper follows the existing NodeBindingsLinux
semaphore/wakeup protocol; only the UI thread calls `uv_run(UV_RUN_NOWAIT)`.
`UV_LOOP_INTERRUPT_ON_IO_CHANGE` wakes the helper when UI work adds a timer.
No periodic timer drives the Node loop. Chromium keeps owning its UI scheduler.

The diagnostic schedules a Chromium UI task after startup. That task starts a
25ms Node timer while the helper is polling, followed by promise and nextTick
callbacks. Native checks require the browser UI thread and Android main-thread
ID. Pixel tests pass async filesystem I/O, timers, the Termux-built N-API addon,
that wakeup sequence, and environment/heartbeat continuity across Activity and
renderer replacement. Termux CLI/addon/fork/fuse and ASAR regressions also pass.

```sh
python3 script/electromux/context_ownership_probe.py \
  --serial 192.0.2.10:5555 --cookie-test --ui-node-test \
  --output /path/to/ui-node-evidence
```

The runtime and poller intentionally live for the Android process lifetime;
Activity or renderer replacement does not tear them down. Orderly Electron app
quit/restart is still a separate gate: stop/join the helper before releasing its
file descriptors or Node/V8 state. The current diagnostic does not implement
that teardown. This gate establishes UI execution, **not** the GUI Electron
bootstrap or JavaScript Session API. See runtime evidence.

## Actual Cookies wrapper runtime gate

With both UI Node and context integration enabled, an internal diagnostic binding
exports an instance of Electron's original `electron::api::Cookies`. It uses
AW's default native context and the notifier owned by `AndroidSessionServices`.
No JavaScript Cookies implementation or replacement Session module is involved.
The common service now has its own GN source set, shared by host and diagnostic.

The diagnostic uses Electron's EventEmitter binding with Node's EventEmitter
prototype. It also performs the Event constructor initialization normally done
by `NodeBindings::CreateEnvironment`; omitting this step initially produced an
event without `preventDefault`. Test listener checks are evaluated in the async
test flow so an assertion does not throw out of a native event callback.

Pixel verifies native promise results for set/get/remove/flushStore, cookie
attributes, invalid-URL rejection and inserted/deleted change events with native
Event methods. The test only touches its own unique cookie on a reserved `.test`
origin, removes it in `finally`, and logs no cookie names or values. Activity and
renderer replacement preserve the native context and Node environment.

```sh
python3 script/electromux/context_ownership_probe.py \
  --serial 192.0.2.10:5555 --cookie-binding-test \
  --output /path/to/cookie-binding-evidence
```

Runtime evidence records this gate.
This is a genuine binding-level diagnostic; `require('electron').session`,
Session partition lookup and the GUI browser bootstrap remain pending.

## Shared Session preload registry

Session's existing register/unregister validation now lives in the original
`SessionPreferences` service. The real desktop Session methods delegate to it
and preserve their return values, error strings and deprecated relative-path
behavior. The native helper returns typed success/error results; it does not
depend on a Session wrapper. `CreateForBrowserContext` is idempotent so attaching
Session later preserves registrations already made on the same native context.

Android's checked service accessor retrieves this same registry from the AW
context's UserData. It creates no second profile or preference store. This is
the in-memory preload metadata service, distinct from persistent PrefService
integration, which remains pending. Chromium's pinned, unmodified
`extensions/common/url_pattern.cc` supplies the existing matcher through the
Electron GN target without enabling the extensions subsystem.

The internal native diagnostic exercises the shared registration helpers and
original PreloadScript converters/matchers. Pixel checks cover duplicate IDs,
absolute paths, deprecated validation, malformed/empty filters, generated IDs,
URL exclusions, origin fallback, service-worker scopes, unregister errors and
repeated attachment. A reserved-origin sentinel remains in memory; each Node
heartbeat reads the registry afresh to verify it survives Activity and renderer
replacement. It refers to an unexecuted diagnostic path and is discarded when
the Android process exits.

```sh
python3 script/electromux/context_ownership_probe.py \
  --serial 192.0.2.10:5555 --preload-registry-test \
  --output /path/to/preload-registry-evidence
```

Registry evidence records the checks.
No renderer or service-worker preload execution is implemented by this gate;
contextBridge and genuine Electron renderer IPC remain pending. Android compiled
and ran the shared native implementation. Desktop GN generation passes, but the
desktop Session binary has not been rebuilt or runtime-tested after extraction.
The ordinary [desktop contract fixture](../../spec/fixtures/electromux/preload-registry-app/README.md)
passes on official Electron45.2.3, establishing the existing API's validation/
registration/unregister behavior. CLI/addon/fork/fuse/ASAR regressions pass after
the Android APK update and launcher refresh.

## Initial persistent profile preferences

`RegisterSessionProfilePrefs` shares Electron's existing download-directory,
last file-picker directory and DevTools filesystem registrations between the
desktop context and Android host. Desktop keeps its existing default download
path. Android defaults to an empty path until an app chooses one. Session's
download-path setter delegates to the same native helper used by the diagnostic.

AW creates its PrefService inside its base constructor, and its
SegregatedPrefStore persists only an explicit key allowlist. The opt-in
`RegisterEmbedderPrefs` constructor callback registers these keys before service
creation and adds them to that existing store's persistent set. Stock callers
pass no callback and retain the original path. No parallel PrefService, profile,
or settings file is created. The native service accessor verifies it is the same
instance exposed through `user_prefs::UserPrefs` on the real AW context.

Chromium changes are exported in
`patches/chromium/build_allow_webview_embedder_profile_preferences.patch`,
appended after the existing context-factory patch. Replaying those two patches
on their preceding patched tree produces the exact current Chromium tree.
There are now 254 Chromium patches; dependencies remain upstream checkouts.

```sh
python3 script/electromux/profile_preferences_probe.py \
  --serial 192.0.2.10:5555 --output /path/to/profile-pref-evidence
```

The test explicitly stages a temporary control file. Node saves the original
download preference and whether it had a user value, commits a diagnostic path,
then a fresh browser process reads that path from disk. It restores the original
value or clears the user override, awaits another commit, verifies restoration,
and removes the control. Normal launches only inspect the registered preferences.
The subsequent Activity/renderer recovery gate includes Cookies and preload
registry regressions. Persistence evidence.

This proves the initial keys and download-path setting storage, not Android
download routing, native file-picker behavior, DevTools filesystem access or all
Electron profile preferences. Permission delegates and full Session lookup/
bootstrap remain pending. The modified desktop binary has not been rebuilt;
its registration defaults and setter behavior are preserved in the shared code.

## Native permission-check adapter

`AndroidPermissionManager` is an actual AwPermissionManager subclass. An opt-in
factory passed to the AW context constructor creates it in WebView's existing
owned permission-manager slot, including early initialization during context
construction. The default factory path stays upstream. Context UserData holds
only a typed non-owning link; the Session service accessor checks that it matches
the context's real permission-controller delegate. No AwPermissionManager-to-
ElectronPermissionManager cast is used.

The original Electron permission-check callback type and attribution code are
shared in `permission_check_handler.{h,cc}`. Desktop Electron retains its existing
defaults and geolocation/clipboard rules. Android uses the same callback payload
construction for WebContents, requesting URL, main-frame status and media type.
No handler takes the original AW path. With a handler, app denial returns denied;
app approval preserves AW's result, including denied and prompt states.

Request batches filter app-denied descriptors, pass the remaining descriptors
and original request metadata to AW, and merge results in their original order
through one callback. Frame/context liveness is checked after app callbacks.
AW retains platform request dispatch and cancellation ownership. Existing Java
host resource/geolocation handlers still deny as before; this change adds no
Android runtime permission grants or prompts.

```sh
python3 script/electromux/permission_checks_probe.py \
  --serial 192.0.2.10:5555 --output /path/to/permission-evidence
```

The diagnostic uses **native C++ fixture predicates**, not Session's JavaScript
handler setter. Fresh `navigator.permissions.query` calls from the live renderer
verify sensor allow/deny/reset and notification denial. Native origin queries
also verify that app approval leaves audio at prompt. Actual main-frame callback
attribution and mixed sensor/MIDI/notification requests pass, with ordered results
and one callback. The control/ack files are development instrumentation; cleanup
clears the handler and removes them. Evidence.

The new factory patch is exported after the preference hook. Replaying the
factory/preference/permission patches on their preceding patched tree matches
the current Chromium tree exactly: 255 Chromium patches, 399 overall.

Still pending: JavaScript Session handler registration with real Electron
WebContents conversion, request/device handlers, Android runtime permission UI,
device-label/cache integration and status-change subscription notifications.
Worker/embedded requester paths are implemented but not device-tested here;
neither are cancellation during an outstanding platform prompt or callback-driven
window destruction. The modified desktop permission manager is not rebuilt;
Android compiles/runs the extracted shared callback implementation.

## Actual native Session core

Portable methods now live in `electron_api_session_common.cc`, compiled by both
desktop Electron and the Android host. They are methods of the original
`electron::api::Session` class: Cookies, preload registration/listing/removal,
storage path, persistence status and download-path settings. Desktop supplies
its existing context services; Android supplies checked services on the real AW
context. The desktop Session keeps its existing broader implementation.

`electron_api_session_android.cc` supplies platform construction, native binding
of that core, tracing and isolate-observer cleanup for the same Session class and
wrapper tag. Desktop-only observers and unsupported service members are excluded
from the Android class. Context UserData holds the weak identity link, and the
existing Session self-root/weak-cell pattern retains the instance. Its cached
Cookies object is the actual Electron wrapper.

The internal `ForAndroidHost` factory supports only AW's process-lifetime default
profile. It does not map in-memory partitions onto persistent storage or claim
support for deletable named profiles. It also does not register the public
`electron_browser_session` module or simulate App readiness, `_init`, protocol
initialization or `session-created` notifications. Those belong to the full
browser bootstrap. Unsupported services stay unbound in this core-only host
entry; no replacement JavaScript Session implementation is supplied.

```sh
python3 script/electromux/context_ownership_probe.py \
  --serial 192.0.2.10:5555 --session-core-test \
  --output /path/to/session-core-evidence
```

Pixel verifies the native class/constructor guard, EventEmitter inheritance,
stable Session/Cookies identity, actual storage path and shared registry methods.
Each heartbeat performs fresh native lookups; Session and Cookies identity survive
Activity/renderer replacement. The preference persistence test now goes through
Session's shared download-path method and verifies restoration after restart.
Core evidence. Desktop GN generation
passes; the modified desktop binary has not been rebuilt. Default-context
destruction and isolate teardown are not device-tested.

## Shared Session cache and connections

Android also exposes Electron’s `session.clearCodeCaches({ urls? })`. It calls
Chromium’s `StoragePartition::ClearCodeCaches` on the selected Session and
resolves on completion. An empty options object clears generated code for that
partition. A nonempty URL list uses Electron’s exact URL matcher.

On the Pixel, TE2 Settings’ forced Update Assets request completed for
`persist:te2-framework` with `updated` and `valid` true at version 0.2.356.
The active editor reloaded, and its portal module matched the checkout by
SHA-256. TE2 serves mapped assets from its loopback HTTP relay and proxies
other paths to the framework. This check exercised the whole-partition call.

`getCacheSize`, `clearCache`, `flushStorageData` and `closeAllConnections` now
share their original native implementations between desktop and Android. The
only ownership change is accessing the checked native `content::BrowserContext`
and its default storage partition. Cache operations and connection closure still
use Chromium's existing NetworkContext and Electron's original promise handling.
This does not add a second network stack or enable the public Session module.

The startup diagnostic reads cache size and flushes storage. Explicit cache
clearing and connection closure require a one-shot local diagnostic marker at
`files/node-runtime/session-network-probe.json` containing `{"run":true}` before
launch. The diagnostic consumes the marker before invoking either operation;
ordinary launches do not clear cache or close connections. These are internal
host diagnostics, not a product control channel. After staging the marker and
launching the APK, run:

```bash
python3 script/electromux/context_ownership_probe.py \
  --serial 192.0.2.10:5555 --session-network-test \
  --output /path/outside/repo/session-network-device
```

The normal APK build, Android header checks and desktop GN generation pass.
Pixel PID27054 reports HTTP cache size 11,565,824 bytes before clearing and zero
afterward; clear and close promises resolve to `undefined`. The one-shot marker
is consumed. Session/Cookies identity, preload registry, UI Node/NAPI and cookie
notifications survive Activity/renderer recovery; the packaged Node CLI
regression passes after refreshing its launcher. A normal launch before staging
the marker reports both clear/close flags false. Established socket teardown
has not been independently measured. The modified desktop binary has not been
rebuilt. Runtime evidence.
No proxy, protocol or full application bootstrap support is implied.

## Next boundaries

- Preferences: the initial three keys use the existing profile service and the
  download-path persistence gate passes. Remaining feature-specific registries
  (zoom, media device salts, DevTools settings, etc.) still need integration.
- Session binding and lookup: the actual native default-profile core works.
  The public default-profile factory and normal module/bootstrap lifecycle now
  work; explicit partition ownership and remaining services still need adaptation.
  No AW context may reach ElectronBrowserContext static casts.
- Permissions: the typed AW adapter now shares native check attribution and
  preserves platform results. The Android Session exposes `setPermissionRequestHandler` for managed document requests. A registered handler receives the requesting Electron WebContents, permission, one-shot reply and frame details. An explicit clipboard approval applies to the requesting document; other approved permissions continue through the WebView platform delegate. Clearing or replacing the handler retires pending decisions. Clipboard and startup qualification.
- GUI Node execution: UI-thread execution, Cookies and the native Session core
  pass. A windowless app now runs the genuine browser bundle; remaining bindings
  and renderer/window ownership adapters are next.
- Windows/preload/IPC: NativeWindow/View/WebContentsView still assume desktop
  Views. Genuine Electron IPC handlers depend on the real Session/WebContents
  bindings and renderer integration. Keep the unchanged dialog acceptance app as
  the target; do not substitute a WebView message channel.
