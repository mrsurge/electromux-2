# Floating pane corner fixture

The background window is magenta, the floating window green, and its child WebContentsView blue. The floating frame has a 28 dp radius. Write a mode name to `clip-mode` in the test application's userData directory. The fixture writes the applied geometry to `clip-state`.

With `flush`, the blue pane reaches the bottom corners. With `partial`, it sits 3 dp inside the curve. Both cases should show magenta outside the window arc and blue along the lower edge between the corners. With `inset`, all four blue pane corners should be square inside the green window. Use `owner` to hide the pane and `filled` to maximize. Returning to `flush` restores the floating window. Create `clip-framed` before launch to repeat with native window chrome.
