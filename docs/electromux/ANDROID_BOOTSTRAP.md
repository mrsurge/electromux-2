# Android Electron browser bootstrap

The ordinary windowless [test app](../../spec/fixtures/electromux/session-bootstrap-app/main.cjs)
runs unchanged on official Linux Electron 45.2.3 and the ARM64 Android host.
It uses `require('electron')`, the actual native App and Session classes, and the
existing Electron browser JavaScript bundle. This is the application-startup
foundation for M3; BrowserWindow, preload execution and renderer IPC are next.
Runtime evidence.

## Ownership and startup

The AW store still owns the default BrowserContext, WebContents and storage
partition. No second profile or JavaScript implementation of Electron is added.

`UiNodeRuntime` selects an application when its private Node runtime directory
contains `resources/app/package.json`, `resources/app.asar`, or
`resources/default_app.asar`. Electron's original `LoadAppPackage()` selects the
package, parses its main/type/metadata and honors the ASAR fuse. A present but
invalid package fails startup rather than silently running the diagnostic.
Without a package, the existing Node/Session diagnostic entry remains available.

The host creates the real Electron JavascriptEnvironment and Node Environment on
the Chromium UI thread. Its application entry loads the original `node_init`
preload and `browser_init` bundle, with the original hidden `appPackage` record.
The existing ElectronBindings supplies process APIs and libuv activation.
`appCodeLoaded` schedules native launch notification after the entry has run.
Shared Browser launch code resolves the real readiness promise and notifies the
actual App observer. AW has already initialized Chromium and its profile.

Desktop App singleton/getters/event callbacks and Browser readiness methods now
live in shared implementation units. Android supplies process/profile metadata
and immediate exit through native adapters. Session creation shares the original
`_init` invocation, exception handling and `session-created` emission with desktop.
The normal JavaScript Session module installs its actual prototype methods.

Android currently gates the desktop bootstrap's eager IPC/RPC/guest-view and
WebContents/frame/service-worker imports. Those require the forthcoming native
renderer/window adapters. This does not provide an alternative IPC channel.
Unsupported APIs remain compatibility gaps, including graceful `app.quit`,
relaunch and most platform App APIs. Native App currently binds readiness,
name/version, app path, userData/sessionData paths and immediate `app.exit`.
GUI `process.execPath`/fork and orderly environment/isolate shutdown are not
validated; separate run-as-Node CLI spawn/fork remains verified.

## Protocol and network services

The original Protocol wrapper and portable methods are shared with desktop.
`session.protocol`, modern `protocol.handle()` and the actual Session/net fetch
frontends use the original native loaders. String, buffer, file and stream
handlers also pass the internal native diagnostic.

ProtocolRegistry uses a typed BrowserContext UserData link, rather than casting
AW to ElectronBrowserContext. Handler loaders retain the base context's weak
pointer. AndroidSessionServices owns the registry until context shutdown; its
explicit deleter lets the context-only host remain independent of Node linkage.
Desktop retains its existing interception notification callback. Android has no
interception/WebRequest adapter yet.

SimpleURLLoaderWrapper uses AW's existing browser-process network factory for
HTTP, the real registry for custom protocols and Electron's ASAR loader for
files. Desktop continues to use its original interception/file factories.
Session DNS resolution shares the original implementation against the base
context. Client-certificate selection is not integrated on Android: requests
continue without a certificate instead of entering a desktop singleton.

Node starts after WebView's scheme tables are initialized. Android therefore
rejects `registerSchemesAsPrivileged()` explicitly; safe early scheme declaration
and renderer routing require further startup integration. Browser-process custom
protocol success does not establish renderer navigation/subresource support.

## Running and updating the test app

With the Node/UI/context profile enabled, stage the fixture as:

```text
/data/data/org.electromux.termux/files/node-runtime/resources/app/
  package.json
  main.cjs
```

Only replace an app you own. Termux's shared UID permits writing these files by
SSH. Updating JavaScript/package files requires a browser-process restart, not
another APK install. This is the current development entry; immutable deployment
artifacts and the independent DEX/native loader remain separate work.

Launch the host and verify its actual application heartbeat across Activity and
renderer replacement:

```bash
python3 script/electromux/context_ownership_probe.py \
  --serial 192.0.2.10:5555 --browser-app-test \
  --output /path/outside/repo/bootstrap-device
```

The app writes `electromux-bootstrap-test/result.json` under
`app.getPath('userData')`. Its source is identical on desktop and Android; hashes
are recorded in the evidence. The test exercises readiness ordering, pre-ready
Session rejection, exactly one session-created event, stable default Session,
preload registration, modern protocol responses, Session/net fetch, direct HTTP
and the real Chromium cookie store. It unregisters handlers, removes its own
cookie and closes its ephemeral local test server. Preloads are registered but
not executed. The test server is only a fixture.

## Verified checkpoint and limits

Pixel browser PID5604 passes the app tests and retains its process/heartbeat
through Activity and renderer replacement. A separate diagnostic-mode run passes
UI Node/NAPI, native Session/Cookies/preloads and primitive protocol handlers.
Termux CLI/fork/fuse and ASAR regressions pass after refreshing the launcher.
Normal APK build, Android header checks and desktop GN generation pass. The
modified desktop binary has not been rebuilt; the desktop app baseline uses the
existing verified official Electron download.

HTTP protocol delegation is a recorded gap: `registerHttpProtocol()` followed by
fetch returns `net::ERR_UNEXPECTED` on both the official desktop baseline and
Android. Direct HTTP fetch with the Session cookie passes on both. This gap is
not counted as successful delegation.

Only the default persistent AW profile is supported. Named/in-memory partitions,
`fromPath`, remaining Session services, privileged schemes, renderer protocol
routing, genuine BrowserWindow/WebContents, renderer preload/contextBridge/IPC,
Android window presentation and graceful shutdown remain pending. The reference
page/native-dialog demo still uses its earlier connector and is not Electron IPC.
