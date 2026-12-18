// Ordinary Electron history APIs; identical code runs on official desktop Electron.
const {app,BrowserWindow} = require('electron');
const assert = require('node:assert/strict');
const fs = require('node:fs');
const path = require('node:path');
const http = require('node:http');
const directory = process.env.ELECTROMUX_EVIDENCE_DIR ||
  path.join(app.getPath('userData'),'electromux-history-test');
fs.mkdirSync(directory,{recursive:true});
const report = {pid:process.pid,success:false,phase:'startup',ticks:0,
  rendererIpc:false,backUiChanged:false};
const write = () => fs.writeFileSync(path.join(directory,'result.json'),JSON.stringify(report));
const delay = ms => new Promise(resolve=>setTimeout(resolve,ms));
app.on('window-all-closed',()=>{});
write();
app.whenReady().then(async()=>{
  const windows=[];
  const create = () => {
    const window=new BrowserWindow({show:false,width:360,height:240,
      webPreferences:{sandbox:true,contextIsolation:true,nodeIntegration:false}});
    windows.push(window);
    const history=window.webContents.navigationHistory;
    assert.strictEqual(history,window.webContents.navigationHistory);
    assert.equal(Object.getOwnPropertyDescriptor(window.webContents,'navigationHistory').writable,false);
    assert.deepEqual(history.getAllEntries(),[]);
    return {window,contents:window.webContents,history};
  };
  const server=http.createServer((request,response)=>{
    const label=new URL(request.url,'http://localhost').pathname.slice(1);
    response.writeHead(200,{'Content-Type':'text/html; charset=utf-8'});
    response.end('<!doctype html><title>History '+label+'</title><p>'+label+'</p>');
  });
  await new Promise(resolve=>server.listen(0,'127.0.0.1',resolve));
  const base='http://127.0.0.1:'+server.address().port+'/';
  const waitPage = async (entry,label) => {
    for (let i=0;i<150 && (entry.contents.getURL()!==base+label ||
      entry.contents.getTitle()!=='History '+label);++i) await delay(50);
    assert.equal(entry.contents.getURL(),base+label);
    assert.equal(entry.contents.getTitle(),'History '+label);
  };
  try {
    const entry=create();const h=entry.history;
    for (const label of ['a','b','c']) {await entry.window.loadURL(base+label);await waitPage(entry,label);}
    assert.deepEqual(h.getAllEntries().map(value=>value.url),['a','b','c'].map(value=>base+value));
    assert.equal(h.length(),3);assert.equal(h.getActiveIndex(),2);
    assert(h.canGoBack());assert(!h.canGoForward());assert(h.canGoToOffset(-2));
    assert(!h.canGoToOffset(1));
    h.goBack();await waitPage(entry,'b');assert.equal(h.getActiveIndex(),1);
    assert(h.canGoForward());h.goForward();await waitPage(entry,'c');
    h.goToIndex(0);await waitPage(entry,'a');
    h.goToOffset(1);await waitPage(entry,'b');
    assert.equal(h.getActiveIndex(),1);
    h.goToIndex(-1);h.goToOffset(999);assert.equal(h.getActiveIndex(),1);
    assert.equal(h.getEntryAtIndex(-1),null);assert.equal(h.getEntryAtIndex(999),null);
    const saved=JSON.parse(JSON.stringify(h.getAllEntries()));
    assert.deepEqual(saved.map(value=>value.title),['a','b','c'].map(value=>'History '+value));
    assert(saved.every(value=>typeof value.pageState==='string' && Buffer.from(value.pageState,'base64').length>0));
    report.entries=saved.map(value=>({url:value.url,title:value.title,pageStateBytes:Buffer.from(value.pageState,'base64').length}));
    const restored=create();
    const promise=restored.history.restore({entries:saved,index:1});
    assert(promise instanceof Promise);await promise;await waitPage(restored,'b');
    assert.equal(restored.history.getActiveIndex(),1);
    assert.deepEqual(restored.history.getAllEntries().map(value=>value.url),saved.map(value=>value.url));
    assert(restored.history.canGoBack());assert(restored.history.canGoForward());
    await assert.rejects(restored.history.restore({entries:saved,index:0}),/previously loaded/);
    restored.history.goBack();await waitPage(restored,'a');
    const defaults=create();await defaults.history.restore({entries:saved});await waitPage(defaults,'c');
    assert.equal(defaults.history.getActiveIndex(),2);
    const invalid=create();
    assert.throws(()=>invalid.history.restore({entries:saved,index:-1}),/Invalid index/);
    assert.throws(()=>invalid.history.restore({entries:saved,index:99}),/Invalid index/);
    assert.throws(()=>invalid.history.restore({entries:[]}),/Invalid index/);
    await assert.rejects(invalid.history.restore({entries:[{url:base+'a'}]}),/Invalid navigation entry/);
    await invalid.history.restore({entries:saved,index:0});await waitPage(invalid,'a');
    assert.equal(h.removeEntryAtIndex(-1),false);assert.equal(h.removeEntryAtIndex(999),false);
    assert.equal(h.removeEntryAtIndex(h.getActiveIndex()),false);
    assert.equal(h.removeEntryAtIndex(0),true);
    assert.deepEqual(h.getAllEntries().map(value=>value.url),[base+'b',base+'c']);
    assert.equal(h.getActiveIndex(),0);h.clear();
    assert.equal(h.length(),1);assert.deepEqual(h.getAllEntries().map(value=>value.url),[base+'b']);
    assert(!h.canGoBack());assert(!h.canGoForward());
    report.nativeHistory=true;report.restorePromises=true;
    report.serializedPageState=true;report.validationAndRemoval=true;
    report.clearAndOffsets=true;
  } finally {
    for (const window of windows) {
      if (window.isDestroyed()) continue;
      const closed=new Promise(resolve=>window.once('closed',resolve));
      window.destroy();await closed;
    }
    server.closeAllConnections();await new Promise(resolve=>server.close(resolve));
  }
  report.success=true;report.phase='complete';write();
  if (process.env.ELECTROMUX_HISTORY_EXIT==='1') app.exit(0);
  else setInterval(()=>{report.ticks++;write();},1000);
}).catch(error=>{
  report.success=false;report.phase='failed';report.error=String(error.stack);write();
  if (process.env.ELECTROMUX_HISTORY_EXIT==='1') app.exit(1);
});
