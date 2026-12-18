# Synchronous dialog configuration qualification

Android fixture using ordinary Electron APIs. An external driver waits for each
fresh progress phase and a visible native dialog, then toggles system night mode.
Message/open/save must cancel with the standard synchronous result. The owner,
WebContents, frame and DOM nonce survive; renderer theme changes and libuv resumes.
The driver must restore the original theme and app package in a finally block.
This does not qualify arbitrary Activity loss, renderer death or process death.
