// Original public executeJavaScript APIs, no application-IPC simulation.
const {app,BrowserWindow,webContents}=require('electron');
const assert=require('node:assert/strict');const fs=require('node:fs');const path=require('node:path');
const directory=process.env.ELECTROMUX_EVIDENCE_DIR ||
  path.join(app.getPath('userData'),'electromux-electron-frame-test');
fs.mkdirSync(directory,{recursive:true});
const report={pid:process.pid,phase:'startup',success:false,ticks:0,rendererIpc:false};
const write=()=>fs.writeFileSync(path.join(directory,'result.json'),JSON.stringify(report));
const delay=ms=>new Promise(resolve=>setTimeout(resolve,ms));
const bounded=async promise=>{
  let timer;try{return await Promise.race([promise,new Promise((_resolve,reject)=>{
    timer=setTimeout(()=>reject(new Error('ElectronFrame reply timed out')),5000);
  })]);}finally{clearTimeout(timer);}
};
app.on('window-all-closed',()=>{});write();
app.whenReady().then(async()=>{
  const window=new BrowserWindow({show:false});const wc=window.webContents;
  const page=n=>'data:text/html,'+encodeURIComponent('<title>Frame '+n+'</title><p>page</p>');
  try {
    await window.loadURL(page(1));
    assert.equal(await bounded(wc.executeJavaScript('6*7')),42);
    const state=await wc.executeJavaScript('({title:document.title,node:typeof require,process:typeof process})');
    assert.deepEqual(state,{title:'Frame 1',node:'undefined',process:'undefined'});
    const cloned=await wc.executeJavaScript(`(()=>{const x={n:123n,bytes:new Uint8Array([1,2,255]),map:new Map([['answer',42]])};x.self=x;return x})()`);
    assert.equal(cloned.n,123n);assert.deepEqual([...cloned.bytes],[1,2,255]);
    assert.equal(cloned.map.get('answer'),42);assert.strictEqual(cloned.self,cloned);
    const large=await wc.executeJavaScript('new Uint8Array(200000).fill(123)');
    assert.equal(large.length,200000);assert(large.every(value=>value===123));
    assert.equal(await wc.executeJavaScript('new Promise(resolve=>setTimeout(()=>resolve(81),30))'),81);
    await assert.rejects(wc.executeJavaScript('throw new TypeError("sync-throw")'),/Script failed to execute/);
    await assert.rejects(wc.executeJavaScript('Promise.reject(new TypeError("frame-reject"))'),
      error=>error.name==='TypeError' && error.message==='frame-reject');
    await assert.rejects(wc.executeJavaScript('Promise.reject("literal-rejection")'),error=>error==='literal-rejection');
    await assert.rejects(wc.executeJavaScript('(()=>{})'),/clon/i);
    await wc.executeJavaScript('globalThis.electromuxWorld=41');
    assert.equal(await wc.executeJavaScriptInIsolatedWorld(1001,[{code:'globalThis.electromuxWorld=99;electromuxWorld'}]),99);
    assert.equal(await wc.executeJavaScript('electromuxWorld'),41);
    assert.equal(await wc.executeJavaScriptInIsolatedWorld(1001,[{code:'typeof require'}]),'undefined');
    assert.equal(await wc.executeJavaScript('navigator.userActivation.isActive',true),true);
    report.roundTrips=true;report.structuredClone=true;report.largePayload=true;
    report.asyncAndErrors=true;report.isolatedWorlds=true;
    const pending=wc.executeJavaScript('new Promise(()=>{})');
    const navigationRejected=assert.rejects(pending,/disposed|removed|destroyed|cancel/i);
    await delay(50);await window.loadURL(page(2));await bounded(navigationRejected);
    assert.equal(await wc.executeJavaScript('document.title'),'Frame 2');
    report.navigationInvalidatesReply=true;
    if(process.platform==='android') {
      const references=webContents.getAllWebContents().filter(contents=>contents.getType()==='remote');
      assert(references.length>0);
      for(const reference of references)await bounded(assert.rejects(
        reference.executeJavaScript('globalThis.electromuxUnexpected=1'),/disposed|managed/i));
      report.referenceDenied=true;
    }
    const dying=wc.executeJavaScript('new Promise(()=>{})');
    const destroyedRejected=assert.rejects(dying,/disposed|removed|destroyed|cancel/i);
    await delay(50);
    const closed=new Promise(resolve=>window.once('closed',resolve));window.destroy();
    await bounded(destroyedRejected);await closed;report.destructionInvalidatesReply=true;
  } finally {
    if(!window.isDestroyed())await new Promise(resolve=>{window.once('closed',resolve);window.destroy();});
  }
  report.phase='complete';report.success=true;write();
  if(process.env.ELECTROMUX_FRAME_API_EXIT==='1')app.exit(0);
  else setInterval(()=>{report.ticks++;write();},1000);
}).catch(error=>{
  report.phase='failed';report.error=String(error.stack);write();
  if(process.env.ELECTROMUX_FRAME_API_EXIT==='1')app.exit(1);
});
