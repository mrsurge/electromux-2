# Android preload and application IPC integration

Status: genuine sandboxed preload/contextBridge/ipcRenderer and the unchanged
BrowserWindow dialog now pass on the Pixel. The current renderer, startup,
graphics fix and acceptance contract are in
[the sandboxed preload gate](ANDROID_SANDBOXED_PRELOAD.md).
The earlier browser-backend gate below records its narrower acceptance scope.

## Existing foundation

The AW-derived renderer composes actual ElectronSandboxedRendererClient and its
original frame observer/service once per frame. Associated ElectronFrame script
control and original browser IPC receive/dispatch remain enabled. Per-window and
Session preloads now use the original ordered startup builder and isolated context.
The original public browser send/event.reply/sendToFrame paths now pass the
[browser message gate](ANDROID_BROWSER_MESSAGES.md) for managed primary frames.

## Verified browser backend

Steps 1–2 below are now linked into the opt-in Node/UI/context APK. The binder
hook is installed before AW browser startup, after the context factory is set.
AW registers all original associated interfaces before calling the optional hook;
its main delegate, browser client and feature-list creator are unchanged.
The new patch is build_allow_webview_embedder_associated_frame_binders.patch in
patches/chromium/.patches. Clean isolated-index replay matches its Chromium tree.

The original ElectronApiIPCHandlerImpl receives messages and invokes. Android
enters the actual Session wrapper's browser V8 context around event creation,
then uses the original frame event, reply channel, dispatcher and Node callback
scope. WebContents::Session is shared verbatim with desktop. The original JS
ipc-dispatch registration and WebFrameMain.ipc getter now run on Android.
Unsupported service-worker event/dispatch implementations remain excluded.

Binding and every message require a live native owner/window, window-type
WebContents, a live RFH and the current primary main frame. Session/profile
membership or a metadata wrapper does not grant IPC authority.

A test-only RenderFrameObserver, behind electromux_enable_renderer_probe
(default false), makes fixed native Message/Invoke calls only on URLs ending in
#electromux-native-ipc-probe-v1. It creates no page API or Node renderer VM and
is not a substitute implementation of ipcRenderer. Its reply callback decodes
and reserializes the original structured result before sending a native ack.

spec/fixtures/electromux/ipc-backend-app verifies actual sender/senderFrame and
native identities; dispatch order is WebContents event, frame.ipc, WebContents.ipc,
then ipcMain. Async results include BigInt, typed arrays and Map. Handler rejection
and missing-handler errors return over the same associated transport. Repeating
from data: to HTTP proves a new frame token reconnects successfully. Native logs
match exact PID/token replies and actual disconnects for a normal subframe and a
raw reference main frame; neither delivers app messages.

The host runner uses CDP solely to navigate/restore the reference page for this
negative test, because raw reference wrappers promise metadata access. The first
attempt to navigate that reference through its public wrapper failed; the owned
fixture was cleaned up before correcting the harness. The accepted run uses the
same APK. No CDP, Java or injected-JS transport carries the tested IPC.

```sh
# With the fixture staged alongside the original bootstrap app:
python3 script/electromux/ipc_backend_probe.py --serial DEVICE \
  --ssh-host USER@DEVICE --ssh-port 11234 --output /path/to/evidence
```

The runner reads the current browser PID's report, verifies native evidence and
restores the reference URL/removes its forwarding port even on failure. Restore
the original app manifest and remove only the exact staged fixture files after
the test. Recorded acceptance.

Only Message/Invoke and invoke callback replies are runtime-tested here.
MessageSync and transferable ports compile but are not verified. Arbitrary
browser-to-renderer messages/event.reply/sendToFrame, worker IPC, renderer
context release and isolated preload are not completed by this gate.

## Integration sequence (steps 1–4 implemented for the sandboxed gate)

1. Preserve AW browser initialization while providing an associated-frame binder
   extension. Register the original ElectronApiIPCHandlerImpl for eligible managed
   frames. Keep AW's existing interface registrations. Bind-time and message-time
   checks must exclude reference/diagnostic contents and invalidated owners.
2. Compile the original frame IPC event, reply-channel and dispatcher path.
   Keep dispatch ordering, senderFrame identity, structured serialization and Node
   callback scopes. Load original lib/browser/ipc-dispatch.ts only after its native
   binding is registered. Separate unsupported worker services without creating
   fake worker objects or replacing frame dispatch with JavaScript events.
3. Integrate original sandboxed renderer context lifecycle with the AW renderer.
   Reuse its existing ElectronApiServiceImpl rather than installing a second
   observer/tracker. Enable the original renderer IPC and contextBridge bindings,
   then the original preload_environment/preload_utils path. Retain AW content
   settings and printing ownership rather than installing competing observers.
4. Store validated per-window preload preferences and use original startup-data
   construction. Send startup data before CommitNavigation, including correct
   document URL/origin filtering. Permit the preload option only once this path
   works with sandbox=true, contextIsolation=true, nodeIntegration=false.
5. Exercise the unchanged public dialog fixture on desktop and Pixel. Implement
   remaining ordinary fixture APIs explicitly; do not silently rewrite the app.
   Add presentation hints/transition animations after the genuine IPC gate.

These are dependency gates within one integration effort, not promises that each
intermediate wiring change is independently usable by applications.

## Browser initialization constraint

The pinned AwMainDelegate::CreateContentBrowserClient creates both its private
AwFeatureListCreator and AwContentBrowserClient. PostEarlyInitialization later
unconditionally uses that same creator to initialize browser feature trials.
Unlike the renderer factory, this browser factory cannot simply be replaced by
an AW subclass with an unrelated creator. The original factory is private, so a
derived delegate cannot call it directly to preserve initialization.

Owning sources in the pinned Chromium checkout:

- android_webview/lib/aw_main_delegate.cc: CreateContentBrowserClient and
  PostEarlyInitialization.
- android_webview/browser/aw_content_browser_client_receiver_bindings.cc:
  RegisterAssociatedInterfaceBindersForRenderFrameHost.

The implemented optional post-registration hook preserves feature-list order
and lifetime and AW binder behavior. Its single new upstream patch is maintained
in Electron's stack, with default unset behavior unchanged. The earlier
no-new-Chromium-patch result applies specifically to the renderer/frame gate.

## Original Electron paths to reuse

| Responsibility | Owning source |
| --- | --- |
| Browser associated binder and frame selection | shell/browser/electron_browser_client.cc |
| Frame receive/invoke/reply entry | shell/browser/electron_api_ipc_handler_impl.cc |
| Event sender, senderFrame and reply channel | shell/browser/api/electron_api_ipc_event.cc |
| Native dispatch ordering and invoke resolution | shell/browser/api/electron_api_ipc_dispatch.cc |
| JS dispatcher registration | lib/browser/ipc-dispatch.ts |
| Startup push before commit | shell/browser/api/electron_api_web_contents.cc |
| Session/per-window preload selection | shell/browser/renderer_startup_data.cc |
| Context isolation and release callbacks | shell/renderer/electron_render_frame_observer.cc |
| Sandboxed preload initialization | shell/renderer/electron_sandboxed_renderer_client.cc |
| Preload module/binding loading | shell/renderer/preload_environment.cc and preload_utils.cc |
| Renderer send/invoke transport | shell/renderer/api/electron_api_ipc_renderer.cc |

Desktop RendererClientBase::RenderFrameCreated installs content settings,
printing and ElectronApiServiceImpl. Android now excludes competing platform
observers and reuses the original Electron-specific service/context steps. RendererClientBase also requires renderer-client-id and registers its
process singleton. Audit that initialization when composing the actual client.

Desktop renderer_startup_data::IsFrameInSandboxedRenderer consults
ElectronBrowserClient::Get(). Android now uses its validated sandbox-only host
policy, preserving the actual AW browser-client type. Android Session's existing
FromBrowserContext lookup already uses a context UserData weak link; preserve it.

The existing CanUseAndroidFrameApi check authorizes the current primary frame
for script execution. It is not automatically the right predicate for a
ReadyToCommitNavigation target: a cross-process target may still be speculative.
Authorize that navigation's managed owner and exact target explicitly, without
requiring it to already equal the old committed primary frame.

## Acceptance

Use spec/fixtures/electromux/dialog-app unchanged. Its owner preload exposes
invoke through contextBridge; the child preload sends OK/Cancel through the real
ipcRenderer. Main validates both sender WebContents and senderFrame. Each child
must be a distinct actual BrowserWindow/WebContents sharing the default Session.
The existing official Electron45.2.3 baseline is recorded separately.

Also verify preload-before-page ordering, isolated globals, async invoke values
and rejection, browser-to-renderer delivery, navigation/context release, destruction
with pending replies and replacement renderer initialization. Reference/diagnostic
frames and ordinary subframes must not gain preload or messaging privileges just
because they share a browser context. Reject unsupported privileged options.
Run existing frame, window, CLI/Node-API and ordinary-app recovery regressions.

The unchanged dialog fixture now passes the sandboxed gate on Android, with
user-confirmed visual output after the multi-surface EGL correction. See the
current acceptance for artifact
identity and limits; arbitrary browser sends and logical restoration remain pending.
