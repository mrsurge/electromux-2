# Android app.quit lifecycle

Implemented and device-qualified. Stock Electron 45.2.3 and the Pixel pass both
the cancellation/multi-window and default-last-window fixtures with identical
event sequences.

## Contract and ownership

The Android App binding exposes the real Browser::Quit. Quit, HandleBeforeQuit,
NotifyAndShutdown, OnWindowCloseCancelled, and OnWindowAllClosed are shared
upstream bodies in browser_lifecycle_common.cc. Desktop shutdown is unchanged.
The Android Browser singleton now observes the original WindowList.

before-quit is cancellable before any windows close. Each window uses normal
close and renderer beforeunload; a veto cancels the quit attempt. Once all
windows close, will-quit can cancel shutdown. Quitting suppresses
window-all-closed; ordinary last-window closure emits it. Electron's existing
browser_init listener quits by default when no application listener handles
window-all-closed. No replacement JS API or additional event loop is involved.

AW destruction enters the original application V8 context with NodeEntryScope
before notifying App observers. Accepted shutdown emits quit with zero, requests
HostActivity.finishAndRemoveTask, then posts process termination after the current
AW destruction callback returns. A cancelled quit never finishes the Activity.
The existing app.exit immediate-exit path is unchanged in this slice.

This is application-requested shutdown, separate from the later surviving-process
Activity detach/reattach work. It does not establish Node exit-hook draining,
session flush guarantees, background-service policy or process-death recovery.

## Qualification

[Lifecycle fixture](../../spec/fixtures/electromux/app-quit-app/README.md) and
[default fixture](../../spec/fixtures/electromux/app-quit-default-app/README.md)
use ordinary Electron calls and real renderer beforeunload. The external Android
runner checks process exit and foreground Activity state before any cleanup.
Both Android runs exited naturally and returned to the launcher before staging
cleanup. No synthetic taps/Back gestures are used. Regression results are recorded
in the runtime evidence; the
build record identifies the installed APK.

Normal last-window closure now reaches Electron's original default quit handler.
An application that wants to remain running without windows must handle
window-all-closed, as on stock Electron. Earlier same-process warm-reopen evidence
predates this observer-registration fix and does not override that API contract.

No new manual interaction is required for these automated API/event tests.
Reentrant app.quit from before-quit, window creation during shutdown, process exit
hooks, and shutdown while a synchronous native dialog is pending remain outside
this bounded qualification.
