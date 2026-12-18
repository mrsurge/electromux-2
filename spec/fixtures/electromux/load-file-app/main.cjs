// Ordinary Electron APIs only; the same fixture runs on official desktop Electron.
const {app, BrowserWindow} = require('electron');
const assert = require('node:assert/strict');
const fs = require('node:fs');
const path = require('node:path');
const {fileURLToPath} = require('node:url');
const directory = process.env.ELECTROMUX_EVIDENCE_DIR ||
  path.join(app.getPath('userData'),'electromux-load-file-test');
fs.mkdirSync(directory,{recursive:true});
const report = {pid:process.pid,success:false,phase:'startup',ticks:0,
  browserWindow:true,rendererIpc:false};
const write = () => fs.writeFileSync(path.join(directory,'result.json'),JSON.stringify(report));
const delay = ms => new Promise(resolve=>setTimeout(resolve,ms));
app.on('window-all-closed',()=>{});
write();
app.whenReady().then(async()=>{
  const window = new BrowserWindow({show:false,width:360,height:240,
    webPreferences:{sandbox:true,contextIsolation:true,nodeIntegration:false}});
  const target = path.join(__dirname,'load-file-fixture','page # ü.html');
  const relative = path.relative(fs.realpathSync(app.getAppPath()),fs.realpathSync(target));
  assert(!relative.startsWith('..'), 'Fixture must be inside the app directory');
  report.appPath=app.getAppPath();report.cwd=process.cwd();report.relative=relative;
  const title = async () => {
    for (let i=0;i<100;++i) {
      try {
        const value=JSON.parse(window.webContents.getTitle());
        if (value.script==='loaded') return value;
      } catch {}
      await delay(50);
    }
    throw new Error('External page script/resources did not finish: '+window.webContents.getTitle());
  };
  try {
    const promise = window.loadFile(relative,{query:{q:'space & # ? ü',repeat:['one','two']},hash:'fragment ü'});
    assert(promise instanceof Promise);
    await promise;
    let page=await title();
    assert.equal(page.color,'rgb(12, 34, 56)');
    assert.equal(page.image,true);assert.equal(page.requireType,'undefined');
    let url=new URL(window.getURL());
    assert.equal(fs.realpathSync(fileURLToPath(url)),fs.realpathSync(target));
    assert.equal(url.searchParams.get('q'),'space & # ? ü');
    assert.deepEqual(url.searchParams.getAll('repeat'),['one','two']);
    assert.equal(decodeURIComponent(url.hash),'#fragment ü');
    report.relativeFile={url:url.href,page};
    await window.webContents.loadFile(target,{search:'?from=search&encoded=a%2Bb',
      query:{ignored:'yes'},hash:'second'});
    page=await title();url=new URL(window.getURL());
    assert.equal(url.searchParams.get('from'),'search');
    assert.equal(url.searchParams.get('encoded'),'a+b');
    assert.equal(url.searchParams.has('ignored'),false);assert.equal(url.hash,'#second');
    report.absoluteFile={url:url.href,page};
    assert.throws(()=>window.loadFile(null),/filePath as a string/);
    assert.throws(()=>window.webContents.loadFile(42),/filePath as a string/);
    await assert.rejects(window.loadFile(path.join(__dirname,'load-file-fixture','missing.html')),
      error=>error.errno===-6 && error.code==='ERR_FILE_NOT_FOUND');
    await window.loadFile(relative);
    await title();url=new URL(window.getURL());
    assert.equal(url.search,'');assert.equal(url.hash,'');
    report.originalHelperSemantics=true;report.relativeResources=true;
    report.fileFailureAndRecovery=true;report.rendererJavaScript=true;
  } finally {
    const closed = new Promise(resolve=>window.once('closed',resolve));
    window.destroy();await closed;
  }
  report.success=true;report.phase='complete';write();
  if (process.env.ELECTROMUX_LOAD_FILE_EXIT==='1') app.exit(0);
  else setInterval(()=>{report.ticks++;write();},1000);
}).catch(error=>{
  report.success=false;report.phase='failed';report.error=String(error.stack);write();
  if (process.env.ELECTROMUX_LOAD_FILE_EXIT==='1') app.exit(1);
});
