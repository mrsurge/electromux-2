# Synchronous file dialog contract fixture

Uses ordinary Electron APIs. Ten validation cases are adapted from the shared
open/save wrapper cases in `spec/api-dialog.spec.ts`. On Android, renderer IPC
destroys the owner while each synchronous picker is open: cancellation returns
`undefined`, the owner retires, and libuv resumes only after the sync call returns.

This does not automate native taps or prove successful selection/overwrite,
Back dismissal, or Activity configuration behavior. Those require separate
acceptance checks. No native picker result is injected or fabricated.
