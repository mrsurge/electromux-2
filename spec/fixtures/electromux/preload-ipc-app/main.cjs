// The same ordinary Electron app runs on desktop and Android without a facade.
const {app, BrowserWindow, session, ipcMain} = require('electron');
// Keep the process alive between the preload and no-listener window checks.
app.on('window-all-closed', () => {});
const assert = require('node:assert/strict');
const fs = require('node:fs');
const path = require('node:path');
const http = require('node:http');
const directory = process.env.ELECTROMUX_EVIDENCE_DIR ||
  path.join(app.getPath('userData'), 'electromux-preload-ipc-test');
fs.mkdirSync(directory, {recursive: true});
const report = {pid: process.pid, phase: 'startup', success: false, ticks: 0};
const write = () => fs.writeFileSync(path.join(directory, 'result.json'), JSON.stringify(report));
const delay = ms => new Promise(resolve => setTimeout(resolve, ms));
write();
app.whenReady().then(async () => {
  const registry = session.defaultSession;
  const registered = registry.registerPreloadScript({type: 'frame',
    filePath: path.join(__dirname, 'session-preload.cjs')});
  const bad = registry.registerPreloadScript({type: 'frame',
    filePath: path.join(__dirname, 'missing-preload.cjs')});
  process.env.ELECTROMUX_PRELOAD_ACCEPTANCE = 'browser-environment';
  const server = http.createServer((_request, response) => {
    response.setHeader('content-type', 'text/html');
    response.end(fs.readFileSync(path.join(__dirname, 'index.html')));
  });
  await new Promise(resolve => server.listen(0, '127.0.0.1', resolve));
  const window = new BrowserWindow({show: false, webPreferences: {
    preload: path.join(__dirname, 'preload.cjs'), sandbox: true,
    contextIsolation: true, nodeIntegration: false}});
  const wc = window.webContents;
  const validate = event => {
    assert.strictEqual(event.sender, wc);
    assert.strictEqual(event.senderFrame, wc.mainFrame);
    assert.equal(event.type, 'frame');
  };
  const deliveries = new Map();
  const delivered = (event, id, value) => {
    validate(event);
    const accept = deliveries.get(id);
    assert(accept, 'unexpected browser message');
    deliveries.delete(id);
    assert.strictEqual(value.cycle.self, value.cycle);
    assert.equal(value.big, 12345678901234567890n);
    assert.deepEqual(value.typed, new Uint8Array([3, 6, 9]));
    assert.equal(value.map.get('answer'), 42);
    accept();
  };
  const reply = event => {validate(event); event.reply('electromux-preload:reply', 'original-event-reply');};
  ipcMain.on('electromux-preload:delivered', delivered);
  ipcMain.on('electromux-preload:request-reply', reply);
  const sendAndWait = async (id, send) => {
    let timeout;
    try {
      await new Promise((resolve, reject) => {
        deliveries.set(id, resolve);
        timeout = setTimeout(() => reject(new Error('delivery timeout: ' + id)), 10000);
        const cycle = {}; cycle.self = cycle;
        send('electromux-preload:from-browser', id, {cycle,
          big:12345678901234567890n, typed:new Uint8Array([3,6,9]),
          map:new Map([['answer',42]])});
      });
    } finally { clearTimeout(timeout); deliveries.delete(id); }
  };
  let ready = 0;
  let sent = 0;
  let preloadErrors = 0;
  const readyListener = event => {validate(event); ready++;};
  const sendListener = (event, value) => {validate(event); assert.equal(value, 'real-send'); sent++;};
  ipcMain.on('electromux-preload:ready', readyListener);
  ipcMain.on('electromux-preload:send', sendListener);
  ipcMain.handle('electromux-preload:invoke', async (event, value) => {
    validate(event);
    assert.strictEqual(value.cycle.self, value.cycle);
    assert.equal(value.big, 12345678901234567890n);
    assert.deepEqual(value.typed, new Uint8Array([3, 6, 9]));
    assert.equal(value.map.get('answer'), 42);
    await delay(5);
    return value;
  });
  ipcMain.handle('electromux-preload:reject', () => {throw new Error('expected preload rejection');});
  wc.on('preload-error', (_event, file, error) => {
    assert.equal(file, path.join(__dirname, 'missing-preload.cjs'));
    assert.match(String(error), /ENOENT/); preloadErrors++;
  });
  try {
    report.documents = [];
    for (let index = 0; index < 3; index++) {
      if (index === 0) await window.loadFile(path.join(__dirname, 'index.html'));
      else await window.loadURL('http://127.0.0.1:' + server.address().port + '/');
      const state = await wc.executeJavaScript(`(async () => {
        const cycle = {value: 42}; cycle.self = cycle;
        const value = {cycle, big:12345678901234567890n,
          typed:new Uint8Array([3,6,9]), map:new Map([['answer',42]])};
        const result = await preloadProbe.invoke(value);
        let rejected = false;
        try { await preloadProbe.reject(); } catch(error) {
          rejected = /expected preload rejection/.test(String(error));
        }
        preloadProbe.send('real-send');
        return {state:preloadProbe.state(), beforePage:pageSawPreload,
          isolated:pageNodeAbsent && pageSecretAbsent, frozen:Object.isFrozen(preloadProbe),
          result:result.cycle.self === result.cycle && result.big === value.big &&
            result.typed[2] === 9 && result.map.get('answer') === 42, rejected};
      })()`);
      assert(state.beforePage && state.isolated && state.frozen && state.result && state.rejected);
      assert.deepEqual(state.state.order, ['session', 'window']);
      assert(state.state.sandboxed && state.state.isolated && state.state.filesystemDenied);
      assert.equal(state.state.type, 'renderer');
      assert.equal(state.state.platform, process.platform);
      assert.equal(state.state.node, process.versions.node);
      assert.equal(state.state.electron, process.versions.electron);
      assert.equal(state.state.env, 'browser-environment');
      if (index === 0) {
        const sibling = new BrowserWindow({show:false, webPreferences:{sandbox:true,
          contextIsolation:true, nodeIntegration:false}});
        try {
          await sibling.loadFile(path.join(__dirname, 'index.html'));
          const foreign = sibling.webContents.mainFrame;
          assert.equal(wc.sendToFrame([foreign.processId, foreign.routingId], 'foreign-window'), false);
          report.foreignWindowRejected = true;
        } finally {
          await new Promise(resolve => {sibling.once('closed', resolve); sibling.destroy();});
        }
      }
      const frame = wc.mainFrame;
      await sendAndWait('contents-' + index, (...args) => wc.send(...args));
      await sendAndWait('frame-' + index, (...args) => frame.send(...args));
      await sendAndWait('routing-' + index, (...args) => {
        assert.equal(wc.sendToFrame(frame.routingId, ...args), true);
      });
      await sendAndWait('process-routing-' + index, (...args) => {
        assert.equal(wc.sendToFrame([frame.processId, frame.routingId], ...args), true);
      });
      assert.equal(await wc.executeJavaScript('preloadProbe.requestReply()'), 'original-event-reply');
      assert.throws(() => wc.send(), /channel/);
      assert.throws(() => frame.send(), /channel/);
      assert.equal(wc.sendToFrame([-1, -1], 'not-delivered'), false);
      report.documents.push({contextId: state.state.contextId, token: wc.mainFrame.frameToken});
    }
    for (let i = 0; i < 100 && (ready !== 3 || sent !== 3 || preloadErrors !== 3); i++) await delay(50);
    assert.equal(ready, 3); assert.equal(sent, 3); assert.equal(preloadErrors, 3);
    assert.equal(new Set(report.documents.map(document => document.contextId)).size, 3);
    report.preloadBeforePage = true; report.sessionThenWindow = true;
    report.isolatedContextBridge = true; report.genuineIpcRenderer = true;
    report.structuredInvoke = true; report.invokeRejection = true;
    report.preloadError = true; report.navigationReinitializes = true;
    report.browserSend = true; report.frameSend = true; report.eventReply = true;
    report.sendToFrameRoutingId = true; report.sendToFrameProcessRouting = true;
    report.structuredBrowserMessages = true; report.invalidChannelRejected = true;
  } finally {
    registry.unregisterPreloadScript(registered); registry.unregisterPreloadScript(bad);
    ipcMain.removeListener('electromux-preload:delivered', delivered);
    ipcMain.removeListener('electromux-preload:request-reply', reply);
    ipcMain.removeListener('electromux-preload:ready', readyListener);
    ipcMain.removeListener('electromux-preload:send', sendListener);
    ipcMain.removeHandler('electromux-preload:invoke'); ipcMain.removeHandler('electromux-preload:reject');
    await new Promise(resolve => {window.once('closed', resolve); window.destroy();});
    server.closeAllConnections(); await new Promise(resolve => server.close(resolve));
    delete process.env.ELECTROMUX_PRELOAD_ACCEPTANCE;
  }
  const plain = new BrowserWindow({show:false, webPreferences:{sandbox:true,
    contextIsolation:true, nodeIntegration:false}});
  try {
    await plain.loadFile(path.join(__dirname, 'index.html'));
    plain.webContents.send('no-preload-listener', 'safe-drop');
    await delay(100);
    assert.equal(await plain.webContents.executeJavaScript('document.title'), 'Real preload and IPC');
    report.noPreloadMessageSafe = true;
  } finally {
    await new Promise(resolve => {plain.once('closed', resolve); plain.destroy();});
  }
  report.phase = 'complete'; report.success = true; write();
  if (process.env.ELECTROMUX_PRELOAD_EXIT === '1') app.exit(0);
  else setInterval(() => {report.ticks++; write();}, 1000);
}).catch(error => {
  report.phase = 'failed'; report.error = String(error.stack); write();
  if (process.env.ELECTROMUX_PRELOAD_EXIT === '1') app.exit(1);
});
