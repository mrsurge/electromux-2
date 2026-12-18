#!/system/bin/sh
# Run under adb shell on a development device with the writable demo installed.
set -eu
pkg=org.electromux.termux
dir=files/node-runtime/resources/app
appfile() { run-as "$pkg" "$@"; }
active() { appfile cmp -s "$dir/android-demo-launcher.sh" "$dir/.theme-launcher-ready"; }
appfile cp "$dir/android-demo-launcher.sh" "$dir/.theme-launcher-ready"
while active; do
  if appfile test -f "$dir/.restart-theme-demo"; then
    appfile rm "$dir/.restart-theme-demo"
    am force-stop "$pkg"
    am start -n "$pkg/org.electromux.host.HostActivity"
  fi
  sleep 1
done
