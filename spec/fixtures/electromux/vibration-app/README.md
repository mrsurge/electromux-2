# Standard browser vibration fixture

Run unchanged on stock Electron 45.2.3 and Android. Uses real navigator.vibrate
through an actual BrowserWindow: activation policy, short pattern, zero and
empty cancellation returns, hidden-page rejection, show restoration, and an
unactivated child frame. executeJavaScript's standard userGesture argument
supplies activation for automated checks; no Android tap injection is used.

Results: userData/electromux-vibration-test/result.json. API success does not
establish physical vibration or hardware cancellation. The Android service probe
and manual permanent demo controls qualify those separately.
