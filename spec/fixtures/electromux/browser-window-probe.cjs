// Public BrowserWindow/native WebContents navigation. No renderer preload/IPC.
const {app, BaseWindow, BrowserWindow, session} = require('electron');
const assert = require('node:assert/strict');
const fs = require('node:fs');
const path = require('node:path');
const http = require('node:http');
const directory = path.join(app.getPath('userData'), 'electromux-browser-windows-test');
fs.mkdirSync(directory, {recursive:true});
const report = {pid:process.pid,success:false,phase:'startup',ticks:0,
  browserWindow:true,rendererIpc:false,created:[],closed:[],destroyedContents:[]};
const write = () => fs.writeFileSync(path.join(directory,'result.json'),JSON.stringify(report));
const fail = error => {report.success=false;report.phase='failed';report.error=String(error.stack);write();};
const delay = ms => new Promise(resolve=>setTimeout(resolve,ms));
app.on('browser-window-created', (_event, window) => report.created.push(window.id));
if (!app.isReady()) {
  assert.throws(()=>new BrowserWindow({show:false}),/before app is ready/);
  report.preReadyRejected=true;
}
write();
app.whenReady().then(async()=>{
  report.readyWithActivity=true;
  const platform=process._linkedBinding('electromux_window_surface_probe');
  const waitReady=async()=>{
    for (let i=0;i<150 && !platform.isReady();++i) await delay(100);
    assert(platform.isReady(), 'Presentation requires a resumed Activity');
  };
  for (const preferences of [{preload:'relative-preload.cjs'},{nodeIntegration:true},
      {contextIsolation:false},{sandbox:false},{partition:'other'}]) {
    assert.throws(()=>new BrowserWindow({show:false,webPreferences:preferences}),/not supported yet|absolute path/);
  }
  const create = parent => {
    const options = {show:false,width:360,height:240,
      webPreferences:{sandbox:true,contextIsolation:true,nodeIntegration:false}};
    if (parent) {options.parent=parent;options.modal=true;}
    const window = new BrowserWindow(options);
    const contents = window.webContents;
    const id = window.id;
    const contentsId = contents.id;
    assert(window instanceof BrowserWindow);
    assert(window instanceof BaseWindow);
    assert.strictEqual(BrowserWindow.fromId(id),window);
    assert.strictEqual(BaseWindow.fromId(id),window);
    assert.strictEqual(BrowserWindow.fromWebContents(contents),window);
    assert.strictEqual(contents.getOwnerBrowserWindow(),window);
    assert.strictEqual(contents.session,session.defaultSession);
    assert.equal(contents.getType(),'window');
    assert.equal(contents.constructor.name,'WebContents');
    assert(BrowserWindow.getAllWindows().includes(window));
    assert(report.created.includes(id));
    assert.equal(Object.getOwnPropertyDescriptor(window,'id').writable,false);
    assert.deepEqual(window._browserViews,[]);
    assert.equal(typeof Object.getOwnPropertyDescriptor(window,'devToolsWebContents').get,'function');
    window.on('closed',event=>{
      try {
        assert.equal(typeof event.preventDefault,'function');
        assert(window.isDestroyed());
        assert.equal(window.id,id);
        assert.equal(BrowserWindow.fromId(id),null);
        assert(!report.closed.includes(id), 'Duplicate closed event');
        report.closed.push(id);write();
      } catch (error) {fail(error);}
    });
    contents.on('destroyed',()=>{
      if (report.destroyedContents.includes(contentsId)) return fail(new Error('Duplicate WebContents destroyed event'));
      report.destroyedContents.push(contentsId);write();
    });
    return {window,contents,id,contentsId};
  };
  const destroyed = async entry => {
    for (let i=0;i<100 && (!entry.window.isDestroyed() || !entry.contents.isDestroyed() ||
        !report.closed.includes(entry.id) || !report.destroyedContents.includes(entry.contentsId));++i) await delay(25);
    assert(entry.window.isDestroyed());assert(entry.contents.isDestroyed());
    assert.equal(report.closed.filter(id=>id===entry.id).length,1);
    assert.equal(report.destroyedContents.filter(id=>id===entry.contentsId).length,1);
  };
  const asset = entry => 'file:///android_asset/window_surface_probe.html?surface='+entry.id;
  const load = async entry => {
    let finished=0;
    entry.contents.once('did-finish-load',()=>finished++);
    const promise = entry.window.loadURL(asset(entry));
    assert(promise instanceof Promise);
    await promise;
    assert.equal(finished,1);
    assert.equal(entry.window.getURL(),asset(entry));
    assert.equal(entry.contents.getTitle(),'Surface '+entry.id);
  };
  const parent = create();
  const child = create(parent.window);
  assert.notEqual(parent.contentsId,child.contentsId);
  await Promise.all([load(parent),load(child)]);
  await assert.rejects(parent.window.loadURL('invalid URL'),error=>error.code==='ERR_INVALID_URL' && error.errno===-300);
  await parent.window.loadURL(asset(parent)+'#same-document');
  assert.equal(parent.contents.getURL(),asset(parent)+'#same-document');
  await assert.rejects(parent.window.loadURL(asset(parent),{extraHeaders:'X-Test: unused'}),
    error=>error.code==='ERR_NOT_IMPLEMENTED');
  await parent.window.loadURL(asset(parent));
  report.actualBrowserWindow=true;report.actualJsInit=true;
  report.rendererJavaScript=true;report.sessionIdentity=true;
  await waitReady();
  parent.window.show();child.window.show();
  await delay(300);child.window.hide();
  let requests=0;
  const veto=event=>{requests++;event.preventDefault();};
  child.window.on('close',veto);child.window.close();
  assert.equal(requests,1);assert(!child.window.isDestroyed());
  child.window.removeListener('close',veto);child.window.close();
  await destroyed(child);
  const forced=create(parent.window);
  forced.window.on('close',event=>{event.preventDefault();throw new Error('Forced close must bypass veto');});
  parent.window.destroy();await Promise.all([destroyed(parent),destroyed(forced)]);
  report.nativeCloseEvents=true;report.ownerCascade=true;

  let notify;
  const entered = new Promise(resolve=>{notify=resolve;});
  const server=http.createServer((_req,res)=>{res.writeHead(200,{'Content-Type':'text/html'});res.write('<title>Pending</title>');notify();});
  await new Promise(resolve=>server.listen(0,'127.0.0.1',resolve));
  try {
    const pending=create();
    const promise=pending.window.loadURL('http://127.0.0.1:'+server.address().port+'/pending');
    await entered;
    pending.window.destroy();
    await assert.rejects(promise,error=>[-2,-3].includes(error.errno));
    await destroyed(pending);
  } finally {server.closeAllConnections();await new Promise(resolve=>server.close(resolve));}
  report.navigationPromises=true;

  const orphanId=(()=>create().id)();
  process._linkedBinding('electromux_web_contents_probe').collectGarbage();
  const orphan=BrowserWindow.fromId(orphanId);
  assert(orphan);orphan.destroy();
  for (let i=0;i<100 && !report.closed.includes(orphanId);++i) await delay(25);
  assert.equal(report.closed.filter(id=>id===orphanId).length,1);
  report.gcPinned=true;
  const waitingParent=create();const waitingChild=create(waitingParent.window);
  report.phase='await-owner-teardown';report.success=true;write();
  while (!waitingParent.window.isDestroyed() || !waitingChild.window.isDestroyed()) {
    if (report.error) return;
    report.ticks++;write();await delay(200);
  }
  await Promise.all([destroyed(waitingParent),destroyed(waitingChild)]);
  report.activityTeardown=true;
  await waitReady();
  const replacement=create();await load(replacement);replacement.window.destroy();await destroyed(replacement);
  assert.equal(BrowserWindow.getAllWindows().length,0);
  report.recreatedFactory=true;report.phase='complete';write();
  setInterval(()=>{report.ticks++;write();},1000);
}).catch(fail);
