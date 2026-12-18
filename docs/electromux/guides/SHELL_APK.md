# Bring your Electron app

If you already have an Electron app, start here. The shell APK supplies Android’s Activity, Chromium, Node, and Electron. You supply the app directory. Your first successful launch should look pleasantly ordinary: your main script creates a BrowserWindow and your page appears.

## Get the shell onto your phone

The current development route uses the ARM64 Termux shared-UID shell. If you have a matching signed shell APK, skip straight to installation. To build one yourself, follow the runtime build commands in the [repository README](../../../README.md#build-and-run-an-app). The output is `out/AndroidNodeProbe/apks/ElectromuxTermux.apk`. Use that file as the input to the [Termux signing procedure](../TERMUX_HOST.md#build-and-sign). The shell and the installed copy of Termux need matching signing certificates to share the app directory.

From your development machine with the device connected to ADB:

```sh
adb install --no-incremental -r ElectromuxTermux-signed.apk
adb shell pm path org.electromux.termux
```

The second command should print the installed package path. This gives you one reusable development APK. The planned shell packaging workflow will also produce a dedicated APK containing the Electron app you supply. Today the steps below stage the app separately. For a consumer with its own Android identity, see [Using the AAR](AAR.md).

## Pack a tiny app

An existing app needs its package.json, compiled main entry, renderer assets, preloads, and production dependencies. If you want a smoke test first, put these three files together in an empty directory.

**package.json**

```json
{"name":"hello-electromux","version":"1.0.0","main":"main.cjs"}
```

**main.cjs**

```js
const { app, BrowserWindow } = require('electron');
const path = require('node:path');

let mainWindow;
app.whenReady().then(async () => {
  mainWindow = new BrowserWindow({ title: 'Hello from Android' });
  await mainWindow.loadFile(path.join(__dirname, 'index.html'));
});
```

**index.html**

```html
<!doctype html>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>Hello from Android</title>
<h1>Hello from Android</h1>
```

From the app directory on your development machine, copy it into your Termux home. Set `TERMUX_SSH` to your own SSH destination. If your SSH server uses a custom port, configure a host alias or add `-p PORT` to the SSH command.

```sh
tar -cf - . | ssh "$TERMUX_SSH" 'mkdir "$HOME/electromux-first-app" && tar -xf - -C "$HOME/electromux-first-app"'
```

## Give it a window

Stop the current host from the development machine with `adb shell am force-stop org.electromux.termux`. Then run the following **inside Termux**. This sequence keeps any existing app beside the new one under a timestamped backup name.

```sh
(
  set -eu
  resources=/data/data/org.electromux.termux/files/node-runtime/resources
  mkdir -p "$resources"
  stage=$(mktemp -d "$resources/app-stage.XXXXXX")
  cp -R "$HOME/electromux-first-app/." "$stage/"
  test -f "$stage/package.json"
  if [ -e "$resources/app" ]; then
    backup="$resources/app-before-$(date +%Y%m%d-%H%M%S)"
    test ! -e "$backup"
    mv "$resources/app" "$backup"
    echo "Previous app saved at $backup"
  fi
  mv "$stage" "$resources/app"
)
```

From your development machine, launch the host:

```sh
adb shell am start -W -n org.electromux.termux/org.electromux.host.HostActivity
```

Look for **Hello from Android** in an application window. To try another JS change, stop the host, update the staged app, and launch it again. If your window never appears, check that the package’s `main` path exists in the staged directory and inspect startup errors with `adb logcat`. JavaScript-only dependencies travel with the package. Native addons need a compatible Android ARM64 build. [App loading](../ANDROID_BOOTSTRAP.md) · [Node on Android](../NODE_ANDROID.md)

Next, give your app a second window or a native picker in [Working with windows](WINDOWS.md).
