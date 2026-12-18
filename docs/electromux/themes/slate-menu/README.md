# Slate menu reference

Frozen from the menu entry decoration qualification on the Pixel. The [stylesheet](native.css) covers the native menu bar, dropdowns and context menus in light and dark modes, including checked, disabled, focused and pressed items.

To reuse it, copy the CSS into the app and point the package.json field `electromux.stylesheet` at its relative path. For the two accented items, assign the matching entry from [presentation-hints.json](presentation-hints.json) to the MenuItem template’s `presentationHints`. The fixture uses `first` for the context menu’s First command and `style-entry` for File → Styled native item.

[Original fixture](../../../../spec/fixtures/electromux/menu-navigation-app/main.cjs) · Pixel qualification
