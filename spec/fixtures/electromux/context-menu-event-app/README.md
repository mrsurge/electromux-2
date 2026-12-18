# Native context-event fixture

Run this ordinary Electron app on stock Electron45.2.3 or Electromux. Physical
long-press/right-click targets exercise the actual Chromium event; no DOM handler,
preload bridge, synthetic event or private Electron binding supplies its data.
User drives Android input. The main process records event data, main-frame identity,
menu command and completion in userData/context-menu-events.json and the page.

Check plain/link/selection/editable requests, coordinates, command/callback counts,
and no duplicate browser popup. Android text-selection UI and subframe behavior
need explicit qualification; this fixture does not establish them by existing.
