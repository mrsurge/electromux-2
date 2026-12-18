# Android Back beforeunload acceptance

Run under the real Electron application host. Press system Back once: the
renderer veto must retain the window and enable the page button. Click
**Allow next Back to close**, then press system Back again. The main-process
`will-prevent-unload` handler permits this second close using `preventDefault()`.

The button uses genuine preload/renderer IPC with sender/frame validation.
Results are written to `userData/electromux-beforeunload-back-test/result.json`.
No synthetic Android input is used. This fixture requires physical acceptance;
the separate beforeunload-app fixture tests programmatic close and destroy.
