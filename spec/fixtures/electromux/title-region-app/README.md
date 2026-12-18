# Title-region input fixture

Stage this package in a disposable Android consumer. It opens one frameless floating window and places a second WebContentsView inside it. Both documents declare a draggable header containing a no-drag button. The visible labels identify the window and pane.

The fixture writes the current window bounds, pin state, both button counts, and the native drag probe to `title-region.json` under Electron’s userData directory. On each header, verify that tapping its button increments just its count. Swipe from the button and check that neither the count nor the window bounds change. The corresponding title-overscroll probe should be true until the next touch in that document’s content.

Hold either header, then choose **Always on top**. Both menus change the same owner's pin state. A secondary mouse click in the child header opens the same menu. Drag the child header beyond touch slop and verify that the owner bounds change without opening a menu.
