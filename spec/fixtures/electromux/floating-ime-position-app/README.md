# Floating window keyboard position

Stage the package in the disposable Android consumer on a portrait phone. It places a 300 × 250 DIP floating window at (40, 825) where space permits. The file `ime-position.json` in the app's userData directory reports the current Electron outer bounds.

1. Record the starting bounds. Tap the input to show the keyboard. Verify the keyboard moves the window upward, then dismiss it with Back and compare all four bounds with the starting values.
2. Open the keyboard again. Drag the title to a new visible position. Record those bounds while the keyboard is still open. Dismiss it and compare with the dragged bounds.
