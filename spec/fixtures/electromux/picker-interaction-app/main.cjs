const {app,BrowserWindow,dialog,ipcMain}=require('electron');
const fs=require('node:fs');const path=require('node:path');
app.on('window-all-closed',()=>{});
app.whenReady().then(async()=>{
 const directory=path.join(app.getPath('userData'),'electromux-picker-interaction-test','entries');
 fs.mkdirSync(directory,{recursive:true});
 fs.writeFileSync(path.join(directory,'alpha.txt'),'unchanged overwrite fixture\n');
 fs.writeFileSync(path.join(directory,'beta.bin'),'filter fixture\n');
 const owner=new BrowserWindow({width:420,height:600,webPreferences:{preload:path.join(__dirname,'preload.cjs'),sandbox:true,contextIsolation:true,nodeIntegration:false}});
 owner.removeMenu();
 ipcMain.handle('picker-test:open',async(event,kind)=>{
  if(event.sender!==owner.webContents||event.senderFrame!==owner.webContents.mainFrame)throw Error('Untrusted fixture sender');
  if(!['open','save'].includes(kind))throw Error('Invalid fixture kind');
  const options={title:'Picker interaction '+kind,defaultPath:kind==='save'?path.join(directory,'alpha.txt'):directory,
   filters:[{name:'Text files',extensions:['txt']},{name:'All files',extensions:['*']}]};
  const result=kind==='save'?await dialog.showSaveDialog(owner,{...options,properties:['showOverwriteConfirmation']}):await dialog.showOpenDialog(owner,{...options,properties:['openFile']});
  const expectedPath=path.join(directory,'alpha.txt');
  const expected=fs.statSync(expectedPath);
  const selected=result.filePath?fs.statSync(result.filePath):null;
  return {result,originalBytes:fs.readFileSync(expectedPath,'utf8'),expectedPath,
   sameSelectedFile:!!selected&&selected.dev===expected.dev&&selected.ino===expected.ino};
 });
 await owner.loadFile(path.join(__dirname,'index.html'));owner.show();owner.focus();
});
