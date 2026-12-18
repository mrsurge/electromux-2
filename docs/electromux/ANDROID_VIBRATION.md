# Android browser vibration

Implemented with bounded API, service and physical acceptance. The permanent
file:///android_asset/index.html demo has Pulse (200 ms), Pattern (three pulses),
and Stop controls. They call navigator.vibrate directly from a real click;
this is Chromium's browser API, not an Electron IPC replacement.

## Source path and integration

Pinned Blink VibrationController obtains device::mojom::VibrationManager through
RenderFrameHost's browser interface broker. DeviceService selects
VibrationManagerAndroid; its existing JNI adapter invokes Chromium's Java
VibrationManagerAndroid and Android's Vibrator. Both native and Java components
were already in the host build. Both Electromux manifests now explicitly request
android.permission.VIBRATE. Previously the Termux shared UID happened to have
that permission; the host must not rely on another installed package granting it.

Blink retains its existing activation, visibility, fenced-frame, pattern
normalization and lifecycle rules. The Java adapter retains system silent-mode
handling and its duration bounds. No second JS engine, JavaScript shim, new public
API or alternative native vibration service is introduced.

## Cancellation gap

The pinned VibrationManagerImpl::Cancel acknowledges Mojo and records a test flag,
but does not invoke PlatformCancel. The Pixel baseline confirmed that
navigator.vibrate(0) returned true while Android still showed the original
four-second vibration active 700 ms after the request (cancel issued at 150 ms).

The Electron-owned Chromium patch adds an Android Cancel override that invokes
PlatformCancel before delegating to the original acknowledgement. Non-Android
implementations are unchanged. The exported patch replays byte-identically;
upstream repository pins remain unchanged.

## Evidence and limits

The ordinary vibration-app fixture passes stock Electron's API checks:
activation, pattern acceptance, zero/empty cancellation return values, hidden-page
rejection/show restoration, and unactivated child-frame rejection. This does not
prove actuator output. Android service evidence and physical demo acceptance are
separate gates; a true API result alone is not proof of vibration.

The identical five API groups pass on Android. The final service probe records
the four-second vibration cancelled_by_user after 148 ms, with no active
Electromux vibration at the later snapshot. The baseline ran for 4081 ms.
The user physically confirmed Pulse, Pattern and Stop interruption on the
permanent demo. Native-menu and browser-dialog regression suites pass. Normal
app staging is restored, with no remaining test forwards.

Build record and
runtime/service/physical evidence.

Standalone
manifest permission is declared but a standalone install has not been qualified.
Absent hardware, simultaneous-window arbitration, renderer-loss cancellation,
Activity replacement/backgrounding and exhaustive frame/origin behavior remain
separate qualification work.
