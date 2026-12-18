const { app, BrowserWindow } = require('electron');
const fs = require('node:fs');
const path = require('node:path');
const assert = require('node:assert/strict');
const pause = ms => new Promise(resolve => setTimeout(resolve, ms));
app.on('window-all-closed', () => {});
app.whenReady().then(async () => {
  const dir = path.join(app.getPath('userData'), 'electromux-modal-backdrop-test');
  fs.mkdirSync(dir, { recursive: true });
  const windows = [];
  const run = require('node:crypto').randomUUID();
  const result = { success: false, stages: [] };
  async function open(title, options) {
    const win = new BrowserWindow({ title, show: false, ...options });
    windows.push(win);
    win.removeMenu();
    const pattern = 'repeating-linear-gradient(90deg, #fff 0 4px, #000 4px 8px)';
    await win.loadURL('data:text/html,' + encodeURIComponent(
      '<meta name="viewport" content="width=device-width,initial-scale=1"><title>' + title +
      '</title><style>html{background:' + pattern + '}h1{background:white;color:black}</style><h1>' + title + '</h1>'));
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
    const first = await open('Backdrop owner', {});
    // The bundled demo opens its own window during host startup.
    for (let i = 0; i < 100 && !BrowserWindow.getAllWindows().some(
      w => w !== first && w.webContents.getURL() === 'file:///android_asset/index.html'); i++) await pause(100);
    await pause(700);
    const probe = process._linkedBinding('electromux_window_surface_probe');
    const supportsGestureZoom = win => JSON.parse(probe.windowDraggingState(win)).gestureZoomSupported;
    assert.equal(supportsGestureZoom(first), true);
    await capture('owner', first);
    for (const modal of [false, true]) {
      const child = await open('Foreground', { parent: first, modal, width: 220, height: 180,
        presentationHints: { role: 'dialog', placement: 'center-owner', animation: 'none' } });
      assert.equal(supportsGestureZoom(child), false);
      await capture(modal ? 'modal' : 'nonmodal', child);
      if (modal) {
        child.hide();
        await capture('hidden', first);
        child.show();
        await capture('reshown', child);
      }
      child.destroy();
    }
    await capture('closed', first);
    result.success = true;
  } catch (error) { result.error = String(error.stack); }
  finally {
    for (const win of windows.reverse()) if (!win.isDestroyed()) win.destroy();
    fs.writeFileSync(path.join(dir, 'result.json'), JSON.stringify(result));
  }
});
