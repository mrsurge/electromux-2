const {app, BaseWindow, BrowserWindow, WebContentsView} = require('electron');
const assert = require('node:assert/strict');
const fs = require('node:fs');
const path = require('node:path');

const checks = [];
const delay = ms => new Promise(resolve => setTimeout(resolve, ms));
const page = title => 'data:text/html;charset=utf-8,' + encodeURIComponent('<title>'+title+'</title>');
function titles(win, value) {
  assert.equal(win.getTitle(), value);
  assert.equal(win.title, value);
}
async function until(test, label) {
  for (let i = 0; i < 600; ++i) {
    if (test()) return;
    await delay(25);
  }
  throw new Error('Timed out: '+label);
}
async function test() {
  const base = new BaseWindow({title:'Base initial', show:false});
  titles(base,'Base initial');
  base.setTitle('');
  titles(base,'');
  base.title = 'Base 🪟';
  titles(base,'Base 🪟');
  checks.push('BaseWindow constructor, empty title, Unicode property');
  const owner = new BrowserWindow({title:'Owner initial'});
  const hiddenBar = new BrowserWindow({frame:false,title:'Hidden initial'});
  titles(owner,'Owner initial');
  await owner.loadURL(page('Document title'));
  await until(()=>owner.title === 'Document title','page title');
  owner.title = 'Visible native 日本語';
  hiddenBar.setTitle('Frameless native Ω');
  titles(owner,'Visible native 日本語');
  titles(hiddenBar,'Frameless native Ω');
  assert.equal(await owner.webContents.executeJavaScript('document.title'),'Document title');
  checks.push('independent window titles, frameless setter, HTML title preserved');
  let veto = 0;
  owner.on('page-title-updated',(event,title)=>{
    if (title==='Blocked title') { event.preventDefault(); ++veto; }
  });
  await owner.webContents.executeJavaScript('document.title="Blocked title"');
  await until(()=>veto>0,'cancelable title update');
  titles(owner,'Visible native 日本語');
  await owner.webContents.executeJavaScript('document.title="Accepted title"');
  await until(()=>owner.title==='Accepted title','later document title');
  const pane = new WebContentsView();
  owner.contentView.addChildView(pane);
  await pane.webContents.loadURL(page('Pane title'));
  titles(owner,'Accepted title');
  titles(hiddenBar,'Frameless native Ω');
  checks.push('page title veto, accepted update and child view isolation');
  owner.setTitle('Visible native 日本語');
  owner.show();
  owner.focus();
  // The Pixel driver inspects the native title and strip without injecting input.
  if (fs.existsSync(path.join(__dirname,'capture-request'))) {
    for (const [phase, win] of [['framed', owner], ['frameless', hiddenBar]]) {
      win.focus();
      await until(()=>win.isFocused(),'native capture focus');
      fs.writeFileSync(path.join(__dirname,'ready-'+phase),'');
      await until(()=>fs.existsSync(path.join(__dirname,'done-'+phase)), 'native capture '+phase);
    }
  }
}
function finish(result) {
  fs.writeFileSync(path.join(__dirname,'result.json'),JSON.stringify({...result,checks}));
  app.exit(result.success?0:1);
}
app.whenReady().then(test).then(()=>finish({success:true}),error=>finish({success:false,error:error.stack}));
