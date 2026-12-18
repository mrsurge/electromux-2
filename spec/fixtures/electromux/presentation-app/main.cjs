const {app, BrowserWindow, ipcMain} = require('electron');
const path = require('node:path');
app.on('window-all-closed', () => {});
const mobile={cornerRadius:12,mobile:{width:'available',edgePadding:10}};
const examples = {
  bottom:{role:'dialog',placement:'bottom-center',animation:{enter:'pop-up-from-bottom',exit:'pop-down-to-bottom'},android:mobile},
  raised:{role:'dialog',placement:'bottom-center',animation:'pop-up-from-bottom',offset:{y:-24},animationTiming:'0.5x',android:{...mobile,cornerRadius:24}},
  centered:{role:'dialog',placement:'center-owner',animation:{enter:'fade',exit:'fade'},animationTiming:'2x',android:{...mobile,cornerRadius:24}},
  'fade-entry':{role:'dialog',placement:'center-owner',animation:{enter:'fade',exit:'none'},animationTiming:'150ms',android:mobile},
  instant:{role:'dialog',placement:'center-owner',animation:'none',android:mobile},
  system:{role:'dialog',placement:'center-owner',animation:{enter:'fade',exit:'fade'},animationTiming:'system',android:{...mobile,cornerRadius:24}}
};
let owner, child;
const preferences = file => ({preload:path.join(__dirname,file), sandbox:true,
  contextIsolation:true, nodeIntegration:false});
ipcMain.handle('presentation:list', event => {
  if (!owner || event.sender !== owner.webContents || event.senderFrame !== owner.webContents.mainFrame)
    throw new Error('Only the demo owner can list presentations');
  return examples;
});
ipcMain.handle('presentation:open', (event, name) => {
  if (!owner || event.sender !== owner.webContents || event.senderFrame !== owner.webContents.mainFrame)
    throw new Error('Only the demo owner can open a dialog');
  if (!Object.hasOwn(examples,name)) throw new Error('Unknown presentation example');
  if (child && !child.isDestroyed()) throw new Error('Close the current dialog first');
  return new Promise((resolve,reject) => {
    const hints = examples[name];
    const window = new BrowserWindow({parent:owner, modal:true, show:false,
      width:500, height:320, presentationHints:hints,
      webPreferences:preferences('dialog-preload.cjs')});
    child = window;
    let choice = 'cancel';
    const choose = (event, value) => {
      if (event.sender !== window.webContents || event.senderFrame !== window.webContents.mainFrame) return;
      if (!['ok','cancel','close'].includes(value)) return;
      choice=value;window.close();
    };
    ipcMain.on('presentation:choose',choose);
    window.on('closed', () => {
      ipcMain.removeListener('presentation:choose',choose);if (child===window)child=null;
      resolve({choice, example:name, hints, windowId:window.id});
    });
    window.webContents.once('did-finish-load', async () => {
      try {
        await window.webContents.executeJavaScript('window.configurePresentation('+JSON.stringify({name,hints,cornerRadius:process.platform==='android'?hints.android.cornerRadius:undefined})+')');
        window.show();
      } catch(error) {reject(error);window.destroy();}
    });
    window.loadFile(path.join(__dirname,'dialog.html')).catch(error => {reject(error);window.destroy();});
  });
});
app.whenReady().then(async () => {
  owner = new BrowserWindow({width:420, height:650, title:'Android presentation examples',
    webPreferences:preferences('owner-preload.cjs')});
  await owner.loadFile(path.join(__dirname,'index.html'));
});
