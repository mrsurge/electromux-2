const {app,BrowserWindow,ipcMain}=require('electron');
const fs=require('node:fs'),path=require('node:path'),assert=require('node:assert/strict');
app.on('window-all-closed',()=>{});
const directory=process.env.ELECTROMUX_EVIDENCE_DIR||path.join(app.getPath('userData'),'electromux-unsandboxed-recovery-test');
fs.mkdirSync(directory,{recursive:true});
const report={success:false,phase:'starting',events:[]};
const write=()=>fs.writeFileSync(path.join(directory,'result.json'),JSON.stringify(report,null,2));
write();
app.whenReady().then(async()=>{
 const windows=[];
 try{
  ipcMain.handle('unsandboxed-recovery:ping',(_e,v)=>v);
  for(let i=0;i<2;i++){
   const w=new BrowserWindow({show:false,webPreferences:{sandbox:false,contextIsolation:true,nodeIntegration:false,preload:path.join(__dirname,'preload.cjs')}});windows.push(w);
   w.webContents.on('render-process-gone',(_e,details)=>{report.events.push({id:w.id,...details});write();});
   await w.loadURL('data:text/html,<title>Unsandboxed recovery '+i+'</title>');
  }
  const [first,peer]=windows,contents=first.webContents;
  const before=await contents.executeJavaScript('recoveryProbe.state()');
  const peerBefore=await peer.webContents.executeJavaScript('recoveryProbe.state()');
  assert.notEqual(before.pid,peerBefore.pid);
  report.before=before;report.peerBefore=peerBefore;report.phase='armed';write();
  await new Promise((resolve,reject)=>{
   const timer=setTimeout(()=>reject(Error('crash signal timeout')),30000);
   contents.once('render-process-gone',()=>{clearTimeout(timer);resolve();});
  });
  await new Promise(resolve=>setTimeout(resolve,500));
  assert.strictEqual(first.webContents,contents);assert(!first.isDestroyed());
  await new Promise((resolve,reject)=>{
   const timer=setTimeout(()=>reject(Error('recovery reload timeout')),10000);
   contents.once('did-finish-load',()=>{clearTimeout(timer);resolve();});contents.reload();
  });
  const after=await contents.executeJavaScript('recoveryProbe.state()');
  assert.equal(after.uid,before.uid);assert.notEqual(after.pid,before.pid);assert.notEqual(after.instance,before.instance);
  assert.equal(await contents.executeJavaScript("recoveryProbe.ping('recovered-café-日本語')"),'recovered-café-日本語');
  assert.deepEqual(await peer.webContents.executeJavaScript('recoveryProbe.state()'),peerBefore);
  assert.equal(report.events.length,1);assert.equal(contents.getLastWebPreferences().sandbox,false);
  report.after=after;report.success=true;report.phase='complete';write();
 }catch(error){report.error=error.stack;report.phase='failed';write();}
 finally{for(const w of windows)if(!w.isDestroyed())w.destroy();app.exit(report.success?0:1);}
});
