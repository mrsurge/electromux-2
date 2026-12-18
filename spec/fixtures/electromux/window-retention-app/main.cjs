const {app,BrowserWindow,ipcMain}=require('electron');
const fs=require('node:fs'),path=require('node:path'),assert=require('node:assert/strict');
const binding=process._linkedBinding('electromux_window_surface_probe');
const windows=[],identities=[];
const report={success:false,ready:false,checks:[],steps:[]};
const delay=ms=>new Promise(resolve=>setTimeout(resolve,ms));
app.on('window-all-closed',()=>{});
ipcMain.handle('retention-probe:ping',(event,value)=>({sender:event.sender.id,value}));
app.whenReady().then(async()=>{
 const dir=path.join(app.getPath('userData'),'electromux-window-retention-test');fs.mkdirSync(dir,{recursive:true});
 const write=()=>fs.writeFileSync(path.join(dir,'result.json'),JSON.stringify(report,null,2));
 const wait=async fn=>{for(let i=0;i<60;i++){if(await fn())return;await delay(100);}throw Error('Transition timeout');};
 const dom=w=>w.webContents.executeJavaScript(`(async()=>({nonce:retentionNonce,text:document.querySelector('#editor').value,width:innerWidth,height:innerHeight,focused:document.hasFocus(),keyboardFocus:document.activeElement.id==='editor',ipc:await retentionProbe.ping('café 日本語')}))()`);
 const snapshot=async()=>Promise.all(windows.map(async(w,i)=>{
  assert(!w.isDestroyed());const d=await dom(w);
  assert.strictEqual(w.webContents,identities[i].contents);assert.strictEqual(w.webContents.mainFrame,identities[i].frame);
  assert.equal(d.nonce,identities[i].nonce);assert.equal(d.text,identities[i].text);
  assert.deepEqual(d.ipc,{sender:w.webContents.id,value:'café 日本語'});
  return {id:w.id,contents:w.webContents.id,minimized:w.isMinimized(),visible:w.isVisible(),focused:w.isFocused(),dom:d,native:JSON.parse(binding.windowDraggingState(w))};
 }));
 try{
  for(const floating of [false,true]){
   const w=new BrowserWindow({show:false,width:300,height:360,title:floating?'Shell lifecycle floating':'Shell lifecycle filled',presentationHints:{role:'document',presentation:floating?'floating':'fill',animation:'none'},webPreferences:{preload:path.join(__dirname,'preload.cjs'),sandbox:true,contextIsolation:true,nodeIntegration:false}});
   windows.push(w);await w.loadFile(path.join(__dirname,'index.html'));
   identities.push({contents:w.webContents,frame:w.webContents.mainFrame,...await dom(w)});w.show();
  }
  await delay(500);report.ready=true;report.steps.push({action:'ready',snapshot:await snapshot()});write();
  let previous='';let done=false;const deadline=Date.now()+20*60*1000;
  while(!done&&Date.now()<deadline){
   const command=path.join(dir,'command.json');if(!fs.existsSync(command)){await delay(100);continue;}
   const c=JSON.parse(fs.readFileSync(command,'utf8'));if(c.token===previous){await delay(100);continue;}previous=c.token;
   if(c.action==='minimize'){windows[1].minimize();await wait(()=>windows[1].isMinimized());}
   else if(c.action==='restore'){windows[1].restore();windows[1].focus();await wait(()=>!windows[1].isMinimized()&&windows[1].isFocused());}
   else if(c.action==='fill'){windows[1].maximize();await wait(()=>windows[1].isMaximized());}
   else if(c.action==='float'){windows[1].unmaximize();await wait(()=>!windows[1].isMaximized());}
   else if(c.action==='focus-filled'){windows[0].focus();await wait(()=>windows[0].isFocused());}
   else if(c.action==='focus-floating'){windows[1].focus();await wait(()=>windows[1].isFocused());}
   else if(c.action==='finish'){done=true;report.success=true;}
   else assert.equal(c.action,'capture');
   await delay(250);report.steps.push({token:c.token,action:c.action,label:c.label,snapshot:await snapshot()});write();
  }
  assert(done,'Qualification timed out');report.checks.push('all-snapshots-retain-window-contents-frame-document-text-and-real-ipc');
 }catch(error){report.success=false;report.error=String(error.stack);}
 finally{for(const w of windows.reverse())if(!w.isDestroyed())w.destroy();ipcMain.removeHandler('retention-probe:ping');write();}
});
