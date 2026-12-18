# Android native WebContents ownership

The actual `electron::api::WebContents` now has an internal borrowed-wrapper
backend for AW-owned contents. Identity, Session access, URL/title metadata,
collection pinning and destruction invalidation pass on Pixel. This is the
ownership foundation for BrowserWindow and IPC, not their completed integration.
Evidence.

## Native ownership contract

The AW store and Java host retain native context, view and WebContents ownership.
The Electron wrapper observes the existing contents and never takes them into an
InspectableWebContents/unique_ptr or replaces their delegate. Every attachment
checks that `AwContents::FromWebContents` remains valid and the delegate pointer
is unchanged. Repeated attachment returns the same wrapper.

The shared Electron implementation now owns the original ID map, typed UserData
link, From/FromID/list lookups, wrapper metadata and URL/title helpers. Desktop
continues to use its original constructors and delegates. Android excludes the
desktop exclusive-access, inspector, OSR and other UI observers from this class
and supplies a small native borrowed constructor.

The wrapper uses Electron's existing DeprecatedWrappable, Constructible, Pinnable,
EventEmitter and WebContentsObserver machinery. It holds the real default Session
and pins its JavaScript object while AW contents are alive. Native destruction
removes the ID/UserData link, invalidates weak lookups, detaches observation,
clears the JavaScript native pointer, releases its Session/root and emits the real
native destroyed event. The immutable id remains readable; methods reject stale
objects. Destroying the wrapper does not destroy AW's contents.

The host records weak native references when its existing ownership JNI callback
observes a surface. Once application code has loaded, it enables attachment in
the Node context; replacement surfaces attach on observation. Node/UI/context
integration remains opt-in. The ordinary no-Node host is unchanged.

## Gin compatibility

The Android whole-library link exposed two definitions of legacy Gin wrapper
lookup: the restored Chromium helper and Electron's local null-safe override.
The new patch `fix_support_cppgc_objects_in_legacy_gin_wrapper_lookup.patch`
moves the existing Electron null-field/tag logic into Gin's single definition;
the redundant shell override is removed. New cppgc objects leave their legacy
fields null, so this safety is needed when rejecting a Session as a WebContents.
The applied Chromium commit is `151d0f17de`; replay from `e7224584b8` produces the
same tree `9ccef4a34612aa11b244c5cc5c8ef1a342f66712`. Chromium now has 256 patches,
400 across the configured stacks. Dependency base revisions are unchanged.

## Acceptance probe

The internal `electromux_web_contents_probe` binding returns the actual native
wrappers and requests an embedder low-memory collection. It is not a public
webContents module or a renderer transport. The
[probe](../../spec/fixtures/electromux/web-contents-core-probe.cjs) runs alongside
the unchanged ordinary bootstrap app via a temporary test entry file.

The device fixture's package main temporarily requires `main.cjs` and then the
probe. With that test entry staged through SSH, run:

```bash
python3 script/electromux/context_ownership_probe.py \
  --serial 192.0.2.10:5555 --borrowed-web-contents-test \
  --output /path/outside/repo/web-contents-device
```

Pixel browser PID9458 passes: wrapper1 survives low-memory collection; mixed
cppgc/plain-object receivers are rejected; repeated lookup and Session identity
are stable. Activity replacement destroys wrapper1 and creates wrapper2;
renderer recovery destroys wrapper2 and creates wrapper3, with the same native
profile and browser PID. Destruction events have the real Event prototype, old
objects report destroyed and reject methods, and old IDs leave the live map.
No automated touch/scroll was used.

The temporary probe entry/files were removed and the original package manifest
restored. The ordinary bootstrap/fetch/cookie app regression passes at PID10339,
including recovery. CLI/NAPI/spawn/fork/fuses and ASAR regressions pass after
refreshing the launcher. Normal APK build, Android header checks and desktop GN
generation pass; the modified desktop binary and orderly isolate teardown have
not been tested.

## Next: native surfaces and actual renderer integration

The normal WebContents JavaScript `_init`, web-contents-created event,
WebContents navigation APIs, BrowserWindow and renderer preload/contextBridge/IPC
remain pending. The internal factory does not simulate those initialization hooks.

1. Add AW-backed surface creation and presentation for the native window model.
   Coordinate Activity/window-token readiness with application startup; a window
   requested from app.whenReady must acquire a usable native model even while
   Android presentation is pending. Keep AW's delegate and lifecycle ownership.
2. Integrate normal WebContents/window JavaScript initialization and real frame
   identity/lifetime services, using this native wrapper as the actual sender.
3. Bind Electron's existing frame-associated Mojo IPC and renderer/preload services
   only for surfaces eligible through the Electron window factory/webPreferences.
   Merely observing an arbitrary reference-page surface grants no renderer API.
4. Run the unchanged parent/child BrowserWindow acceptance app and its actual IPC
   round trip before adding Android presentation hints and TE2 dialog styling.

The current reference page/native-dialog demonstration retains its earlier
connector. This gate adds no public renderer IPC, JavaScript Electron facade,
replacement WebView renderer, or JavaScript execution/preload mechanism.
