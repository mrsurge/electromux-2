// Internal ownership diagnostic, loaded alongside the ordinary bootstrap app.
// No public webContents module or renderer IPC is supplied by this probe.
const {app, session} = require('electron');
const {EventEmitter} = require('node:events');
const assert = require('node:assert/strict');
const fs = require('node:fs');
const path = require('node:path');
const probe = process._linkedBinding('electromux_web_contents_probe');
const output = path.join(app.getPath('userData'), 'electromux-web-contents-test');
fs.mkdirSync(output, {recursive:true});
const report = {pid:process.pid, success:false, ticks:0, destroyed:[], snapshots:[],
  publicWebContentsModule:false, browserWindow:false, rendererIpc:false};
const write = () => fs.writeFileSync(path.join(output, 'result.json'), JSON.stringify(report));
const fail = error => {report.success = false; report.error = String(error.stack); write();};
app.whenReady().then(async () => {
  let wrappers = probe.getWrappers();
  for (let i = 0; wrappers.length === 0 && i < 40; ++i) {
    await new Promise(resolve => setTimeout(resolve, 100));
    wrappers = probe.getWrappers();
  }
  assert.equal(wrappers.length, 1);
  let first = wrappers[0];
  assert(first instanceof EventEmitter);
  assert.equal(first.constructor.name, 'WebContents');
  assert.strictEqual(first.session, session.defaultSession);
  assert.equal(first.isDestroyed(), false);
  assert.throws(() => new first.constructor({}), /native surface adapter/);
  const firstId = first.id;
  const weak = new WeakRef(first);
  wrappers = null;
  first = null;
  await new Promise(resolve => setTimeout(resolve, 10));
  probe.collectGarbage();
  const pinned = probe.getWrappers()[0];
  assert.equal(pinned.id, firstId);
  assert.strictEqual(weak.deref(), pinned);
  assert.throws(() => pinned.getURL.call(session.defaultSession));
  assert.throws(() => pinned.getURL.call({}));
  report.mixedWrapperRejection = true;
  report.gcPinned = true;
  const retained = new Map();
  const snapshot = () => {
    for (const contents of probe.getWrappers()) {
      assert(contents instanceof EventEmitter);
      assert.equal(contents.isDestroyed(), false);
      assert.equal(typeof contents.getURL(), 'string');
      assert.equal(typeof contents.getTitle(), 'string');
      assert.strictEqual(contents.session, session.defaultSession);
      assert.strictEqual(probe.getWrappers().find(value => value.id === contents.id), contents);
      if (!retained.has(contents.id)) {
        retained.set(contents.id, contents);
        report.snapshots.push({id:contents.id, url:contents.getURL()});
        contents.once('destroyed', event => {
          try {
            assert.equal(typeof event.preventDefault, 'function');
            assert(contents.isDestroyed());
            assert.throws(() => contents.getURL(), /destroyed/i);
            assert(!probe.getWrappers().some(value => value.id === contents.id));
            report.destroyed.push(contents.id);
            write();
          } catch (error) { fail(error); }
        });
      } else {
        assert.strictEqual(retained.get(contents.id), contents);
      }
    }
    report.activeIds = probe.getWrappers().map(contents => contents.id);
    report.stableLookup = true;
    report.sessionIdentity = true;
    report.ticks++;
    write();
  };
  report.success = true;
  snapshot();
  setInterval(() => {try {snapshot();} catch (error) {fail(error);}}, 250);
}).catch(fail);
