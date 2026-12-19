# Electromux-2 runtime architecture

Electromux-2 runs Electron applications on ARM64 Android. It combines Electron **45.2.3**, embedded Node.js **24.22.2**, and Chromium’s Android WebView embedder in a single APK. Electron runs the app’s main process and IPC. Android owns the Activity, rendering surfaces, native controls, and system pickers. The Termux variant shares Termux’s UID when signed with the matching key. [Android runtime](docs/electromux/NODE_ANDROID.md) · [Termux packaging](docs/electromux/TERMUX_HOST.md)

The compatibility target is an ordinary Electron package with its original main, preload, renderer, and dependencies. The unmodified Electron Calculator 1.1.4 runs on the Pixel with the documented relaxed preference policy. The bundled demo exercises a wider range of APIs, including multiple windows, dialogs, menus, and provider-backed Node file access. Most device qualification has been on an ARM64 Pixel running Android 17. [Calculator trial](docs/electromux/ANDROID_CALCULATOR_TRIAL.md) · [Compatibility tracker](docs/electromux/TRACKER.md)

## Build your Electron app for Android

Install the Electromux CLI in your Electron project. This is the primary
packaging workflow for JavaScript projects. Use Node.js 22.12 or newer,
JDK 25, Gradle 9.8.1, and Android SDK platform 37 and Build Tools 37.0.0.
Set `JAVA_HOME` and `ANDROID_HOME` before building.

```sh
npm install --save-dev electromux@alpha
npx electromux build ./staged-app ./dist/my-app.apk
```

Include the app's compiled main, preload, renderer, and production dependencies
in `staged-app`. Set `electromux.android.applicationId` in its `package.json`.
The CLI checks and caches the matching AAR and POM from GitHub Releases, packs
the app as ASAR, and runs Gradle and R8. The APK uses the local Android
development signing key. [CLI configuration and setup](https://github.com/mrsurge/electromux-cli#readme)

## Developer guides

- [Bring your Electron app](docs/electromux/guides/SHELL_APK.md) — manually repack the prebuilt ARM64 shell and sign it without Gradle.
- [Working with windows](docs/electromux/guides/WINDOWS.md) — open a floating tool, ask a question, or give an editor its own sidebar.
- [Styling your Android app](docs/electromux/guides/STYLING.md) — theme native controls, place dialogs, and customize window chrome.
- [Using the AAR](docs/electromux/guides/AAR.md) — integrate the runtime into your own Gradle project.
- [Building with Java](docs/electromux/guides/JAVA_HOST.md) — launch the runtime from an Activity, build the current host, and choose the appropriate app API.

## Runtime and application support

| Area | Implemented on Android |
|---|---|
| App startup and lifecycle | Electron’s browser bootstrap loads an app from `resources/app/package.json`, `app.asar`, or `default_app.asar`. The main process uses Chromium V8 and libuv on the browser UI thread. App readiness, command-line switches, cancellable window close, renderer `beforeunload`, quit events, and default last-window quit are supported. [Bootstrap](docs/electromux/ANDROID_BOOTSTRAP.md) · [Before unload](docs/electromux/ANDROID_BEFOREUNLOAD.md) · [Quit](docs/electromux/ANDROID_APP_QUIT.md) |
| Renderer and preload | Managed windows support sandboxed isolated preloads, session and per-window preloads, `contextBridge`, and explicit `contextIsolation: false`. With `sandbox: false`, the preload can use Node, local CommonJS modules, and the filesystem in a separate app-UID renderer. Default sandboxed renderers retain isolated UIDs. Worker Node integration and page-level `nodeIntegration: true` remain gaps. [Sandboxed preload](docs/electromux/ANDROID_SANDBOXED_PRELOAD.md) · [Unsandboxed renderer](docs/electromux/ANDROID_UNSANDBOXED_RENDERER.md) |
| WebContents and IPC | Managed primary frames support URL and local-file loading, navigation history, load events, script execution, renderer send/invoke, main-process handlers, replies, and targeted browser-to-frame messages. Frame identity and document lifetime govern delivery during navigation, close and recovery. [Local files](docs/electromux/ANDROID_LOCAL_FILE_LOADING.md) · [Frame execution](docs/electromux/ANDROID_ELECTRON_FRAME.md) · [IPC](docs/electromux/ANDROID_PRELOAD_IPC.md) · [Frame messages](docs/electromux/ANDROID_BROWSER_MESSAGES.md) · [Lifetime](docs/electromux/ANDROID_IPC_LIFETIME.md) |
| Default session and networking | Electron’s default Session uses the WebView browser context and storage partition. Coverage includes cookies and change events, Session/net fetch, registered protocol handlers on the tested fetch paths, cache and connection operations, session preloads, and web-content permission checks. Named persistent partitions support shared storage across windows and child views, including TE2’s `persist:te2-framework`. The opt-in pre-WebView shell-scheme adapter loaded TE2’s shell page, module and stylesheet and served renderer fetches on the Pixel. [TE2 shell scheme](docs/electromux/ANDROID_APP_SCHEMES.md) [Session services](docs/electromux/ANDROID_SESSION_SERVICES.md) |
| OS integration | `nativeTheme.themeSource` follows or overrides the system light/dark choice. The Android shell adapter supports external URLs for selected schemes and a system sound effect. About panels use app metadata or caller-supplied text. Chromium `navigator.vibrate()` supports pulses, patterns and cancellation. [Theme and shell coverage](docs/electromux/ANDROID_CALCULATOR_TRIAL.md) · [About panel](docs/electromux/ANDROID_ABOUT_PANEL.md) · [Vibration](docs/electromux/ANDROID_VIBRATION.md) |
| Termux Node CLI | `electromux --run-as-node` and `ELECTRON_RUN_AS_NODE=1` load the APK’s runtime directly. Tested paths include scripts, stdin, ASAR, Node-API addons, process spawning, `child_process.fork()`, stdio and Node IPC. The CLI runs independently of the Activity. [Install and use the CLI](docs/electromux/NODE_CLI.md) · [Filesystem coverage](docs/electromux/ANDROID_NODE_FS.md) |

## Windows, views and rendering

- **Application windows.** Real `BaseWindow`, `BrowserWindow`, and `WebContents` back the Android presentation. A single independent window fills the workspace. Multiple application windows can share a taskbar, switch focus, minimize and restore. Floating windows have native controls, bounded dragging, resizing, fill/float switching, and top/bottom gesture tiling. Dialogs can have an owner, block background input, or dismiss through ordinary app IPC. [Window shell](docs/electromux/ANDROID_WINDOW_SHELL.md) · [Focus](docs/electromux/ANDROID_WINDOW_FOCUS.md) · [Dialog interaction](docs/electromux/ANDROID_DIALOG_INTERACTION.md)
- **Multiple web views in one window.** Attach default-profile `WebContentsView` panes with `window.contentView.addChildView()`, set their bounds and visibility, change their order, and move a pane into a second window and back. Pixel tests verified adjacent rendering, independent touch/text routing, and preserved document, frame, and preload IPC identity. Overlapping hit targets, IME composition, and Activity recreation for child panes still need qualification. [Child-view fixture and results](spec/fixtures/electromux/child-view-composition-app/README.md)
- **Presentation hints.** Android window hints cover roles, placement relative to the owner, offsets, mobile width and edge padding, corners, overscroll, draggable regions, and independent entry/exit animation and timing. The TE2-style examples use app-owned HTML, genuine Electron windows and preload IPC. [Placement](docs/electromux/ANDROID_PRESENTATION_POSITIONS.md) · [Timing](docs/electromux/ANDROID_ANIMATION_TIMING.md) · [Dragging](docs/electromux/ANDROID_WINDOW_DRAGGING.md)
- **Compositing, keyboard and zoom.** The persistent workspace uses ordered SurfaceViews on Android 16/API 36 and newer, with a TextureView fallback on earlier versions. Host backing color follows the main page during IME resizing. WebContents zoom factor/level and menu zoom roles use Chromium page zoom; the demo also exercises a page-controlled pinch lock. [Rendering](docs/electromux/ANDROID_RENDERING_INVESTIGATION.md) · [IME](docs/electromux/ANDROID_IME_RENDERING.md) · [Zoom](docs/electromux/ANDROID_ZOOM_API.md)
- **Retention and recovery.** Managed windows can retain their live document, preload and IPC across Activity configuration replacement. After renderer loss, the recovery path rebuilds the rendering surface and preserves Electron window/WebContents identities across reload. General Activity detachment and process-death restoration are separate work. [Activity retention](docs/electromux/ANDROID_ACTIVITY_RETENTION.md) · [Renderer recovery](docs/electromux/ANDROID_WINDOW_RECOVERY.md)

## Menus, dialogs and styling

| Surface | Supported behavior |
|---|---|
| Application and context menus | Application and per-window `Menu`/`MenuItem`, menu-bar visibility, `Menu.popup()`, cascading submenus with compact fallback, check/radio state, icons, live updates, editing roles (copy/cut/paste/select all/undo/redo), keyboard accelerators, keyboard navigation, and supported window roles. Touch-selection menus leave room around the selected text when space permits, suspend during scrolling, and reanchor at the viewport edge. [Native menus](docs/electromux/ANDROID_NATIVE_MENUS.md) · [Roles](docs/electromux/ANDROID_MENU_ROLES.md) · [Accelerators](docs/electromux/ANDROID_MENU_ACCELERATORS.md) · [Context-menu positioning](docs/electromux/ANDROID_CONTEXT_MENU_EVENTS.md) |
| Native and browser dialogs | Standard Electron message, error, open and save dialogs, including qualified synchronous variants. The native filesystem picker supports files, folders, multi-selection by long press, filters, hidden files, path navigation, save names, and optional overwrite confirmation. Browser alert/confirm, HTML file inputs and single/multiple select controls have native presentations. Browser `prompt()` follows upstream Electron’s rejection behavior. [Standard dialogs](docs/electromux/ANDROID_STANDARD_DIALOGS.md) · [Sync dispatch and platform limits](docs/electromux/ANDROID_SYNC_DIALOGS.md) · [Browser dialogs](docs/electromux/ANDROID_BROWSER_DIALOGS.md) · [File inputs](docs/electromux/ANDROID_FILE_INPUT.md) · [Select controls](docs/electromux/ANDROID_SELECT_STYLING.md) |
| Native CSS | An app selects a master stylesheet through `package.json` → `electromux.stylesheet`. Lexbor parses CSS at startup. Host adapters resolve a bounded GTK 4-inspired vocabulary against native surface types, presentation IDs, classes, control states, and light/dark conditions. Supported surfaces have per-property coverage for colors, fonts, spacing, borders, radii, shadows, and transitions. Picker rows support tintable icons, file sizes and directory counts. [Styling contract](docs/electromux/NATIVE_STYLING_FOUNDATION.md) · [Property coverage matrix](docs/electromux/NATIVE_STYLING_BASELINE.md) · [Picker details](docs/electromux/ANDROID_PICKER_DETAILS.md) |
| Themed window chrome | Slate and Frost apply a coordinated theme to host-owned title bars, taskbars, window controls, menus, alerts, pickers and the demo’s HTML. The demo can replace the native menu bar with an in-page floating hamburger. Frost demonstrates declared tint and blur on supported title/menu surfaces and on owner-backed modal windows. Chromium renders the app’s HTML/CSS; Android draws the native chrome. [Theme demo and blur coverage](spec/fixtures/electromux/theme-demo-app/README.md) · [Surface inventory](docs/electromux/UI_SURFACE_INVENTORY.md) |

## Android APIs for app developers

**System document picker.** The default Electron filesystem picker returns accessible filesystem paths. To browse Android document providers, opt in on an asynchronous open or save call. DocumentsUI handles navigation and grants access to the selected URI. The host returns an opaque process-local path and opens a provider descriptor on the libuv worker when Node accesses it. The examples below run inside an async Electron main-process function; `owner` is the presenting BrowserWindow. The Pixel tests cover single open, multiple open, cancellation, reopening for read, and writing a new document with the default `fs.writeFile` flags. The bundled demo also includes a separate copy-import action and a TE2-style web picker backed by Node filesystem IPC. [Provider API and tested operations](docs/electromux/ANDROID_CAPABILITY_INVENTORY.md) · [TE2 picker](docs/electromux/TE2_PICKER_NOTICE.md)

```js
const { dialog } = require('electron');
const fs = require('node:fs');

const selection = await dialog.showOpenDialog(owner, {
  properties: ['openFile', 'multiSelections'],
  presentationHints: { android: { picker: 'document' } }
});
if (!selection.canceled) {
  fs.readFile(selection.filePaths[0], (error, bytes) => {
    if (error) return console.error(error);
    console.log(bytes.length);
  });
}
```

**Permission awareness.** From the Electron main process, query any set of Android permission names without displaying a prompt. The result distinguishes permissions declared by this APK from effective grants, including grants held through the Termux shared UID. Denied and unknown names appear in `missing`. Use `await app.checkAndroidNotificationDelivery(channelId)` to check the runtime notification permission, app-wide notification setting, and an individual channel’s status. Use `await app.isAndroidBatteryOptimizationExempt()` for the host package’s current battery optimization exemption. Use `await app.checkAndroidStorageAccess(path)` for read, write, and new-file eligibility on a specific path or Android document selection. Open the host’s notification settings with `await shell.openExternal("electromux-settings://notifications")`. [Permission API](docs/electromux/ANDROID_CAPABILITY_INVENTORY.md#permission-awareness)

```js
const { app } = require('electron');
const { missing, permissions } = await app.checkAndroidPermissions([
  'android.permission.POST_NOTIFICATIONS',
  'android.permission.WAKE_LOCK'
]);
```

**Downloads.** Managed links and `webContents.downloadURL()` use Chromium’s session and Electron’s `will-download` event. Default downloads go to Android Downloads with native progress notifications when permitted. [Download controls and destination policy](docs/electromux/ANDROID_DOWNLOADS.md)

**Notifications.** The Electron main process can call `new Notification({ title, body, icon }).show()`. Android uses the optional local image path or `nativeImage` as a large content icon. The packaged drawable alias `electromux_notification_small_icon` selects the monochrome status icon. Use `app.checkAndroidNotificationDelivery("electromux.default")` to inspect the delivery channel after its first use. Pixel results

**Ongoing Android work.** Electron main can start a timed job with a Stop notification and a Java-owned partial CPU wake lock. Finish the job in a `finally` block and handle Stop or timeout through its cancellation callback. [API and example](docs/electromux/ANDROID_CAPABILITY_INVENTORY.md#notification-backed-ongoing-work)

### Keep an Android session running

From a user action in a visible Activity, Electron main can start one foreground service for the local runtime. Android shows an ongoing notification with a **Stop** action. Pressing Home backgrounds the UI while the service continues. By default the CPU may sleep. The bundled demo exposes both controls under **Background session**.

```js
const { app } = require('electron');
const id = await app.startAndroidSession({ title: 'Local editor session' }, reason => {
  // The notification Stop action or service teardown ended the session.
  // Cancel any app-owned work here.
});
app.setAndroidSessionCpuAwake(id, true);  // Optional partial CPU wake lock
app.setAndroidSessionCpuAwake(id, false); // Continue the session, allow sleep
app.stopAndroidSession(id);               // Release the service and its notification
```

Startup resolves after Android promotes the service. A second start while one session is pending or active rejects. Both control methods return false for a retired ID. The notification Stop action releases the lock and service before calling back with `stop`; unexpected live service teardown reports `service-ended`. An explicit stop or normal app exit cleans up without an interruption callback. Notification delivery must be enabled. The APK declares a non-exported `specialUse` service for user-started local runtime sessions. A foreground service improves process priority; Android can still end the process. No session is recreated after process death. Existing Electron last-window and quit behavior still applies. For an operation with a deadline, use the timed ongoing-work API above.

## Build and run an app

Electron is the only fork. Chromium, V8, and Node remain pinned by Electron’s DEPS and checked out by gclient. Dependency changes live in the fork’s patch stacks. The Android runtime profile builds the ARM64-only Termux APK with Chromium V8 and Node in `libelectromux.so`. From a prepared `workspace/src` checkout:

```sh
mkdir -p out/AndroidNodeProbe
# For a new output directory, set its args.gn to import the runtime profile.
test -e out/AndroidNodeProbe/args.gn || echo 'import("//electron/build/args/android_node_host.gn")' > out/AndroidNodeProbe/args.gn
gn gen out/AndroidNodeProbe
ninja -C out/AndroidNodeProbe -j7 electron/shell/android:electromux_termux_apk
```

The APK is `out/AndroidNodeProbe/apks/ElectromuxTermux.apk`. Sign the Termux variant with the matching Termux certificate before installation. Its shared UID gives Termux access to the host’s private files. Stage an app with its `package.json`, main entry, and dependencies under `/data/data/org.electromux.termux/files/node-runtime/resources/app/`; JavaScript app changes can be tested by restarting the host. [Build workspace](docs/electromux/BUILD_WORKSPACE.md) · [Termux signing and deployment](docs/electromux/TERMUX_HOST.md) · [App loading](docs/electromux/ANDROID_BOOTSTRAP.md)

For a smaller download, build `electron/shell/android:electromux_termux_compressed_apk` in the same Ninja output. This produces `apks/ElectromuxTermuxCompressed.apk` with a deflated native library that Android extracts during installation. Both packaging targets reuse the same compiled runtime and use the same Termux signing procedure.

## Compatibility and roadmap

Use the [API fixtures](spec/fixtures/electromux), [recorded acceptance evidence](docs/electromux/evidence), and [milestone tracker](docs/electromux/TRACKER.md) for the scope of individual results. The [TE2 audit](docs/electromux/TRACKER.md) records the qualified shell scheme, persistent partition, owner-window geometry and focus APIs, alongside remaining work such as CSS injection. Android-specific unsupported preference handling defaults to strict validation and offers a documented opt-in relaxed mode. [Preference policy](docs/electromux/ANDROID_UNSUPPORTED_PREFERENCES.md)

The [implementation plan](docs/electromux/PLAN.md) tracks further Android integration, wake-lock ownership, ThinLTO qualification, general runtime/Activity decoupling, and independent DEX/native artifact deployment. The [post-0.2 native presentation DOM plan](docs/electromux/PLAN_0_2_1.md) describes later Lexbor DOM work. These are roadmap items.

## Local dependency workspace

Create a gclient workspace with this repository at `src/electron`.
The workspace's `.gclient` leaves Electron unmanaged and enables
`checkout_android`, `checkout_android_native_support`, and `target_os = ['android']`.

The runtime retains Electron's MIT license. The bundled TE2 picker demo
is separately licensed under PolyForm Noncommercial 1.0.0.
[TE2 picker notice](docs/electromux/TE2_PICKER_NOTICE.md).

For a fresh dependency checkout, follow the exact shallow revision overrides and patch application commands in the [workspace and sync instructions](docs/electromux/BUILD_WORKSPACE.md#workspace-and-sync). Reuse the populated output directory for incremental builds.

## Upstream Electron README

This historical reference describes desktop Electron at the fork’s baseline. The Android runtime, build instructions, and compatibility notes appear above. [Original README at Electron v45.2.3](https://github.com/electron/electron/blob/v45.2.3/README.md)

---

[![Electron Logo](https://electronjs.org/images/electron-logo.svg)](https://electronjs.org)

[![GitHub Actions Build Status](https://github.com/electron/electron/actions/workflows/build.yml/badge.svg)](https://github.com/electron/electron/actions/workflows/build.yml)

:memo: Available Translations: 🇨🇳 🇧🇷 🇪🇸 🇯🇵 🇷🇺 🇫🇷 🇺🇸 🇩🇪.
View these docs in other languages on our [Crowdin](https://crowdin.com/project/electron) project.

The Electron framework lets you write cross-platform desktop applications
using JavaScript, HTML and CSS. It is based on [Node.js](https://nodejs.org/) and
[Chromium](https://www.chromium.org) and is used by the
[Visual Studio Code](https://github.com/Microsoft/vscode/) and many other [apps](https://electronjs.org/apps).

Follow [@electronjs](https://twitter.com/electronjs) on Twitter for important
announcements.

This project adheres to the Contributor Covenant
[code of conduct](https://github.com/electron/electron/tree/main/CODE_OF_CONDUCT.md).
By participating, you are expected to uphold this code. Please report unacceptable
behavior to [coc@electronjs.org](mailto:coc@electronjs.org).

## Installation

To install prebuilt Electron binaries, use [`npm`](https://docs.npmjs.com/).
The preferred method is to install Electron as a development dependency in your
app:

```sh
npm install electron --save-dev
```

For more installation options and troubleshooting tips, see
[installation](docs/tutorial/installation.md). For info on how to manage Electron versions in your apps, see
[Electron versioning](docs/tutorial/electron-versioning.md).

## Platform support

Each Electron release provides binaries for macOS, Windows, and Linux.

* macOS (Ventura and up): Electron provides 64-bit Intel and Apple Silicon / ARM binaries for macOS.
* Windows (Windows 10 and up): Electron provides `x64` (`amd64`) and `arm64` binaries for Windows.
* Linux: Electron provides `x64` (`amd64`) and `arm64` binaries for Linux. Electron supports major Linux distributions (e.g., Ubuntu, Fedora, Debian) in versions that are still supported by both Chromium and the distro maker (without requiring a paid subscription). The prebuilt binaries are built on Ubuntu.

In general, Electron tries to [align with Chromium on platform support](https://support.google.com/chrome/answer/95346).

## Electron Fiddle

Use [`Electron Fiddle`](https://github.com/electron/fiddle)
to build, run, and package small Electron experiments, to see code examples for all of Electron's APIs, and
to try out different versions of Electron. It's designed to make the start of your journey with
Electron easier.

## Resources for learning Electron

* [electronjs.org/docs](https://electronjs.org/docs) - All of Electron's documentation
* [electron/fiddle](https://github.com/electron/fiddle) - A tool to build, run, and package small Electron experiments

## Programmatic usage

Most people use Electron from the command line, but if you require `electron` inside
your **Node app** (not your Electron app) it will return the file path to the
binary. Use this to spawn Electron from Node scripts:

```javascript
const electron = require('electron')
const proc = require('node:child_process')

// will print something similar to /Users/maf/.../Electron
console.log(electron)

// spawn Electron
const child = proc.spawn(electron)
```

### Mirrors

* [China](https://npmmirror.com/mirrors/electron/)

See the [Advanced Installation Instructions](https://www.electronjs.org/docs/latest/tutorial/installation#mirror) to learn how to use a custom mirror.

## Documentation translations

We crowdsource translations for our documentation via [Crowdin](https://crowdin.com/project/electron).
We currently accept translations for Chinese (Simplified), French, German, Japanese, Portuguese,
Russian, and Spanish.

## Contributing

If you are interested in reporting/fixing issues and contributing directly to the code base, please see [CONTRIBUTING.md](CONTRIBUTING.md) for more information on what we're looking for and how to get started.

## Community

Info on reporting bugs, getting help, finding third-party tools and sample apps,
and more can be found on the [Community page](https://www.electronjs.org/community).

## License

[MIT](https://github.com/electron/electron/blob/main/LICENSE)

When using Electron logos, make sure to follow [OpenJS Foundation Trademark Policy](https://trademark-policy.openjsf.org/).
