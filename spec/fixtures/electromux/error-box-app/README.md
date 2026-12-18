# Error-box API acceptance

Ordinary Electron fixture. Adapts upstream native argument validation, then calls
showErrorBox at module evaluation before app.ready. Verify the early title/body
in stderr (and Android logcat); no early GUI is expected under the approved
Android fallback policy. Two ready-state error boxes follow: Unicode/multiline
and empty content. The user dismisses each. Return type, blocking behavior,
libuv resumption and retained window/contents/frame/DOM are asserted.

The external harness must restore the original app package after completion.
No native results or touches are injected. No-Activity fallback, presentation
failure and early uncaught-exception integration require separate checks.
