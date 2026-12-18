const { app, BrowserWindow } = require('electron');
const fs = require('node:fs');
const path = require('node:path');
const assert = require('node:assert/strict');
const pause = ms => new Promise(resolve => setTimeout(resolve, ms));
app.on('window-all-closed', () => {});
app.whenReady().then(async () => {
  const dir = path.join(app.getPath('userData'), 'electromux-window-chrome-test');
  fs.mkdirSync(dir, { recursive: true });
  const windows = [];
  const run = require('node:crypto').randomUUID();
  const result = { success: false, stages: [] };
  async function open(title, options) {
    const win = new BrowserWindow({ title, show: false, ...options });
    windows.push(win);
    win.removeMenu();
    await win.loadURL('data:text/html,' + encodeURIComponent('<style>body{background:' + ({Document:'#eeccaa', Inspector:'#aaccee', Tool:'#bbeeaa'})[title] + '}</style><title>' + title + '</title><h1>' + title + '</h1>'));
    win.show();
    return win;
  }
  async function capture(name, win) {
    win.focus();
    for (let i = 0; i < 40 && !win.isFocused(); i++) await pause(100);
    assert.equal(win.isFocused(), true);
    fs.writeFileSync(path.join(dir, 'progress.json'), JSON.stringify({ name, run }));
    result.stages.push({ name, focusedWindow: win.id });
    const ack = path.join(dir, 'capture-ack.json');
    for (let i = 0; i < 300; i++) {
      if (fs.existsSync(ack)) {
        const marker = JSON.parse(fs.readFileSync(ack));
        if (marker.run === run && marker.name === name) return;
      }
      await pause(100);
    }
    throw Error('Timed out waiting for capture of ' + name);
  }
  try {
    const first = await open('Document', {});
    await capture('single', first);
    const second = await open('Inspector', { width: 280, height: 360,
      presentationHints: { role: 'document', presentation: 'floating', animation: 'none' } });
    await capture('floating', second);
    await capture('document', first);
    await capture('refocused', second);
    const tool = await open('Tool', { width: 170, height: 160,
      presentationHints: { role: 'document', presentation: 'floating', animation: 'none' } });
    await capture('two-floating', tool);
    tool.maximize();
    assert.equal(tool.isMaximized(), true);
    await capture('maximized', tool);
    tool.unmaximize();
    assert.equal(tool.isMaximized(), false);
    await capture('restored', tool);
    result.success = true;
  } catch (error) { result.error = String(error.stack); }
  finally {
    for (const win of windows.reverse()) if (!win.isDestroyed()) win.destroy();
    fs.writeFileSync(path.join(dir, 'result.json'), JSON.stringify(result));
  }
});
