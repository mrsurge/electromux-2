# Using the AAR

Choose this route when you want **your Android app to own the APK**. Gradle supplies your application ID, launcher, app resources and signing identity. Electromux supplies the ARM64 runtime. The first local Maven prototype builds a standalone debug APK containing TE2’s shell qualification app. The Pixel cold-started the shell fixture from its packaged ASAR. Device result Build results

For an Electron project, start with the npm CLI. It fetches the matching
AAR and POM from GitHub Releases and makes them available to Gradle through a
local cache. For a custom Android host, download those two files from the
same GitHub release and place both in your Maven repository layout. Keep the
POM so Gradle can resolve the runtime's dependencies. [CLI setup](https://github.com/mrsurge/electromux-cli#readme) · [Runtime releases](https://github.com/mrsurge/electromux-2/releases)

## Build the AAR from source

Start in the Electron fork with a prepared Chromium workspace and a current GN host build. Use Python 3.11 or newer. The packager reads GN’s Java dependency graph, merged manifest, generated resource classes, resource archives and APK payload. Build the GN target first whenever its sources change.

```sh
runtime_out="$(cd ../out/AndroidNodeProbe && pwd)"
ninja -C "$runtime_out" -j7 electron/shell/android:electromux_termux_apk
work=$(mktemp -d)
version=0.1.0-alpha.2
python3 script/electromux/package_runtime_aar.py \
  --out "$runtime_out" --repository "$work/maven" --version "$version"
```

Your local coordinate is **`io.github.mrsurge:electromux-runtime-arm64:0.1.0-alpha.2`**. Each version has an AAR, a POM and a JSON receipt with the input APK hash, GN arguments, source revision and working-tree status. Choose a fresh version or repository when you change the runtime. The default package bundles its GN Java dependencies. Use that profile for a minimal host that supplies no overlapping libraries.

For a dedicated app APK, add `--without-demo` to the AAR packaging command. This omits the Electromux reference page and its companion fixtures. The host starts your packaged Electron application and retains the Eruda inspector assets.

## Sharing dependencies with an Android app

When your app already uses Kotlin, AndroidX or Compose, the default package can produce duplicate classes. Try the experimental Maven profile with a fresh version. Keep the POM beside the AAR so Gradle can resolve its dependencies from Google Maven and Maven Central.

```sh
version=0.1.0-alpha.shared
python3 script/electromux/package_runtime_aar.py \
  --out "$runtime_out" --repository "$work/maven" --version "$version" \
  --without-demo --maven-dependencies
```

Resolve the coordinate through Gradle. Copying the AAR alone loses the dependency graph. Keep `ndk { abiFilters "arm64-v8a" }` in `defaultConfig` because transitive libraries can supply binaries for other architectures.

Gradle owns the shared Kotlin, coroutines, AndroidX UI, Guava, Protobuf and Play Services classes. The runtime keeps Chromium, its resource bridge, JavaScript sandbox and ad services bindings. Some Chromium inputs are snapshots or locally modified. The Maven profile uses public releases and compiles the missing AndroidX extra-slow interpolator from Chromium's checkout with a renamed lookup helper. Recheck these choices after updating Chromium.

## Pack the shell app

For the first build, use the TE2 shell-scheme fixture. It takes the shell handler and renderer files from a built TE2 Electron checkout. Set `TE2_ELECTRON_DIR` to that checkout’s `desktop_client/electron` directory with its `dist` output present. The commands below use the Electron checkout’s installed ASAR tool and pinned Node binary.

```sh
python3 script/electromux/prepare_te2_shell_scheme.py \
  "$TE2_ELECTRON_DIR" "$work/te2-shell-app"
mkdir "$work/app-assets"
PATH="$PWD/../third_party/node/linux/node-linux-x64/bin:$PATH" \
  node_modules/.bin/asar pack "$work/te2-shell-app" "$work/app-assets/app.asar"
```

The consumer packages this small archive under `assets/app.asar`. Its Application declares the `te2-desktop` scheme before Chromium starts and seeds Electron’s private `resources/app.asar` when that file is missing. An existing archive survives cold starts and in-place APK updates. To deploy new Electron code over Termux SSH, upload the complete archive to a temporary sibling, rename it to `app.asar`, then restart the client. The Electron main script handles the protocol and opens `te2-desktop://shell/index.html`. This fixture is for a self-contained JS app; larger apps and unpacked native modules need their own staging policy. [Consumer Application](../../../spec/fixtures/electromux/aar-consumer/src/main/java/org/electromux/consumer/ShellApplication.java) · [TE2 scheme contract](../ANDROID_APP_SCHEMES.md)

## Build an APK with Gradle

Use Gradle 9.8.1 and an Android SDK containing platform 37 and Build Tools 37.0.0. Set `ANDROID_HOME` to that SDK. Use Chromium’s pinned JDK 25 as `JAVA_HOME`; the published GN host classes use class-file version 69. The sample’s Gradle configuration uses AGP 9.4.1.

```sh
export JAVA_HOME="$(cd ../third_party/jdk/current && pwd)"
cp -R spec/fixtures/electromux/aar-consumer "$work/consumer"
gradle -p "$work/consumer" \
  -PelectromuxRepo="$work/maven" -PelectromuxVersion="$version" \
  -PelectronAppAssets="$work/app-assets" assembleDebug
```

The result is `$work/consumer/build/outputs/apk/debug/electromux-aar-consumer-debug.apk`. This standalone test package uses the ID `org.electromux.consumer` and Gradle debug signing. Its launcher extends HostActivity; the shell and renderer services come from the runtime. The sample keeps Chromium’s memory-mapped assets uncompressed. [Gradle build](../../../spec/fixtures/electromux/aar-consumer/build.gradle) · [Consumer manifest](../../../spec/fixtures/electromux/aar-consumer/src/main/AndroidManifest.xml)

## Check what Gradle packed

```sh
stem="electromux-runtime-arm64-$version"
python3 script/electromux/check_runtime_aar.py \
  --out "$runtime_out" \
  --aar "$work/maven/io/github/mrsurge/electromux-runtime-arm64/$version/$stem.aar" \
  --apk "$work/consumer/build/outputs/apk/debug/electromux-aar-consumer-debug.apk" \
  --electron-asar "$work/app-assets/app.asar" \
  --consumer-symbols "$work/consumer/build/intermediates/runtime_symbol_list/debug/processDebugResources/R.txt"
```

The check compares runtime asset bytes, compression requirements, the native library, the consumer’s Electron archive and linked resource symbols. The first clean build preserved all 353 runtime assets and all 3,127 GN symbols. The Pixel device check verified shell navigation, stylesheet loading, renderer module execution, preload IPC, and fetch through the consumer APK. The full TE2 client, persistent session and extension-view flow follow that shell gate. [Alpha acceptance sequence](../PLAN.md#prototype-runtime-aar-for-the-te2-android-alpha)

## Check dependency compatibility

After packing your shell app, run the four release builds with a fresh output directory. Use the Maven profile above for the full matrix.

```sh
python3 script/electromux/test_aar_consumers.py \
  --out "$runtime_out" --repository "$work/maven" --version "$version" \
  --assets "$work/app-assets" --work "$work/consumers" --without-demo
```

The fixture checks Java, AndroidX Core, Kotlin and Compose consumers. Each runs Gradle's duplicate-class check and R8, then compares the ARM64 runtime, assets, app archive and resource symbols. Kotlin and Compose include compilation probes. The APKs are unsigned. These checks cover packaging, leaving device startup, JNI callbacks, rendering and dependency version overrides for separate qualification.

## Shrink the full TE2 client

Both package profiles now include `proguard.txt`. Android Gradle Plugin applies the Chromium JNI and reflection rules, native registration rules and AndroidX Startup initializer protection automatically. Enable `minifyEnabled` and `shrinkResources` in a non-debuggable release build using `proguard-android-optimize.txt`. The [calculator consumer](../../../spec/fixtures/electromux/calculator-aar/build.gradle) shows the minimal rule configuration.

### Earlier builds

The earlier alpha.4 Pixel qualification build used `assembleRelease`, `minifyEnabled true`, the optimized Android default ProGuard configuration, and compressed JNI packaging. It kept resource shrinking off. The old alpha.4 AAR required manual JNI and annotation rules plus this initializer rule:

```proguard
-keep class * implements androidx.startup.Initializer { public <init>(); }
```

Without the rule the first release APK exited during provider initialization with a missing `androidx.emoji2.text.EmojiCompatInitializer`. With it, the signed shared-UID test APK cold-started, connected to the live framework, and the user verified extension-pane state across detach and reattach. The full APK measured 105,198,523 bytes versus 148,517,505 bytes for the debug build. Its DEX payload occupied 1,954,344 bytes versus 36,139,204. The native library and Electron archive matched the original payload byte for byte.

### Reproduce the ARM64 ThinLTO staging build

For the December 2026 Pixel build, we used a separate GN output directory with these settings in `args.gn`.

```gn
import("//electron/build/args/android_node_host.gn")

electromux_enable_ui_node = true
use_thin_lto = true
thin_lto_enable_optimizations = true
thin_lto_enable_cache = false
```

Use that output directory for the Ninja and AAR commands above. Pass `--without-demo` to the packager. The runtime compiled with `-O2` and ThinLTO. The consumer supplied its own TE2 archive and used the complete runtime rules, compressed DEX and JNI libraries, and these release settings.

```groovy
android.buildTypes.release {
    debuggable false
    minifyEnabled true
    shrinkResources true
}
```

Run `assembleRelease`. Check the Gradle log for `minifyReleaseWithR8` and any warnings about debugging disabling optimizations. The debuggable comparison build also ran that task.

| Pixel staging result | Bytes |
| --- | ---: |
| Runtime AAR | 139,641,805 |
| Signed TE2 APK | 111,193,932 |
| Uncompressed DEX inside the APK | 1,810,452 |

The staging check compared the native library and 352 retained runtime assets with the GN output, verified 3,127 linked resource symbols and matched the packaged TE2 archive to the consumer input. The maintainer confirmed the installed app ran on the Pixel. These sizes describe this particular build.

### Inspecting a window on Android

Call `webContents.openDevTools()` on the page or extension view you want to inspect. Electromux opens Eruda and connects it to that WebContents through Electron’s in-process Chrome DevTools Protocol session. The runtime AAR includes the frontend, its preload and the Eruda license. App developers can use the same open, close and visibility calls on desktop.

```js
extensionView.webContents.openDevTools({ mode: 'detach' });
```

Console, Elements, Network, Resources, Sources, Info, Snippets and Settings use the bundled Eruda 3.4.3 frontend. The inspector keeps its own document and console history while the inspected page navigates. The header minimizes, detaches and re-docks the same inspector. Closing the inspected WebContents closes its inspector.

Load an optional Eruda plug-in from **Snippets**. Its upstream code runs in the inspected page’s JavaScript context. Electromux mounts its controls in a separate child view with a document created by that page’s origin. The controls move with the inspector. Navigation retires the old page’s plug-ins. Load a plug-in again to inspect the new document. Upstream loaders normally use the network. The test fixture serves pinned copies locally so a CDN outage cannot affect its results. [DevTools fixture](../../../spec/fixtures/electromux/devtools-app/main.cjs)

A detached inspector starts as an unpinned frameless window. Drag the Eruda title to move it. Collapse leaves a 36 dp header at its current position, and expand restores its previous height. When tiled, the collapsed header stays against the top or bottom edge of the workspace. The rest of the tile is available for input in the window beneath it. Expand fills the same tile using the current workspace size. Minimize sends the window to the Electromux taskbar. In docked mode, collapse leaves the header inside the inspected window.

Use the pin in the inspector header, or long-press or right-click a native application title to open **Always on top**. Applications can request the same workspace layer through Electron's `alwaysOnTop` constructor option, `setAlwaysOnTop(boolean)`, and `isAlwaysOnTop()`. A pinned window can stay visible while another window has keyboard focus. The layer applies inside the Electromux workspace.

## Prepare a Central Portal upload

Use a full OpenPGP fingerprint from your release keyring. The Android signing certificate stays with your APK. Maven users can verify each library artifact with your OpenPGP public key. Protect and back up the private key. Publish only the public key to a [Central-supported keyserver](https://central.sonatype.org/publish/requirements/gpg/) and check that it can be retrieved before uploading.

Run from the Electron checkout with the tested GN output, a fresh Maven version and an empty staging directory. Use your usual GnuPG agent to unlock the key. The packaging command never asks for a portal token.

```sh
gpg --list-secret-keys --fingerprint
export GPG_TTY="$(tty)"
work=$(mktemp -d)
runtime_out="$(cd ../out/AndroidThinLTO && pwd)"
version=0.1.0-alpha.1
: "${ELECTROMUX_SIGNING_KEY:?Set the full release key fingerprint}"
python3 script/electromux/package_runtime_aar.py \
  --out "$runtime_out" --repository "$work/maven" --version "$version" \
  --without-demo --maven-dependencies --signing-key "$ELECTROMUX_SIGNING_KEY" \
  --central-bundle "$work/electromux-$version.zip"
python3 script/electromux/test_central_bundle.py "$work/electromux-$version.zip" \
  --version "$version" --signing-key "$ELECTROMUX_SIGNING_KEY"
```

The ZIP contains the runtime AAR, POM, host Java sources and generated Javadocs with the developer guides. Each artifact gets a detached signature and MD5, SHA-1, SHA-256 and SHA-512 checksums. The local build receipt stays outside the upload. The source JAR covers the host and modified interpolator. Native sources and Chromium dependency sources require the corresponding source repositories.

Review the POM, source revision, third-party notices and release qualification before publishing. Use [Publish Component](https://central.sonatype.org/publish/publish-portal-upload/) in the verified namespace. Review Central's validation result before confirming publication. Local verification checks the archive structure and signatures. Only the portal can confirm namespace permissions and remote key availability.
