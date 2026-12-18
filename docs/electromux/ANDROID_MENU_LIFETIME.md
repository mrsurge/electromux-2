# Android menu lifetime qualification

On the installed menu-navigation APK (source checkpoint 5bda9882ab), the actual
Electron Menu/BrowserWindow fixture passed six bounded checks:

- Disabling an item retires its popup.
- Explicit close completes once, including a repeated close request.
- Replacing a popup completes the old callback; closing the old Menu does not
  close the replacement.
- Night-mode Activity recreation retires the open popup with one completion.
- Deliberate chrome://crash renderer loss, followed by reload, preserves bounded
  menu completion without firing a command.
- Owner destruction completes the popup once without firing a command.

Recorded result.
The normal demo package was restored after staging; night mode restored to yes.
No product source changes or rebuild were needed. Tests inject no touches.
The initial fixture attempted an unavailable forcefullyCrashRenderer method;
that harness error was corrected to the Chromium crash URL before qualification.

The fixture is spec/fixtures/electromux/menu-lifetime-app. Stage using the existing
guarded menu-navigation staging workflow with menu-lifetime names. The Activity
case writes activity-ready in its userData/electromux-menu-lifetime-test directory;
the harness changes night mode and writes activity-done within eight seconds.
Remove those marker files before rerunning. Renderer loss is deliberate and can
interrupt other windows sharing the renderer.

Limits: no direct replay of a retired JNI selection token, queued-input race
proof, nested-popup Activity matrix, focus-return matrix, process death, or
exhaustive resource qualification. These results qualify retirement and callback
behavior, not every possible stale-action race. Hardware keyboard/accessibility
and remaining menu-role coverage stay separate.
