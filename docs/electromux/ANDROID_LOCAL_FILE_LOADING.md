# Managed local-file loading

The unchanged calculator initially opened a white window. Its HTML and inline
bootstrap loaded, but app_bin.js failed while fetching locales/en/messages.json
from the same file directory. Chromium reported CorsDisabledScheme / Failed to
fetch; the FOAM loader was never reached, X was undefined and there were zero
calculator canvases. A same-APK reload reproduced the error with scrcpy already
off. A title or successful HTML navigation was not visual acceptance.

Desktop ElectronBrowserClient::OverrideWebPreferences grants local-file and
universal file-origin access when the existing GrantFileProtocolExtraPrivileges
fuse is enabled. RendererClientBase also registers file as fetch-capable under
that fuse. These defaults were missing from the Android composition path.

The Android managed-frame preference override now uses the same fuse for both
file-origin preference bits. Raw reference contents are excluded by the existing
live managed-frame capability check. HostRendererClient forwards the original
Electron RenderThreadStarted callback, and RendererClientBase registers file
fetch support on Android too. File-scheme service-worker support remains outside
this Android slice. Web security is not globally disabled.

The cross-scheme fixture also exposed an early process-allocation error in the
Android policy hook: pending SiteInstance::GetProcess was called when no process
existed. A same-APK retry reproduced Chromium's CHECK. The hook now explicitly
uses SiteInstanceImpl::GetOrCreateProcess with kEmbedder allocation context, as
required by the current Chromium API, rather than suppressing the check.

The ordinary local-file-fetch-app fixture tests external JavaScript and Unicode
JSON fetch through file navigation in sandboxed and unsandboxed windows, two
loads each, plus denial of local-file fetch from an opaque data origin. It passes
stock Electron 45.2.3 and the final Pixel APK. The final APK also passes ten
window/menu/dialog/preload/policy regression groups and CLI/NAPI/fork/fuses,
nine-group filesystem and ASAR checks.

The original calculator manifest/main/preload/HTML/scripts were hash-verified and
launched without the diagnostic entrypoint, using only the private host startup
flag for relaxed optional preferences. The user confirmed its UI was visible;
an Android screenshot shows the keypad and display. The page has 45 canvases,
and a fresh original FOAM calculator model computes 2+3=5. This is initial
rendering/arithmetic acceptance, not exhaustive menu, physical-input or lifecycle
qualification. Evidence.
