// Exercises the actual public BaseWindow/native TrackableObject binding.
// BrowserWindow, renderer preload and IPC are deliberately separate gates.
const {app, BaseWindow, session} = require('electron');
const assert = require('node:assert/strict');
const fs = require('node:fs');
const path = require('node:path');
const directory = path.join(app.getPath('userData'), 'electromux-base-windows-test');
fs.mkdirSync(directory, {recursive:true});
const report = {pid:process.pid, success:false, phase:'startup', ticks:0,
  browserWindow:false, rendererIpc:false, closed:[]};
const write = () => fs.writeFileSync(path.join(directory, 'result.json'), JSON.stringify(report));
const delay = ms => new Promise(resolve => setTimeout(resolve, ms));
const fail = error => {report.success=false;report.phase='failed';report.error=String(error.stack);write();};
assert.throws(() => BaseWindow({}), /constructor/);
if (!app.isReady()) {
  assert.throws(() => new BaseWindow({show:false}), /before app is ready/);
  report.preReadyRejected = true;
}
write();
app.whenReady().then(async () => {
  report.readyWithActivity = true;
  assert.throws(() => new BaseWindow({parent:{}, show:false}), /live BaseWindow/);
  assert.throws(() => new BaseWindow({parent:session.defaultSession, show:false}), /live BaseWindow/);
  assert.throws(() => BaseWindow.prototype.close.call(session.defaultSession), /Illegal invocation/);
  const ids = new WeakMap();
  const create = parent => {
    const options = {show:false,width:360,height:240};
    if (parent) {options.parent=parent;options.modal=true;}
    const window = new BaseWindow(options);
    assert.equal(window.constructor.name, 'BaseWindow');
    assert(window instanceof BaseWindow);
    assert.strictEqual(BaseWindow.fromId(window.id), window);
    assert(BaseWindow.getAllWindows().includes(window));
    assert.strictEqual(window.getParentWindow(), parent || null);
    assert.equal(window.isVisible(), false);
    assert(!Object.hasOwn(options, 'owner'));
    const id = window.id;
    ids.set(window, id);
    window.once('closed', event => {
      try {
        assert.equal(typeof event.preventDefault, 'function');
        assert(window.isDestroyed());
        assert.equal(BaseWindow.fromId(id), null);
        assert(!BaseWindow.getAllWindows().includes(window));
        report.closed.push(id);
        write();
      } catch (error) {fail(error);}
    });
    return window;
  };
  const destroyed = async window => {
    for (let i=0;i<100 && (!window.isDestroyed() || !report.closed.includes(ids.get(window)));++i) await delay(25);
    assert(window.isDestroyed());
    assert.equal(report.closed.filter(id=>id===ids.get(window)).length,1, 'Expected one closed event for '+ids.get(window));
    assert.throws(() => window.show(), /destroyed/);
  };
  const parent = create();
  const child = create(parent);
  const parentId = parent.id;
  const childId = child.id;
  assert.deepEqual(parent.getChildWindows(), [child]);
  let shows=0, hides=0, closeRequests=0;
  child.on('show', () => shows++);
  child.on('hide', () => hides++);
  child.show();child.show();
  assert(child.isVisible());
  child.hide();child.hide();
  assert(!child.isVisible());
  assert.equal(shows, 1);assert.equal(hides, 1);
  const veto = event => {closeRequests++;assert.equal(typeof event.preventDefault,'function');event.preventDefault();};
  child.on('close', veto);
  child.close();
  assert.equal(closeRequests,1);
  assert.equal(child.isDestroyed(),false);
  assert.strictEqual(BaseWindow.fromId(childId),child);
  child.removeListener('close',veto);
  child.close();child.close();
  await destroyed(child);
  assert.equal(report.closed.filter(id=>id===childId).length,1);
  assert.deepEqual(parent.getChildWindows(),[]);
  assert.throws(()=>new BaseWindow({parent:child,show:false}),/live BaseWindow/);
  const forced = create(parent);
  forced.on('close',event=>{event.preventDefault();throw new Error('Force must bypass close');});
  parent.destroy();
  await Promise.all([destroyed(parent),destroyed(forced)]);
  assert.equal(report.closed.filter(id=>id===parentId).length,1);
  assert.equal(BaseWindow.getAllWindows().length,0);
  report.actualBaseWindow = true;
  report.nativeCloseEvents = true;
  report.identity = true;
  report.ownerCascade = true;
  const orphanId = (() => create().id)();
  process._linkedBinding('electromux_web_contents_probe').collectGarbage();
  const retained = BaseWindow.fromId(orphanId);
  assert(retained, 'Open native window must retain its wrapper without an app reference');
  retained.destroy();await destroyed(retained);
  report.unreferencedGC = true;
  const waitingParent = create();
  const waitingChild = create(waitingParent);
  process._linkedBinding('electromux_web_contents_probe').collectGarbage();
  assert.strictEqual(BaseWindow.fromId(waitingParent.id),waitingParent);
  report.gcPinned = true;
  report.phase='await-owner-teardown';report.success=true;write();
  while (!waitingParent.isDestroyed() || !waitingChild.isDestroyed()) {
    if (report.error) return;
    report.ticks++;write();await delay(200);
  }
  report.activityTeardown=true;
  assert.equal(BaseWindow.getAllWindows().length,0);
  const platform = process._linkedBinding('electromux_window_surface_probe');
  for (let i=0;i<100 && !platform.isReady();++i) await delay(25);
  assert(platform.isReady());
  const replacement = create();
  replacement.destroy();await destroyed(replacement);
  report.recreatedFactory=true;
  report.phase='complete';write();
  setInterval(()=>{report.ticks++;write();},1000);
}).catch(fail);
