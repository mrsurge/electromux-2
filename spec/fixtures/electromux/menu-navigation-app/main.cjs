const {app,BrowserWindow,Menu,ipcMain}=require('electron');
const path=require('node:path');
const styleFixture=JSON.parse(require('node:fs').readFileSync(path.join(app.getAppPath(),'package.json'),'utf8')).electromuxMenuStyleFixture===true;
const probe=process._linkedBinding('electromux_window_surface_probe');
let window,menu;
const events={actions:[],shows:0,closes:0,callbacks:0};
app.on('window-all-closed',()=>{});
const pause=ms=>new Promise(resolve=>setTimeout(resolve,ms));
function action(item,owner,event){events.actions.push({id:item.id,checked:item.checked,owner:owner?.id,accelerator:event.triggeredByAccelerator,control:event.ctrlKey});}
function createMenu(kind){
 const entries=kind==='long'?Array.from({length:45},(_,i)=>({id:'long-'+i,label:'Long item '+i,enabled:i!==43,click:action})):
 kind==='empty'?[]:kind==='disabled'?[{label:'Unavailable',enabled:false}]:[
 {id:'first',label:'First',click:action},{label:'Disabled',enabled:false,click:action},
 {type:'separator'},{id:'hidden',label:'Hidden',visible:false,click:action},
 {id:'check',label:'Check',type:'checkbox',click:action},
 {label:'More',submenu:[{label:'Disabled child',enabled:false},{id:'nested',label:'Nested',click:action},
 {label:'Deeper',submenu:[{id:'deep',label:'Deep leaf',click:action}]}]},
 {id:'radio-a',label:'Radio A',type:'radio',checked:true,click:action},
 {id:'radio-b',label:'Radio B',type:'radio',click:action}];
 if(styleFixture && kind==='normal') entries[0].presentationHints={classes:['accent'],style:{'border-style':'solid','border-width':'1px','border-color':'#808080'}};
 const value=Menu.buildFromTemplate(entries);
 value.on('menu-will-show',()=>events.shows++);value.on('menu-will-close',()=>events.closes++);
 return value;
}
app.whenReady().then(async()=>{
 window=new BrowserWindow({width:500,height:700,webPreferences:{preload:path.join(__dirname,'preload.cjs')}});
 if(styleFixture) window.setMenu(Menu.buildFromTemplate([
  {id:'fixture-file',label:'File',submenu:[{id:'style-entry',label:'Styled native item',presentationHints:{classes:['accent'],style:{'font-weight':'700'}}},
   {label:'Checked',type:'checkbox',checked:true},{label:'Disabled',enabled:false}]},
  {label:'Edit',submenu:[{role:'copy'},{role:'paste'}]}]));
 else window.setMenu(null);
 const trusted=e=>{if(e.sender!==window.webContents||e.senderFrame!==window.webContents.mainFrame)throw Error('Untrusted fixture caller');};
 ipcMain.handle('menu-nav:inspect',e=>{trusted(e);return {...events,window:window.id,focused:window.isFocused(),presentation:JSON.parse(probe.windowDraggingState(window))};});
 ipcMain.handle('menu-nav:open',async(e,kind='normal')=>{
  trusted(e);if(menu)menu.closePopup(window);window.focus();
  const deadline=Date.now()+3000;while(!window.isFocused()&&Date.now()<deadline)await pause(25);
  if(!window.isFocused())throw Error('Fixture must own focus');await pause(150);
  menu=createMenu(kind);menu.popup({window,x:20,y:60,callback:()=>events.callbacks++});return true;
 });
 ipcMain.handle('menu-nav:mutate',e=>{trusted(e);menu.getMenuItemById('first').enabled=false;return true;});
 ipcMain.handle('menu-nav:close',e=>{trusted(e);if(menu)menu.closePopup(window);return true;});
 await window.loadFile(path.join(__dirname,'index.html'));window.show();window.focus();
});
