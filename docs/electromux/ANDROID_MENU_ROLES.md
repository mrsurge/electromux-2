# Standard menu role audit

The shared menu-roles-app fixture records all 42 original MenuItem role defaults
and exercises explicit-owner reload/force reload, cancellable close and isolation,
and parentless quit cancellation. All five groups pass on stock Electron 45.2.3
Linux and Android. Role metadata matches except application-name-dependent
about/hide/appmenu labels. Public enabled values describe the model; native
computed availability is a separate check in menu_roles::IsEnabled.

## Implemented dispatch

Close, reload, force reload, undo, redo, cut, copy, paste, paste-and-match-style,
delete and select-all have Android dispatch. Prior editing qualification covers
copy/cut/paste/select-all/undo/redo. This slice qualifies reload/force reload and
close using original MenuItem.click with explicit owner and peer isolation.

Quit previously had no Android execution branch and was disabled by computed
availability despite the implemented app.quit lifecycle. It now uses the original
Browser::Quit and is available. The shared test vetoes before-quit, proves one
event and surviving peer, and uses no window argument. Accepted process exit is
covered by the earlier app.quit work, not repeated here through a menu.

## Remaining action gaps

- About: Android role currently selects no action; no host About panel.
- Minimize/fullscreen: Android native window semantics need implementation and
  qualification before enabling roles.
- Zoom in/out/reset: Android WebContents binding lacks desktop zoom API wiring;
  enable only with real Chromium zoom support and isolation tests.
- DevTools: no local InspectableWebContents/DevTools window; remote inspection
  does not establish local role compatibility.
- Spellchecker: desktop preference backend is excluded on Android; requires
  explicit Android spellchecking ownership.
- macOS-specific actions (hide, services, speech, substitutions, recent-document
  roles) must be evaluated against platform-specific upstream behavior.

Default submenu construction remains original Electron code. This audit does
not imply every role is implemented merely because its model exists.

## Evidence

evidence/m4-menu-roles-runtime.json retains
both runtime results/default inventories. Build/signature/ABI information is in
evidence/m4-menu-roles-build.json.
Original Termux signer, ARM64-only; native source fix compiled/relinked normally.
No dependency changes. Install followed by explicit user authorization for tests.
Normal staged app restored after qualification. No physical menu-tap acceptance
or complete provider/lifecycle coverage claimed.
