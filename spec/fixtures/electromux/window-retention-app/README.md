# Android window retention qualification

Stage this fixture through the existing guarded app-entry workflow. It creates independent filled and floating Electron windows and preserves references to their WebContents and main frames. It writes `electromux-window-retention-test/result.json` under `app.getPath('userData')` after initialization and every command.

Write an atomic `command.json` beside that result, using a fresh token per command:

```json
{"token":"unique-request","action":"capture","label":"before-recreation"}
```

Supported actions: `capture`, `minimize`, `restore`, `fill`, `float`, `focus-filled`, `focus-floating`, `finish`. The result acknowledges each token. `finish` closes fixture windows and removes its IPC handler. A 20-minute timeout also ends the fixture. Check `success` and absence of `error` in the final result.

For the bounded device qualification:

1. Capture floating geometry and ordering. Change system night mode to force configuration recreation, then capture again.
2. Minimize the floating window, recreate, capture its minimized state, then restore and compare geometry.
3. Focus the filled window, recreate, and compare active state and ordering.
4. Have the user physically tile the floating window into the lower half. Capture it, recreate in both themes, and compare tile state/bounds. Repeat minimize/recreate/restore while tiled.
5. Have the user open the text field's keyboard without editing the retained text. Capture state and Android IME visibility, then have the user dismiss it and compare restored tile bounds.
6. Have the user drag the tile away, confirming restored floating size. Repeat keyboard open/close; floating position may remain clamped after the keyboard disappears.
7. Send `finish`, save the final result, and use guarded cleanup to restore the original application package and permanent demo. Restore the original system night mode.

Every snapshot asserts the same WebContents wrapper, main-frame wrapper, document nonce, Unicode text and real preload/IPC response. External comparisons must assert bounds, tile, minimized and ordering state for the relevant phases; snapshots alone are not acceptance. Hidden windows may have zero DOM dimensions after recreation, so compare their geometry after restore. Physical gestures must be user-driven under this repository's device-testing policy.

This qualifies configuration replacement, not terminal Activity destruction, process death, arbitrary background lifetime or M4L runtime retention.
