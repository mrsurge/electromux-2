# Live windows across Android configuration recreation

Managed windows now retain their existing AW document through a configuration
change that recreates HostActivity. The host adopts the live contents into fresh
Java containers and rebuilds the Android Dialogs. Electron window/WebContents
identity, the renderer context, DOM and pending IPC remain alive.
Acceptance.

## Lifecycle and ownership

HostActivity passes isChangingConfigurations to WindowSurfaceManager.detach.
On a configuration recreation, the manager pauses managed surfaces, dismisses
their Dialogs with destruction listeners disconnected, and detaches their views.
Children are detached before parents. The native isManaged query requires a live
NativeWindow; raw diagnostic surfaces are destroyed rather than retained.

Each live AwContents is first adopted into a detached application-context
ChromiumView. This releases the old Activity-owned container/window association
without destroying the document. When the replacement Activity attaches, the
same AwContents is adopted into a fresh Activity-context ChromiumView and a new
Dialog is created with the stored owner, modal, size, placement and animation
configuration. No navigation, preload startup, Electron JS initialization or
native WebContents replacement is performed.

AwContents.adopt is an existing pinned Chromium API. It requires both old and
new containers to be detached, updates context-dependent settings and native
WindowAndroid, switches the internal view delegate and rebinds container
observers. AW caches WindowAndroid by Context identity, so merely changing a
MutableContextWrapper's base is insufficient. Fresh context/container identities
are used instead. ChromiumView.adoptContentsFrom transfers its AW reference only
after adoption succeeds; the previous container relinquishes that reference.

The managed AW client callback follows AW identity rather than a captured Java
view. A later renderer exit therefore reaches the current surface after adoption;
callbacks from old, destroyed contents cannot recover a newer generation. If a
renderer exits while no Activity is available, the surface records it and performs
the existing renderer-loss replacement after reattachment.

The manager keeps insertion order for parent-before-child reconstruction and
records show order for restoring visible Dialogs on resume. Hidden surfaces stay
hidden; document loads can continue without an attached Dialog, and existing
windows can still be hidden or closed. New surface creation and show require a
ready Activity. Rebuilding a Dialog does not emit Electron show/hide/closed events.
Callbacks from a superseded Activity are ignored by identity. If a new Activity
attaches before its predecessor is destroyed, that transfer still checks the
predecessor's isChangingConfigurations; a normal clear-top replacement closes
windows rather than retaining them.

A normal Activity finish still destroys managed windows. Retention does not turn
finish, force-stop or process death into configuration recreation. Renderer-loss
recovery remains a separate path that replaces AW contents and allows app code
to reload; this path preserves those contents and the live JavaScript document.

## Acceptance

The ordinary activity-retention-app creates a visible owner, visible modal child
and hidden window. An external ADB/SSH driver changes night mode and restores its
original value, producing two genuine configuration recreations. Each cycle must
produce a new root ownership surface generation in the same browser process.

After both cycles the fixture checks unchanged native/JS window and contents
lookups, Session and parent, exact RFH tokens, preload instance nonce, JavaScript
heap marker, input value, history URL/title entries and logical visibility. Invoke
requests and the executeJavaScript calls awaiting them remain pending across
recreation and resolve afterward. No extra page load, renderer-gone, close or
show/hide events are allowed. The hidden window is then shown/hidden successfully,
and all three windows close with exactly one closed/destroyed event each.

Android screenshots show the retained child above its owner and the root page,
including the retained input value. Stock Electron45.2.3 passes the same fixture's
public API and pending-IPC checks; that desktop run does not emulate an Android
Activity. A separate renderer-recovery fixture is first retained through two
configuration recreations and then deliberately crashes its renderer. Original
crash events, immediate handler reload, history/identity/IPC and normal closure
must still pass, verifying callbacks after adoption.

The runner stores evidence outside the repo and restores the original night-mode
setting. Fixtures are staged beside the original bootstrap through Termux SSH;
exact source/entry bytes are checked before cleanup, original manifest bytes are
restored and original main is untouched. No automated touch/scroll input is used.

## Remaining scope

This establishes configuration recreation with the current ported window subset,
not process-death restoration, saved DOM recovery after a renderer crash, or
exhaustive native-resource/Activity-reference reclamation. Background process
eviction, allocation/attach failures, system picker/fullscreen/IME integrations,
and renderer loss precisely inside the detached gap need further qualification.
The existing host draw_fn ContextManager allocates its native manager without
an explicit disposal JNI; manager reclamation is not established by this gate.
The tested root page is recreated normally; only managed windows retain their
documents. Terminal Activity replacement still closes them by design.

The next presentation slice can now map presentationHints onto stable native
windows: role/placement, explicit pop-up-from-bottom transitions, reusable hidden
surfaces, cancellation/stale animation handling and disabled system animations.
No public presentationHints parsing or new animation policy is implemented here.
