// Ordinary Electron startup/error API fixture. Native dismissal is user-driven.
const {app,BrowserWindow,dialog}=require('electron');
const fs=require('node:fs');const path=require('node:path');const assert=require('node:assert/strict');
const report={success:false,platform:process.platform,checks:[],calls:[]};
const output=path.join(app.getPath('userData'),'electromux-error-box-test');fs.mkdirSync(output,{recursive:true});
const run=Date.now();
const progress=phase=>fs.writeFileSync(path.join(output,'progress.json'),JSON.stringify({run,phase}));
app.on('window-all-closed',()=>{});
try {
  // Adapted from spec/api-dialog.spec.ts:224-237, with the original native binding.
  for(const [args,pattern] of [[[],/Insufficient number of arguments/],[[3,'four'],/Error processing argument at index 0/],[['three',4],/Error processing argument at index 1/]])
    assert.throws(()=>dialog.showErrorBox(...args),pattern);
  report.checks.push('upstream-error-box-argument-validation');
  assert.equal(app.isReady(),false);
  progress('early');
  assert.equal(dialog.showErrorBox('Electromux early error Ω','Startup diagnostic — 日本語 😀'),undefined);
  assert.equal(app.isReady(),false);
  report.checks.push('before-ready-returns-undefined-without-entering-readiness');
  progress('early-returned');
}catch(error){report.error=String(error.stack);}
app.whenReady().then(async()=>{
  let owner;
  try {
    if(report.error)throw new Error(report.error);
    owner=new BrowserWindow({width:420,height:320});owner.removeMenu();
    await owner.loadURL('data:text/html,<h2>Error box qualification</h2><script>window.errorNonce=Math.random()</script>');
    await new Promise(resolve=>setTimeout(resolve,800));
    const contents=owner.webContents;const frame=contents.mainFrame;const nonce=await contents.executeJavaScript('errorNonce');
    for(const [phase,title,body] of [['ready-unicode','Error box Ω','Unicode: 日本語 😀\nPress OK to continue.'],['ready-empty','Empty-content error box','']]) {
      progress(phase);
      let timerFired=false;const timer=setTimeout(()=>{timerFired=true;},30);const start=Date.now();
      assert.equal(dialog.showErrorBox(title,body),undefined);
      assert(Date.now()-start>300,'expected native modal wait');
      if(process.platform==='android')assert.equal(timerFired,false,'libuv reentered during error box');
      await new Promise(resolve=>setTimeout(resolve,100));assert(timerFired);clearTimeout(timer);
      assert.strictEqual(owner.webContents,contents);assert.strictEqual(contents.mainFrame,frame);assert.equal(await contents.executeJavaScript('errorNonce'),nonce);
      report.calls.push({phase,returnValue:'undefined',elapsedMs:Date.now()-start,sameContents:true,sameFrame:true,sameDOM:true,libuvResumed:true});
    }
    report.success=true;
  }catch(error){report.error=String(error.stack);}
  finally {
    if(owner&&!owner.isDestroyed())owner.destroy();progress(report.success?'complete':'failed');
    fs.writeFileSync(path.join(output,'result.json'),JSON.stringify({...report,run},null,2));
    console.log('ELECTROMUX_ERROR_BOX_RESULT '+JSON.stringify(report));
  }
});
