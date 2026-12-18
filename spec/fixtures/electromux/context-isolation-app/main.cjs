const {app,BrowserWindow,ipcMain}=require('electron');
const fs=require('node:fs'),path=require('node:path'),assert=require('node:assert/strict');
const report={success:false,checks:[]};const windows=[];
app.on('window-all-closed',()=>{});
ipcMain.handle('isolation:ping',(event,value)=>({sender:event.sender.id,value}));
const loaded=new Map();ipcMain.on('isolation:loaded',(event,state)=>loaded.set(event.sender.id,state));
const delay=ms=>new Promise(r=>setTimeout(r,ms));
app.whenReady().then(async()=>{
 try{
  for(const requested of [false,true,undefined]){
   const isolated=requested!==false;
   const w=new BrowserWindow({show:false,webPreferences:{sandbox:true,nodeIntegration:false,...(requested===undefined?{}:{contextIsolation:requested}),preload:path.join(__dirname,'preload.cjs')}});windows.push(w);const wc=w.webContents;
   for(let round=0;round<2;round++){
    loaded.delete(wc.id);await w.loadURL('data:text/html,<title>Isolation probe</title><script>window.pageSawPreload=typeof preloadMarker</script>');
    for(let i=0;i<40&&!loaded.has(wc.id);i++)await delay(50);
    assert.equal(loaded.get(wc.id)?.isolated,isolated);assert.equal(loaded.get(wc.id)?.sandboxed,true);
    assert.equal(wc.getLastWebPreferences().contextIsolation,isolated);
    const state=await wc.executeJavaScript('({marker:typeof preloadMarker,pageSaw:pageSawPreload,require:typeof require,process:typeof process})');
    assert.deepEqual(state,{marker:isolated?'undefined':'string',pageSaw:isolated?'undefined':'string',require:'undefined',process:'undefined'});
    if(!isolated)assert.deepEqual(await wc.executeJavaScript("sharedProbe.ping('café 日本語')"),{sender:wc.id,value:'café 日本語'});
   }
   report.checks.push((isolated?'isolated':'main-world')+'-preload-navigation-preferences-and-node-global-policy');
  }
  report.success=true;
 }catch(e){report.error=e.stack;}
 finally{
  for(const w of windows)if(!w.isDestroyed())w.destroy();ipcMain.removeHandler('isolation:ping');
  const dir=path.join(app.getPath('userData'),'electromux-context-isolation-test');fs.mkdirSync(dir,{recursive:true});fs.writeFileSync(path.join(dir,'result.json'),JSON.stringify(report,null,2));app.exit(report.success?0:1);
 }
});
