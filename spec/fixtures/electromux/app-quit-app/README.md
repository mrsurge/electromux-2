# App quit lifecycle fixture

Run unchanged on stock Electron 45.2.3 and the Android host. Covers before-quit
cancellation, simultaneous main close and renderer beforeunload vetoes, repeated
quit attempts, will-quit cancellation after windows close, normal last-window
closure with a user handler, no-window cancellation, and final multi-window quit.
The app writes synchronous evidence from quit, then the external runner verifies
that the process exits naturally and Android no longer resumes HostActivity.

On Android only, setup waits for the reference host's bundled owner before
replacing it with the fixture windows. This is test orchestration; lifecycle
operations and assertions use ordinary Electron APIs. No Android input injection.

The sibling app-quit-default-app deliberately installs no window-all-closed
listener, checking Electron's original default handler. These fixtures supplement
upstream api-app.spec.ts window-all-closed cases and the beforeunload fixtures;
they do not constitute execution of the entire upstream test suite.
