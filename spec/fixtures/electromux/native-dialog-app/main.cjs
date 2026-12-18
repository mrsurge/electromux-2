// Ordinary Electron app: original public dialog validation and async message cancellation.
const {app,BrowserWindow,dialog}=require('electron');
const assert=require('node:assert/strict');
const fs=require('node:fs');
const path=require('node:path');
const report={success:false,platform:process.platform,electron:process.versions.electron,checks:[]};
app.whenReady().then(async()=>{
  let window;
  try {
    assert.equal(typeof dialog.showMessageBox,'function');
    assert.equal(typeof dialog.showOpenDialog,'function');
    for(const options of [{type:'invalid'},{title:1},{message:1},{buttons:'OK'},{checkboxChecked:true}])
      assert.throws(()=>dialog.showMessageBox(options));
    for(const options of [{title:1},{defaultPath:1},{buttonLabel:1},{properties:'openFile'}])
      assert.throws(()=>dialog.showOpenDialog(options));
    for(const options of [{title:1},{defaultPath:1},{buttonLabel:1},{message:1},{nameFieldLabel:1}])
      assert.throws(()=>dialog.showSaveDialog(options));
    report.checks.push('original-public-dialog-exports-validation');
    window=new BrowserWindow({width:400,height:400});
    window.removeMenu();
    await window.loadURL('data:text/html,<title>Standard dialog regression</title><p>Public Electron dialog fixture</p>');
    await new Promise(resolve=>setTimeout(resolve,600));
    for(let index=0;index<2;index++) {
      const controller=new AbortController();
      const promise=dialog.showMessageBox(window,{
        title:'Dialog lifecycle test',message:'This dialog closes automatically',
        detail:'Original standard Electron API; no private host binding.',
        buttons:['Proceed','Cancel','Other'],defaultId:0,cancelId:1,
        checkboxLabel:'Remember',checkboxChecked:index===1,signal:controller.signal
      });
      assert.equal(typeof promise.then,'function');
      setTimeout(()=>controller.abort(),500);
      assert.deepEqual(await promise,{response:1,checkboxChecked:index===1});
    }
    report.checks.push('standard-async-message-abort-result-checkbox-single-completion');
    if(process.platform==='android') {
      for (const presentationHints of [null, [], {id:1}, {classes:'picker'}, {buttons:[]},
          {parts:{unknown:{}}}, {parts:{row:{parts:{}}}}, {parts:{path:{style:{padding:8}}}}]) {
        assert.throws(()=>dialog.showOpenDialog(window,{presentationHints}),TypeError);
        assert.throws(()=>dialog.showSaveDialog(window,{presentationHints}),TypeError);
      }
      report.checks.push('android-picker-presentation-metadata-validation');
      assert.throws(()=>dialog.showOpenDialogSync(window,{properties:['createDirectory']}),/currently supports/);
      assert.throws(()=>dialog.showSaveDialogSync(window,{properties:['createDirectory']}),/supports showHiddenFiles/);
      report.checks.push('android-unsupported-sync-file-properties-explicit');
    }
    report.success=true;
  } catch(error) {report.error=String(error.stack);}
  finally {if(window&&!window.isDestroyed())window.destroy();}
  const output=path.join(app.getPath('userData'),'electromux-native-dialog-test');
  fs.mkdirSync(output,{recursive:true});fs.writeFileSync(path.join(output,'result.json'),JSON.stringify(report,null,2));
  console.log('ELECTROMUX_DIALOG_RESULT '+JSON.stringify(report));app.exit(report.success?0:1);
});
