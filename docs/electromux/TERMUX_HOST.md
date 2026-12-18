# Termux shared-UID host

`//electron/shell/android:electromux_termux_apk` packages the same bundled engine
and host classes as M1, using a separate `org.electromux.termux` application ID
and root manifest `android:sharedUserId="com.termux"`. The standalone
`org.electromux.host` APK remains available with its original identity.

This target does not replace Termux, the system WebView, or the existing host.
Dependencies still use Electron's DEPS/gclient workflow, not Git submodules.
Node/Electron runtime integration and isolated renderer recovery are separate work.

## Electron home directory

On startup the shared-UID application supplies `HOME=/data/data/com.termux/files/home` to non-isolated processes when `HOME` is absent and the directory is writable and owned by the process UID. Node reads this through its standard `os.homedir()` implementation. Applications that follow XDG conventions can derive their configuration directory from `HOME` when `XDG_CONFIG_HOME` is unset.

## Build and sign

Use `build/args/android_host.gn` in the existing output directory:

```sh
cd workspace/src
ninja -C out/AndroidWebViewReference -j7 electron/shell/android:electromux_termux_apk
```

GN produces `out/AndroidWebViewReference/apks/ElectromuxTermux.apk`, initially
signed with Chromium's ordinary development key. It must be re-signed with a
certificate matching the device's installed Termux before installation. Keep
keys and passwords outside Git. With the Android SDK/JDK tools on PATH:

```sh
apksigner verify --print-certs installed-termux.apk
keytool -exportcert -keystore "$ELECTROMUX_KEYSTORE" \
  -alias "$ELECTROMUX_KEY_ALIAS" -storepass:env ELECTROMUX_STORE_PASSWORD \
  -file /tmp/electromux-signer.der
sha256sum /tmp/electromux-signer.der
# Require this SHA-256 to match the installed Termux signer before proceeding.
apksigner sign --ks "$ELECTROMUX_KEYSTORE" \
  --ks-key-alias "$ELECTROMUX_KEY_ALIAS" \
  --ks-pass env:ELECTROMUX_STORE_PASSWORD \
  --key-pass env:ELECTROMUX_KEY_PASSWORD \
  --out ElectromuxTermux-signed.apk \
  out/AndroidWebViewReference/apks/ElectromuxTermux.apk
apksigner verify --print-certs ElectromuxTermux-signed.apk
```

For this Pixel, the installed Termux certificate matches the published Termux
GitHub test signing key: SHA-256
`b6da01480eefd5fbf2cd3771b8d1021ec791304bdd6c4bf41d3faabad48ee5e1`.
The key was obtained outside Git from the official Termux source at commit
`8629e632fcb95da272221be327db653fb24befe9`,
[`app/testkey_untrusted.jks`](https://github.com/termux/termux-app/blob/8629e632fcb95da272221be327db653fb24befe9/app/testkey_untrusted.jks).
This does not imply compatibility with another device's Termux signing family.
Termux documents its shared UID/signature requirement in its
[upstream README](https://github.com/termux/termux-app#installation).

## Device verification

Install only the separately signed variant. Verify the *actual* assigned UID,
not merely the manifest declaration. From Termux SSH, check direct access to
`/data/data/org.electromux.termux/files`, host-created browser storage, and bounded
marker-file exchange with the host identity. Check process visibility and
`kill -0` permission without terminating the host. Shared identity does not turn
an isolated renderer into the Termux UID or bypass Android SELinux restrictions.

## Verified Pixel result (2026-11-08)

The signed variant installs and cold-launches with targetSdk37 and actual
UID10364, matching Termux. Its process has the same
`untrusted_app_27:s0:c108,c257,c512,c768` SELinux context. Over SSH, Termux can
read/write the host's private files, inspect its browser-storage directory and
pass a `kill(pid,0)` process-permission probe. A bounded marker exchange between
SSH and `adb run-as` under the host identity passed; both marker files were
removed. This does not yet prove Java-launched execution of Termux toolchains.
CDP verifies the bundled page's JavaScript, DOM storage and generated contents.

The first shared-UID APK used an in-process renderer. The subsequent recovery
build enables a separately isolated renderer and passes ADB/native crash recovery
checks while the shared-UID host stays alive. Termux directly manages the host;
the isolated renderer runs under a different UID. See
recovery evidence.
Structured evidence.
