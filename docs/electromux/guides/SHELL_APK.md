# Bring your Electron app

Write your app in JavaScript, HTML, and CSS. Use the prebuilt Electromux
shell to turn it into an installable Android APK with a few command-line
tools. You don't need to write Java or Kotlin, run Gradle, or rebuild Chromium.

## Get your tools together

Download the **empty shell APK**, `electromux-shell-arm64-0.1.0-alpha.1.apk`,
from the [Electromux release](https://github.com/mrsurge/electromux-2/releases/tag/electromux-v0.1.0-alpha.1).
The shell targets ARM64 devices running Android 10 or newer. It has its own
app data and works independently of Termux.

On your development machine, you'll need Node.js 22.12 or newer, npm, a JDK
for `keytool` and `apksigner`, Android SDK Build Tools 37.0.0, and Python 3.
Use `adb` from Android SDK Platform Tools to install over USB or wireless debugging.
The commands below use a POSIX-style shell.

## Open your first window

Put these three files in a directory named `app`. Keep the downloaded APK
beside that directory.

**`app/package.json`**

```json
{
  "name": "hello-electromux",
  "version": "1.0.0",
  "main": "main.cjs"
}
```

**`app/main.cjs`**

```js
const { app, BrowserWindow } = require('electron');
const { readFile } = require('node:fs/promises');
const path = require('node:path');

let mainWindow;

app.whenReady().then(async () => {
  mainWindow = new BrowserWindow({ title: 'Hello from Android' });
  const html = await readFile(path.join(__dirname, 'index.html'), 'utf8');
  await mainWindow.loadURL('data:text/html;charset=utf-8,' + encodeURIComponent(html));
});
```

**`app/index.html`**

```html
<!doctype html>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>Hello from Android</title>
<h1>Hello from Android</h1>
```

For an existing app, put its compiled main entry, preloads, renderer files,
and JavaScript production dependencies in `app/`. The archive root must
contain `package.json`. Electromux supplies Electron itself. Native Node addons
need a compatible Android ARM64 build and additional packaging.

The starter reads the HTML through Node's ASAR support and gives Chromium a
self-contained page. Chromium's `file://` loader in this shell does not read
renderer files directly from inside `app.asar`. Inline your renderer JavaScript
and CSS for this starter, or use the [app scheme guide](../ANDROID_APP_SCHEMES.md)
for a multi-file renderer with host-side scheme configuration. A `data:`
document has an opaque origin, so apps
that depend on origin-scoped storage should use a stable app URL.

## Turn it into an APK

Set `ANDROID_HOME` to your SDK directory. From the directory that contains
`app/` and the downloaded APK, run:

```sh
set -eu
tools="$ANDROID_HOME/build-tools/37.0.0"
shell="$PWD/electromux-shell-arm64-0.1.0-alpha.1.apk"
work=$(mktemp -d)
mkdir "$work/assets"

npx --yes --package @electron/asar@4.0.1 asar pack app "$work/assets/app.asar"
cp "$shell" "$work/unpacked.apk"
python3 - "$work" <<'PYZIP'
import sys
from pathlib import Path
from zipfile import ZIP_STORED, ZipFile

work = Path(sys.argv[1])
with ZipFile(work / "unpacked.apk", "a") as apk:
    apk.write(work / "assets/app.asar", "assets/app.asar", compress_type=ZIP_STORED)
PYZIP
"$tools/zipalign" -P 16 -f 4 "$work/unpacked.apk" "$work/aligned.apk"
```

Create a signing key once. `keytool` will prompt for a password and certificate
details. Save this keystore somewhere safe and reuse it for later builds of your app.

```sh
keytool -genkeypair -keystore my-app.p12 -storetype PKCS12 \
  -alias my-app -keyalg RSA -keysize 2048 -validity 10000
```

Sign after alignment, then verify the result:

```sh
"$tools/apksigner" sign --ks my-app.p12 --ks-key-alias my-app \
  --out hello-electromux.apk "$work/aligned.apk"
"$tools/apksigner" verify --verbose hello-electromux.apk
"$tools/zipalign" -c -P 16 4 hello-electromux.apk
```

## Install and iterate

```sh
adb install --no-incremental hello-electromux.apk
adb shell am start -W -n org.electromux.shell/org.electromux.consumer.Launcher
```

Look for **Hello from Android** in the window. The shell copies the packaged
archive into private app storage on first launch. An in-place APK update
preserves that copy, so rebuilding the APK alone won't update the staged
JavaScript on an existing installation.

For a disposable test install, rebuild and sign with the same key, then
install with `adb install --no-incremental -r hello-electromux.apk`. If you
want to test a fresh seed, `adb shell pm clear org.electromux.shell` erases
**all data for that package**, including its staged app, preferences, and
browser storage. Use it only on a test install whose data you can discard.
Then launch again.

Every APK repacked this way keeps the shell identity `org.electromux.shell`
and its launcher label. Android permits one installed app for that package
ID per user. If an existing copy uses a different signer, use another test
profile or explicitly remove that copy when you no longer need its data.
For a distinct package ID, launcher name, icon, or Android manifest, use the
[AAR consumer guide](AAR.md).

## Keep building

Use [Working with windows](WINDOWS.md) to add a second window, menu, or picker.
The [styling guide](STYLING.md) shows how to opt into native CSS and Android
presentation hints from JavaScript. The [Termux host guide](../TERMUX_HOST.md)
covers the separate shared-UID development workflow.
