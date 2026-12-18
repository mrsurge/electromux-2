// Same ordinary app on official Electron and Android; no renderer IPC simulation.
const {app,BrowserWindow,webContents}=require('electron');
const {EventEmitter}=require('node:events');
const assert=require('node:assert/strict');
const fs=require('node:fs');const path=require('node:path');
const directory=process.env.ELECTROMUX_EVIDENCE_DIR ||
  path.join(app.getPath('userData'),'electromux-web-contents-init-test');
fs.mkdirSync(directory,{recursive:true});
const report={pid:process.pid,phase:'startup',success:false,ticks:0,rendererIpc:false,
  contentsCreated:[],windowsCreated:[],order:[]};
const write=()=>fs.writeFileSync(path.join(directory,'result.json'),JSON.stringify(report));
const failures=[];const instances=new Map();
app.on('window-all-closed',()=>{});
app.on('web-contents-created',(event,contents)=>{
  if(contents.getType()!=='window')return;
  try {
    assert(!instances.has(contents.id),'duplicate web-contents-created');
    assert.strictEqual(event.sender,contents);
    assert.equal(Object.getOwnPropertyDescriptor(contents,'id').writable,false);
    assert.equal(Object.getOwnPropertyDescriptor(contents,'navigationHistory').writable,false);
    assert(contents.ipc instanceof EventEmitter);
    assert.strictEqual(contents.ipc,contents.ipc);
    assert.equal(typeof contents.ipc.handle,'function');
    assert(contents.listenerCount('-will-add-new-contents')>0);
    assert(contents.listenerCount('-run-dialog')>0);
    assert.strictEqual(webContents.fromId(contents.id),contents);
    assert.strictEqual(webContents.fromFrame(contents.mainFrame),contents);
    assert(webContents.getAllWebContents().includes(contents));
    instances.set(contents.id,contents);report.contentsCreated.push(contents.id);
    report.order.push('contents:'+contents.id);
  } catch(error){failures.push(String(error.stack));}
});
app.on('browser-window-created',(_event,window)=>{
  try {
    const contents=window.webContents;
    assert.strictEqual(instances.get(contents.id),contents);
    assert(!report.windowsCreated.includes(window.id));
    report.windowsCreated.push(window.id);report.order.push('window:'+contents.id);
  } catch(error){failures.push(String(error.stack));}
});
write();
app.whenReady().then(async()=>{
  const windows=[];const retained=[];
  try {
    for(let i=0;i<3;i++) {
      const window=new BrowserWindow({show:false});windows.push(window);
      const contents=window.webContents;
      const id=contents.id;const frame=contents.mainFrame;
      retained.push({contents,id,frame});
      await window.loadURL('data:text/html,<title>Initialization '+i+'</title>');
      assert.equal(contents.getTitle(),'Initialization '+i);
      assert.strictEqual(webContents.fromId(id),contents);
      assert.strictEqual(webContents.fromFrame(contents.mainFrame),contents);
      assert.deepEqual(contents.navigationHistory.getAllEntries().map(x=>x.title),['Initialization '+i]);
    }
    assert.deepEqual(failures,[]);
    assert.equal(report.contentsCreated.length,3);assert.equal(report.windowsCreated.length,3);
    assert.deepEqual(report.order,report.contentsCreated.flatMap(id=>['contents:'+id,'window:'+id]));
    report.originalJsInitialization=true;report.creationOrdering=true;
    report.nativeLookupIdentity=true;
  } finally {
    await Promise.all(windows.map(window=>new Promise(resolve=>{
      if(window.isDestroyed())return resolve();window.once('closed',resolve);window.destroy();
    })));
  }
  for(const {contents,id,frame} of retained) {
    for(let i=0;i<150 && !contents.isDestroyed();i++)await new Promise(resolve=>setTimeout(resolve,50));
    assert(contents.isDestroyed());assert.equal(contents.id,id);
    assert(!webContents.fromId(id));assert(!webContents.getAllWebContents().includes(contents));
    assert(!webContents.fromFrame(frame));
  }
  report.destroyedIdentity=true;report.phase='complete';report.success=true;write();
  if(process.env.ELECTROMUX_INIT_EXIT==='1')app.exit(0);
  else setInterval(()=>{report.ticks++;write();},1000);
}).catch(error=>{
  report.phase='failed';report.error=String(error.stack);report.failures=failures;write();
  if(process.env.ELECTROMUX_INIT_EXIT==='1')app.exit(1);
});
