const { app } = require('electron');
const assert = require('node:assert/strict');
const fs = require('node:fs/promises');
const path = require('node:path');

async function sample() {
  const [exempt, repeated, permissions] = await Promise.all([
    app.isAndroidBatteryOptimizationExempt(),
    app.isAndroidBatteryOptimizationExempt(),
    app.checkAndroidPermissions(['android.permission.WAKE_LOCK'])
  ]);
  assert.equal(typeof exempt, 'boolean');
  assert.equal(repeated, exempt);
  return { pid: process.pid, exempt, wakeLock: permissions.permissions[0] };
}

app.whenReady().then(async () => {
  const request = path.join(__dirname, 'request');
  const result = path.join(__dirname, 'result.json');
  for (;;) {
    try {
      await fs.unlink(request);
      const report = await sample().catch(error => ({ error: error.stack }));
      await fs.writeFile(result + '.tmp', JSON.stringify(report));
      await fs.rename(result + '.tmp', result);
    } catch (error) {
      if (error.code !== 'ENOENT') throw error;
    }
    await new Promise(resolve => setTimeout(resolve, 150));
  }
});
