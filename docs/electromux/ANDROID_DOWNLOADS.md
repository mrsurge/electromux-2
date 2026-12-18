# Downloading files on Android

A download link in a managed Electron page can save a file in Android’s
Downloads collection. Chromium performs the transfer with the originating
session. The default path uses Android MediaStore, which chooses the final
display name when another file has the same name.

For visible progress, enable notifications for the application and the
**Downloads** channel (`electromux.downloads`). The host does not prompt for
permission during a download. With notifications disabled, the file still
downloads. Android shows bytes received and a percentage when the size is
known, or an indeterminate bar otherwise. Cancellation removes the progress
notification. Completion and interruption replace it with a status message.

## Taking control from Electron

Register the handler before starting navigation or calling `downloadURL`.
The following example only handles requests from the specified window.

```js
const contents = win.webContents;
contents.session.on('will-download', (event, item, sender) => {
  if (sender !== contents) return;
  item.on('updated', (_, state) => {
    console.log(state, item.getReceivedBytes(), item.getTotalBytes());
  });
  item.once('done', (_, state) => console.log(item.getFilename(), state));
});
contents.downloadURL('https://example.org/report.pdf');
```

- Call `event.preventDefault()` synchronously to reject a transfer. The server
  may already have received the request when Chromium recognizes a download.
- Call `item.setSavePath(absolutePath)` synchronously for an app-managed file.
  Use a writable location and choose the filename deliberately. A caller-supplied
  target can overwrite an existing file. A configured `session.setDownloadPath`
  directory uses Chromium’s filename reservation and collision handling.
- Explicit destinations take over UI policy too. The automatic notification is
  for the default public collection. A MediaStore destination is not guaranteed
  to have a Node filesystem path.
- Use `pause()`, `resume()`, `isPaused()`, `canResume()` and `cancel()` on the
  live item. Track received bytes during updates. Cancellation can reset the
  counter.

The host uses Chromium's download manager and Electron's DownloadItem. The
transfer depends on the app process. Process-death recovery, notification
actions, custom save-dialog options, and interrupted transfer resumption
across launches remain unqualified. Raw WebView surfaces and transient
requests are excluded. Use a session policy to reject unwanted downloads
when loading untrusted content.

## Checking the behavior

[The fixture](../../spec/fixtures/electromux/download-app/main.cjs) runs a
loopback server with a fresh filename per run. It checks the sender, cookies,
custom headers, byte delivery to a private path, pause/resume, explicit
cancellation, prevention, an unknown-length transfer cancelled in flight,
and a plain download link. The final Android case leaves a 256 KiB file in
Downloads for independent verification. Match its UUID to the fixture log
before removing it. Its SHA-256 is
`97a2fc5541dcc9c06b99b2a84c34961fa0c3af20dba3968df2f96a56c6bc00c9`.

Build the fixture as the consumer’s `app.asar`. The test logs to
`download-test.jsonl` in the test app’s user data directory. Use a separate
test application ID. Check Android’s notification records during the
transfer and verify cancellation, progress and final state. Repeat with
notification permission denied. For the stock desktop comparison, the
fixture saves to a private target and exits once checks finish.
