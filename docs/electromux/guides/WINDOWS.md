# Working with windows

One ordinary BrowserWindow fills the Android workspace. Open a second independent application window and the host gives the user a taskbar to switch between them. For an inspector or tool palette, you can ask Android to float it above the workspace. For a question that needs an answer before work continues, give the dialog an owner.

## Float a tool window

Run this in the Electron main process after `app.whenReady()`. Keep the returned window with the rest of your application state.

```js
const { BrowserWindow } = require('electron');
const path = require('node:path');

async function openInspector() {
  const inspector = new BrowserWindow({
    title: 'Inspector',
    width: 320,
    height: 400,
    show: false,
    presentationHints: { role: 'document', presentation: 'floating' }
  });
  await inspector.loadFile(path.join(__dirname, 'inspector.html'));
  inspector.show();
  return inspector;
}
```

Supply `inspector.html` in the app package. Android supplies the floating window controls. Use `maximize()` to fill the workspace and `unmaximize()` to restore floating bounds. The document stays alive through that switch. For a frameless window, mark its title area with CSS `app-region: drag` and its interactive controls with `app-region: no-drag`. [Window shell](../ANDROID_WINDOW_SHELL.md) · [Window mode fixture](../../../spec/fixtures/electromux/window-mode-app/main.cjs)

## Ask a question

A standard Electron dialog is a good fit for a short confirmation. Pass the owning window first so the host knows which surface the answer belongs to.

```js
const { dialog } = require('electron');

async function confirmDiscard(owner) {
  const { response } = await dialog.showMessageBox(owner, {
    type: 'question',
    message: 'Discard your edits?',
    buttons: ['Keep editing', 'Discard'],
    defaultId: 0,
    cancelId: 0
  });
  return response === 1;
}
```

For a file path, `await dialog.showOpenDialog(owner, { properties: ['openFile'] })` returns `canceled` and `filePaths`. Check cancellation before opening the first path with Node. To design your own dialog in HTML, create a child BrowserWindow with `parent: owner` and `modal: true`. Its preload can expose a narrow action with `contextBridge`; validate the sending window and frame in main before accepting its reply. [Standard dialogs](../ANDROID_STANDARD_DIALOGS.md) · [Working dialog and IPC examples](../ANDROID_DIALOG_INTERACTION.md)

## Put two views in one window

A sidebar that belongs to the editor can use a WebContentsView. Create the pane in main, attach it with `owner.contentView.addChildView(pane)`, then use `pane.setBounds({ x, y, width, height })` to give it space in the owner. Recompute the bounds when the owner resizes. The pane has its own `webContents`; use that object to load its page and identify its IPC sender. The child-view fixture shows how to move the same pane into a detached window and back. [Child-view example](../../../spec/fixtures/electromux/child-view-composition-app/README.md)

Call `pane.setBorderRadius(8)` to round the child view itself, including when moving it into a detached window. The radius is in logical pixels. Call `pane.setBorderRadius(0)` to return to square corners when you reattach it. The owner’s outer window clip still applies.

## Follow the phone’s preferences

Use `nativeTheme.shouldUseDarkColors` in main and `prefers-color-scheme` in your web page. For host-owned controls, the app can declare a native stylesheet through `electromux.stylesheet` in package.json. Start with one semantic surface such as a message box. The inventory lists the supported selectors, and the styling guide explains which properties each presenter accepts. [Surface inventory](../UI_SURFACE_INVENTORY.md) · [Styling your Android app](STYLING.md)
