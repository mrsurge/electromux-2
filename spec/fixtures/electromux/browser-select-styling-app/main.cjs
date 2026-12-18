const {app, BrowserWindow, ipcMain} = require('electron');
const path = require('node:path');
let owner;
const results = [];
app.whenReady().then(async () => {
  owner = new BrowserWindow({title: 'Browser select styling', webPreferences: {
    preload: path.join(__dirname, 'preload.cjs'), sandbox: true,
    contextIsolation: true, nodeIntegration: false
  }});
  owner.setMenu(null);
  const owned = event => {
    if (owner.isDestroyed() || event.sender !== owner.webContents || event.senderFrame !== event.sender.mainFrame)
      throw Error('Unexpected select fixture sender');
  };
  ipcMain.handle('select-fixture:focus', event => {
    owned(event); owner.show(); owner.focus();
    return {id: owner.id, focused: owner.isFocused()};
  });
  ipcMain.handle('select-fixture:result', (event, result) => {
    owned(event);
    results.push(result);
    return {received: result, count: results.length};
  });
  await owner.loadFile(path.join(__dirname, 'index.html'));
});
