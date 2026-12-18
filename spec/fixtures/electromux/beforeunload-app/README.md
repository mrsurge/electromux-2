# Before-unload close compatibility

Ordinary Electron fixture adapted from upstream BrowserWindow beforeunload and
WebContents will-prevent-unload tests: undefined permits close, false/empty string
veto, repeated attempts, main-process event.preventDefault overriding renderer
veto, main close cancellation before renderer dispatch, and destroy bypass.
Uses real DOM handlers and original Electron events. No Android touches injected.
Also checks that user-activated navigation veto rejects loadURL with ERR_ABORTED,
retains the original page, and permits navigation when main overrides the veto.
Subframes, app.quit and physical Android Back are separate gates.
