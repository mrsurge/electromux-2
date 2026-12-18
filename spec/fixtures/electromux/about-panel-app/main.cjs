const {app,BrowserWindow,Menu,ipcMain}=require('electron');
const path=require('node:path');
app.on('window-all-closed',()=>{});
app.whenReady().then(async()=>{
 const owner=new BrowserWindow({width:500,height:650,webPreferences:{preload:path.join(__dirname,'preload.cjs')}});
 owner.setMenu(Menu.buildFromTemplate([{role:'help',submenu:[{role:'about'}]}]));
 ipcMain.handle('about-test:show',(event,kind)=>{
  if(event.sender!==owner.webContents||event.senderFrame!==owner.webContents.mainFrame)throw Error('Untrusted caller');
  app.setAboutPanelOptions(kind==='default'?{}:{applicationName:'About fixture 日本語',applicationVersion:'1.2.3',copyright:'Copyright © fixture',website:'https://example.com',authors:['Alpha','Beta']});
  if(kind==='role')Menu.buildFromTemplate([{role:'about'}]).items[0].click({},owner,owner.webContents);
  else app.showAboutPanel();
  return {shown:true,kind};
 });
 await owner.loadFile(path.join(__dirname,'index.html'));
});
