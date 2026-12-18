# TE2 Android release candidate

Build from the unified TE2 Electron client and the ARM64 Electromux runtime AAR. The release candidate replaces TE2 Termux (`com.termux.extensions.te2termux`), with its existing Termux signer and shared UID. Use a separate development package for qualification until an explicitly authorized in-place upgrade. Compare the installed package, signing certificate, shared UID, version code, private data paths and retained settings against the shipping APK before the upgrade test.

## Starting the shared-UID consumer

Initialize the Termux environment before starting the host. Follow the UID, access and existing-environment checks in `TermuxHostApplication.attachBaseContext` when the consumer supplies its own Application class for staging assets. The standalone bootstrap left TE2 trying to create `/data/.config`. The corrected qualification APK ran the original desktop client from its packaged ASAR, connected to a live framework and retained the same Terminal document through a detach and reattach. Pixel acceptance

## Getting the editing menus right

Qualify an editable field in the shell, a frameless settings or input dialog, a detached extension, and an iframe in a tiled extension. Select text and open Chromium’s Android floating toolbar under TE2’s mobile policy. Verify the originating document receives the command, the popup clears the selection handles, and the terminal retains its gesture. Include a reattach round trip and a read-only selection. Qualify asynchronous Electron editing menus separately in a window that registers its own listener. Renderer IPC retains its own frame authorization.

## Bringing Android settings across

The earlier client stores its settings UX in `desktop_client/android_shell/electromux-settings.js`. Its native installer and local-framework adapters live in `desktop_client/electromux/`. Implement the mobile controls in the maintained `desktop_client/electron` client. Derive a capability map in Electron main from Android platform plus available Electromux methods, then expose that map to the trusted shell. A store or browser UA change must not enable privileged commands. Keep desktop settings and ordinary browser clients working.

* Expose notification delivery, permission and battery-exemption status, and scoped storage access where needed. Link to the relevant Android settings activities and refresh on return.
* Restore the keep-alive preference and connect session start, optional CPU wake lock, release and notification-stop callbacks to the actual Android session service. Report Wi-Fi lock state only if the runtime supports and measures it.
* Bring the earlier Termux installer's discovery, explicit install, progress, cancellation and retry UX into the shared client. Run it under the Termux UID. Verify a clean install, an existing framework, a failed download and a restart. Preserve existing framework configuration.
  The maintainer verified the editable Termux install on the Pixel.
* Keep the existing DevTools button. On mobile offer a full Chromium inspector for a selected CDP target and a bundled Eruda console for the current page. Eruda initializes inside the inspected page. Full DevTools requires a frontend attached to the intended CDP target. The host currently enables its socket for debuggable APKs; a deliberate opt-in on a release build, target selection, disable/revoke, and remote exposure need qualification. Keep the legacy IME workaround and Run Profile debugging toggles out of the migration.

## Producing the release artifacts

Qualify the TE2 shell custom scheme, local framework startup/upgrade, extension views, child-window menus, permissions, keep-alive, debugging and desktop regressions. Publish the TE2 APK on the TE2 GitHub release only after extensive qualification and the maintainer-selected next major TE2 tag. Publish the standalone Electromux shell separately with its Frost and Slate demo and embedded little-to-no-Java guide. [Standalone shell release checks](PLAN.md#standalone-shell-release-demo). Keep the calculator as the standalone AAR test fixture. Publication requires separate authorization.

### Detached Chromium inspector qualification

The release-mode Pixel fixture opened the bundled Chromium inspector on a
BrowserWindow and on a WebContentsView moved to a detached extension window.
The frontend evaluated the two distinct document titles and returned 80,000
Unicode characters over its in-process CDP connection. Repeated open reused
the frontend. Closing from the target, closing the inspector window, and
closing the inspected extension cleared the corresponding session.
See the [fixture](../../spec/fixtures/electromux/devtools-app/main.cjs) and
[asset packaging instructions](guides/AAR.md#including-chromium-developer-tools).
The TE2 detached header uses the same toggle helper as the main header.
Eruda and external CDP opt-in/revocation remain separate release items.
