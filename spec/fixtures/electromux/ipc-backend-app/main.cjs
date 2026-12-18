// Android test-only native renderer probe, not preload/ipcRenderer acceptance.
const {app, BrowserWindow, ipcMain, webContents} = require('electron');
const assert = require('node:assert/strict');
const fs = require('node:fs');
const path = require('node:path');
const http = require('node:http');
const directory = path.join(app.getPath('userData'), 'electromux-ipc-backend-test');
fs.mkdirSync(directory, {recursive: true});
const report = {pid: process.pid, phase: 'startup', success: false, ticks: 0,
  nativeRendererProbe: true, preloadVerified: false, ipcRendererVerified: false};
const write = () => fs.writeFileSync(path.join(directory, 'result.json'), JSON.stringify(report));
const delay = ms => new Promise(resolve => setTimeout(resolve, ms));
const marker = '#electromux-native-ipc-probe-v1';
const page = title => 'data:text/html;charset=utf-8,' + encodeURIComponent(
  '<!doctype html><title>' + title + '</title><p>Native IPC backend acceptance</p>') + marker;
write();
app.whenReady().then(async () => {
  const server = http.createServer((_request, response) => {
    response.setHeader('content-type', 'text/html');
    response.end('<!doctype html><title>HTTP IPC probe</title><p>New frame</p>');
  });
  await new Promise((resolve, reject) => {
    server.once('error', reject); server.listen(0, '127.0.0.1', resolve);
  });
  const window = new BrowserWindow({show: false});
  const wc = window.webContents;
  let reference;
  let round;
  const listeners = [];
  const on = (target, channel, listener) => {
    target.on(channel, listener);
    const remove = () => target.removeListener(channel, listener);
    listeners.push(remove);
    return remove;
  };
  const validate = event => {
    assert.equal(event.type, 'frame');
    assert.strictEqual(event.sender, wc);
    assert.strictEqual(event.senderFrame, wc.mainFrame);
    assert.equal(event.frameTreeNodeId, wc.mainFrame.frameTreeNodeId);
    assert.equal(event.processId, wc.mainFrame.processId);
    assert.equal(event.frameId, wc.mainFrame.routingId);
  };
  on(wc, 'ipc-message', (event, channel) => {
    validate(event);
    if (channel === 'electromux-probe:message') round.order.push('webContents');
  });
  on(wc.ipc, 'electromux-probe:message', event => {
    validate(event); round.order.push('contents');
  });
  on(ipcMain, 'electromux-probe:message', (event, pid, token) => {
    validate(event); round.order.push('main');
    assert.equal(pid, wc.mainFrame.osProcessId);
    assert.equal(token.toLowerCase(), wc.mainFrame.frameToken.toLowerCase());
    round.rendererPid = pid;
    round.token = token;
  });
  ipcMain.handle('electromux-probe:invoke', async (event, value) => {
    validate(event);
    await delay(5);
    return {value: value + 1, big: 12345678901234567890n,
      typed: new Uint8Array([2, 4, 8]), nested: new Map([['answer', 42]])};
  });
  ipcMain.handle('electromux-probe:reject', async event => {
    validate(event); await delay(5); throw new Error('expected native probe rejection');
  });
  on(ipcMain, 'electromux-probe:ack', (event, channel, reply) => {
    validate(event);
    if (channel === 'electromux-probe:invoke') {
      assert.equal(reply.result.value, 43);
      assert.equal(reply.result.big, 12345678901234567890n);
      assert.deepEqual(reply.result.typed, new Uint8Array([2, 4, 8]));
      assert.deepEqual(reply.result.nested, new Map([['answer', 42]]));
    } else if (channel === 'electromux-probe:reject') {
      assert.match(reply.error, /expected native probe rejection/);
    } else {
      assert.equal(channel, 'electromux-probe:missing');
      assert.match(reply.error, /No handler registered/);
    }
    assert(!round.replies.includes(channel));
    round.replies.push(channel);
  });
  try {
    report.rounds = [];
    for (let index = 0; index < 2; index++) {
      round = {order: [], replies: []};
      // The getter must resolve the original per-frame emitter before dispatch.
      const frameRemovers = [];
      const attach = () => {
        frameRemovers.push(on(wc.mainFrame.ipc, 'electromux-probe:message', event => {
          validate(event); round.order.push('frame');
        }));
      };
      on(wc, 'dom-ready', attach);
      const url = index === 0 ? page('IPC round 0') :
        'http://127.0.0.1:' + server.address().port + '/probe' + marker;
      await window.loadURL(url);
      for (let i = 0; i < 150 && round.replies.length !== 3; i++) await delay(50);
      assert.equal(round.replies.length, 3, 'native renderer did not acknowledge all replies');
      assert.deepEqual(round.order, ['webContents', 'frame', 'contents', 'main']);
      report.rounds.push(round);
      wc.removeListener('dom-ready', attach);
      for (const remove of frameRemovers) remove();
    }
    assert.notEqual(report.rounds[0].token, report.rounds[1].token);
    report.frameSwapRoundTrip = true;
    report.realAssociatedTransport = true;
    report.senderIdentity = true;
    report.dispatchOrder = true;
    report.asyncStructuredReplies = true;
    report.invokeErrors = true;
    report.navigationRoundTrip = true;
    // Attempt the same native probe from an ordinary subframe and raw reference.
    round = {order: [], replies: []};
    await wc.executeJavaScript(`new Promise(resolve => {
      const child = document.createElement('iframe'); child.onload = resolve;
      child.src = ${JSON.stringify(page('Unauthorized child'))}; document.body.append(child);
    })`);
    report.deniedChild = {token: wc.mainFrame.frames[0].frameToken,
      rendererPid: wc.mainFrame.frames[0].osProcessId};
    reference = webContents.getAllWebContents().find(value => value.getType() === 'remote');
    assert(reference);
    // External CDP test orchestration navigates this metadata-only reference.
    // Public raw-wrapper loadURL is not part of the host contract.
    report.referenceProbeUrl = page('Unauthorized reference');
    report.phase = 'reference-ready'; write();
    for (let i = 0; i < 200 && reference.getURL() !== report.referenceProbeUrl; i++) await delay(50);
    assert.equal(reference.getURL(), report.referenceProbeUrl);
    await delay(250);
    report.deniedReference = {token: reference.mainFrame.frameToken,
      rendererPid: reference.mainFrame.osProcessId};
    await delay(750);
    assert.deepEqual(round, {order: [], replies: []});
    report.noUnauthorizedDispatch = true;
  } finally {
    for (const remove of listeners) remove();
    ipcMain.removeHandler('electromux-probe:invoke');
    ipcMain.removeHandler('electromux-probe:reject');
    await new Promise(resolve => { window.once('closed', resolve); window.destroy(); });
    server.closeAllConnections();
    await new Promise(resolve => server.close(resolve));
  }
  report.phase = 'complete'; report.success = true; write();
  setInterval(() => { report.ticks++; write(); }, 1000);
}).catch(error => {
  report.phase = 'failed'; report.error = String(error.stack); write();
});
