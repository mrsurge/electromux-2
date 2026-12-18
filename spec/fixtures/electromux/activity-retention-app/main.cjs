const {app, BrowserWindow, webContents, ipcMain} = require('electron');
const assert = require('node:assert/strict');
const fs = require('node:fs');
const path = require('node:path');
app.on('window-all-closed', () => {});
const directory = process.env.ELECTROMUX_EVIDENCE_DIR ||
  path.join(app.getPath('userData'), 'electromux-activity-retention-test');
fs.mkdirSync(directory, {recursive:true});
const command = path.join(directory, 'command.json');
if (fs.existsSync(command)) fs.unlinkSync(command);
const report = {pid:process.pid, started:Date.now(), phase:'startup', success:false,
  ticks:0, events:[], rounds:[], windows:[]};
const write = () => fs.writeFileSync(path.join(directory, 'result.json'), JSON.stringify(report));
const delay = ms => new Promise(resolve => setTimeout(resolve, ms));
const bounded = async promise => {
  let timer;
  try {return await Promise.race([promise, new Promise((_resolve, reject) => {
    timer = setTimeout(() => reject(new Error('Retained window IPC timed out')), 10000);
  })]);} finally {clearTimeout(timer);}
};
write();
app.whenReady().then(async () => {
  const windows = [], contents = [], sessions = [], pending = new Map();
  ipcMain.handle('electromux-activity:echo', (event, value) => {
    assert(contents.includes(event.sender)); assert.strictEqual(event.senderFrame, event.sender.mainFrame);
    return value;
  });
  ipcMain.handle('electromux-activity:hold', (event, id) => {
    assert(contents.includes(event.sender)); assert(!pending.has(id));
    return new Promise(resolve => pending.set(id, resolve));
  });
  let pendingScripts = [];
  const arm = async prefix => {
    pendingScripts = contents.map((wc, i) => {
      const id = prefix + '-' + i;
      const promise = wc.executeJavaScript('activityProbe.pending(' + JSON.stringify(id) + ')');
      promise.catch(() => {});
      return {id, promise};
    });
    for (let j = 0; j < 200 && pending.size !== windows.length; j++) await delay(25);
    assert.equal(pending.size, windows.length);
  };
  for (let i = 0; i < 3; i++) {
    const window = new BrowserWindow({show:i !== 2, width:460-i*50, height:330-i*30,
      ...(i === 1 ? {parent:windows[0], modal:true} : {}), webPreferences:{
        preload:path.join(__dirname, 'preload.cjs'), sandbox:true,
        contextIsolation:true, nodeIntegration:false}});
    const wc = window.webContents;
    windows.push(window); contents.push(wc); sessions.push(wc.session);
    for (const name of ['closed','show','hide'])
      window.on(name, () => {report.events.push({kind:name, id:window.id}); write();});
    for (const name of ['destroyed','render-process-gone','did-finish-load'])
      wc.on(name, () => {report.events.push({kind:name, id:wc.id}); write();});
    await window.loadFile(path.join(__dirname, 'index.html'));
    const state = await bounded(wc.executeJavaScript(`({
      instance:activityProbe.instance(), value:(document.querySelector('#value').value='retained-${i}'),
      nonce:(globalThis.documentNonce=Math.random()), node:typeof require})`));
    assert.equal(state.node, 'undefined');
    report.windows.push({windowId:window.id, contentsId:wc.id, state,
      token:wc.mainFrame.frameToken, visible:window.isVisible(),
      history:wc.navigationHistory.getAllEntries().map(({url,title}) => ({url,title}))});
  }
  report.initialEventCount = report.events.length;
  await arm('round-1');
  report.phase='armed';write();
  let busy = false;
  setInterval(async () => {
    report.ticks++;write();
    if (busy || !fs.existsSync(command)) return;
    busy = true;
    try {
      const action = JSON.parse(fs.readFileSync(command,'utf8')); fs.unlinkSync(command);
      assert.equal(action.action, 'verify');
      assert.equal(report.events.length, report.initialEventCount);
      for (let i = 0; i < windows.length; i++) {
        const window = windows[i], wc = contents[i], before = report.windows[i];
        assert(!window.isDestroyed()); assert.strictEqual(window.webContents, wc);
        assert.strictEqual(BrowserWindow.fromId(before.windowId), window);
        assert.strictEqual(webContents.fromId(before.contentsId), wc);
        assert.strictEqual(wc.session, sessions[i]);
        assert.equal(wc.mainFrame.frameToken, before.token);
        assert.equal(window.isVisible(), before.visible);
        assert.deepEqual(wc.navigationHistory.getAllEntries().map(({url,title}) => ({url,title})), before.history);
        const state = await bounded(wc.executeJavaScript(`(async()=>({
          instance:activityProbe.instance(), value:document.querySelector('#value').value,
          nonce:globalThis.documentNonce, node:typeof require,
          echo:await activityProbe.echo('after-${i}')}))()`));
        assert.equal(state.instance, before.state.instance);
        assert.equal(state.value, before.state.value); assert.equal(state.nonce, before.state.nonce);
        assert.equal(state.node, 'undefined'); assert.equal(state.echo, 'after-' + i);
      }
      assert.strictEqual(windows[1].getParentWindow(), windows[0]);
      for (const {id} of pendingScripts) {pending.get(id)('retained result: ' + id);pending.delete(id);}
      for (const {id,promise} of pendingScripts) assert.equal(await bounded(promise), 'retained result: ' + id);
      report.rounds.push({round:report.rounds.length+1, retainedHeap:true,
        retainedPreload:true, pendingIpcSurvived:true, identities:true, visibility:true, parent:true});
      if (action.finish) {
        windows[2].show(); assert(windows[2].isVisible()); windows[2].hide();
        report.hiddenReusable = true;
        for (const window of windows.slice().reverse()) {
          const wc=window.webContents;
          const closed=new Promise(resolve=>window.once('closed',resolve));
          const destroyed=new Promise(resolve=>wc.once('destroyed',resolve));
          window.destroy();await bounded(Promise.all([closed,destroyed]));
        }
        assert.equal(report.events.filter(event=>event.kind==='closed').length,3);
        assert.equal(report.events.filter(event=>event.kind==='destroyed').length,3);
        report.normalClose=true;report.phase='complete';report.success=true;write();
      } else {
        await arm('round-' + (report.rounds.length+1)); report.phase='armed';write();busy=false;
      }
    } catch(error) {report.phase='failed';report.error=String(error.stack);write();}
  },250);
}).catch(error=>{report.phase='failed';report.error=String(error.stack);write();});
