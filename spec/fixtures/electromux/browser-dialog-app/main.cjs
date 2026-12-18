// Same public Electron calls on desktop and Android. The test-only message-box
// stub proves browser -> original Electron JS policy, not physical native input.
const {app,BrowserWindow,dialog}=require('electron');
const assert=require('node:assert/strict');
const fs=require('node:fs');
const path=require('node:path');
const report={success:false,platform:process.platform,electron:process.versions.electron,checks:[]};
app.on('window-all-closed',()=>{}); // The fixture replaces its test window between cases.
const original=dialog.showMessageBox;
let window;
const calls=[];
let answer={response:0,checkboxChecked:false};
dialog.showMessageBox=async(parent,options)=>{
  assert.equal(parent,window);
  calls.push({message:options.message,buttons:options.buttons,checkboxLabel:options.checkboxLabel});
  return answer;
};
const timeout=setTimeout(()=>{
  report.error='Browser dialog fixture timed out';finish();
},20000);
function finish(){
  clearTimeout(timeout);dialog.showMessageBox=original;
  if(window&&!window.isDestroyed())window.destroy();
  const output=path.join(app.getPath('userData'),'electromux-browser-dialog-test');
  fs.mkdirSync(output,{recursive:true});fs.writeFileSync(path.join(output,'result.json'),JSON.stringify(report,null,2));
  console.log('ELECTROMUX_BROWSER_DIALOG_RESULT '+JSON.stringify(report));app.exit(report.success?0:1);
}
async function open(preferences={}){
  if(window&&!window.isDestroyed())window.destroy();
  window=new BrowserWindow({width:400,height:400,webPreferences:{sandbox:true,contextIsolation:true,nodeIntegration:false,...preferences}});
  window.removeMenu();
  await window.loadURL('data:text/html,<title>Browser dialogs</title><input id="text">');
}
app.whenReady().then(async()=>{
  try{
    await open();
    assert.equal(await window.webContents.executeJavaScript("alert('café 日本語'); 'continued'"),'continued');
    assert.equal(calls.at(-1).message,'café 日本語');
    assert.deepEqual(calls.at(-1).buttons,['OK']);
    assert.equal(await window.webContents.executeJavaScript("confirm('Accept?')"),true);
    assert.deepEqual(calls.at(-1).buttons,['OK','Cancel']);
    answer={response:1,checkboxChecked:false};
    assert.equal(await window.webContents.executeJavaScript("confirm('Cancel?')"),false);
    report.checks.push('real-browser-alert-confirm-through-original-message-box-policy-and-owner');
    await open({disableDialogs:true});
    const before=calls.length;
    assert.equal(await window.webContents.executeJavaScript("alert('Suppressed'); confirm('Suppressed')"),false);
    assert.equal(calls.length,before);
    report.checks.push('disableDialogs-no-presentation');
    await open({safeDialogs:true,safeDialogsMessage:'Stop these dialogs'});
    answer={response:0,checkboxChecked:false};
    assert.equal(await window.webContents.executeJavaScript("confirm('First')"),true);
    assert.equal(calls.at(-1).checkboxLabel,'');
    answer={response:0,checkboxChecked:true};
    assert.equal(await window.webContents.executeJavaScript("confirm('Second')"),true);
    assert.equal(calls.at(-1).checkboxLabel,'Stop these dialogs');
    const suppressed=calls.length;
    assert.equal(await window.webContents.executeJavaScript("confirm('Third')"),false);
    assert.equal(calls.length,suppressed);
    report.checks.push('safeDialogs-original-per-origin-checkbox-suppression');
    report.success=true;
  }catch(error){report.error=String(error.stack);}
  finish();
});
