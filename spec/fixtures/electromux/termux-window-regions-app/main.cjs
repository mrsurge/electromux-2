const { app, BrowserWindow, WebContentsView } = require('electron');
const assert = require('node:assert/strict');
const { execFileSync } = require('node:child_process');
const fs = require('node:fs');
const path = require('node:path');

const checks = [];
const pause = ms => new Promise(resolve=>setTimeout(resolve,ms));
async function until(test, label) {
  for (let i=0;i<100;++i) {
    if (test()) return;
    await pause(50);
  }
  throw Error('Timed out: '+label);
}
const page = 'data:text/html,' + encodeURIComponent(`
  <meta name="viewport" content="width=device-width,initial-scale=1">
  <style>*{box-sizing:border-box}body{margin:0}header{height:80px;app-region:drag;background:#234}
  button{position:absolute;left:30px;top:0;width:35px;height:60px;app-region:no-drag}</style>
  <header><button>OK</button></header>`);
async function test() {
  const bin='/data/data/com.termux/files/usr/bin';
  assert.equal(process.env.PATH.split(':').filter(p=>p===bin).length,1);
  assert.equal(execFileSync('bash',['--noprofile','--norc','-c','command -v te2'],{encoding:'utf8'}).trim(),bin+'/te2');
  assert.match(execFileSync('python',['-c','import sys;print(sys.executable)'],{encoding:'utf8'}),/com\.termux\/files\/usr\/bin\/python/);
  checks.push('Termux bash and Python executed by name; bash resolves te2');
  const probe=process._linkedBinding('electromux_window_surface_probe');
  const win=new BrowserWindow({frame:false,width:340,height:360});
  await win.loadURL(page);
  win.focus();
  const hit=(x,y)=>probe.windowDragHit(win,x,y);
  const state=()=>JSON.parse(probe.windowDraggingState(win));
  await until(()=>state().regionUpdates>0,'Blink drag regions');
  assert(!hit(15,15));
  win.unmaximize();
  await until(()=>state().floating && hit(15,15),'floating owner DOM drag');
  assert(!hit(45,15));
  assert(!hit(15,95));
  checks.push('filled window stays fixed; floating owner accepts header and excludes button');
  const child=new WebContentsView();
  win.contentView.addChildView(child);
  child.setBounds({x:80,y:100,width:180,height:125});
  await child.webContents.loadURL(page);
  await until(()=>hit(95,115),'offset child DOM drag');
  assert(!hit(125,115));
  assert(!hit(95,195));
  child.setBounds({x:0,y:0,width:180,height:125});
  await child.webContents.executeJavaScript("document.querySelector('header').style.webkitAppRegion='no-drag'");
  await until(()=>!hit(15,15),'covering child no-drag excludes owner header');
  win.contentView.removeChildView(child);
  await until(()=>hit(15,15),'exposed owner header');
  // Scrolling a no-drag row behind the header must not punch a hole in it.
  await win.webContents.executeJavaScript(`(() => {
    const body = document.createElement('section');
    body.style.cssText = 'height:100px;overflow:auto;app-region:drag';
    body.innerHTML = '<div style="height:40px"></div><div style="height:35px;app-region:no-drag">selected row</div><div style="height:300px"></div>';
    document.body.append(body);
    const range = document.createRange();
    range.selectNodeContents(body.children[1]);
    getSelection().removeAllRanges();
    getSelection().addRange(range);
  })()`);
  await until(()=>hit(90,100) && !hit(90,135),'visible no-drag row');
  await win.webContents.executeJavaScript(`new Promise(resolve => {
    document.querySelector('section').scrollTop = 110;
    requestAnimationFrame(() => requestAnimationFrame(() => resolve(true)));
  })`);
  await until(()=>hit(90,135),'old visible row position is draggable again');
  assert.equal(await win.webContents.executeJavaScript("document.elementFromPoint(90,25).tagName"),'HEADER');
  assert(hit(90,25), 'clipped selected row cannot override the exposed header');
  assert(!hit(45,15), 'visible header button still excludes dragging');
  checks.push('scrolled-out no-drag row leaves header draggable with text selected');
  win.maximize();
  await until(()=>!hit(15,15),'return to filled');
  checks.push('pane hit coordinates, no-drag occlusion, detach, return to fill');
}
app.whenReady().then(test).then(()=>finish({success:true}),err=>finish({success:false,error:err.stack}));
function finish(result){
  fs.writeFileSync(path.join(__dirname,'result.json'),JSON.stringify({...result,checks}));
  app.exit(result.success?0:1);
}
