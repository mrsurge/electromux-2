const {app,BrowserWindow,Menu}=require('electron');
const fs=require('node:fs');
const path=require('node:path');
const probe=process._linkedBinding('electromux_window_surface_probe');
const pause=ms=>new Promise(r=>setTimeout(r,ms));
const assert=(v,m)=>{if(!v)throw Error(m);};
const result={success:false,checks:[]};
let owner,menu,actions=0,closes=0,callbacks=0;
app.on('window-all-closed',()=>{});
const state=()=>JSON.parse(probe.windowDraggingState(owner));
const panes=()=>state().contextMenuPresentation?.keyboardPanes||[];
async function wait(f){const end=Date.now()+8000;while(Date.now()<end){if(f())return;await pause(50);}throw Error('Timed out');}
async function open(){
 owner.focus();await wait(()=>owner.isFocused());await pause(200);
 menu=Menu.buildFromTemplate([{id:'action',label:'Lifetime action',click:()=>actions++},{label:'More',submenu:[{label:'Nested',click:()=>actions++}]}]);
 menu.on('menu-will-close',()=>closes++);
 menu.popup({window:owner,x:20,y:60,callback:()=>callbacks++});await wait(()=>panes().length===1);
}
async function retired(label,before){await wait(()=>!panes().length);await pause(250);assert(actions===0,label+': unexpected command');assert(callbacks===before+1,label+': completion count');assert(closes===callbacks,label+': close count');result.checks.push(label);}
app.whenReady().then(async()=>{
 const out=path.join(app.getPath('userData'),'electromux-menu-lifetime-test');fs.mkdirSync(out,{recursive:true});
 try{
  owner=new BrowserWindow({width:500,height:650});owner.setMenu(null);await owner.loadURL('data:text/html,<title>Menu lifetime qualification</title><body>Menu lifetime qualification</body>');
  await pause(2500);
  let before=callbacks;await open();menu.getMenuItemById('action').enabled=false;await retired('model-disable-retires-popup',before);
  before=callbacks;await open();menu.closePopup(owner);await retired('explicit-close-completes-once',before);menu.closePopup(owner);await pause(200);assert(callbacks===before+1,'duplicate close callback');
  before=callbacks;await open();const previous=menu;await open();await pause(200);assert(callbacks===before+1,'replacement callback');previous.closePopup(owner);await pause(200);assert(panes().length===1,'old menu closed replacement');menu.closePopup(owner);await retired('replacement-old-close-isolated',before+1);
  before=callbacks;await open();fs.writeFileSync(path.join(out,'activity-ready'),'ready');await wait(()=>fs.existsSync(path.join(out,'activity-done')));await retired('activity-recreation-retires-popup',before);
  before=callbacks;await open();const gone=new Promise(r=>owner.webContents.once('render-process-gone',r));owner.webContents.loadURL('chrome://crash').catch(()=>{});await gone;await pause(600);result.rendererAfterCrash=state();assert(actions===0,'crash command');owner.webContents.reload();await new Promise(r=>owner.webContents.once('did-finish-load',r));await pause(500);menu.closePopup(owner);await retired('renderer-crash-reload-completion',before);
  before=callbacks;await open();const closed=new Promise(r=>owner.once('closed',r));owner.destroy();await closed;await pause(500);assert(callbacks===before+1,'owner destruction callback');assert(actions===0,'owner destruction action');result.checks.push('owner-destruction-completes-once');
  result.success=true;
 }catch(e){result.error=e.stack;}
 fs.writeFileSync(path.join(out,'result.json'),JSON.stringify(result,null,2));
});
