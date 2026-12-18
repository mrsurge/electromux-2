const { app } = require('electron');
const assert = require('node:assert/strict');
const fs = require('node:fs');
const path = require('node:path');

async function run() {
  const names = [
    'android.permission.VIBRATE', 'android.permission.POST_NOTIFICATIONS',
    'android.permission.WAKE_LOCK', 'android.permission.CAMERA',
    'com.termux.permission.RUN_COMMAND', 'org.electromux.missing.TEST_PERMISSION'
  ];
  const query = names => app.checkAndroidPermissions(names);
  assert.deepEqual(await query([]), { missing: [], permissions: [] });
  const [result, repeated] = await Promise.all([query([...names, names[0]]), query(names)]);
  assert.deepEqual(result, repeated);
  assert.deepEqual(result.permissions.map(p => p.name), names);
  assert.deepEqual(result.missing, result.permissions.filter(p => p.status !== 'granted').map(p => p.name));
  assert.deepEqual(result.permissions.at(-1), {name: names.at(-1), declared: false, status: 'unknown'});
  for (const invalid of [null, 'android.permission.VIBRATE', [1], [''], ['a\0b']]) {
    await assert.rejects(async () => query(invalid));
  }
  return { ok: true, result };
}

app.whenReady().then(run).catch(error => ({ok: false, error: error.stack})).then(report => {
  fs.writeFileSync(path.join(__dirname, 'result.json'), JSON.stringify(report));
  app.exit(report.ok ? 0 : 1);
});
