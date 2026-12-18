const {app,BrowserWindow,ipcMain}=require('electron');
const path=require('node:path');
const windows=new Set();
app.on('window-all-closed',()=>{});
function create(title){
 const w=new BrowserWindow({title,webPreferences:{preload:path.join(__dirname,'preload.cjs')}});windows.add(w);w.setMenu(null);
 w.on('closed',()=>windows.delete(w));
 w.loadURL('data:text/html,'+encodeURIComponent(`<meta name="viewport" content="width=device-width,initial-scale=1"><meta name="color-scheme" content="light dark"><title>${title}</title><style>body{font:20px sans-serif;padding:20px}button,input{padding:12px;margin:8px}</style><h1>${title}</h1><input placeholder="Retained text"><button onclick="this.textContent='Count '+(++count)">Count 0</button><button onclick="shellTest.open()">New window</button><button onclick="shellTest.close()">Close this window</button><script>let count=0;globalThis.shellNonce=Math.random()</script>`));return w;
}
app.whenReady().then(()=>{
 const trusted=e=>{const w=BrowserWindow.fromWebContents(e.sender);if(!windows.has(w)||e.senderFrame!==e.sender.mainFrame)throw Error('Untrusted');return w;};
 ipcMain.handle('shell-test:open',e=>{trusted(e);return create('Window '+(windows.size+1)).id;});
 ipcMain.handle('shell-test:close',e=>{trusted(e).close();return true;});
 create('Window 1');
});
