// Standard Electron sync-file API validation and Android owner-lifetime checks.
const {app,BrowserWindow,dialog,ipcMain}=require('electron');
const assert=require('node:assert/strict');
const fs=require('node:fs');const path=require('node:path');
const report={success:false,platform:process.platform,checks:[],calls:[]};
app.on('window-all-closed',()=>{});
app.whenReady().then(async()=>{
  let owner;let token;let received=false;
  const receive=(event,value)=>{
    if(owner&&!owner.isDestroyed()&&event.sender===owner.webContents&&value===token){received=true;owner.destroy();}
  };
  ipcMain.on('sync-probe:complete',receive);
  try {
    // Adapted from spec/api-dialog.spec.ts; both overloads use the upstream wrapper.
    const common=[['title',300,'Title'],['buttonLabel',[],'Button label'],['defaultPath',{},'Default path'],['message',{},'Message']];
    for(const [method,extra] of [['showOpenDialogSync',[['properties',false,'Properties']]],['showSaveDialogSync',[['nameFieldLabel',{},'Name field label']]]]) {
      for(const [key,value,label] of [...common,...extra]) {
        const message=label+(key==='properties'?' must be an array':' must be a string');
        assert.throws(()=>dialog[method]({[key]:value}),{name:'TypeError',message});
        report.checks.push(method+':'+key);
      }
    }
    if(process.platform==='android') {
      for(const method of ['showOpenDialogSync','showSaveDialogSync']) {
        owner=new BrowserWindow({width:420,height:320,webPreferences:{sandbox:true,contextIsolation:true,nodeIntegration:false,preload:path.join(__dirname,'preload.cjs')}});
        owner.removeMenu();await owner.loadFile(path.join(__dirname,'index.html'));
        await new Promise(resolve=>setTimeout(resolve,600));
        token=method;received=false;
        await owner.webContents.executeJavaScript(`setTimeout(()=>syncProbe.complete(${JSON.stringify(token)}),700);true`);
        let timerFired=false;const timer=setTimeout(()=>{timerFired=true;},30);
        const options={title:'Sync file owner lifetime test',defaultPath:app.getPath('userData')};
        if(method==='showOpenDialogSync')options.properties=['openFile'];
        const result=dialog[method](owner,options);
        assert.equal(result,undefined);assert(received);assert.equal(timerFired,false);
        await new Promise(resolve=>setTimeout(resolve,100));assert(timerFired);clearTimeout(timer);
        for(let i=0;i<40&&!owner.isDestroyed();i++)await new Promise(resolve=>setTimeout(resolve,50));
        assert(owner.isDestroyed());
        report.calls.push({method,canceledWithUndefined:true,ownerDestroyed:true,ipcReceived:received,libuvResumed:true});
      }
    }
    report.success=true;
  } catch(error){report.error=String(error.stack);}
  finally {
    ipcMain.removeListener('sync-probe:complete',receive);
    if(owner&&!owner.isDestroyed())owner.destroy();
    const dir=path.join(app.getPath('userData'),'electromux-sync-files-test');fs.mkdirSync(dir,{recursive:true});
    fs.writeFileSync(path.join(dir,'result.json'),JSON.stringify(report,null,2));
    console.log('ELECTROMUX_SYNC_FILES_RESULT '+JSON.stringify(report));app.exit(report.success?0:1);
  }
});
