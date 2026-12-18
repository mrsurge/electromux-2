# Calculator in its own APK

This Gradle consumer packages Electron Calculator 1.1.4 and the Electromux presentation demo together. Switch between them with the native taskbar. The launcher uses the calculator project's icon.

## Build it

Use the [runtime AAR guide](../../../../docs/electromux/guides/AAR.md) to prepare the local Maven repository and Android build tools. Check out the calculator revision named in prepare.py and install its runtime dependencies in app/node_modules. From this fixture directory run:

```sh
python3 prepare.py "$CALCULATOR_CHECKOUT" "$CALCULATOR_PAYLOAD"
gradle assembleDebug -PelectromuxVersion=0.1.0-alpha.2 \
    -PelectromuxRepo="$LOCAL_MAVEN_REPO" -PcalculatorPayload="$CALCULATOR_PAYLOAD" \
    -PcalculatorKeystore="$CALCULATOR_KEYSTORE"
```

Use absolute paths. The signing configuration reads CALCULATOR_KEY_PASSWORD from the environment for both the PKCS12 store and its calculator key alias. Retain this dedicated key for updates.

On first launch the application extracts the bundled Electron package into its private files directory. Its wrapper loads the upstream calculator entry point and applies the demo's web theme to the bundled demo pages. The package stylesheet colors the Android window chrome and controls through the runtime's existing native style resolver. The calculator's original renderer and preload ship with the application. The debug APK includes the ARM64 runtime and runs independently of a Termux installation.

## Compare the R8 build

Use the same build command and signing key with `assembleRelease`. Package a
fresh runtime AAR with embedded consumer rules first. Gradle imports the
JNI, reflection and AndroidX Startup rules from the AAR. Android resource
shrinking is disabled for this comparison. The APK and R8 mapping are under
`build/outputs/apk/release/` and `build/outputs/mapping/release/`.

Add `-PcompressNativeLibs=true` to package the ARM64 shared library with
ZIP compression. Android extracts it during installation. Compare signed APK
sizes separately from installed disk usage.
