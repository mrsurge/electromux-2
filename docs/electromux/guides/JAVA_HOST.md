# Building with Java

Sometimes the thing you want to change is Android itself: the launcher entry, a native Activity, or how your app opens an Android settings screen. Start with the Java host for that work. The Electron main process can keep owning BrowserWindows, menus, and app IPC.

## Meet the host

In the current source build, Android starts the Application class from the manifest. HostActivity initializes the browser and attaches the workspace. The Termux variant selects its own Application class for the shared-UID environment. Read the manifest for the variant you intend to build; its services and process declarations are part of the runtime. [Standalone manifest](../../../shell/android/AndroidManifest.xml) · [Termux manifest](../../../shell/android/AndroidManifest-termux.xml) · [HostActivity](../../../shell/android/java/org/electromux/host/HostActivity.java)

## Open the host from Java

For a Java Activity in the same application package as the runtime, the existing host is an ordinary Android Activity. For example, a native welcome screen can open it from a button listener:

```java
import android.content.Intent;
import org.electromux.host.HostActivity;

// Inside your Activity, after you have obtained the launch button:
launchButton.setOnClickListener(view ->
        startActivity(new Intent(this, HostActivity.class)));
```

Your Activity needs its own manifest entry if Android launches it. HostActivity must also be declared. Starting HostActivity opens the configured runtime; Electron’s package loader selects the app and runs its main entry. Additional app windows can then use `new BrowserWindow()` in JavaScript. [Package loading](../ANDROID_BOOTSTRAP.md) · [Working with windows](WINDOWS.md)

## Make a change and build it

For the current GN host, place new Java sources alongside the existing host classes and list them in the `host_java` target in [shell/android/BUILD.gn](../../../shell/android/BUILD.gn). Add Android resources to its resources target and select the matching manifest. From a prepared Chromium workspace’s `src` directory, build the Termux variant:

```sh
ninja -C out/AndroidNodeProbe -j7 electron/shell/android:electromux_termux_apk
```

Use the runtime GN profile, signing instructions, and installation steps in [Bring your Electron app](SHELL_APK.md). Cold-start the app after installation and verify both sides of your change: the native Activity opens and the Electron main script still loads its first window. The local AAR prototype builds consumer-owned Activities and resources in a Gradle application module. Its device qualification is pending. [Using the AAR](AAR.md)

## Reach for an existing API first

If the app just needs to open its own Android notification settings, main can call `await shell.openExternal('electromux-settings://notifications')`. To find out whether a channel can deliver, use `await app.checkAndroidNotificationDelivery(channelId)`. For a file choice use `dialog.showOpenDialog()`; for status between windows use Electron IPC. These APIs already have Android adapters and give you a smaller Java integration to maintain. [Android capability inventory](../ANDROID_CAPABILITY_INVENTORY.md) · [Window and dialog examples](WINDOWS.md)
