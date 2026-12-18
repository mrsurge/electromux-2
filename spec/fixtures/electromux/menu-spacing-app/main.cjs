const {app,BrowserWindow,Menu,ipcMain}=require('electron');
const path=require('node:path');
const fs=require('node:fs');
const probe=process._linkedBinding('electromux_window_surface_probe');
let main,floating,popup,bar,pings=0,revision=0;
const pause=ms=>new Promise(r=>setTimeout(r,ms));
const alive=w=>w&&!w.isDestroyed();
app.on('window-all-closed',()=>{});
const owned=e=>{const w=BrowserWindow.fromWebContents(e.sender);if(![main,floating].includes(w)||!alive(w)||e.senderFrame!==w.webContents.mainFrame)throw Error('Untrusted spacing fixture');return w;};
const state=async w=>({id:w.id,focused:w.isFocused(),contents:w.webContents.id,
 presentation:JSON.parse(probe.windowDraggingState(w)),
 page:await w.webContents.executeJavaScript('({width:innerWidth,height:innerHeight,nonce:window.fixtureNonce,count:window.inputCount,lastInput:window.lastInput,ratio:devicePixelRatio,zoom:visualViewport.scale,visualWidth:visualViewport.width,button:document.getElementById("under-shadow").getBoundingClientRect().toJSON()})')});
async function focus(w){w.show();w.focus();for(let i=0;i<40&&!w.isFocused();i++)await pause(50);if(!w.isFocused())throw Error('Fixture must own focus');}
function makeMenu(){return Menu.buildFromTemplate([{id:'file',label:'File',submenu:[{label:'First'},{label:'Nested',submenu:[{label:'Deep leaf'}]}]},{label:'Edit',submenu:[{role:'copy'}]}]);}
app.whenReady().then(async()=>{
 main=new BrowserWindow({show:false,width:500,height:700,title:'Menu spacing main',webPreferences:{preload:path.join(__dirname,'preload.cjs'),sandbox:true,contextIsolation:true,nodeIntegration:false}});
 bar=makeMenu();main.setMenu(bar);probe.configureDemoTitleBar(main,'Menu spacing main',true);
 ipcMain.handle('spacing:inspect',async e=>{owned(e);return {main:await state(main),floating:alive(floating)?await state(floating):null,pings,revision};});
 ipcMain.handle('spacing:ping',e=>{owned(e);return ++pings;});
 ipcMain.handle('spacing:focus',async e=>{owned(e);await focus(main);return true;});
 ipcMain.handle('spacing:popup',async e=>{owned(e);await focus(main);popup=Menu.buildFromTemplate([{label:'First'},{label:'More',submenu:[{label:'Deep leaf'}]}]);popup.popup({window:main,x:40,y:80});return true;});
 ipcMain.handle('spacing:close',e=>{owned(e);if(popup)popup.closePopup(main);return true;});
 ipcMain.handle('spacing:refresh',e=>{owned(e);bar.getMenuItemById('file').label='File '+(++revision);return revision;});
 ipcMain.handle('spacing:floating',async e=>{
  owned(e);
  if(!alive(floating)){
   floating=new BrowserWindow({show:false,width:280,height:330,title:'Menu spacing floating',presentationHints:{role:'document',presentation:'floating',placement:'center-screen',animation:'none'},webPreferences:{preload:path.join(__dirname,'preload.cjs'),sandbox:true,contextIsolation:true,nodeIntegration:false}});
   floating.setMenu(makeMenu());probe.configureDemoTitleBar(floating,'Menu spacing floating',true);await floating.loadFile(path.join(__dirname,'index.html'),{query:{floating:'1'}});
  }
  await focus(floating);return true;
 });
 ipcMain.handle('spacing:destroy-floating',async e=>{owned(e);if(alive(floating)){const w=floating;await new Promise((resolve,reject)=>{const timer=setTimeout(()=>reject(Error('Floating close timeout')),4000);w.once('closed',()=>{clearTimeout(timer);resolve();});w.destroy();});}await focus(main);return true;});
 await main.loadFile(path.join(__dirname,'index.html'));await focus(main);
}).catch(error=>fs.writeFileSync(path.join(app.getPath('userData'),'startup-error.json'),JSON.stringify({error:String(error),stack:error.stack})));
