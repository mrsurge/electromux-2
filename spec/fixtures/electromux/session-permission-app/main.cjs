const {app, BrowserWindow, session} = require('electron');
const assert = require('node:assert/strict');
const {randomUUID} = require('node:crypto');
const fs = require('node:fs');
const path = require('node:path');
const http = require('node:http');
const checks = [];
const events = [];
const delay = ms => new Promise(resolve => setTimeout(resolve, ms));
async function until(test) {
  for (let i = 0; i < 100; ++i) {
    if (await test()) return;
    await delay(50);
  }
  throw new Error('Timed out waiting for ' + String(test));
}
async function focus(win) {
  for (const peer of BrowserWindow.getAllWindows()) if (peer !== win && peer.isVisible()) peer.hide();
  win.show();
  win.focus();
  if (typeof win.webContents.focus === "function") win.webContents.focus();
  await until(() => win.webContents.executeJavaScript('document.hasFocus()'));
}
async function test() {
  const server = http.createServer((_req,res) => {
    res.writeHead(200, {'Content-Type':'text/html'});
    res.end('<title>Clipboard permission</title>');
  });
  await new Promise((ok,fail) => server.once('error',fail).listen(0,'127.0.0.1',ok));
  try {
    const url = 'http://127.0.0.1:' + server.address().port;
    const partition = 'persist:permission-clipboard-test';
    const profile = session.fromPartition(partition);
    assert.throws(() => profile.setPermissionRequestHandler({}), TypeError);
    const trusted = new BrowserWindow({webPreferences:{partition}});
    const denied = new BrowserWindow({webPreferences:{partition}});
    const other = new BrowserWindow({});
    for (const win of [trusted,denied,other]) await win.loadURL(url + '/page');
    let held;
    let hold = false;
    profile.setPermissionRequestHandler((wc, permission, done, details) => {
      const allowed = wc === trusted.webContents && details.requestingUrl === url+'/page'
          && details.isMainFrame && ['clipboard-read','clipboard-sanitized-write'].includes(permission);
      events.push({permission, allowed, main:details.isMainFrame, window:wc.id});
      if (hold) held = done;
      else setImmediate(() => done(allowed));
    });
    const token = 'Electromux permission test ' + randomUUID();
    const read = 'navigator.clipboard.readText()';
    await focus(trusted);
    await trusted.webContents.executeJavaScript('navigator.clipboard.writeText('+JSON.stringify(token)+')', true);
    assert.equal(await trusted.webContents.executeJavaScript(read,true), token);
    assert(events.some(e=>e.permission==='clipboard-read' && e.allowed));
    assert(events.some(e=>e.permission==='clipboard-sanitized-write' && e.allowed));
    checks.push('trusted clipboard round trip');
    await focus(denied);
    const readError = read + '.then(()=>"allowed",e=>e.name)';
    assert.equal(await denied.webContents.executeJavaScript(readError,true), 'NotAllowedError');
    assert(events.some(e=>e.permission==='clipboard-read' && !e.allowed));
    checks.push('same-origin second window denied');
    const eventCount = events.length;
    session.defaultSession.setPermissionRequestHandler((_wc,_perm,callback)=>callback(false));
    await focus(other);
    assert.equal(await other.webContents.executeJavaScript(readError,true),'NotAllowedError');
    assert.equal(events.length,eventCount);
    checks.push('default session independent');
    session.defaultSession.setPermissionRequestHandler(null);
    await focus(trusted);
    hold = true;
    await trusted.webContents.executeJavaScript('void '+read+'.catch(()=>{})',true);
    await until(()=>Boolean(held));
    await trusted.loadURL(url+'/replacement');
    held(true);
    hold = false;
    assert.equal(await trusted.webContents.executeJavaScript(readError,true),'NotAllowedError');
    checks.push('late reply cannot authorize replacement document');
    held = undefined;
    hold = true;
    const outstanding = trusted.webContents.executeJavaScript(readError,true);
    await until(()=>Boolean(held));
    profile.setPermissionRequestHandler(null);
    assert.equal(await outstanding, 'NotAllowedError');
    held(true);
    checks.push('clearing handler settles pending request');
    const prior = events.length;
    await trusted.webContents.executeJavaScript(readError,true);
    assert.equal(events.length,prior);
    checks.push('handler cleared');
  } finally {server.close();}
}
function finish(result) {
  fs.writeFileSync(path.join(__dirname,'result.json'),JSON.stringify({...result,checks,events}));
  app.exit(result.success ? 0 : 1);
}
app.whenReady().then(test).then(()=>finish({success:true}),e=>finish({success:false,error:e.stack}));
