// Ordinary Electron app: no Electromux runtime APIs or replacement IPC bridge.
const { app, BrowserWindow, ipcMain } = require('electron');
const path = require('node:path');
const assert = require('node:assert/strict');

const smoke = process.argv.includes('--smoke-test');
let owner;
let dialog;
let requestedSmokeChoice;

function restrictNavigation (window) {
  window.webContents.setWindowOpenHandler(() => ({ action: 'deny' }));
  window.webContents.on('will-navigate', event => event.preventDefault());
}

function openDialog () {
  if (dialog) throw new Error('A dialog is already open');
  return new Promise((resolve, reject) => {
    const child = new BrowserWindow({
      parent: owner,
      modal: true,
      width: 400,
      height: 280,
      title: 'Browser window dialog',
      webPreferences: {
        preload: path.join(__dirname, 'dialog-preload.cjs'),
        contextIsolation: true,
        sandbox: true,
        nodeIntegration: false
      }
    });
    dialog = child;
    const webContentsId = child.webContents.id;
    const windowId = child.id;
    const sameSession = child.webContents.session === owner.webContents.session;
    let choice = 'cancel';
    const choose = (event, value) => {
      if (event.sender !== child.webContents || event.senderFrame !== child.webContents.mainFrame) return;
      if (value !== 'ok' && value !== 'cancel') return;
      choice = value;
      child.close();
    };
    ipcMain.on('electromux-demo:choose', choose);
    restrictNavigation(child);
    child.on('closed', () => {
      ipcMain.removeListener('electromux-demo:choose', choose);
      dialog = null;
      resolve({ choice, windowId, webContentsId, sameSession });
    });
    child.webContents.once('did-finish-load', () => {
      if (!smoke) return;
      // Drive the real child HTML button, preload and ipcRenderer.send path.
      child.webContents.executeJavaScript(
        `document.getElementById(${JSON.stringify(requestedSmokeChoice)}).click()`
      ).catch(reject);
    });
    child.loadFile(path.join(__dirname, 'dialog.html')).catch(reject);
  });
}

ipcMain.handle('electromux-demo:open-dialog', event => {
  if (!owner || event.sender !== owner.webContents || event.senderFrame !== owner.webContents.mainFrame) {
    throw new Error('Only the owner main frame may open this dialog');
  }
  return openDialog();
});

app.whenReady().then(async () => {
  owner = new BrowserWindow({
    width: 640,
    height: 480,
    title: 'Electron window/IPC acceptance',
    webPreferences: {
      preload: path.join(__dirname, 'owner-preload.cjs'),
      contextIsolation: true,
      sandbox: true,
      nodeIntegration: false
    }
  });
  restrictNavigation(owner);
  await owner.loadFile(path.join(__dirname, 'index.html'));
  if (!smoke) return;
  const results = [];
  for (const choice of ['ok', 'cancel']) {
    requestedSmokeChoice = choice;
    // Run the same exposed owner API as the visible button: real invoke/reply.
    const result = await owner.webContents.executeJavaScript('window.dialogDemo.open()');
    assert.equal(result.choice, choice);
    assert.notEqual(result.webContentsId, owner.webContents.id);
    assert.equal(result.sameSession, true);
    assert.equal(dialog, null);
    results.push(result);
  }
  assert.notEqual(results[0].webContentsId, results[1].webContentsId);
  const isolation = await owner.webContents.executeJavaScript(
    '({requireType: typeof require, processType: typeof process})'
  );
  assert.deepEqual(isolation, { requireType: 'undefined', processType: 'undefined' });
  console.log('ELECTROMUX_DIALOG_SMOKE ' + JSON.stringify({
    success: true,
    versions: process.versions,
    ownerWindowId: owner.id,
    ownerWebContentsId: owner.webContents.id,
    results,
    isolation
  }));
  app.exit(0);
}).catch(error => {
  console.error(error);
  app.exit(1);
});

app.on('window-all-closed', () => app.quit());
