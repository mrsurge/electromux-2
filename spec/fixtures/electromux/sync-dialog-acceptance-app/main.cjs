// User-driven native input acceptance. No injected taps or private dialog results.
const {app,BrowserWindow,dialog}=require('electron');
const assert=require('node:assert/strict');const fs=require('node:fs');const path=require('node:path');
const report={success:false,platform:process.platform,checks:[]};
// Android may return /data/data while userData uses /data/user/0. Compare
// filesystem identity, retaining the leaf name for a not-yet-created save file.
const resolvedPath=value=>{
  assert.equal(typeof value,'string');
  return fs.existsSync(value)?fs.realpathSync(value):path.join(fs.realpathSync(path.dirname(value)),path.basename(value));
};
const expectPaths=(actual,expected)=>{
  assert(Array.isArray(actual));
  assert.deepEqual(actual.map(resolvedPath).sort(),expected.map(resolvedPath).sort());
};
app.on('window-all-closed',()=>{});
app.whenReady().then(async()=>{
  const output=path.join(app.getPath('userData'),'electromux-sync-dialog-acceptance-test');
  fs.mkdirSync(output,{recursive:true});
  const seed=fs.mkdtempSync(path.join(output,'files-'));
  fs.writeFileSync(path.join(seed,'alpha.txt'),'alpha\n');fs.writeFileSync(path.join(seed,'beta.txt'),'beta\n');fs.mkdirSync(path.join(seed,'folder'));
  let owner;
  const phase=(name)=>fs.writeFileSync(path.join(output,'progress.json'),JSON.stringify({phase:name,checks:report.checks,seed}));
  const check=async(name,run)=>{phase(name);run();report.checks.push(name);await new Promise(resolve=>setTimeout(resolve,400));};
  try {
    owner=new BrowserWindow({width:440,height:360});owner.removeMenu();
    await owner.loadURL('data:text/html,<meta name="viewport" content="width=device-width"><h2>Synchronous dialog acceptance</h2><p>Follow each native dialog title. Results are recorded by the main process.</p>');
    await new Promise(resolve=>setTimeout(resolve,600));
    for(const [name,instruction,expected] of [['message-second','Tap Second',1],['message-cancel','Tap Cancel',2],['message-back','Press Android Back',2]])
      await check(name,()=>assert.equal(dialog.showMessageBoxSync(owner,{title:instruction,message:instruction,buttons:['First','Second','Cancel'],cancelId:2,defaultId:0}),expected));
    await check('open-single',()=>expectPaths(dialog.showOpenDialogSync(owner,{title:'Select alpha.txt, then Open',defaultPath:seed,properties:['openFile']}),[path.join(seed,'alpha.txt')]));
    await check('open-multiple',()=>{
      const result=dialog.showOpenDialogSync(owner,{title:'Long press alpha, select beta, Open',defaultPath:seed,properties:['openFile','multiSelections']});
      expectPaths(result,['alpha.txt','beta.txt'].map(name=>path.join(seed,name)));
    });
    await check('open-directory',()=>expectPaths(dialog.showOpenDialogSync(owner,{title:'Enter folder, then select it',defaultPath:seed,properties:['openDirectory']}),[path.join(seed,'folder')]));
    await check('open-parentless-cancel',()=>assert.equal(dialog.showOpenDialogSync({title:'Cancel this open dialog',defaultPath:seed,properties:['openFile']}),undefined));
    await check('save-new',()=>{
      const selected=dialog.showSaveDialogSync(owner,{title:'Save new.txt (keep its name)',defaultPath:path.join(seed,'new.txt')});
      assert.equal(resolvedPath(selected),resolvedPath(path.join(seed,'new.txt')));assert.equal(fs.existsSync(selected),false,'dialog must not create the file');
      fs.writeFileSync(selected,'written by Node after sync return\n');
    });
    await check('save-overwrite',()=>{
      assert.equal(resolvedPath(dialog.showSaveDialogSync(owner,{title:'Save alpha.txt; confirm overwrite',defaultPath:path.join(seed,'alpha.txt'),properties:['showOverwriteConfirmation']})),resolvedPath(path.join(seed,'alpha.txt')));
      assert.equal(fs.readFileSync(path.join(seed,'alpha.txt'),'utf8'),'alpha\n','picker must not overwrite file itself');
    });
    await check('save-parentless-cancel',()=>assert.equal(dialog.showSaveDialogSync({title:'Cancel this save dialog',defaultPath:path.join(seed,'cancel.txt')}),undefined));
    report.success=true;phase('complete');
  }catch(error){report.error=String(error.stack);phase('failed');}
  finally {
    if(owner&&!owner.isDestroyed())owner.destroy();
    fs.writeFileSync(path.join(output,'result.json'),JSON.stringify({...report,seed},null,2));
    console.log('ELECTROMUX_SYNC_DIALOG_ACCEPTANCE '+JSON.stringify(report));
    // Leave process alive for inspection; the harness restores the original app.
  }
});
