# Android Electron menu icons

Implemented and qualified on stock Electron 45.2.3 and the Android 17 Pixel.

The Android presenter reads the original MenuItem::GetIcon image. Electron's
existing converter still owns NativeImage/path validation and preserves the
original JS getter value. The browser bootstrap registers the already-linked
nativeImage binding so applications can construct images through the standard
Electron API.

The native snapshot encodes a PNG no larger than 64×64 pixels, preserving aspect
ratio and transparency. The app's original image is unchanged. Java decodes only
bounded PNG payloads and places the bitmap in a 20dp start-side slot with an 8dp
label gap. A popup pane reserves that column for every row when any visible row
has an icon; menus without icons keep their existing geometry. Check/radio
indicators remain separate. Submenus and context menus use the same presenter.

Supplied pixel colors are retained without automatic theme tinting. Disabled-row
alpha applies to the icon and label. Invalid/absent image payloads retain a usable
text row. Existing snapshot revision tracking and mutation refresh also cover
icon replacement/removal; old popup sessions follow the existing retirement
policy. This does not add CSS selectors, styling hints, or accelerator behavior.

## Permanent demo

File's Hello action has an information icon; More has a folder, its child
has an information icon, and the disabled action has a dimmed icon. Cycle Hello
icon rotates information → folder → none and reports the result through the
existing demo IPC readout. The context menu demonstrates icons alongside check
indicators and on nested/disabled actions. The six dialog examples are unchanged.

## Qualification

The ordinary [fixture](../../spec/fixtures/electromux/menu-icons-app/README.md)
passes stock Electron 45.2.3 and Android, covering NativeImage/path input, getter identity,
replacement/removal/error preservation, checkbox/radio behavior and menu
attachment/removal with a large non-square source image. Android native-menu and
browser-dialog regressions pass. Dark/light captures verify icon alignment,
separate check indicators and disabled dimming. The user confirmed all physical
checks pass: replacement/removal, icon-bearing actions, checked/nested actions
and IPC readouts. The normal demo and original dark theme are restored.

See runtime evidence. Raw bitmap input to
NativeImage is platform-dependent; the presenter preserves the resulting image
colors rather than interpreting the original bitmap bytes itself.

Template-image recoloring, exhaustive scale/accessibility
coverage and in-place NativeImage mutation without property reassignment are not
qualified by this slice.
