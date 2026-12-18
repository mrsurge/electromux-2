const { app, BrowserWindow } = require('electron');
const assert = require('node:assert/strict');
const fs = require('node:fs');
const path = require('node:path');
const report = { success: false, platform: process.platform, pid: process.pid, checks: [], events: [] };
const output = path.join(app.getPath('userData'), 'electromux-app-quit-test');
const write = () => { fs.mkdirSync(output, { recursive: true }); fs.writeFileSync(path.join(output, 'result.json'), JSON.stringify(report, null, 2)); };
const delay = ms => new Promise(resolve => setTimeout(resolve, ms));
const wait = async fn => { for (let i = 0; i < 100; i++) { if (fn()) return; await delay(40); } throw Error('Timed out waiting for lifecycle event'); };
let phase = 'setup', before = 0, will = 0, all = 0, finalWindows = [];
const log = event => report.events.push({ phase, event });
app.on('before-quit', () => { before++; log('before-quit'); });
app.on('will-quit', () => { will++; log('will-quit'); });
app.on('window-all-closed', () => { all++; log('window-all-closed'); });
app.on('quit', (_event, code) => {
  log('quit'); report.exitCode = code;
  if (phase === 'final') {
    try {
      assert.equal(code, 0); assert(finalWindows.every(w => w.isDestroyed()));
      assert.equal(all, 1);
      const events = report.events.filter(e => e.phase === 'final').map(e => e.event);
      assert.equal(events[0], 'before-quit');
      assert.deepEqual(events.slice(-2), ['will-quit', 'quit']);
      assert.equal(events.filter(e => e === 'closed').length, 2);
      report.checks.push('final-multiwindow-event-order-and-exit'); report.success = true;
    } catch (error) { report.error = String(error.stack); }
  }
  write();
});
const create = async (veto = false) => {
  const w = new BrowserWindow({ width: 360, height: 260 }); w.removeMenu();
  await w.loadURL('data:text/html,' + encodeURIComponent(`<h2>App quit lifecycle</h2><script>window.onbeforeunload=()=>${veto ? 'false' : 'undefined'};</script>`));
  return w;
};
app.whenReady().then(async () => {
  try {
    assert.equal(typeof app.quit, 'function');
    // The Android reference host opens its bundled owner after app ready.
    if (process.platform === 'android') {
      await wait(() => BrowserWindow.getAllWindows().some(w => w.webContents.getURL() === 'file:///android_asset/index.html'));
      await delay(300);
    }
    const existing = BrowserWindow.getAllWindows();
    const a = await create(); const b = await create(true);
    for (const w of existing) w.destroy();
    await wait(() => existing.every(w => w.isDestroyed())); await delay(200);
    report.events = []; before = will = all = 0;
    phase = 'before-veto'; app.once('before-quit', event => event.preventDefault());
    let aClose = 0, bVeto = 0;
    const cancelClose = event => { aClose++; log('close-veto'); event.preventDefault(); };
    a.on('close', cancelClose);
    b.webContents.on('will-prevent-unload', () => { bVeto++; log('renderer-veto'); });
    app.quit(); await delay(100);
    assert.equal(before, 1); assert.equal(will, 0); assert.equal(aClose, 0); assert.equal(bVeto, 0);
    assert(!a.isDestroyed() && !b.isDestroyed()); report.checks.push('before-quit-veto-keeps-all-windows');
    phase = 'window-veto';
    for (let i = 1; i <= 2; i++) {
      app.quit(); await wait(() => bVeto === i); await delay(100);
      assert.equal(aClose, i); assert.equal(will, 0); assert.equal(all, 0);
      assert(!a.isDestroyed() && !b.isDestroyed());
    }
    report.checks.push('main-and-renderer-veto-cancel-quit-and-allow-retry');
    phase = 'will-veto';
    a.removeListener('close', cancelClose);
    b.webContents.once('will-prevent-unload', event => event.preventDefault());
    app.once('will-quit', event => event.preventDefault()); app.quit();
    await wait(() => will === 1); await delay(100);
    assert(a.isDestroyed() && b.isDestroyed()); assert.equal(all, 0);
    report.checks.push('will-quit-veto-after-windows-close-without-window-all-closed');
    phase = 'normal-close'; const normal = await create(); normal.on('closed', () => log('closed'));
    normal.close(); await wait(() => all === 1);
    assert.equal(BrowserWindow.getAllWindows().length, 0);
    assert.deepEqual(report.events.filter(e => e.phase === phase).map(e => e.event), ['closed', 'window-all-closed']);
    report.checks.push('normal-last-window-close-emits-and-user-handler-keeps-app');
    phase = 'empty-veto'; app.once('will-quit', event => event.preventDefault()); app.quit();
    assert.equal(will, 2); assert.equal(all, 1); report.checks.push('no-window-quit-remains-cancellable');
    phase = 'final'; finalWindows = [await create(), await create()];
    for (const w of finalWindows) w.on('closed', () => log('closed'));
    setTimeout(() => { report.error = 'Final app.quit did not terminate'; write(); app.exit(1); }, 5000);
    app.quit();
  } catch (error) { report.error = String(error.stack); write(); app.exit(1); }
});
