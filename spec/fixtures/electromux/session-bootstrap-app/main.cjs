// Ordinary Electron app: the same source is exercised on desktop and Android.
const {app, session, protocol, net} = require('electron');
const assert = require('node:assert/strict');
const {EventEmitter} = require('node:events');
const fs = require('node:fs');
const path = require('node:path');
const output = path.join(app.getPath('userData'), 'electromux-bootstrap-test');
fs.mkdirSync(output, {recursive:true});
const resultPath = path.join(output, 'result.json');
const events = [];
const created = [];
const report = {pid:process.pid, success:false, versions:process.versions,
  platform:process.platform, browserWindow:false, rendererIpc:false};
const write = () => fs.writeFileSync(resultPath, JSON.stringify(report, null, 2));
process.on('uncaughtExceptionMonitor', error => {
  report.error = String(error.stack);
  write();
});
assert(app instanceof EventEmitter);
assert.equal(process.type, 'browser');
assert.equal(app.isReady(), false);
assert.throws(() => session.defaultSession, /app is ready/);
app.on('will-finish-launching', () => events.push('will-finish-launching'));
app.on('ready', () => events.push('ready'));
app.on('session-created', value => created.push(value));
const ready = app.whenReady();
assert(ready instanceof Promise);
ready.then(async () => {
  assert(app.isReady());
  assert.deepEqual(events, ['will-finish-launching', 'ready']);
  assert.equal(app.getName(), 'electromux-session-bootstrap-test');
  assert.equal(app.getVersion(), '1.0.0');
  const current = session.defaultSession;
  assert(current instanceof EventEmitter);
  assert.strictEqual(current, session.defaultSession);
  assert.strictEqual(current, session.fromPartition(''));
  assert.deepEqual(created, [current]);
  assert.equal(typeof current.fetch, 'function');
  assert.equal(typeof current._init, 'function');
  assert(current.isPersistent());
  assert.equal(current.storagePath, app.getPath('sessionData'));
  const preload = current.registerPreloadScript({type:'frame',
    filePath:path.join(__dirname, 'not-executed.cjs')});
  assert(current.getPreloadScripts().some(value => value.id === preload));
  current.unregisterPreloadScript(preload);
  const scheme = 'electromux-bootstrap';
  protocol.handle(scheme, request => new Response('native-session:' + new URL(request.url).pathname,
    {status:201, headers:{'content-type':'text/plain', 'x-electromux-test':'native-protocol'}}));
  try {
    const response = await current.fetch(scheme + '://host/session');
    assert.equal(response.status, 201);
    assert.equal(response.headers.get('x-electromux-test'), 'native-protocol');
    assert.equal(await response.text(), 'native-session:/session');
    const globalResponse = await net.fetch(scheme + '://host/net');
    assert.equal(await globalResponse.text(), 'native-session:/net');
  } finally {
    protocol.unhandle(scheme);
  }
  const http = require('node:http');
  const cookieName = 'electromux-bootstrap-' + process.pid;
  const server = http.createServer((request, response) => {
    response.setHeader('content-type', 'application/json');
    response.end(JSON.stringify({cookie:request.headers.cookie ?? '', url:request.url}));
  });
  await new Promise((resolve, reject) => {
    server.once('error', reject);
    server.listen(0, '127.0.0.1', resolve);
  });
  const httpUrl = 'http://127.0.0.1:' + server.address().port + '/';
  const httpScheme = 'electromux-bootstrap-http';
  try {
    report.phase = 'http-cookie-set';
    await current.cookies.set({url:httpUrl, name:cookieName, value:'chromium-session'});
    report.phase = 'http-direct';
    const direct = await (await current.fetch(httpUrl + 'direct', {credentials:'include'})).json();
    assert(direct.cookie.split('; ').includes(cookieName + '=chromium-session'));
    report.phase = 'http-register';
    assert(protocol.registerHttpProtocol(httpScheme, (_request, callback) =>
      callback({url:httpUrl + 'delegated'})));
    report.phase = 'http-delegated';
    try {
      const delegated = await (await net.fetch(httpScheme + '://host/test')).json();
      assert.equal(delegated.url, '/delegated');
      report.httpProtocol = true;
    } catch (error) {
      // Electron 45.2.3's desktop baseline returns this error for delegation.
      // Record the gap separately; direct HTTP/cookies above must still pass.
      assert.match(String(error), /net::ERR_UNEXPECTED/);
      report.httpProtocol = false;
      report.httpProtocolError = String(error);
    }
    Object.assign(report, {httpFetch:true, chromiumSessionCookies:true});
  } finally {
    protocol.unregisterProtocol(httpScheme);
    await current.cookies.remove(httpUrl, cookieName);
    server.closeIdleConnections();
    await new Promise(resolve => server.close(resolve));
  }
  report.phase = 'complete';
  Object.assign(report, {success:true, ordinaryElectronApp:true, events,
    actualApp:true, readyPromise:true, sessionCreatedOnce:created.length === 1,
    stableDefaultSession:true, actualSessionInit:true, preloadRegistry:true,
    sessionFetch:true, netFetch:true, protocolHandle:true, ticks:0});
  write();
  setInterval(() => {report.ticks++; write();}, 1000);
}).catch(error => {report.error = String(error.stack); write();});
