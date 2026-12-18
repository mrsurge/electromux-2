# Android WebView reference build workspace

Current status: reference APK completed; see [completed APK](#completed-reference-apk-2026-11-07).
Basic Pixel device acceptance now passes; see [device checkpoint](#pixel-device-checkpoint-2026-11-07).
Earlier preparation/failure sections preserve evidence history.

Verified preparation checkpoint: 2026-11-07, Electron v45.2.3 plus its existing
patch stack. Readiness evidence records source pins,
patched trees, tools and check results. There is no Electromux Android runtime yet.

## Preparation results (superseded by completed APK below)

- Shallow gclient sync completed successfully. All 186 Git checkouts were checked
  against the sync's recorded pins or expected patched ancestry: zero mismatches.
- All 17 patch repositories and 380 series entries were inventoried before import.
  Electron's standard patch importer passed. Resetting only these newly applied
  commits to the recorded clean pins and importing again produced identical trees
  in all 17 repositories. Child Git checkout changes must be excluded when checking
  the parent repository for unrelated tracked edits (`--ignore-submodules=all`).
- Chromium's version-generation hooks for LASTCHANGE, GPU list version, Skia and
  Dawn were run explicitly. Full `gclient runhooks` and Electron's Yarn setup were
  **not** run. The reference target does not build Electron's application runtime.
- GN generation passed: 67,857 targets / 4,737 build files. A Ninja dry run of
  `android_webview/test:webview_instrumentation_apk` passed with 50,013 actions.
- A C shared library compiled and linked for ARM64 Android API 29. Like Chromium's
  custom libunwind configuration, the standalone probe used `--unwindlib=none`;
  the default standalone link expected an absent prebuilt libunwind. Chromium
  builds that library from source. This is not a full browser link check.
- Pinned JDK 25 compiled a small Java class and SDK D8 produced `classes.dex`.
  This desktop toolchain check does not establish on-device DEX development.

The ARM64-only compile was started after this preparation checkpoint; follow
`/path/to/workspace/evidence/m0/build.log` for progress. No completed
APK or installation has been verified. A dry run does not establish that
all native, Java, Rust, R8 or Python actions will succeed. No device state changed.

## Workspace and sync

Physical root: `/path/to/workspace`; Electron: `src/electron`.
`/path/to/electromux-2` remains a symlink to Electron. External depot_tools:
`/path/to/depot_tools`, revision recorded in the readiness JSON.

Workspace `.gclient`:

```python
solutions = [{
    'name': 'src/electron',
    'url': 'https://github.com/electron/electron.git',
    'managed': False,
    'custom_deps': {},
    'custom_vars': {
        'checkout_android': True,
        'checkout_android_native_support': True,
    },
}]
target_os = ['android']
```

From a **clean upstream dependency checkout**, verify/sync this baseline with:

```sh
cd /path/to/workspace
export PATH=/path/to/depot_tools:$PATH
export DEPOT_TOOLS_UPDATE=0
gclient sync --no-history --nohooks --noprehooks --jobs=4 \
  --revision src@fb096c0011f9d50f0a264a9376420cdea9c421e3 \
  --revision src/third_party/electron_node@f7f273a9bb6445f6f7fb6349105e7532972045fb
python3 src/electron/script/apply_all_patches.py src/electron/patches/config.json
```

These overrides are the exact commits behind the tags pinned in Electron's DEPS;
they do not upgrade dependencies. The generic sync tried a broad Chromium branch
fetch on an existing shallow checkout; using resolved commits avoided that fetch.
`--no-history` primarily controls initial cloning, so inspect fetch behavior on
later updates. Resolve new pins when rebasing Electron; do not retain these hashes
across a version upgrade.

The workspace is currently **already patched**. Do not run the patch importer a
second time on patched heads: it uses `git am`, not an idempotent overlay. Do not
sync/reset dependencies with local changes without preserving them. The replay
check reset only agent-created patch commits after verifying clean tracked files.
Raw pre-import pins are in `evidence/m0/patch-inventory-before.json` outside Electron.

Required version-generation hooks, from workspace root after patches:

```sh
python3 src/build/util/lastchange.py -o src/build/util/LASTCHANGE
python3 src/build/util/lastchange.py -m GPU_LISTS_VERSION --revision-id-only \
  --header src/gpu/config/gpu_lists_version.h
python3 src/build/util/lastchange.py -m SKIA_COMMIT_HASH -s src/third_party/skia \
  --header src/skia/ext/skia_commit_hash.h
python3 src/build/util/lastchange.py -m DAWN_COMMIT_HASH -s src/third_party/dawn \
  --revision src/gpu/webgpu/DAWN_VERSION --header src/gpu/webgpu/dawn_commit_hash.h
```

## Generate and build

The [reference args](../../build/args/android_webview_reference.gn) select ARM64,
non-component/non-debug output, no debug symbols, no PGO and local Ninja execution.
`enable_android_secondary_abi = false` explicitly excludes the 32-bit Android ABI.
Linux x86-64 host tools in the graph do not imply x86-64 libraries in the APK.
They deliberately do not import Electron's desktop `all.gn`. This reference uses
the Electron-patched dependency checkout but does not link Electron or Node.

From `workspace/src`, the prepared output directory has:

```gn
import("//electron/build/args/android_webview_reference.gn")
```

as `out/AndroidWebViewReference/args.gn`. Then:

```sh
buildtools/linux64/gn gen out/AndroidWebViewReference
ninja -C out/AndroidWebViewReference -n android_webview/test:webview_instrumentation_apk
# Full compile: started after the preparation checkpoint.
ninja -C out/AndroidWebViewReference -j2 android_webview/test:webview_instrumentation_apk
```

Expected output: `out/AndroidWebViewReference/apks/WebViewInstrumentation.apk`,
with `libstandalonelibwebviewchromium.so`. Target is Chromium's test-only direct
AW host, not the framework SystemWebViewShell or a replacement WebView provider.
It is a feasibility reference; M1 will own an Electromux APK and trim test support.

Debian 13 host: 8 CPUs, 15 GiB RAM, about 11 GiB available RAM and 112 GiB disk free
at this checkpoint. Start with `-j2`, monitor memory/disk and reduce concurrency
if necessary. Chromium's Android instructions require at least 100 GB free and
recommend more than 16 GB RAM. The generic `install-build-deps.py --quick-check`
reported missing packages (see raw `host-deps.log`); do not interpret that broad
desktop-oriented list as either Android build failure or full prerequisite success.
Address actual missing tools/libraries from the target's build output. No system
packages were installed in this pass.

The hermetic JDK is 25; system Java is 21 and development Node is 20. Those system
versions are not substitutes for Electron's future Yarn/runtime setup. Chromium's
NDK package variable is `2@30.0.16248370`; its README's older r28 description is not
the authoritative package revision. Siso is present but disabled for this reference.

## Remaining M0 acceptance

Compile the target, record elapsed time/peak memory/disk and APK/native/DEX sizes,
then test startup, page rendering and input on an identified Android device.
Keep device installation separate from existing Termux/TE2 clients and do not
replace the system WebView provider. Full Electron hooks/npm setup remains a later
integration prerequisite; this checkpoint validates reference-build preparation.

Raw logs and probes are under `/path/to/workspace/evidence/m0`, outside
the Electron Git repository. No generated SDK, shared library, DEX or APK is tracked.

## Concurrency update (2026-11-07)

At user request, the running `-j2` build was interrupted after about 23,900
actions and resumed with `-j7` in the same output directory. Completed outputs
were retained; the appended log starts a new remaining-action counter. About
9.7 GiB RAM was available at restart. Ninja is incremental, not a separate
content-addressed compiler cache: preserve the output directory, `.ninja_log`,
`.ninja_deps`, generated files and objects. Interrupted actions can rerun.
Changing only the job count does not invalidate compiled objects.

## Pointer-lock test-helper build fix (2026-11-07)

The full reference compile reached `content/public/test/fake_render_widget_host.cc`
and failed: its three-argument `RequestMouseLock` no longer overrode the generated
four-argument interface. Electron's existing
`fix_plumb_the_requesting_frame_through_pointer_lock_requests.patch` changes that
interface but omits this fake. Added
`fix_update_fake_render_widget_host_pointer_lock_signature.patch` to the normal
Chromium series and imported it with `git am`. The no-op test implementation now
accepts the frame token; no production behavior or dependency revision changed.

The exact failing object rebuilt successfully (`[1/1] CXX`); see raw
`evidence/m0/pointer-lock-fix-build.log`. Full incremental build resumed at `-j7`,
appending to the same `build.log`. Initial 380-patch replay/readiness evidence is
historical; the current series contains 381 patches including this follow-up.

## Android URL delegate build fix (2026-11-07)

The next failure was in `web_contents_delegate_android.cc`: Electron's
`chore_provide_iswebcontentscreationoverridden_with_full_params.patch` supplied
`params.target_url.spec()` where `GURLAndroid::FromNativeGURL` requires `const GURL&`.
Added `fix_pass_gurl_to_android_web_contents_creation_delegate.patch`, passing
`params.target_url` directly. The exact failing object compiled successfully;
raw evidence: `evidence/m0/android-gurl-fix-build.log`. Resumed full cached build
at `-j7`. Current series: 382 patches; the clean replay evidence predates both
follow-up fixes. No dependency upgrade or APK acceptance is implied.

## Printing build-flag fix (2026-11-07)

Electron's `printing.patch` adds a renderer call to `PrintManagerHost.UpdatePrintSettings`,
but the Mojo method is gated on `enable_print_preview`; Android WebView disables
that feature. Added `fix_guard_custom_print_settings_without_print_preview.patch`
to use the same `ENABLE_PRINT_PREVIEW` guard at the call site. Default settings
retain their existing path; custom settings return false when the IPC is absent.
Preview-enabled desktop builds retain the call. This does not establish Android
Electron printing support or enable desktop print preview.

The exact failing `print_render_frame_helper.o` compiles successfully. Evidence:
`evidence/m0/printing-guard-fix-build.log`. Full cached build resumed at `-j7`.
Current series: 383 patches; initial clean-replay evidence covers the original 380.

## WebView JavaScript injection interface fix (2026-11-07)

The next compile failures were `js_communication.o` and `js_binding.o` in
`components/js_injection/renderer`. Electron's renderer interface patches add
an isolate argument to `WillReleaseScriptContext` and a raw-result callback to
`RequestExecuteScript`. WebView's injection component still used the old forms.
Added `fix_adapt_webview_js_injection_to_electron_renderer_interfaces.patch`:
accept/use the supplied isolate and pass `base::NullCallback()` for raw results,
retaining existing converted-result handling and V8 binding cleanup.

Both failed objects compiled successfully; raw evidence is
`evidence/m0/js-injection-fix-build.log`. Full cached build resumed at `-j7`.
Current series: 384 patches; original 380-patch replay evidence remains historical.
This is still the WebView reference APK, not an integrated Electron runtime.

## WebView window-creation signature fix (2026-11-07)

Electron's `can_create_window.patch` adds raw feature-string and request-body
arguments to `ContentBrowserClient::CanCreateWindow`. AW's browser-client override
omitted both; the mismatch failed all includers of its header. Added
`fix_adapt_webview_window_creation_to_electron_browser_client.patch` to accept both
parameters without changing AW's AwSettings/user-gesture popup policy.

Both `aw_content_browser_client.o` and `aw_browser_main_parts.o` compile after the
fix; raw evidence: `evidence/m0/aw-window-creation-fix-build.log`. Full cached
build resumed at `-j7`. Current series: 385 patches; baseline replay covers 380.

## AW printing and permission dispatch fix (2026-11-07)

AW's print manager called `PrintRequestedPages` without the settings argument
added by Electron. Its permission manager's exhaustive switches also omitted
Electron's seven added permission values. Added
`fix_adapt_webview_printing_and_permissions_to_electron.patch`: pass an empty
dictionary for default printing; explicitly deny unsupported Electron permissions
in requests/status and do nothing on cancellation of those denied permissions.
Enum aliases are represented by one case each; no broad default branch or warning
suppression is used. Existing WebView permissions retain their previous behavior.

`aw_print_manager.o` and `aw_permission_manager.o` both compile. Raw validation:
`evidence/m0/aw-print-permission-fix-build.log`. Full cached build resumed at
`-j7`. Current series: 386 patches; initial replay covers only the original 380.

## Direct Ninja Android analysis configuration (2026-11-07)

The default Android analysis mode uses a background build server and requires
`AUTONINJA_BUILD_ID` supplied by autoninja. Our direct Ninja launch therefore
failed in `android_webview_product_config_java__validate_deps`. The reference
args now set `android_static_analysis = "on"`, keeping dependency/Error Prone
checks enabled but running synchronously. GN regeneration and the exact failed
target plus its Error Prone check pass; raw evidence:
`evidence/m0/foreground-analysis-validation.log`. Full cached build resumed at
`-j7`; no source patch or dependency revision change was needed.

## Patched BoringSSL native-link fix (2026-11-07)

The standalone library link failed on `RIPEMD160_Init/Update/Final`: Electron's
BoringSSL patch exposes these unconditionally, while `boringssl_build_gn.patch`
included the implementation only for `is_electron_build`. The reference host
intentionally does not enable that flag. Added
`fix_link_ripemd_for_all_electron_patched_boringssl_consumers.patch`, moving the
RIPEMD sources outside that condition and avoiding duplicate inclusion in Electron
builds. Other Node-compatible additions remain behind their existing condition.

The full `libstandalonelibwebviewchromium.so` link now passes; raw evidence:
`evidence/m0/boringssl-ripemd-link.log`. Cached full APK build resumed at `-j7`.
Current series: 387 patches; original clean replay covered 380. No APK/device
acceptance is implied by successful native linking.

## Completed reference APK (2026-11-07)

The full build exited 0; final output ended at `[504/504]` Android analysis.
Linking had already succeeded in the targeted native-library check and was cached
for that final run. Ninja does not print a separate success banner.

Output: `out/AndroidWebViewReference/apks/WebViewInstrumentation.apk`.
Size: 429,377,685 bytes (409.49 MiB). Native ZIP entries verified exclusively
`arm64-v8a`. SHA-256:
`f298c7f357e4b2d9e7c0ab9519c426fe1751f2d447346a9ad51802dcf653c1dd`.
See structured results.

The main native library is 330,764,424 bytes, stored uncompressed in the APK.
The test trace processor adds 13,352,376 bytes; DEX files total 46,578,408 bytes.
This test-support-heavy reference is not a minimized product-size baseline.
No device launch/rendering acceptance or Electron/Node integration is established.

## Pixel device checkpoint (2026-11-07)

Installed on the connected Pixel 9 Pro XL, ARM64/API 37. The initial APK opened
about:blank but the toolbar overlapped the status/title-bar area. Starting another
Activity with an explicit URL asserted in `WebViewCachedFlags.init`; after moving
that initialization to Application, another startup-complete DCHECK identified
the same lifetime bug in `AwBrowserProcess.startForTesting`.

Added two normal Chromium follow-ups:
`fix_webview_reference_shell_initialization_and_system_insets.patch` and
`fix_start_webview_reference_browser_once_per_process.patch`. The Application owns
flags and once-only successful browser startup (on the UI thread). Activity hides
the redundant platform action bar and applies system-bar/cutout insets via AndroidX.
No native engine rebuild was required; Java compilation, dependency analysis,
Error Prone, DEX and APK packaging passed.

Updated the same reference package in place. Final checks passed: visible toolbar
in portrait/landscape observations; external page rendering; cold launch and two
additional explicit VIEW launches in the same PID without crash; local data-page
button updates its text through JS after a native tap; URL typing/Enter navigates;
Back/Forward restore the expected pages. Refresh control coordinates after a
device orientation change. No final-PID crash-buffer entries appeared during checks.

Final APK: 429,377,157 bytes, ARM64-only, device copy SHA-256 verified.
Exact hash and acceptance scope: Pixel results.
Raw evidence includes `shell-device-fix-build.log`, `shell-once-startup-build.log`,
the earlier crash logs, UI XML checkpoints and screenshots under workspace evidence.
The same updated APK is in `/sdcard/Download/Electromux2-WebViewReference-arm64.apk`.
Current patch total: 389. This is basic reference-host acceptance; full lifecycle,
renderer recovery, performance and Electron/Node integration remain pending.

## DOM storage and GPU follow-up (2026-11-07)

Enabled `AwSettings.setDomStorageEnabled(true)` through
`fix_enable_dom_storage_in_webview_reference_shell.patch` (390 total patches).
The prior page observed null localStorage; updated APK built/installed and live
CDP verification found a Storage object, callable getItem and no prior null error.
User confirmed the app works. No app source or stored data was changed by the probe.

Live GPU diagnostics confirm GPU compositing, rasterization, accelerated canvas
and WebGL enabled on Mali-G715 through ANGLE/OpenGL ES, with GaneshGL. Chromium
Vulkan is off; Android UI reports Skia Vulkan, which is a separate pipeline.
See GPU evidence. Android gfxinfo showed cumulative
680 frames/308 janky, median frame28ms versus median GPU4ms; these are uncontrolled
UI counters, not a page benchmark or proof of the bottleneck. GPU enablement
alone does not establish smooth performance.

## Assertion-free scrolling checkpoint (2026-11-08)

The optimized reference build still inherited development assertions. During a
manual scroll, the symbolized native CPU profile attributed 31.89% inclusive
sample weight to Blink's `AssertLayoutTreeUpdated`; nested checks overlap.
32.09% of callchains were incomplete, so this is diagnostic evidence rather than
a complete CPU accounting. The helper and per-style-update call are guarded by
`DCHECK_IS_ON()`. GPU compositing was already enabled.

Reference GN args now explicitly disable `dcheck_always_on`,
`enable_expensive_dchecks`, and `enable_java_asserts`. GN generation and all
43,874 rebuild actions completed successfully at `-j7`. The ARM64-only APK is
308,484,313 bytes, compared with 429,377,149 bytes for the preceding assertion-on
APK. User confirms the scrolling regression is fixed on the Pixel; no matched
post-fix timing or complete lifecycle result is claimed. See
evidence.

Raw profiles, effective args and build log reside outside Git in workspace
`evidence/perf/`. The assertion-on APK, symbols and hash manifest are retained
under `assertions-on-baseline/`. Keep assertions disabled in performance
comparisons; retain Android static analysis. This remains a reference WebView
host, without Electron or Node integration.
