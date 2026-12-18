const {app,BrowserWindow,ipcMain}=require('electron');
const fs=require('node:fs'),path=require('node:path'),assert=require('node:assert/strict');
const report={success:false,checks:[],states:[]};const windows=[];const loaded=new Map();
app.on('window-all-closed',()=>{});
ipcMain.handle('unsandboxed:ping',(event,value)=>({sender:event.sender.id,value}));
ipcMain.on('unsandboxed:loaded',(event,state)=>loaded.set(event.sender.id,state));
const pause=ms=>new Promise(r=>setTimeout(r,ms));
app.whenReady().then(async()=>{
 try{
  const uid=Number(fs.readFileSync('/proc/self/status','utf8').match(/^Uid:\s+(\d+)/m)[1]);
  const sandboxed=new BrowserWindow({show:false,webPreferences:{preload:path.join(__dirname,'sandboxed-preload.cjs')}});windows.push(sandboxed);
  await sandboxed.loadURL('data:text/html,<title>Sandboxed coexistence probe</title>');
  assert.deepEqual(await sandboxed.webContents.executeJavaScript('sandboxedProbe.state()'),{sandboxed:true,fsAvailable:false});
  for(const isolated of [false,true]){
   const w=new BrowserWindow({show:false,webPreferences:{sandbox:false,contextIsolation:isolated,nodeIntegration:false,preload:path.join(__dirname,'preload.cjs')}});windows.push(w);
   let previous;
   for(let round=0;round<2;round++){
    loaded.delete(w.webContents.id);await w.loadURL('data:text/html,<title>Unsandboxed preload probe</title>');
    for(let i=0;i<80&&!loaded.has(w.webContents.id);i++)await pause(100);
    const state=await w.webContents.executeJavaScript('nodePreloadProbe.state()');
    assert.notEqual(state.pid,process.pid);assert.equal(state.uid,uid);assert.equal(state.contextIsolated,isolated);assert.equal(state.module,'local-module-café-日本語');assert.equal(state.node,process.versions.node);
    if(previous)assert.notEqual(state.instance,previous);previous=state.instance;
    assert.deepEqual(await w.webContents.executeJavaScript("nodePreloadProbe.ping('IPC-café-日本語')"),{sender:w.webContents.id,value:'IPC-café-日本語'});
    assert.deepEqual(await w.webContents.executeJavaScript('({require:typeof require,process:typeof process})'),{require:'undefined',process:'undefined'});
    assert.equal(w.webContents.getLastWebPreferences().sandbox,false);report.states.push(state);
   }
   report.checks.push('unsandboxed-'+(isolated?'isolated':'main-world')+'-node-fs-local-module-ipc-and-navigation');
  }
  await sandboxed.reload();
  for(let i=0;i<80;i++){
   try{if(await sandboxed.webContents.executeJavaScript('typeof sandboxedProbe!=="undefined"'))break;}catch{}
   await pause(100);
  }
  assert.deepEqual(await sandboxed.webContents.executeJavaScript('sandboxedProbe.state()'),{sandboxed:true,fsAvailable:false});
  assert.deepEqual(await sandboxed.webContents.executeJavaScript("sandboxedProbe.ping('still-sandboxed')"),{sender:sandboxed.webContents.id,value:'still-sandboxed'});
  assert.equal(sandboxed.webContents.getLastWebPreferences().sandbox,true);
  assert.notEqual(report.states[0].pid,report.states[2].pid);
  report.checks.push('sandboxed-window-coexists-and-remains-restricted-after-unsandboxed-navigation');
  report.success=true;
 }catch(e){report.error=e.stack;}
 finally{
  for(const w of windows)if(!w.isDestroyed())w.destroy();ipcMain.removeHandler('unsandboxed:ping');
  const dir=path.join(app.getPath('userData'),'electromux-unsandboxed-preload-test');fs.mkdirSync(dir,{recursive:true});fs.writeFileSync(path.join(dir,'result.json'),JSON.stringify(report,null,2));app.exit(report.success?0:1);
 }
});
