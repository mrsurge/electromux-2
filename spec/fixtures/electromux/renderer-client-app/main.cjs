// Public Electron app; native log evidence separately verifies the AW extension.
const {app,BrowserWindow,session}=require('electron');
const assert=require('node:assert/strict');const http=require('node:http');
const fs=require('node:fs');const path=require('node:path');
const directory=process.env.ELECTROMUX_EVIDENCE_DIR ||
  path.join(app.getPath('userData'),'electromux-renderer-client-test');
fs.mkdirSync(directory,{recursive:true});
const report={pid:process.pid,phase:'startup',success:false,ticks:0,rendererIpc:false};
const write=()=>fs.writeFileSync(path.join(directory,'result.json'),JSON.stringify(report));
const delay=ms=>new Promise(resolve=>setTimeout(resolve,ms));
app.on('window-all-closed',()=>{});write();
app.whenReady().then(async()=>{
  const server=http.createServer((req,res)=>{
    res.setHeader('Content-Type','text/html; charset=utf-8');
    if(req.url==='/child') {
      res.end('<title>Child</title><script>window.name="child-script-ran";</script>');
    } else {
      res.end('<title>Initial</title><script>document.title="Root script ran";</script><iframe name="child" src="/child"></iframe>');
    }
  });
  await new Promise(resolve=>server.listen(0,'127.0.0.1',resolve));
  const window=new BrowserWindow({show:false});
  try {
    assert.strictEqual(window.webContents.session,session.defaultSession);
    await window.loadURL('http://127.0.0.1:'+server.address().port+'/');
    const root=window.webContents.mainFrame;
    for(let i=0;i<150 && (root.frames.length!==1 || root.frames[0].name!=='child-script-ran');i++)await delay(50);
    assert.equal(window.webContents.getTitle(),'Root script ran');
    assert.equal(root.frames.length,1);const child=root.frames[0];
    assert.equal(child.name,'child-script-ran');assert.strictEqual(child.parent,root);
    report.frames=[root,child].map((frame,i)=>({role:i?'child':'main',token:frame.frameToken,
      rendererPid:frame.osProcessId,chromiumProcessId:frame.processId,origin:frame.origin}));
    assert(report.frames.every(frame=>frame.rendererPid>0 && frame.token));
    assert.notEqual(report.frames[0].token,report.frames[1].token);
    report.upstreamPageJavaScript=true;report.nativeFrames=true;report.defaultSession=true;
  } finally {
    await new Promise(resolve=>{window.once('closed',resolve);window.destroy();});
    server.closeAllConnections();await new Promise(resolve=>server.close(resolve));
  }
  report.phase='complete';report.success=true;write();
  if(process.env.ELECTROMUX_RENDERER_EXIT==='1')app.exit(0);
  else setInterval(()=>{report.ticks++;write();},1000);
}).catch(error=>{
  report.phase='failed';report.error=String(error.stack);write();
  if(process.env.ELECTROMUX_RENDERER_EXIT==='1')app.exit(1);
});
