# Android unsandboxed renderer foundation

Android `BrowserWindow` accepts the standard boolean `webPreferences.sandbox`
option. The default remains `true`. With `sandbox:false`, the renderer runs in a
separate, non-isolated Android child service under the APK's UID. In the Termux
build this is the shared Termux UID. The browser process remains separate.

The unsandboxed renderer composes WebView's renderer client with the original
ElectronRendererClient. Electron's original NodeBindings creates the preload Node
environment on Chromium's V8, in the existing libelectromux.so. It uses the
original Electron renderer bootstrap, Node module loader and Electron IPC.
There is no separate libnode.so or second JavaScript engine.

## Launch policy and ownership

WebView may start a renderer inside the AwContents constructor. A scoped native
policy surrounds managed BrowserWindow surface creation; OnWebContentsCreated
records that policy before AwContents can launch its child. Applying the setting
only after constructing the Electron wrapper is too late.

Pending navigation process assignments are checked against the window's policy.
Unknown/raw reference contents default to sandboxed. Cross-window process reuse
and spare renderers are disabled in this initial implementation to prevent a
process from being reused across privilege modes. Windows may therefore consume
more renderer processes than the earlier shared-process Android implementation;
resource usage and broader process scheduling remain qualification work.

Only an explicitly marked renderer with --no-sandbox selects the existing Android
non-isolated child-service launcher. Four non-exported services are declared in
both host manifests. Ordinary renderers retain isolated services. Chromium changes
are maintained in
[the Electron-owned patch](../../patches/chromium/feat_android_webview_optional_unsandboxed_renderer.patch);
upstream dependency revisions are unchanged.

Renderer-loss replacement constructs its new AwContents under the original
window's sandbox policy before rebinding the existing Electron identities.
Activity/runtime decoupling remains a separate planned capability.

## Verified scope

The ordinary Electron fixture in
[unsandboxed-preload-app](../../spec/fixtures/electromux/unsandboxed-preload-app/main.cjs)
passes on stock Electron 45.2.3 and the Pixel's Android 17 host:

- Node 24.22.2 preload fs access and local CommonJS module resolution.
- App UID access in a renderer PID distinct from the browser.
- contextIsolation false and true, two navigations each, fresh preload instances.
- Unicode Electron IPC invoke/reply and original web-preference reporting.
- Page require/process globals absent with nodeIntegration:false.
- A simultaneous default sandboxed window cannot require fs and retains its
  sandboxed preload/IPC behavior after unsandboxed windows navigate.

The [recovery fixture](../../spec/fixtures/electromux/unsandboxed-recovery-app/main.cjs)
also passes on the Pixel: a controlled renderer crash preserves the original
BrowserWindow/WebContents identities, replaces the process with one under the same
app UID, restores Node preload and Unicode IPC, and leaves the other unsandboxed
window's process and preload instance unchanged.

The initial candidate crashed because ShouldUseSpareRenderProcessHost returned
false without the required refusal reason. Supplying DefaultDisabled corrected
that startup CHECK. The next candidate launched but still used isolated services;
early construction policy selection corrected that ordering problem.

## Remaining qualification

The final installed APK passes eight fixture groups: unsandboxed preload,
context isolation, window focus, window modes, shell state, native menus,
browser dialogs and menu icons. Its installed APK hash matches the signed artifact.
Runtime evidence records the exact
artifact, source fingerprints, stock comparison, recovery and regression results.

The unchanged calculator now launches with its original manifest under the explicit
relaxed optional-preference policy. Its display/keypad are visible and the original
model passes a basic arithmetic smoke test after the local-file loading fix.
[Current acceptance and limits](ANDROID_CALCULATOR_TRIAL.md#first-visible-unchanged-app-checkpoint).

Renderer nodeIntegration:true, Node-enabled workers/subframes and native addon
loading are outside this bounded preload foundation. Unsupported preferences
continue to reject; this does not establish unchanged calculator acceptance or
universal Electron compatibility. The initial four-service limit, process reuse,
resource reclamation, browser environment propagation through Android service
launch, and background/process-death behavior need broader coverage.

## Experimental feature preference policy

The Android adapter accepts experimentalFeatures:false. True follows the general
fail-unsupported policy: default strict mode rejects it; relaxed mode logs a native
diagnostic and ignores it. The preference does not enable Chromium's broad
experimental-feature category, and getLastWebPreferences reports effective false.
This user-selected policy is separate from sandbox support and differs from desktop
Electron's switch-forwarding behavior. See
[configuration and boundaries](ANDROID_UNSUPPORTED_PREFERENCES.md).
