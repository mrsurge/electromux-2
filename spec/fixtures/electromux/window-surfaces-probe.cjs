// Internal native surface diagnostic, not a BrowserWindow/IPC implementation.
const {app, session} = require('electron');
const assert = require('node:assert/strict');
const fs = require('node:fs');
const path = require('node:path');
const surfaces = process._linkedBinding('electromux_window_surface_probe');
const windows = process.env.ELECTROMUX_WINDOW_LIFECYCLE_TEST === '1'
  ? process._linkedBinding('electromux_window_lifecycle_probe') : null;
const directory = path.join(app.getPath('userData'), 'electromux-window-surfaces-test');
fs.mkdirSync(directory, {recursive:true});
const report = {pid:process.pid, success:false, phase:'startup', ticks:0,
  browserWindow:false, rendererIpc:false, events:[]};
const write = () => fs.writeFileSync(path.join(directory, 'result.json'), JSON.stringify(report));
const fail = error => {report.success=false; report.phase='failed'; report.error=String(error.stack); write();};
const delay = ms => new Promise(resolve => setTimeout(resolve, ms));
if (!surfaces.isReady()) {
  assert.throws(() => surfaces.create({}), /not ready/);
  report.preReadyRejected = true;
}
write();
app.whenReady().then(async () => {
  assert(surfaces.isReady());
  report.readyWithActivity = true;
  assert.throws(() => surfaces.create({width:-1}), /Invalid/);
  assert.throws(() => surfaces.create({owner:2147483647}), /owner/);
  const create = (owner=0, modal=false) => {
    const id = surfaces.create({owner, modal, width:360, height:240,
      placement:'center-owner', animation:'pop-up-from-bottom', show:false});
    if (windows) {
      assert(windows.adopt(id, owner));
      assert.equal(windows.adopt(id, owner), false);
      assert.equal(windows.state(id).parent, owner);
    }
    const contents = surfaces.webContents(id);
    assert.equal(contents.constructor.name, 'WebContents');
    assert.strictEqual(contents, surfaces.webContents(id));
    assert.strictEqual(contents.session, session.defaultSession);
    contents.once('destroyed', () => {
      try {
        assert(contents.isDestroyed());
        assert.equal(surfaces.webContents(id), null);
        report.events.push(id);
        write();
      } catch (error) {fail(error);}
    });
    return {id, contents};
  };
  const load = async surface => {
    assert(surfaces.loadURL(surface.id,
      'file:///android_asset/window_surface_probe.html?surface='+surface.id));
    for (let i=0; i<150 && surface.contents.getTitle() !== 'Surface '+surface.id; ++i)
      await delay(100);
    assert.equal(surface.contents.getTitle(), 'Surface '+surface.id);
  };
  const waitDestroyed = async surface => {
    for (let i=0; i<100 && !surface.contents.isDestroyed(); ++i) await delay(25);
    assert(surface.contents.isDestroyed());
    if (windows) {
      for (let i=0; i<100 && !windows.state(surface.id).closed; ++i) await delay(25);
      assert.equal(windows.state(surface.id).closedEvents, 1);
      assert(!windows.state(surface.id).liveIds.includes(surface.id));
    }
  };
  const parent = create();
  const child = create(parent.id, true);
  assert.notEqual(parent.contents.id, child.contents.id);
  await Promise.all([load(parent), load(child)]);
  report.initial = {surfaceIds:[parent.id,child.id],
    webContentsIds:[parent.contents.id,child.contents.id]};
  report.rendererJavaScript = true;
  assert((windows || surfaces).show(parent.id));
  assert((windows || surfaces).show(child.id));
  await delay(600);
  assert((windows || surfaces).hide(child.id));
  assert.strictEqual(child.contents, surfaces.webContents(child.id));
  assert((windows || surfaces).show(child.id));
  await delay(300);
  if (windows) {
    assert.equal(windows.state(child.id).showEvents, 2);
    assert.equal(windows.state(child.id).hideEvents, 1);
    assert(windows.show(child.id));
    assert.equal(windows.state(child.id).showEvents, 2);
    assert(windows.setPreventClose(child.id, true));
    const cancelled = windows.state(child.id).cancelled;
    assert(windows.requestAndroidClose(child.id));
    assert.equal(windows.state(child.id).closeRequests, 1);
    assert.equal(windows.state(child.id).closeButtons, 0);
    assert.equal(windows.state(child.id).cancelled, cancelled+1);
    assert.equal(windows.state(child.id).closed, false);
    assert.strictEqual(child.contents, surfaces.webContents(child.id));
    report.nativeCloseCancellation = true;
  }
  assert(surfaces.destroy(parent.id));
  await Promise.all([waitDestroyed(parent), waitDestroyed(child)]);
  assert.equal(surfaces.destroy(parent.id), false);
  assert.equal(surfaces.destroy(child.id), false);
  assert.equal(report.events.filter(id => id === parent.id).length, 1);
  assert.equal(report.events.filter(id => id === child.id).length, 1);
  report.ownerCascade = true;
  report.showHideStable = true;
  report.destroyOnce = true;
  if (windows) {
    const blocked = create();
    const allowed = create();
    windows.setPreventClose(blocked.id, true);
    windows.closeAll();
    assert(windows.close(allowed.id, false));
    assert.equal(windows.state(allowed.id).closeRequests, 1);
    await waitDestroyed(allowed);
    assert.equal(windows.state(allowed.id).closeButtons, 1);
    assert.equal(windows.state(blocked.id).closed, false);
    windows.setPreventClose(blocked.id, false);
    assert(windows.requestAndroidClose(blocked.id));
    await waitDestroyed(blocked);
    assert.equal(windows.state(blocked.id).closeButtons, 1);
    const forced = create();
    windows.setPreventClose(forced.id, true);
    windows.destroyAll();
    await waitDestroyed(forced);
    assert.equal(windows.state(forced.id).closeRequests, 0);
    assert.equal(windows.state(forced.id).liveIds.length, 0);
    for (const surface of [parent, child, blocked, allowed, forced]) {
      assert(windows.release(surface.id));
      assert.equal(windows.state(surface.id), null);
    }
    report.nativeWindowList = true;
    report.nativeForcedDestruction = true;
  }
  const waitingParent = create();
  const waitingChild = create(waitingParent.id, true);
  report.waitingOwnerIds = [waitingParent.id, waitingChild.id];
  report.phase = 'await-owner-teardown';
  report.success = true;
  write();
  while (!waitingParent.contents.isDestroyed() || !waitingChild.contents.isDestroyed()) {
    if (report.error) return;
    report.ticks++;
    write();
    await delay(200);
  }
  if (windows) {
    await Promise.all([waitDestroyed(waitingParent), waitDestroyed(waitingChild)]);
    assert.equal(windows.state(waitingParent.id).liveIds.length, 0);
    assert(windows.release(waitingParent.id));
    assert.equal(windows.state(waitingChild.id).parent, 0);
    assert(windows.release(waitingChild.id));
  }
  report.activityTeardown = true;
  report.phase = 'await-owner-return';
  write();
  for (let i=0; i<150 && !surfaces.isReady(); ++i) await delay(100);
  assert(surfaces.isReady());
  const replacement = create();
  await load(replacement);
  assert(surfaces.destroy(replacement.id));
  await waitDestroyed(replacement);
  report.recreatedFactory = true;
  if (windows) {
    assert(windows.release(replacement.id));
    report.nativeWindowLifecycle = true;
  }
  report.phase = 'complete';
  write();
  setInterval(() => {report.ticks++; write();}, 1000);
}).catch(fail);
