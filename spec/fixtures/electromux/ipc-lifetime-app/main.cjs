// Identical ordinary Electron source on stock desktop and the Android host.
const {app, BrowserWindow, ipcMain} = require('electron');
const assert = require('node:assert/strict');
const fs = require('node:fs');
const path = require('node:path');
const http = require('node:http');
app.on('window-all-closed', () => {});
const directory = process.env.ELECTROMUX_EVIDENCE_DIR ||
  path.join(app.getPath('userData'), 'electromux-ipc-lifetime-test');
fs.mkdirSync(directory, {recursive:true});
const report = {pid:process.pid, phase:'startup', success:false, ticks:0, navigations:[]};
const write = () => fs.writeFileSync(path.join(directory, 'result.json'), JSON.stringify(report));
const delay = ms => new Promise(resolve => setTimeout(resolve, ms));
const bounded = async promise => {
  let timer;
  try {
    return await Promise.race([promise, new Promise((_resolve, reject) => {
      timer = setTimeout(() => reject(new Error('IPC lifetime test timed out')), 10000);
    })]);
  } finally {clearTimeout(timer);}
};
const until = async predicate => {
  for (let i = 0; i < 200; i++) {
    if (predicate()) return;
    await delay(25);
  }
  throw new Error('IPC lifetime observation timed out');
};
write();
app.whenReady().then(async () => {
  const windows = new Set();
  const pending = new Map();
  const awaiting = new Set();
  const replies = new Map();
  const settlements = [];
  const unhandled = [];
  const warnings = [];
  const onUnhandled = error => unhandled.push(String(error));
  const onWarning = warning => warnings.push(warning.message);
  const validate = event => {
    assert([...windows].some(window => !window.isDestroyed() && window.webContents === event.sender));
    assert.strictEqual(event.senderFrame, event.sender.mainFrame);
  };
  const onSettled = (event, id, contextId) => {
    validate(event); settlements.push({id, contextId});
  };
  const onAwaiting = (event, id) => {validate(event); awaiting.add(id);};
  const onCapture = (event, id, contextId) => {
    validate(event); replies.set(id, {event, contextId});
  };
  ipcMain.handle('lifetime:hold', (event, id, contextId) => {
    validate(event);
    assert(!pending.has(id));
    return new Promise((resolve, reject) => pending.set(id, {resolve, reject, contextId}));
  });
  ipcMain.handle('lifetime:echo', (event, value) => {validate(event); return value;});
  ipcMain.on('lifetime:settled', onSettled);
  ipcMain.on('lifetime:awaiting', onAwaiting);
  ipcMain.on('lifetime:capture-reply', onCapture);
  process.on('unhandledRejection', onUnhandled);
  process.on('warning', onWarning);
  const server = http.createServer((_request, response) => {
    response.setHeader('content-type', 'text/html');
    response.end(fs.readFileSync(path.join(__dirname, 'index.html')));
  });
  await new Promise(resolve => server.listen(0, '127.0.0.1', resolve));
  const url = 'http://127.0.0.1:' + server.address().port + '/';
  const create = () => {
    const window = new BrowserWindow({show:false, webPreferences:{
      preload:path.join(__dirname, 'preload.cjs'), sandbox:true,
      contextIsolation:true, nodeIntegration:false}});
    windows.add(window);
    return window;
  };
  const destroy = window => new Promise(resolve => {
    if (window.isDestroyed()) return resolve();
    window.once('closed', resolve); window.destroy();
  });
  const snapshot = wc => bounded(wc.executeJavaScript('lifetimeProbe.snapshot()'));
  const hold = async (wc, id) => {
    await bounded(wc.executeJavaScript('lifetimeProbe.begin(' + JSON.stringify(id) + ')'));
    await until(() => pending.has(id));
  };
  const settle = (id, reject = false) => {
    const request = pending.get(id); assert(request); pending.delete(id);
    if (reject) request.reject(new Error('expected late rejection: ' + id));
    else request.resolve('late result: ' + id);
  };
  const assertFresh = async (wc, marker) => {
    assert.equal(await bounded(wc.executeJavaScript('lifetimeProbe.echo(' + JSON.stringify(marker) + ')')), marker);
    wc.send('lifetime:message', marker);
    for (let i = 0; i < 100; i++) {
      const state = await snapshot(wc);
      if (state.received.includes(marker)) return state;
      await delay(10);
    }
    throw new Error('Fresh document did not receive browser message');
  };
  try {
    const peer = create();
    await peer.loadFile(path.join(__dirname, 'index.html'));
    const peerBefore = await snapshot(peer.webContents);
    const target = create();
    const wc = target.webContents;
    await target.loadFile(path.join(__dirname, 'index.html'));
    const contexts = [(await snapshot(wc)).contextId];
    for (const id of ['cross-origin', 'same-origin']) {
      report.phase = id; write();
      const before = await snapshot(wc);
      const frameTokenBefore = wc.mainFrame.frameToken;
      await hold(wc, id + '-resolve');
      await hold(wc, id + '-reject');
      const execution = wc.executeJavaScript('lifetimeProbe.result(' + JSON.stringify(id + '-resolve') + ')')
        .then(() => ({resolved:true}), error => ({error:String(error)}));
      await until(() => awaiting.has(id + '-resolve'));
      await target.loadURL(url);
      const executionResult = await bounded(execution);
      assert.match(executionResult.error || '', /disposed|removed|destroyed|cancel/i);
      settle(id + '-resolve'); settle(id + '-reject', true);
      const after = await assertFresh(wc, id + '-fresh');
      assert.notEqual(before.contextId, after.contextId);
      assert.deepEqual(after.settled, []);
      contexts.push(after.contextId);
      report.navigations.push({kind:id, beforeContext:before.contextId,
        afterContext:after.contextId, beforeFrame:frameTokenBefore,
        afterFrame:wc.mainFrame.frameToken, executionRejected:true});
    }
    report.phase = 'destroy'; write();
    await hold(wc, 'destroy-resolve'); await hold(wc, 'destroy-reject');
    await wc.executeJavaScript("lifetimeProbe.captureReply('destroy')");
    await until(() => replies.has('destroy'));
    const deadFrame = wc.mainFrame;
    const dying = wc.executeJavaScript("lifetimeProbe.result('destroy-resolve')")
      .then(() => ({resolved:true}), error => ({error:String(error)}));
    await until(() => awaiting.has('destroy-resolve'));
    await destroy(target);
    assert.match((await bounded(dying)).error || '', /disposed|removed|destroyed|cancel/i);
    assert(deadFrame.isDestroyed());
    settle('destroy-resolve'); settle('destroy-reject', true);
    const replacement = create();
    await replacement.loadURL(url);
    const replyOutcome = {};
    try {replies.get('destroy').event.reply('lifetime:message', 'stale-reply');}
    catch (error) {replyOutcome.error = String(error);}
    deadFrame.send('lifetime:message', 'stale-frame');
    await until(() => warnings.some(message => /disposed/.test(message)));
    const replacementState = await assertFresh(replacement.webContents, 'replacement-fresh');
    await delay(100);
    assert.deepEqual(replacementState.settled, []);
    assert.deepEqual(replacementState.received, ['replacement-fresh']);
    assert.deepEqual(await snapshot(peer.webContents), peerBefore);
    assert.deepEqual(settlements, []);
    assert.deepEqual(unhandled, []);
    assert.equal(new Set(contexts).size, 3);
    report.pendingInvokesIsolated = true;
    report.scriptPromisesRejectedOnNavigationAndDestroy = true;
    report.lateResolveAndRejectSafe = true;
    report.destroyedFrameWarns = true;
    report.destroyedEventReply = replyOutcome;
    report.peerUnaffected = true;
    report.replacementFresh = true;
    report.unhandledRejections = unhandled;
    report.warnings = warnings;
  } finally {
    for (const request of pending.values()) request.resolve('test cleanup');
    pending.clear();
    for (const window of windows) await destroy(window);
    replies.clear();
    ipcMain.removeHandler('lifetime:hold'); ipcMain.removeHandler('lifetime:echo');
    ipcMain.removeListener('lifetime:settled', onSettled);
    ipcMain.removeListener('lifetime:awaiting', onAwaiting);
    ipcMain.removeListener('lifetime:capture-reply', onCapture);
    process.removeListener('unhandledRejection', onUnhandled);
    process.removeListener('warning', onWarning);
    server.closeAllConnections(); await new Promise(resolve => server.close(resolve));
  }
  report.phase = 'complete'; report.success = true; write();
  if (process.env.ELECTROMUX_LIFETIME_EXIT === '1') app.exit(0);
  else setInterval(() => {report.ticks++; write();}, 1000);
}).catch(error => {
  report.phase = 'failed'; report.error = String(error.stack); write();
  if (process.env.ELECTROMUX_LIFETIME_EXIT === '1') app.exit(1);
});
