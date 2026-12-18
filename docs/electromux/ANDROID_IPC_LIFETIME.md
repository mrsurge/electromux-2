# Pending IPC across document and window teardown

The unchanged `spec/fixtures/electromux/ipc-lifetime-app` now passes on official
Electron 45.2.3 Linux and the installed Android ARM64 host. This is an acceptance
test of the existing runtime; no native source, dependency patch or APK changed.
Recorded results.

## What the fixture establishes

Two real BrowserWindows use sandboxed, isolated preloads and contextBridge. Main
holds two ipcRenderer.invoke handlers open while one window navigates, first from
a file to HTTP and then to the same HTTP URL. Main resolves one old handler and
rejects the other only after the old document has gone away. A second window
remains alive as a control.

The replaced document's pending executeJavaScript call, which was awaiting the
invoke result, rejects on teardown. Late handler results do not settle requests
in the new preload context. Fresh browser messages and renderer invokes still
work after each navigation. Android reuses its RFH token for the same-origin
navigation while creating a new preload context; stock desktop replaces its RFH.
Both cases pass the same assertions.

The fixture repeats the pending-reply scenario during window destruction, then
creates a replacement BrowserWindow. A retained destroyed frame reports itself
destroyed and warns on send. A retained event.reply after destruction is a no-op
on both runtimes. Neither stale operation reaches the replacement or the peer.
The peer's context and message state remain unchanged, and no unhandled rejection
is observed in the browser process.

This does not cancel application work in ipcMain.handle. Its handler promise
continues until application code settles it. The test verifies safe handling of
its late reply, not a new cancellation API or a guarantee that the destroyed
renderer can observe its invoke promise rejecting.

The relevant original implementations remain IPCRenderFrame's context-release
remote reset, browser ReplyChannel/IPC dispatch, WebFrameMain disposal and the
ElectronFrame script callback/drop handling. The test exercises public APIs and
does not replace or mock these transports.

## Running and deployment

Run the ordinary app with official Electron, setting ELECTROMUX_EVIDENCE_DIR to
an external directory and ELECTROMUX_LIFETIME_EXIT=1 for an automated desktop run.
On a headless Linux host, the accepted invocation used:

```sh
ELECTROMUX_EVIDENCE_DIR=/absolute/evidence/path \
ELECTROMUX_LIFETIME_EXIT=1 xvfb-run -a /path/to/electron --no-sandbox \
  spec/fixtures/electromux/ipc-lifetime-app
```

For Android, the exact same four fixture files were deployed through Termux SSH
beside the original bootstrap app. A temporary entry required the original main
and the fixture main. The manifest was restored byte-for-byte and only the exact
owned staged files were removed after comparing their contents. Original main
was never edited. The external staging helper is workspace
evidence/m2/ipc-lifetime-app-stage.py; deployment infrastructure is not a product
dependency. The report appears under userData/electromux-ipc-lifetime-test.

All windows are deliberately hidden and destroyed by the test. It requires no
touch input, UI interaction, APK installation or native build. Expected late
handler rejections and the disposed-frame warning appear in the desktop log.

## Remaining coverage and next boundary

This gate does not establish managed-window recovery after renderer loss,
Activity recreation with live managed windows, app quit/beforeunload ordering,
worker/subframe IPC, exhaustive GC/native resource reclamation or safety of
retained renderer functions called after context release. It also does not
establish document-scoped delivery for delayed event.reply after navigation;
that API addresses a frame, not an application request ID.

At this lifetime checkpoint, root recovery and managed-window recovery were
separate: HostActivity recreated itself while WindowSurfaceManager destroyed its
managed surfaces. The subsequent [renderer-loss gate](ANDROID_WINDOW_RECOVERY.md)
now preserves Electron window/contents identity while replacing AW contents and
keeps root recovery in the same Activity. Configuration Activity recreation
subsequently passes the [live-document retention gate](ANDROID_ACTIVITY_RETENTION.md),
including pending invoke and awaiting script calls.
