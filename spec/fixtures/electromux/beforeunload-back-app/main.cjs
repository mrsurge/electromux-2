const {app,BrowserWindow,ipcMain}=require('electron');const fs=require('node:fs');const path=require('node:path');
app.on('window-all-closed',()=>{});
app.whenReady().then(async()=>{
 let parent;
 if(process.platform==='android') {
  for(let i=0;i<100;i++) {
   parent=BrowserWindow.getAllWindows().find(window=>window.webContents.getURL()==='file:///android_asset/index.html');
   if(parent)break;
   await new Promise(resolve=>setTimeout(resolve,50));
  }
  if(!parent)throw new Error('Bundled demo owner not ready');
  await new Promise(resolve=>setTimeout(resolve,300));
 }
 const w=new BrowserWindow({parent,width:400,height:420,presentationHints:{role:'dialog',placement:'center-owner',android:{mobile:{width:'available',edgePadding:10}}},webPreferences:{preload:path.join(__dirname,'preload.cjs'),contextIsolation:true,sandbox:true,nodeIntegration:false}});
 w.removeMenu();let attempts=0,allow=false;const report={success:false,attempts:0};
 const receive=event=>{if(event.sender===w.webContents&&event.senderFrame===w.webContents.mainFrame&&attempts>=1){allow=true;w.webContents.send('beforeunload-back:status','Allow received by main. Press Back to close.');}};
 ipcMain.on('beforeunload-back:allow',receive);
 w.webContents.on('will-prevent-unload',event=>{
  attempts++;
  if(allow)event.preventDefault();
  else w.webContents.send('beforeunload-back:status','First Back was vetoed. Click the button, then press Back again.');
 });
 w.on('closed',()=>{
  ipcMain.removeListener('beforeunload-back:allow',receive);
  report.attempts=attempts;report.allowReceived=allow;report.success=attempts>=2&&allow;
  const dir=path.join(app.getPath('userData'),'electromux-beforeunload-back-test');fs.mkdirSync(dir,{recursive:true});fs.writeFileSync(path.join(dir,'result.json'),JSON.stringify(report,null,2));
 });
 await w.loadFile(path.join(__dirname,'index.html'));
});
