// Intentionally no window-all-closed listener: exercise Electron's default.
const { app, BrowserWindow } = require('electron');
const assert = require('node:assert/strict');
const fs = require('node:fs');
const path = require('node:path');
const report = { success: false, platform: process.platform, pid: process.pid, events: [] };
const output = path.join(app.getPath('userData'), 'electromux-app-quit-default-test');
const write = () => { fs.mkdirSync(output, { recursive: true }); fs.writeFileSync(path.join(output, 'result.json'), JSON.stringify(report, null, 2)); };
const delay = ms => new Promise(resolve => setTimeout(resolve, ms));
let ready = false;
app.on('before-quit', () => { report.events.push('before-quit'); report.windowsAtBeforeQuit = BrowserWindow.getAllWindows().length; });
app.on('will-quit', () => report.events.push('will-quit'));
app.on('quit', (_e, code) => {
  report.events.push('quit'); report.exitCode = code;
  try {
    assert(ready); assert.equal(code, 0); assert.equal(report.windowsAtBeforeQuit, 0);
    assert.deepEqual(report.events, ['closed', 'before-quit', 'will-quit', 'quit']);
    report.success = true;
  } catch (error) { report.error = String(error.stack); }
  write();
});
app.whenReady().then(async () => {
  try {
    if (process.platform === 'android') {
      for (let i = 0; i < 100; i++) {
        if (BrowserWindow.getAllWindows().some(w => w.webContents.getURL() === 'file:///android_asset/index.html')) break;
        await delay(50);
      }
      await delay(300);
    }
    const existing = BrowserWindow.getAllWindows();
    const w = new BrowserWindow({ width: 360, height: 260 }); w.removeMenu();
    await w.loadURL('data:text/html,<h2>Default last-window quit</h2>');
    for (const window of existing) window.destroy();
    for (let i = 0; i < 100 && existing.some(window => !window.isDestroyed()); i++) await delay(40);
    assert(existing.every(window => window.isDestroyed()));
    w.on('closed', () => report.events.push('closed'));
    ready = true;
    setTimeout(() => { report.error = 'Default quit did not terminate'; write(); app.exit(1); }, 5000);
    w.close();
  } catch (error) { report.error = String(error.stack); write(); app.exit(1); }
});
