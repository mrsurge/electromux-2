// Identical public frame identity/lifetime checks on desktop Electron and Android.
const {app,BrowserWindow,webFrameMain}=require('electron');
const assert=require('node:assert/strict');
const http=require('node:http');
const fs=require('node:fs');
const path=require('node:path');
const directory=process.env.ELECTROMUX_EVIDENCE_DIR ||
  path.join(app.getPath('userData'),'electromux-frame-lifetime-test');
fs.mkdirSync(directory,{recursive:true});
const report={pid:process.pid,phase:'startup',success:false,ticks:0,rendererIpc:false};
const write=()=>fs.writeFileSync(path.join(directory,'result.json'),JSON.stringify(report));
const delay=ms=>new Promise(resolve=>setTimeout(resolve,ms));
const wait=async predicate=>{
  for(let i=0;i<150;i++) {if(predicate())return;await delay(50);}
  throw new Error('Timed out waiting for frame lifecycle');
};
app.on('window-all-closed',()=>{});
assert.throws(()=>webFrameMain.fromId(-1,-1),/only after app ready/);
write();
app.whenReady().then(async()=>{
  let remove=false;
  const server=http.createServer((req,res)=>{
    res.setHeader('Cache-Control','no-store');
    if(req.url==='/command') {res.end(remove?'remove':'keep');return;}
    res.setHeader('Content-Type','text/html; charset=utf-8');
    if(req.url==='/child') {res.end('<title>Child frame</title>child');return;}
    res.end(`<title>Frame test</title><iframe name="child" src="/child"></iframe>
      <script>setInterval(async()=>{if(await(await fetch('/command')).text()==='remove')
        document.querySelector('iframe')?.remove();},30);</script>`);
  });
  await new Promise(resolve=>server.listen(0,'0.0.0.0',resolve));
  const port=server.address().port;
  const window=new BrowserWindow({show:false});
  const wc=window.webContents;
  try {
    const initial=wc.mainFrame;
    const nodeId=initial.frameTreeNodeId;
    await window.loadURL('http://127.0.0.1:'+port+'/');
    const root=wc.mainFrame;
    assert.strictEqual(root,initial);
    assert.equal(root.frameTreeNodeId,nodeId);
    assert.strictEqual(root.top,root);assert.equal(root.parent,null);
    assert.strictEqual(webFrameMain.fromId(root.processId,root.routingId),root);
    assert.strictEqual(webFrameMain.fromFrameToken(root.processId,root.frameToken),root);
    await wait(()=>root.frames.length===1 && root.frames[0].url.endsWith('/child'));
    const child=root.frames[0];const childProcess=child.processId,childRouting=child.routingId;
    const childToken=child.frameToken;
    assert.equal(child.name,'child');assert.strictEqual(child.parent,root);
    assert.strictEqual(child.top,root);assert(root.framesInSubtree.includes(child));
    assert.strictEqual(webFrameMain.fromId(childProcess,childRouting),child);
    assert.strictEqual(webFrameMain.fromFrameToken(childProcess,childToken),child);
    remove=true;
    await wait(()=>child.isDestroyed());
    assert.equal(child.detached,true);assert.equal(root.frames.length,0);
    assert.throws(()=>child.url,/disposed/);
    assert.equal(webFrameMain.fromId(childProcess,childRouting),undefined);
    assert.equal(webFrameMain.fromFrameToken(childProcess,childToken),null);
    report.childDisposal=true;
    const beforeToken=root.frameToken;
    remove=false;
    await window.loadURL('http://localhost:'+port+'/');
    assert.strictEqual(wc.mainFrame,root);assert.equal(root.frameTreeNodeId,nodeId);
    assert.notEqual(root.frameToken,beforeToken);
    assert.equal(root.origin,'http://localhost:'+port);
    assert.strictEqual(webFrameMain.fromId(root.processId,root.routingId),root);
    assert.strictEqual(webFrameMain.fromFrameToken(root.processId,root.frameToken),root);
    await wait(()=>root.frames.length===1 && root.frames[0].url.endsWith('/child'));
    const finalChild=root.frames[0];
    const closed=new Promise(resolve=>window.once('closed',resolve));window.destroy();await closed;
    await wait(()=>root.isDestroyed() && finalChild.isDestroyed());
    assert(root.isDestroyed());assert(finalChild.isDestroyed());
    assert.throws(()=>root.url,/disposed/);
    report.identity=true;report.frameTree=true;report.navigationSwap=true;
    report.windowDisposal=true;report.nodeId=nodeId;
  } finally {
    if(!window.isDestroyed()) await new Promise(resolve=>{window.once('closed',resolve);window.destroy();});
    server.closeAllConnections();await new Promise(resolve=>server.close(resolve));
  }
  report.success=true;report.phase='complete';write();
  if(process.env.ELECTROMUX_FRAME_EXIT==='1') app.exit(0);
  else setInterval(()=>{report.ticks++;write();},1000);
}).catch(error=>{
  report.phase='failed';report.error=String(error.stack);write();
  if(process.env.ELECTROMUX_FRAME_EXIT==='1') app.exit(1);
});
