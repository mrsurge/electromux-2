const { app, BrowserWindow, shell } = require('electron');
const fs = require('node:fs/promises');
const path = require('node:path');
const assert = require('node:assert/strict');

app.whenReady().then(async () => {
  const owner = new BrowserWindow({title: 'Settings link test'});
  await owner.loadURL('data:text/html,<title>Settings link test</title>Settings link test');
  const snapshot = async () => ({
    pid: process.pid, windowId: owner.id, contentsId: owner.webContents.id,
    nonce: await owner.webContents.executeJavaScript('window.settingsNonce ??= Math.random()'),
    batteryExempt: await app.isAndroidBatteryOptimizationExempt(),
    notifications: await app.checkAndroidNotificationDelivery()
  });
  const invalid = ['electromux-settings://unknown', 'electromux-settings://notifications/path',
    'electromux-settings://notifications?package=other', 'electromux-settings://app-details#fragment',
    'electromux-settings://notifications:80', 'file:///etc/passwd'];
  const request = path.join(__dirname, 'request');
  const result = path.join(__dirname, 'result.json');
  for (;;) {
    let action;
    try { action = (await fs.readFile(request, 'utf8')).trim(); }
    catch (error) { if (error.code !== 'ENOENT') throw error; }
    if (action !== undefined) {
      await fs.unlink(request);
      let row;
      try {
        if (action === 'inspect') {
          row = await snapshot();
        } else if (action === 'invalid') {
          for (const url of invalid) await assert.rejects(shell.openExternal(url));
          row = {rejected: invalid.length};
        } else {
          assert.ok(['app-details','notifications','battery-optimization'].includes(action));
          await shell.openExternal('electromux-settings://' + action);
          row = {launched: action};
        }
      } catch (error) { row = {error: error.stack}; }
      await fs.writeFile(result + '.tmp', JSON.stringify(row));
      await fs.rename(result + '.tmp', result);
    }
    await new Promise(resolve => setTimeout(resolve, 150));
  }
});
