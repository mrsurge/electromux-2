// Shared original WebContents navigation-history initialization.
import type { NavigationEntry } from 'electron/main';

export function initializeNavigationHistory (this: Electron.WebContents) {
  // Add navigationHistory property which handles session history,
  // maintaining a list of navigation entries for backward and forward navigation.
  Object.defineProperty(this, 'navigationHistory', {
    value: {
      canGoBack: this._canGoBack.bind(this),
      canGoForward: this._canGoForward.bind(this),
      canGoToOffset: this._canGoToOffset.bind(this),
      clear: this._clearHistory.bind(this),
      goBack: this._goBack.bind(this),
      goForward: this._goForward.bind(this),
      goToIndex: this._goToIndex.bind(this),
      goToOffset: this._goToOffset.bind(this),
      getActiveIndex: this._getActiveIndex.bind(this),
      length: this._historyLength.bind(this),
      getEntryAtIndex: this._getNavigationEntryAtIndex.bind(this),
      removeEntryAtIndex: this._removeNavigationEntryAtIndex.bind(this),
      getAllEntries: this._getHistory.bind(this),
      restore: ({ index, entries }: { index?: number; entries: NavigationEntry[] }) => {
        if (index === undefined) {
          index = entries.length - 1;
        }

        if (index < 0 || !entries[index]) {
          throw new Error(
            'Invalid index. Index must be a positive integer and within the bounds of the entries length.'
          );
        }

        try {
          return this._restoreHistory(index, entries);
        } catch (error) {
          return Promise.reject(error);
        }
      }
    },
    writable: false,
    enumerable: true
  });
}
