# Unchanged Electron Calculator trial

Consumer: the same Electron Calculator 1.1.4 used by Electromux-1,
Alex313031 source commit `1bd90d3adb449a94bdff3dec04d01884fe335546`.
Original app/main/preload/renderer and installed dependencies were deployed as files,
with a hash inventory. No calculator-specific Electron facade is used.

The initial unchanged launch and unlocked-device retry both failed before creating
a window. A temporary diagnostic entrypoint captured the exception while requiring
the original app.js; the original manifest was restored afterward. First failure:
`No such binding was linked: electron_browser_native_theme`, imported on app.js:1.

The Android target now links/registers Electron's original nativeTheme implementation.
The direct host forwards Android night configuration through Chromium's existing
OsSettingsProviderAndroidBridge at startup and Application configuration changes.
On Pixel, cold-start probes under system dark/light both report the correct system
preference, forced dark=true/light=false, then the correct restored system value.
Build, Java/ErrorProne, Termux signing and ARM64 packaging checks pass. Live theme
updated-event and broad regression qualification remain pending.

The next actual startup failure is `electron_common_shell`, imported by electron-dl
through electron-context-menu. The app has not yet reached its BrowserWindow
preferences. Its later sandbox:false/contextIsolation:false and @electron/remote
requirements remain compatibility targets; they must not be silently coerced.

Current candidate APK SHA256:
`b3f8020a0f08dee4baeae1560c3c913501b5b70e4f0331148c34f4c1e71ca02f`.
External evidence: workspace/evidence/m2/calculator-{native-theme-dark,native-theme-light}.json,
calculator-system-theme-build.log and install-calculator-system-theme.log.
The normal demo is restored; original calculator remains on-device at
resources/calculator-unmodified-trial. No claim that the calculator currently runs.

## Shell adapter checkpoint

Original Electron shell binding is linked and registered. Android external URL
handoff uses ACTION_VIEW with BROWSABLE for http/https/mailto/tel/sms/geo/market;
other schemes reject explicitly. A resumed Activity and available handler are
required. `activate`, working-directory and usage flags have no Android equivalent
in this bounded adapter. `beep` requests the platform click sound (system settings
may silence it). `openPath` resolves an unsupported-error string, `trashItem`
rejects, and `showItemInFolder` throws; no filesystem provider handoff is claimed.

The calculator now advances to app.js:317, failing because app.commandLine is
undefined at appendSwitch(). It has not reached unsandboxed renderer execution.
External app launch and audible beep require separate acceptance; automated checks
only exercise exports and error semantics. Android Notification is a separate
Electron API and remains a proposed subsequent adaptation, not shell behavior.

## Command-line checkpoint

Android exposes app.commandLine through the original FillCommandLine implementation.
The original cached App::GetCommandLine body is shared with desktop through
App common code. Pixel checks pass stable identity, Unicode append/query/remove,
boolean switches, missing-argument validation and appendArgument export. The
unchanged calculator now reaches BrowserWindow creation and rejects
nodeIntegrationInWorker:false. That disabled preference needs acceptance before
its explicit sandbox:false/contextIsolation:false requirements can be exercised.
Appending switches after browser initialization does not establish that already
initialized Chromium subsystems react to those switches. No such effect is claimed.

Explicit nodeIntegrationInWorker:false is now accepted. Pixel checks confirm that
true/nonboolean values reject and an actual Blob web worker has no require,
process or Buffer globals. The calculator's next rejection is contextIsolation:false.
Worker Node-enabled support is separately scheduled after the unsandboxed renderer
foundation; accepting false does not implement that capability.

## Context isolation checkpoint

Explicit contextIsolation:false now selects the existing Electron main-world
preload path. Default and explicit true remain isolated. Android WebContents
stores this value and reapplies it through navigation and AW settings recomputation;
getLastWebPreferences reports it. The existing wrapper retains the setting when
its physical contents are replaced, though a fresh false-mode crash/recreation
qualification remains pending.

The context-isolation-app fixture passes false/true/default across two navigations:
preload runs before page script, main-world values are visible only with false,
real Unicode IPC works, and page require/process remain absent with sandbox:true.
The existing window-focus fixture also passes. This does not implement sandbox:false
or renderer Node. The unchanged calculator now reaches and rejects sandbox:false.
Evidence.

## Unsandboxed preload checkpoint

The Android host now accepts sandbox:false and launches the original Electron
Node preload runtime in a separate renderer process with the app/Termux UID.
Node fs/local-module loading, false/true context isolation, navigation and genuine
IPC pass the same fixture on stock Electron 45.2.3 and Android. A simultaneous
sandboxed window retains restricted module access. Controlled renderer recovery
preserves Electron identities, restores Node/IPC and leaves its peer unchanged.
Eight final window/menu/dialog/preload regression groups pass.

The calculator's diagnostic launch now rejects
`Android webPreferences option is not supported yet: experimentalFeatures` at
BrowserWindow creation. This is after sandbox:false validation, but before its
own window is created; calculator execution is still unqualified. No preference
was silently coerced. The diagnostic manifest was restored, app.js remained
unchanged, and the normal demo was restored.

[Unsandboxed contract and limits](ANDROID_UNSANDBOXED_RENDERER.md) and
runtime evidence record the scope.

### Experimental-feature preference investigation

The app repeats experimentalFeatures:true in its main, About and external-content
window options; it does not select a specific experimental Blink feature. Upstream
RendererProcessPreferences forwards this boolean to Chromium's broad
enable-experimental-web-platform-features switch. That enables the experimental
runtime-feature category, with additional switch-dependent feature overrides.

Source inspection found ordinary DOM/canvas calculator machinery, framework
feature detection and polyfills. A stock Electron 45.2.3 renderer-only probe loads
the unchanged index.html with experimentalFeatures:false and no preload: 45 canvas
elements initialize and the original FOAM calculator model computes 2+3=5. Existing
service-worker/error-collector console messages are recorded; this is not a claim
of error-free startup or full application/menu/preload acceptance. Evidence is
workspace/evidence/m2/calculator-stable-renderer-probe/result.json.

User-selected Android policy: experimentalFeatures:true follows the general
fail-unsupported switch. Default strict mode rejects it; relaxed mode warns and
ignores it. False is accepted. Neither accepted value adds Chromium's experimental
feature switch, and getLastWebPreferences reports the effective false value.
This is an explicit Android compatibility difference, not full upstream preference
support. See [policy and startup configuration](ANDROID_UNSUPPORTED_PREFERENCES.md).
The experimental-preference-app fixture covers precedence, retained guards and
absence of the actual renderer switch across navigation. The configurable policy
passes on the Pixel, including the private startup-file path before app loading.

## First visible unchanged-app checkpoint

Relaxed preferences allowed construction, but the initial page was white because
WebView rejected the calculator's local JSON fetch. The host now applies Electron's
existing fuse-controlled file-origin privileges and file-fetch scheme registration
to managed windows. A cross-scheme fixture also exposed an early SiteInstance
process-creation call; using the explicit allocation API corrected its CHECK.
[Local-file contract](ANDROID_LOCAL_FILE_LOADING.md).

The final installed APK launches the calculator's original package.json/main,
preload and HTML/JS without a diagnostic entrypoint; six original source files
match their upstream checkout hashes. The only compatibility selection is the
host's private --fail-unsupported=false startup file. The user confirms visible UI,
and an inspected Android screenshot shows its display/keypad. The page contains
45 canvases and a fresh original FOAM model computes 2+3=5; page require/process
globals remain absent. Ten API fixture groups and CLI/NAPI/fork/fuses/filesystem/
ASAR checks pass. Evidence.

The calculator is left active for manual review. The demo is preserved at
resources/electromux-demo-before-calculator. Exhaustive arithmetic, physical input,
menus, @electron/remote API coverage and lifecycle acceptance remain open, as do
unsandboxed service capacity and orderly close qualification. Earlier white-window
and native-check failure evidence is preserved; title/navigation alone did not
establish successful rendering.
