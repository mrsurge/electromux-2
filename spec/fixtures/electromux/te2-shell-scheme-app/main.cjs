const {app, BrowserWindow, ipcMain, protocol} = require('electron');
const assert = require('node:assert/strict');
const fs = require('node:fs');
const path = require('node:path');
const report = {platform: process.platform, requests: []};
// The Gradle consumer ships the fixture inside a read-only ASAR.
const outputDirectory = path.extname(__dirname) === '.asar' ? path.dirname(__dirname) : __dirname;
const result = path.join(outputDirectory, 'result.json');
function finish(error) {
  if (error) report.error = String(error.stack || error);
  report.success = !error;
  fs.writeFileSync(result, JSON.stringify(report, null, 2));
  app.exit(error ? 1 : 0);
}
async function run() {
  assert.equal(app.isReady(), false);
  if (process.platform === 'android') {
    const privileges = {standard:true, secure:true, supportFetchAPI:true, corsEnabled:true};
    for (const [scheme, flags] of [['other-desktop', privileges],
      ['te2-desktop', {...privileges, bypassCSP:true}], ['te2-desktop', {standard:true}]]) {
      assert.throws(() => protocol.registerSchemesAsPrivileged([{scheme, privileges:flags}]), /declaration/);
    }
  }
  // Requiring the extracted TE2 module executes its original registration call.
  const handle = require('./te2-handler.cjs');
  await app.whenReady();
  assert.throws(() => protocol.registerSchemesAsPrivileged([]), /before.*ready/);
  protocol.handle('te2-desktop', request => {
    report.requests.push(request.url);
    return handle(request);
  });
  const win = new BrowserWindow({show:true, webPreferences: {
    preload:path.join(__dirname, 'dist/shell-preload.cjs'), sandbox:true, contextIsolation:true,
  }});
  // Supply only the main-process startup data needed by the real shell module.
  const replies = {
    get_settings:{zoomLevel:1, startLocalFrameworkOnLaunch:true, autostart:true, preferredAppId:'fixture'},
    get_browser_framework_origin:{origin:'http://127.0.0.1'},
    get_asset_status:{localVersion:'fixture'},
  };
  report.ipc = [];
  ipcMain.handle('te2-desktop:native-request', (event, method) => {
    assert.equal(event.sender, win.webContents);
    assert.equal(event.senderFrame, win.webContents.mainFrame);
    assert.ok(Object.hasOwn(replies, method), method);
    report.ipc.push(method);
    return {ok:true, value:replies[method]};
  });
  await win.loadURL('te2-desktop://shell/index.html');
  const page = await win.webContents.executeJavaScript(`(async () => {
    await import('./index.js');
    const css = await fetch('./index.css');
    const missing = await fetch('./missing.txt');
    const foreignHost = await fetch('te2-desktop://other/index.html')
      .then(async response => ({status:response.status, body:await response.text()}), () => null);
    return {title:document.title, origin:location.origin, secure:isSecureContext,
      assetBadge:document.querySelector('#asset-version').textContent,
      hasToolbar:!!document.querySelector('#desktop-header'), cssRules:document.styleSheets[0].cssRules.length,
      cssStatus:css.status, cssType:css.headers.get('Content-Type'), css:await css.text(),
      missing:missing.status, foreignHost};
  })()`);
  assert.equal(page.css, fs.readFileSync(path.join(__dirname, 'dist/renderer/index.css'), 'utf8'));
  delete page.css;
  report.page = page;
  assert.equal(page.assetBadge, 'Assets vfixture');
  assert.deepEqual(report.ipc, Object.keys(replies));
  assert.equal(page.title, 'TE2 Desktop');
  assert.equal(page.origin, 'te2-desktop://shell');
  assert.ok(page.secure && page.hasToolbar && page.cssRules > 0);
  assert.equal(page.cssStatus, 200);
  assert.match(page.cssType, /^text\/css/);
  assert.equal(page.missing, 404);
  if (page.foreignHost !== null) assert.deepEqual(page.foreignHost, {status:404, body:'Not found'});
  for (const resource of ['index.html','index.css','index.js'])
    assert.ok(report.requests.includes('te2-desktop://shell/'+resource));
}
run().then(()=>finish(),finish);
