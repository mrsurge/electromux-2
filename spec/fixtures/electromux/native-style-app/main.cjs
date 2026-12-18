// Actual public Electron dialog API; styling is the optional Android extension.
const { app, BrowserWindow, dialog } = require('electron');
const assert = require('node:assert/strict');
const fs = require('node:fs');
const path = require('node:path');
const report = { success: false, platform: process.platform, checks: [] };
const output = path.join(app.getPath('userData'), 'electromux-native-style-test');
fs.mkdirSync(output, { recursive: true });
const holdMs = Math.min(5000, Math.max(700, Number(require('./package.json').nativeStyleTestHoldMs) || 700));
const cases = [
  ['type', undefined],
  ['class', { classes: ['compact'], buttons: [{classes:['primary']}, {id:'cancel-action', style:{'border-width':'2px'}}] }],
  ['escaped-id', { id: 'dialog.settings', classes: ['compact'], parts:{title:{id:'dialog-title',style:{'font-size':'22px'}},detail:{classes:['quiet']},actions:{style:{margin:'4px 0'}}} }],
  ['inline-zero', { id: 'dialog.settings', style: { 'border-radius': '0', padding: '0', 'box-shadow':'none' }, buttons:[{style:{'box-shadow':'none'}},{style:{'box-shadow':'none'}}] }],
  ['invalid-css-value', { style: { color: 'not-a-color' } }]
];
app.whenReady().then(async () => {
  let window;
  try {
    window = new BrowserWindow({ width: 420, height: 500, webPreferences: { sandbox: true } });
    window.removeMenu();
    await window.loadURL('data:text/html,<title>Native CSS qualification</title><h1>Native CSS</h1><p>Message boxes close automatically through AbortSignal.</p>');
    await new Promise(resolve => setTimeout(resolve, 600));
    if (process.platform === 'android') {
      for (const presentationHints of [null, [], { id: 1 }, { classes: 'compact' }, { style: { padding: 4 } }, {parts:{unknown:{}}}, {parts:{title:{parts:{}}}}, {parts:{message:{style:{'font-size':18}}}}]) {
        assert.throws(() => dialog.showMessageBox(window, { message: 'Invalid metadata', presentationHints }), TypeError);
      }
      report.checks.push('invalid-metadata-rejected-before-native-presentation');
    }
    for (const [name, presentationHints] of cases) {
      fs.writeFileSync(path.join(output, 'progress.json'), JSON.stringify({ name, at: Date.now() }));
      const controller = new AbortController();
      const promise = dialog.showMessageBox(window, {
        title: `Native CSS: ${name}`, message: 'Unicode café 日本語', detail: 'Original response and checkbox contract.',
        buttons: ['OK', 'Cancel'], cancelId: 1, defaultId: 0,
        checkboxLabel: 'Remember', checkboxChecked: true, signal: controller.signal,
        ...(presentationHints ? { presentationHints } : {})
      });
      setTimeout(() => controller.abort(), holdMs);
      assert.deepEqual(await promise, { response: 1, checkboxChecked: true });
      report.checks.push(name + ':original-abort-response-checkbox');
    }
    report.success = true;
  } catch (error) { report.error = String(error.stack); }
  finally { if (window && !window.isDestroyed()) window.destroy(); }
  fs.writeFileSync(path.join(output, 'result.json'), JSON.stringify(report, null, 2));
  console.log('ELECTROMUX_NATIVE_STYLE_RESULT ' + JSON.stringify(report));
  app.exit(report.success ? 0 : 1);
});
