const { app } = require('electron');
const fs = require('node:fs/promises');
const path = require('node:path');
const assert = require('node:assert/strict');

async function sample() {
  const id = (await fs.readFile(path.join(__dirname, 'channel.txt'), 'utf8')).trim();
  const appLevel = await app.checkAndroidNotificationDelivery();
  const channel = await app.checkAndroidNotificationDelivery(id);
  const missing = await app.checkAndroidNotificationDelivery(id + '.absent');
  const permissions = await app.checkAndroidPermissions(['android.permission.POST_NOTIFICATIONS']);
  assert.equal(appLevel.permission, permissions.permissions[0].status); // Android 13+ fixture
  assert.equal(appLevel.channel, 'unchecked');
  assert.equal(appLevel.canPost, appLevel.permission === 'granted' && appLevel.appEnabled);
  assert.equal(missing.channel, 'missing');
  assert.equal(missing.canPost, false);
  assert.equal(channel.canPost, appLevel.canPost && channel.channel === 'enabled');
  for (const bad of ['', 3, null, 'a\0b']) {
    await assert.rejects(async () => app.checkAndroidNotificationDelivery(bad));
  }
  return {pid: process.pid, appLevel, channel, missing};
}

app.whenReady().then(async () => {
  const request = path.join(__dirname, 'request');
  const result = path.join(__dirname, 'result.json');
  for (;;) {
    try {
      await fs.unlink(request);
      const json = JSON.stringify(await sample().catch(error => ({error: error.stack})));
      await fs.writeFile(result + '.tmp', json);
      await fs.rename(result + '.tmp', result);
    } catch (error) {
      if (error.code !== 'ENOENT') throw error;
    }
    await new Promise(resolve => setTimeout(resolve, 150));
  }
});
