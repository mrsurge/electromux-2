const {app, BrowserWindow, webContents, ipcMain} = require('electron');
const assert = require('node:assert/strict');
const fs = require('node:fs');
const path = require('node:path');
app.on('window-all-closed', () => {});
const directory = process.env.ELECTROMUX_EVIDENCE_DIR ||
  path.join(app.getPath('userData'), 'electromux-window-recovery-test');
fs.mkdirSync(directory, {recursive:true});
const command = path.join(directory, 'command.json');
const immediate = process.env.ELECTROMUX_RECOVERY_IMMEDIATE === '1';
if (fs.existsSync(command)) fs.unlinkSync(command);
const report = {pid:process.pid, started:Date.now(), phase:'startup', success:false,
  ticks:0, immediateReload:immediate, events:[], windows:[]};
const write = () => fs.writeFileSync(path.join(directory, 'result.json'), JSON.stringify(report));
write();
app.whenReady().then(async () => {
  const windows = [];
  const reloads = new Map();
  const options = {show:false, webPreferences:{preload:path.join(__dirname, 'preload.cjs'),
    sandbox:true, contextIsolation:true, nodeIntegration:false}};
  ipcMain.handle('electromux-recovery:echo', (event, value) => {
    assert(windows.some(window => !window.isDestroyed() && window.webContents === event.sender));
    assert.strictEqual(event.senderFrame, event.sender.mainFrame);
    return value;
  });
  app.on('render-process-gone', (_event, wc, details) => {
    report.events.push({kind:'app-gone', id:wc.id, ...details}); write();
  });
  for (let i = 0; i < 2; i++) {
    const window = new BrowserWindow({...options, ...(i ? {parent:windows[0]} : {})});
    windows.push(window);
    const wc = window.webContents;
    window.on('closed', () => {report.events.push({kind:'closed', id:window.id}); write();});
    wc.on('destroyed', () => {report.events.push({kind:'destroyed', id:wc.id}); write();});
    wc.on('render-process-gone', (_event, details) => {
      assert.equal(details.reason, 'crashed');
      report.events.push({kind:'contents-gone', id:wc.id, ...details}); write();
      if (immediate) {
        const loaded = Promise.race([
          new Promise(resolve => wc.once('did-finish-load', resolve)),
          new Promise((_resolve, reject) => setTimeout(() => reject(new Error('handler reload timeout')), 10000))
        ]);
        loaded.catch(() => {}); reloads.set(wc, loaded);
        wc.reload();
      }
    });
    await window.loadFile(path.join(__dirname, 'index.html'));
    await window.loadFile(path.join(__dirname, 'index.html'), {query:{stage:'before-crash'}});
    const state = await wc.executeJavaScript('windowRecovery.state()');
    report.windows.push({windowId:window.id, contentsId:wc.id, contextId:state.contextId, rendererPid:state.pid, instance:state.instance,
      frameToken:wc.mainFrame.frameToken, history:wc.navigationHistory.getAllEntries()});
  }
  const contents = windows.map(window => window.webContents);
  const sessions = contents.map(wc => wc.session);
  const frames = contents.map(wc => wc.mainFrame);
  report.referenceReloadDenied = 0;
  for (const reference of webContents.getAllWebContents().filter(wc => wc.getType() === 'remote')) {
    assert.throws(() => reference.reload(), /managed/); report.referenceReloadDenied++;
  }
  report.phase = 'armed'; write();
  let busy = false;
  setInterval(async () => {
    report.ticks++;
    report.live = windows.map(window => !window.isDestroyed()); write();
    if (busy || !fs.existsSync(command)) return;
    busy = true;
    try {
      const action = JSON.parse(fs.readFileSync(command, 'utf8'));
      fs.unlinkSync(command);
      assert.equal(action.action, 'reload');
      for (let i = 0; i < windows.length; i++) {
        const window = windows[i], wc = contents[i];
        assert(!window.isDestroyed());
        assert.strictEqual(window.webContents, wc);
        assert.strictEqual(webContents.fromId(report.windows[i].contentsId), wc);
        assert.strictEqual(BrowserWindow.fromId(report.windows[i].windowId), window);
        assert.strictEqual(wc.session, sessions[i]);
        report.windows[i].oldFrameDisposed = frames[i].isDestroyed();
        if (!immediate) assert(frames[i].isDestroyed());
        const history = wc.navigationHistory.getAllEntries();
        if (immediate) {
          // A completed reload updates encoded page state on stock Electron too.
          const summary = entries => entries.map(({url, title}) => ({url, title}));
          assert.deepEqual(summary(history), summary(report.windows[i].history));
        } else assert.deepEqual(history, report.windows[i].history);
        if (immediate) {
          assert(reloads.has(wc)); await reloads.get(wc);
        } else if (i === 0) {
          await Promise.race([
            new Promise(resolve => {wc.once('did-finish-load', resolve); wc.reload();}),
            new Promise((_resolve, reject) => setTimeout(() => reject(new Error('reload timeout')), 10000))
          ]);
        } else await window.loadFile(path.join(__dirname, 'index.html'));
        const state = await wc.executeJavaScript(`(async()=>({
          contextId:windowRecovery.state().contextId,
          pid:windowRecovery.state().pid, instance:windowRecovery.state().instance,
          echo:await windowRecovery.echo('fresh-'+${i}),
          requireType:typeof require, processType:typeof process}))()`);
        assert.notEqual(state.instance, report.windows[i].instance);
        assert.equal(state.echo, 'fresh-' + i);
        assert.equal(state.requireType, 'undefined'); assert.equal(state.processType, 'undefined');
        assert(!wc.mainFrame.isDestroyed());
        report.windows[i].after = {contextId:state.contextId, rendererPid:state.pid, instance:state.instance, frameToken:wc.mainFrame.frameToken};
        const appEvent = report.events.findIndex(event => event.kind === 'app-gone' && event.id === wc.id);
        const wcEvent = report.events.findIndex(event => event.kind === 'contents-gone' && event.id === wc.id);
        assert(appEvent >= 0 && wcEvent > appEvent);
      }
      assert.strictEqual(windows[1].getParentWindow(), windows[0]);
      assert(!report.events.some(event => ['closed','destroyed'].includes(event.kind)));
      for (const window of windows.slice().reverse()) {
        const closed = new Promise(resolve => window.once('closed', resolve));
        const destroyed = new Promise(resolve => window.webContents.once('destroyed', resolve));
        window.destroy(); await Promise.all([closed, destroyed]);
      }
      assert.equal(report.events.filter(event => event.kind === 'closed').length, 2);
      assert.equal(report.events.filter(event => event.kind === 'destroyed').length, 2);
      report.closeAfterRecovery = true;
      report.phase = 'complete'; report.success = true; write();
    } catch (error) {
      report.phase = 'failed'; report.error = String(error.stack); write();
    }
  }, 250);
}).catch(error => {report.phase='failed';report.error=String(error.stack);write();});
