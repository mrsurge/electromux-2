const {app,BrowserWindow,dialog,ipcMain}=require('electron');
const assert=require('node:assert/strict');
const fs=require('node:fs');const path=require('node:path');
const report={success:false,platform:process.platform,checks:[],calls:[]};
app.on('window-all-closed',()=>{});
app.whenReady().then(async()=>{
  let owner;let helper;let active;
  const actions=new Map();
  const receive=(event,token)=>{
    if(owner&&!owner.isDestroyed()&&event.sender===owner.webContents&&actions.has(token)) {
      actions.get(token)();return;
    }
    if(!active||event.sender!==owner.webContents||token!==active.token)return;
    active.received=true;
    active.controller.abort();
  };
  ipcMain.on('sync-probe:complete',receive);
  try {
    owner=new BrowserWindow({width:420,height:320,webPreferences:{sandbox:true,contextIsolation:true,nodeIntegration:false,preload:path.join(__dirname,'preload.cjs')}});
    report.upstreamContract=require('./upstream-contract.cjs')(dialog,owner);
    report.checks.push('upstream-shared-validation-adapted-to-sync');
    await owner.loadFile(path.join(__dirname,'index.html'));
    await new Promise(resolve=>setTimeout(resolve,600));
    const contents=owner.webContents;const frame=contents.mainFrame;
    const nonce=await contents.executeJavaScript('documentNonce');
    for(let i=0;i<3;i++) {
      active={token:'sync-'+i,controller:new AbortController(),received:false};
      if(process.platform==='android')await contents.executeJavaScript(`setTimeout(()=>syncProbe.complete(${JSON.stringify(active.token)}),500);true`);
      let timerFired=false;
      const timer=setTimeout(()=>{timerFired=true;},30);
      const started=Date.now();
      // Valid info/parented and error/parentless overloads mirror upstream's
      // TypeScript smoke examples, exercised here as real runtime calls.
      const options={title:'Synchronous message regression',message:'Synchronous result test.',type:i===0?'info':i===1?'error':'none',buttons:['Proceed','Cancel','Other'],cancelId:1,defaultId:0,...(process.platform==='android'?{signal:active.controller.signal}:{})};
      const response=i===1?dialog.showMessageBoxSync(options):dialog.showMessageBoxSync(owner,options);
      assert.equal(response,1);
      if(process.platform==='android')assert(active.received);
      if(process.platform==='android')assert.equal(timerFired,false,'libuv ran inside synchronous dialog');
      report.calls.push({overload:i===1?'parentless':'parented',type:options.type,response,ipcReceived:active.received,timerFiredBeforeReturn:timerFired,elapsedMs:Date.now()-started});
      await new Promise(resolve=>setTimeout(resolve,80));
      assert(timerFired,'libuv did not resume');clearTimeout(timer);
    }
    assert.strictEqual(owner.webContents,contents);assert.strictEqual(contents.mainFrame,frame);
    assert.equal(await contents.executeJavaScript('documentNonce'),nonce);
    report.checks.push('sync-integer-result-three-calls',process.platform==='android'?'renderer-ipc-cancellation':'external-native-dialog-cancellation','libuv-resumes-after-return','owner-contents-frame-dom-retained');
    if(process.platform==='android') {
      helper=new BrowserWindow({width:300,height:250});
      await helper.loadURL('data:text/html,<p>Nested synchronous dialog owner</p>');
      await new Promise(resolve=>setTimeout(resolve,300));
      const outer=new AbortController();const inner=new AbortController();const order=[];
      actions.set('nested-enter',()=>{
        order.push('enter');
        const value=dialog.showMessageBoxSync(helper,{message:'Inner synchronous dialog',buttons:['OK','Cancel'],cancelId:1,signal:inner.signal});
        assert.equal(value,1);order.push('inner-return');
      });
      actions.set('nested-cancel',()=>inner.abort());
      actions.set('outer-cancel',()=>outer.abort());
      await contents.executeJavaScript("setTimeout(()=>syncProbe.complete('nested-enter'),300);setTimeout(()=>syncProbe.complete('nested-cancel'),650);setTimeout(()=>syncProbe.complete('outer-cancel'),1000);true");
      assert.equal(dialog.showMessageBoxSync(owner,{message:'Outer synchronous dialog',buttons:['OK','Cancel'],cancelId:1,signal:outer.signal}),1);
      order.push('outer-return');assert.deepEqual(order,['enter','inner-return','outer-return']);
      report.nestedOrder=order;report.checks.push('nested-sync-scope-and-independent-cancel');
      actions.clear();helper.destroy();
      actions.set('destroy-owner',()=>owner.destroy());
      await contents.executeJavaScript("setTimeout(()=>syncProbe.complete('destroy-owner'),300);true");
      assert.equal(dialog.showMessageBoxSync(owner,{message:'Owner destruction test',buttons:['OK','Cancel'],cancelId:1}),1);
      // AW retires WebContents asynchronously after canceling the native dialog.
      for(let i=0;i<40&&!owner.isDestroyed();i++)await new Promise(resolve=>setTimeout(resolve,50));
      assert(owner.isDestroyed());report.checks.push('owner-destruction-cancels-sync-dialog');
      await new Promise(resolve=>setTimeout(resolve,80));
    }
    report.success=true;
  }catch(error){report.error=String(error.stack);}
  finally {
    ipcMain.removeListener('sync-probe:complete',receive);
    if(owner&&!owner.isDestroyed())owner.destroy();
    if(helper&&!helper.isDestroyed())helper.destroy();
    const dir=path.join(app.getPath('userData'),'electromux-sync-message-test');
    fs.mkdirSync(dir,{recursive:true});fs.writeFileSync(path.join(dir,'result.json'),JSON.stringify(report,null,2));
    console.log('ELECTROMUX_SYNC_MESSAGE_RESULT '+JSON.stringify(report));app.exit(report.success?0:1);
  }
});
