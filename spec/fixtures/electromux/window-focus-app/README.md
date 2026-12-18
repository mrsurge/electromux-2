# Window focus compatibility

Ordinary Electron fixture for focus(), isFocused(), getFocusedWindow() and
isDevToolsFocused(). Repeated independent-window transfers check real focus
events, globally selected editing commands, sandbox preload IPC, frame identity,
DOM retention and absence of show/hide/closed events during focus. Hidden focus
must remain a no-op; modal closure must permit owner focus again.

The native menu `_activate` diagnostic invokes the original model activation
path; no Android touches or scroll gestures are injected. Clipboard is unchanged.

Modal-owner focus is recorded on both platforms. Android asserts its existing
modal input lockout policy. Stock Electron under bare Xvfb allows the owner to
focus, so that result is not used as a portable modal-focus assertion. No desktop
window manager was installed for this comparison.

Results: userData/electromux-window-focus-test/result.json. This fixture does not
qualify hardware keyboards, IME transitions, background activation or renderer
replacement. Physical focus presentation on Android needs its own acceptance.

Android additionally requires the workspace presenter and verifies that repeated
focus transfers keep the original rendering surface (one creation, zero
destructions), as well as editor selection and renderer activation.
