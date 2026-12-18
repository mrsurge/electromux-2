// External driver changes system night mode while each synchronous dialog is open.
const {app,BrowserWindow,dialog}=require('electron');
const assert=require('node:assert/strict');const fs=require('node:fs');const path=require('node:path');
app.on('window-all-closed',()=>{});
app.whenReady().then(async()=>{
  const output=path.join(app.getPath('userData'),'electromux-sync-config-test');fs.mkdirSync(output,{recursive:true});
  const run=Date.now();const report={success:false,run,platform:process.platform,calls:[]};let owner;
  const progress=(phase,dark)=>fs.writeFileSync(path.join(output,'progress.json'),JSON.stringify({run,phase,dark}));
  try {
    owner=new BrowserWindow({width:440,height:360});owner.removeMenu();
    await owner.loadURL('data:text/html,<h2>Sync configuration qualification</h2><script>window.retentionNonce=Math.random()</script>');
    await new Promise(resolve=>setTimeout(resolve,800));
    const contents=owner.webContents;const frame=contents.mainFrame;const nonce=await contents.executeJavaScript('retentionNonce');
    for(const method of ['showMessageBoxSync','showOpenDialogSync','showSaveDialogSync']) {
      const beforeDark=await contents.executeJavaScript("matchMedia('(prefers-color-scheme:dark)').matches");
      progress(method,beforeDark);
      let timerFired=false;const timer=setTimeout(()=>{timerFired=true;},50);
      const start=Date.now();
      const options={title:'Configuration '+method,...(method==='showMessageBoxSync'?{message:'Waiting for external configuration change',buttons:['OK','Cancel'],cancelId:1}:{defaultPath:output})};
      const result=dialog[method](owner,options);
      assert.equal(result,method==='showMessageBoxSync'?1:undefined);
      assert.equal(timerFired,false);assert(Date.now()-start>500,'dialog returned before external transition');
      for(let i=0;i<100;i++) {
        if(await contents.executeJavaScript("matchMedia('(prefers-color-scheme:dark)').matches")!==beforeDark)break;
        await new Promise(resolve=>setTimeout(resolve,50));
      }
      assert.equal(await contents.executeJavaScript("matchMedia('(prefers-color-scheme:dark)').matches"),!beforeDark);
      await new Promise(resolve=>setTimeout(resolve,300));assert(timerFired);clearTimeout(timer);
      assert(!owner.isDestroyed());assert.strictEqual(owner.webContents,contents);assert.strictEqual(contents.mainFrame,frame);
      assert.equal(await contents.executeJavaScript('retentionNonce'),nonce);
      report.calls.push({method,canceled:true,result:result===undefined?'undefined':result,windowId:owner.id,contentsId:contents.id,sameFrame:true,sameDOM:true,themeChanged:true,libuvResumed:true});
      progress(method+'-complete');
      await new Promise(resolve=>setTimeout(resolve,700));
    }
    report.success=true;progress('complete');
  }catch(error){report.error=String(error.stack);progress('failed');}
  finally {
    if(owner&&!owner.isDestroyed())owner.destroy();
    fs.writeFileSync(path.join(output,'result.json'),JSON.stringify(report,null,2));
    console.log('ELECTROMUX_SYNC_CONFIG_RESULT '+JSON.stringify(report));
  }
});
