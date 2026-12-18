const { app, BrowserWindow, WebContentsView, session } = require('electron');
const assert = require('node:assert/strict');
const fs = require('node:fs');
const http = require('node:http');
const path = require('node:path');
const crypto = require('node:crypto');
const marker = path.join(__dirname, 'marker.json');
const previous = fs.existsSync(marker) && JSON.parse(fs.readFileSync(marker));
const phase = previous ? 2 : 1;
const cookie = previous?.cookie || 'electromux_' + crypto.randomBytes(8).toString('hex');
const partition = 'persist:te2-framework';

async function test() {
  const server = http.createServer((req, res) => res.end('<html>partition test</html>'));
  await new Promise((resolve, reject) => server.once('error', reject)
      .listen(previous?.port || 0, '127.0.0.1', resolve));
  const port = server.address().port;
  const url = 'http://127.0.0.1:' + port;
  const named = session.fromPartition(partition);
  assert.equal(named, session.fromPartition(partition));
  assert.notEqual(named, session.defaultSession);
  const main = new BrowserWindow({});
  const pane = new WebContentsView({webPreferences: {partition}});
  main.contentView.addChildView(pane);
  pane.setBounds({x: 0, y: 0, width: 200, height: 200});
  const peer = new BrowserWindow({webPreferences: {partition}});
  assert.equal(main.webContents.session, session.defaultSession);
  for (const surface of [pane, peer]) assert.equal(surface.webContents.session, named);
  for (const surface of [main, pane, peer]) await surface.webContents.loadURL(url);
  const read = surface => surface.webContents.executeJavaScript(
      'document.cookie.split("; ").find(c => c.startsWith(' + JSON.stringify(cookie + '=') + '))');
  if (phase === 1) {
    await pane.webContents.executeJavaScript('document.cookie = ' +
        JSON.stringify(cookie + '=named; Path=/; Max-Age=3600'));
    await main.webContents.executeJavaScript('document.cookie = ' +
        JSON.stringify(cookie + '=default; Path=/; Max-Age=3600'));
  } else {
    assert.notEqual(process.pid, previous.pid);
  }
  for (const surface of [pane, peer]) assert.equal(await read(surface), cookie + '=named');
  assert.equal(await read(main), cookie + '=default');
  for (const [profile, expected] of [[named, 'named'], [session.defaultSession, 'default']]) {
    const cookies = await profile.cookies.get({url, name: cookie});
    assert.deepEqual(cookies.map(c => c.value), [expected]);
    if (phase === 2) await profile.cookies.remove(url, cookie);
    await profile.cookies.flushStore();
  }
  if (phase === 1) fs.writeFileSync(marker, JSON.stringify({port, cookie, pid: process.pid}));
  server.close();
}
app.whenReady().then(test).then(() => finish({success:true}), error =>
  finish({success:false,error:String(error.stack || error)}));
function finish(result) {
  fs.writeFileSync(path.join(__dirname, 'result-' + phase + '.json'), JSON.stringify({...result, phase, pid:process.pid}));
  app.exit(result.success ? 0 : 1);
}
