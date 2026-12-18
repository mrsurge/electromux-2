// Public Electron frame events; identical fixture on desktop and Android.
const {app,BrowserWindow,webFrameMain}=require('electron');
const assert=require('node:assert/strict');
const fs=require('node:fs');
const path=require('node:path');
const http=require('node:http');
const directory=process.env.ELECTROMUX_EVIDENCE_DIR ||
  path.join(app.getPath('userData'),'electromux-frame-events-test');
fs.mkdirSync(directory,{recursive:true});
const report={pid:process.pid,phase:'startup',success:false,ticks:0,rendererIpc:false};
const write=()=>fs.writeFileSync(path.join(directory,'result.json'),JSON.stringify(report));
const delay=ms=>new Promise(resolve=>setTimeout(resolve,ms));
const wait=async predicate=>{
  for(let i=0;i<150;i++){if(predicate())return;await delay(50);}
  throw new Error('Timed out waiting for frame events');
};
app.on('window-all-closed',()=>{});write();
app.whenReady().then(async()=>{
  let remove=false;
  const server=http.createServer((req,res)=>{
    if(req.url==='/command'){res.end(remove?'remove':'keep');return;}
    res.setHeader('Content-Type','text/html; charset=utf-8');
    if(req.url==='/child'){res.end('<title>Child events</title>child');return;}
    res.end(`<title>Frame events</title><iframe src="/child"></iframe><script>
      setInterval(async()=>{if(await(await fetch('/command')).text()==='remove')
        document.querySelector('iframe')?.remove();},30);</script>`);
  });
  await new Promise(resolve=>server.listen(0,'127.0.0.1',resolve));
  const window=new BrowserWindow({show:false});const wc=window.webContents;
  const root=wc.mainFrame;let rootReady=0;
  root.on('dom-ready',()=>rootReady++);
  const events=[];const ready=[];
  wc.on('frame-created',(_event,details)=>{
    try {
      const frame=details.frame;
      assert(frame);assert.strictEqual(details.frame,frame);
      assert.strictEqual(webFrameMain.fromId(frame.processId,frame.routingId),frame);
      events.push({frame,details,processId:frame.processId,routingId:frame.routingId});
      frame.on('dom-ready',()=>ready.push(frame));
    } catch(error){report.eventError=String(error.stack);write();}
  });
  try {
    await window.loadURL('http://127.0.0.1:'+server.address().port+'/');
    await wait(()=>root.frames.length===1 && ready.includes(root.frames[0]));
    const child=root.frames[0];
    assert.equal(rootReady,1);assert.strictEqual(child.parent,root);
    const childEvents=events.filter(value=>value.frame===child);
    assert.equal(childEvents.length,1);
    assert.equal(ready.filter(value=>value===child).length,1);
    assert(!report.eventError,report.eventError);
    remove=true;await wait(()=>child.isDestroyed());
    assert.equal(childEvents[0].details.frame,null);
    assert.equal(webFrameMain.fromId(childEvents[0].processId,childEvents[0].routingId),undefined);
    report.lazyFrameAccessor=true;report.childCreatedBeforeDomReady=true;
    report.mainFrameDomReady=true;report.staleAccessorSafe=true;
    const closed=new Promise(resolve=>window.once('closed',resolve));window.destroy();await closed;
    await wait(()=>root.isDestroyed());
    assert.throws(()=>root.url,/disposed/);
    report.destroyedFramesInvalidated=true;
  } finally {
    if(!window.isDestroyed())await new Promise(resolve=>{window.once('closed',resolve);window.destroy();});
    server.closeAllConnections();await new Promise(resolve=>server.close(resolve));
  }
  report.phase='complete';report.success=true;write();
  if(process.env.ELECTROMUX_EVENTS_EXIT==='1')app.exit(0);
  else setInterval(()=>{report.ticks++;write();},1000);
}).catch(error=>{
  report.phase='failed';report.error=String(error.stack);write();
  if(process.env.ELECTROMUX_EVENTS_EXIT==='1')app.exit(1);
});
