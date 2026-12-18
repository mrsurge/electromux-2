# Browser dialog policy regression

Run this ordinary Electron app on stock Electron45.2.3 and the Android host.
It calls actual renderer alert/confirm and temporarily stubs the public
dialog.showMessageBox method inside the fixture to record policy/options and
return deterministic results. It checks ownership, Unicode message, boolean
results, disableDialogs and safeDialogs suppression. It does not prove native
widget appearance, physical OK/Cancel, focus restoration, or navigation lifetime.
Those use the permanent bundled demo and separate device acceptance.

Output: userData/electromux-browser-dialog-test/result.json and a console marker.
The fixture exits explicitly after completion; do not treat that as a crash.
