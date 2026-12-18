// Public Menu.popup/closePopup qualification. No native taps are injected.
const {app,BrowserWindow,Menu,webContents}=require('electron');
const assert=require('node:assert/strict');
const fs=require('node:fs');
const path=require('node:path');
const report={success:false,platform:process.platform,electron:process.versions.electron,checks:[],events:[]};
const windows=[];
app.on('window-all-closed',()=>{});
const delay=ms=>new Promise(resolve=>setTimeout(resolve,ms));
async function makeWindow(){
  const w=new BrowserWindow({width:400,height:350,webPreferences:{sandbox:true,contextIsolation:true,nodeIntegration:false}});
  windows.push(w);w.removeMenu();
  await w.loadURL('data:text/html,<title>Context menu qualification</title><p>Ordinary Electron API fixture</p>');
  await delay(150);return w;
}
function makeMenu(){
  const m=Menu.buildFromTemplate([{id:'action',label:'Action · café 日本語'},
    {id:'check',type:'checkbox',label:'Check',checked:true},
    {type:'separator'},{label:'Nested',submenu:[{label:'Nested action'}]},
    {label:'Disabled',enabled:false}]);
  m.on('menu-will-show',()=>report.events.push('show'));
  m.on('menu-will-close',()=>report.events.push('close'));
  return m;
}
async function cycle(menu,window,action,name,options={}){
  const events=[];let callbacks=0;let actionPromise=Promise.resolve();
  const shown=()=>events.push('show'),closed=()=>events.push('close');
  menu.on('menu-will-show',shown);menu.on('menu-will-close',closed);
  let timer;
  try{
    await new Promise((resolve,reject)=>{
      timer=setTimeout(()=>reject(new Error('Popup timed out: '+name)),5000);
      menu.popup({window,x:12,y:20,...options,callback:()=>{callbacks++;events.push('callback');resolve();}});
      setTimeout(()=>{actionPromise=Promise.resolve().then(action);actionPromise.catch(reject);},150);
    });
    await actionPromise;await delay(100);
    assert.equal(callbacks,1,name);assert.deepEqual(events,['show','close','callback'],name);
    report.checks.push(name);
  }finally{clearTimeout(timer);menu.off('menu-will-show',shown);menu.off('menu-will-close',closed);}
}
const watchdog=setTimeout(()=>{report.error='Fixture watchdog';finish();},45000);
function finish(){
  clearTimeout(watchdog);
  for(const w of windows)if(!w.isDestroyed())w.destroy();
  const output=path.join(app.getPath('userData'),'electromux-context-menu-test');
  fs.mkdirSync(output,{recursive:true});fs.writeFileSync(path.join(output,'result.json'),JSON.stringify(report,null,2));
  console.log('ELECTROMUX_CONTEXT_MENU_RESULT '+JSON.stringify(report));app.exit(report.success?0:1);
}
app.whenReady().then(async()=>{
  try{
    let w=await makeWindow();const menu=makeMenu();
    for(const options of [null,3,{x:1.5},{y:NaN},{positioningItem:Infinity},{sourceType:'invalid-source'}])
      assert.throws(()=>menu.popup(options));
    report.checks.push('original-popup-option-validation');
    const peer=await makeWindow();
    if(process.platform==='android'){
      const describe=frame=>frame?{type:typeof frame,url:frame.url,processId:frame.processId,
        routingId:frame.routingId,constructor:frame.constructor?.name}:null;
      report.frameDiagnostics={ownerId:w.id,peerId:peer.id,ownerContentsId:w.webContents.id,
        peerContentsId:peer.webContents.id,owner:describe(w.webContents.mainFrame),
        peer:describe(peer.webContents.mainFrame),same:w.webContents.mainFrame===peer.webContents.mainFrame};
      try { report.frameDiagnostics.fromFrameId=webContents.fromFrame(peer.webContents.mainFrame)?.id; }
      catch(error) { report.frameDiagnostics.fromFrameError=String(error); }
      assert.throws(()=>menu.popup({window:w,frame:peer.webContents.mainFrame}),/owning window/);
      report.checks.push('foreign-window-frame-rejected');
    }
    let wrongWindowCallbacks=0;
    menu.popup({window:w,x:12,y:20,callback:()=>wrongWindowCallbacks++});
    await delay(150);menu.closePopup(peer);await delay(150);
    assert.equal(wrongWindowCallbacks,0);
    menu.closePopup(w);await delay(200);assert.equal(wrongWindowCallbacks,1);
    report.checks.push('closePopup-foreign-window-does-not-close-owner');
    peer.destroy();w.show();await delay(150);
    await cycle(menu,w,()=>menu.closePopup(w),'explicit-current-main-frame-popup', {frame:w.webContents.mainFrame});
    await cycle(menu,w,()=>menu.closePopup(w),'explicit-window-close-once-and-event-order');
    await cycle(menu,w,()=>menu.closePopup(),'all-window-close-once');
    await cycle(menu,w,()=>{w.hide();menu.closePopup(w);},'owner-hide-close-once');
    w.show();await delay(150);
    await cycle(menu,w,()=>{menu.getMenuItemById('action').label='Changed';
      if(process.platform!=='android')menu.closePopup(w);},'model-mutation-retirement-android');
    await cycle(menu,w,async()=>{await w.loadURL('data:text/html,<title>After context navigation</title>');menu.closePopup(w);},'navigation-and-close-single-completion');
    // Replacement must finish both the retired request and the new request.
    const completions=[];
    menu.popup({window:w,x:12,y:20,callback:()=>completions.push('first')});
    await delay(150);
    menu.popup({window:w,x:24,y:30,callback:()=>completions.push('second')});
    await delay(150);menu.closePopup(w);await delay(300);
    report.replacementCallbacks=[...completions];
    assert.equal(completions.filter(x=>x==='second').length,1);
    assert(completions.filter(x=>x==='first').length<=1);
    // Stock45.2.3 Linux can drop the retired runner's callback on replacement.
    // Android deliberately retires both requests with one completion each.
    if(process.platform==='android')assert.deepEqual([...completions].sort(),['first','second']);
    report.checks.push('same-window-replacement-completes-both-once');
    await cycle(menu,w,()=>w.destroy(),'owner-destruction-close-once');
    w=await makeWindow();
    if(process.platform==='android'){
      menu.once('menu-will-show',()=>menu.closePopup(w));
      await cycle(menu,w,()=>menu.closePopup(w),'reentrant-menu-will-show-close-once');
      const retiring=await makeWindow();
      let retiredCallbacks=0,retiredError=false;
      try{menu.popup({window:retiring,get callback(){retiring.destroy();return()=>retiredCallbacks++;}});}
      catch(error){assert.match(String(error),/owner is unavailable/);retiredError=true;}
      // AW destruction may finish asynchronously: an already-closed owner
      // rejects, while a still-live retiring wrapper cancels once without UI.
      await delay(250);assert(retiring.isDestroyed());
      assert.equal(retiredCallbacks,retiredError?0:1);
      report.checks.push('owner-retired-by-option-getter-error-or-single-cancel');
    }else{
      report.referenceLimits=['Stock45.2.3 Linux crashed with an observer-reentrancy check in this case; kept as separately recorded baseline evidence.'];
    }
    report.success=true;
  }catch(error){report.error=String(error.stack);}
  finish();
});
