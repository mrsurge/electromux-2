# Menu icon compatibility fixture

Run unchanged on stock Electron 45.2.3 and Android. Exercises ordinary nativeImage
bitmap/buffer/path creation and PNG encoding; original MenuItem getter identity,
icon mutation/removal, invalid assignment preservation, checked/radio behavior,
and menu attachment/removal. A 512×256 icon exercises the native snapshot's
bounded image transport without changing the original MenuItem source image.

Results: userData/electromux-menu-icons-test/result.json. Actual Android icon
appearance, theme contrast, alignment and native tap/IPC results are separate
manual acceptance on the permanent demo page's File and context menus.
