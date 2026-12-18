const { app, BrowserWindow } = require('electron');
const assert = require('node:assert/strict');
const fs = require('node:fs');
const path = require('node:path');
const report = { success: false, platform: process.platform, checks: [] };
const delay = ms => new Promise(resolve => setTimeout(resolve, ms));
const output = path.join(app.getPath('userData'), 'electromux-vibration-test');
let w;
app.on('window-all-closed', () => {});
app.whenReady().then(async () => {
  try {
    w = new BrowserWindow({ width: 360, height: 260 }); w.removeMenu();
    await w.loadURL('data:text/html,<h2>Standard vibration API checks</h2>'); await delay(500);
    const fresh = await w.webContents.executeJavaScript('({api:typeof navigator.vibrate,active:navigator.userActivation.hasBeenActive,visible:document.visibilityState,result:navigator.vibrate(0)})');
    assert.equal(fresh.api, 'function'); assert.equal(fresh.visible, 'visible');
    assert.equal(fresh.result, fresh.active); report.fresh = fresh;
    report.checks.push('standard-api-and-activation-policy');
    assert.equal(await w.webContents.executeJavaScript('navigator.vibrate([25,25,25])', true), true);
    await delay(150); report.checks.push('activated-pattern-request');
    assert.equal(await w.webContents.executeJavaScript('navigator.vibrate(1000)'), true);
    await delay(50);
    assert.equal(await w.webContents.executeJavaScript('navigator.vibrate(0)'), true);
    assert.equal(await w.webContents.executeJavaScript('navigator.vibrate([])'), true);
    report.checks.push('zero-and-empty-cancellation-return-values');
    w.hide(); await delay(250);
    const hidden = await w.webContents.executeJavaScript('({visible:document.visibilityState,result:navigator.vibrate(25)})');
    assert.equal(hidden.visible, 'hidden'); assert.equal(hidden.result, false);
    w.show(); await delay(250);
    assert.equal(await w.webContents.executeJavaScript('navigator.vibrate(25)'), true);
    await delay(100); report.checks.push('hidden-rejects-and-reshown-accepts');
    const child = await w.webContents.executeJavaScript(`new Promise(resolve=>{const f=document.createElement('iframe');f.srcdoc='<p>Unactivated child</p>';f.onload=()=>resolve({active:f.contentWindow.navigator.userActivation.hasBeenActive,result:f.contentWindow.navigator.vibrate(25)});document.body.append(f);})`);
    assert.equal(child.active, false); assert.equal(child.result, false);
    report.checks.push('unactivated-child-frame-rejected');
    report.success = true;
  } catch(error) { report.error = String(error.stack); }
  finally {
    if (w && !w.isDestroyed()) w.destroy();
    fs.mkdirSync(output, { recursive: true }); fs.writeFileSync(path.join(output, 'result.json'), JSON.stringify(report, null, 2));
    app.exit(report.success ? 0 : 1);
  }
});
