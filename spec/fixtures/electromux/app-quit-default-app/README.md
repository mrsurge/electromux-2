# Default last-window quit

No application window-all-closed handler is installed. Closing the last window
must produce closed → before-quit → will-quit → quit, with zero windows at
before-quit, and exit naturally with code zero. Compare unchanged source on stock
Electron and Android. See the sibling app-quit-app for cancellation coverage.
