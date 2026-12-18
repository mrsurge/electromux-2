const {app, BaseWindow, BrowserWindow, WebContentsView} = require('electron');
const assert = require('node:assert/strict');
const fs = require('node:fs');
const path = require('node:path');
const page = 'data:text/html,' + encodeURIComponent('<meta name="viewport" content="width=device-width, initial-scale=1"><title>Content size</title>');
const observations = {};
const delay = ms => new Promise(resolve => setTimeout(resolve, ms));
function size(win) {
  const value = win.getContentSize();
  assert(Array.isArray(value) && value.length===2 && value.every(n=>Number.isInteger(n)&&n>0), JSON.stringify(value));
  return value;
}
async function compare(win,view,label,offset=0) {
  for(let i=0;i<100;i++) {
    const [w,h] = size(win);
    const viewport = await view.webContents.executeJavaScript('[innerWidth,innerHeight]');
    observations[label] = {content:[w,h],viewport,offset};
    if(Math.abs(w-viewport[0])<=1 && Math.abs((h-offset)-viewport[1])<=1) return;
    await delay(40);
  }
  throw new Error(label+' '+JSON.stringify(observations[label]));
}
async function test() {
  const base = new BaseWindow({width:300,height:320,show:false});
  observations.hiddenBase = size(base);
  const owner = new BrowserWindow({frame:false, width:430,height:500});
  const peer = new BrowserWindow({width:300,height:340,
      ...(process.platform==='android'?{presentationHints:{role:'document',presentation:'floating'}}:{})});
  await owner.loadURL(page);
  await peer.loadURL(page);
  await compare(owner,owner,'frameless');
  await compare(peer,peer,'secondary');
  assert.notDeepEqual(size(peer),size(owner));
  const pane = new WebContentsView();
  owner.contentView.addChildView(pane);
  const [width,height] = size(owner);
  pane.setBounds({x:0,y:48,width,height:height-48});
  await pane.webContents.loadURL(page);
  await compare(owner,pane,'embedded',48);
  peer.hide();
  await compare(owner,owner,'afterPeerHidden');
}
app.whenReady().then(test).then(()=>finish({success:true}),e=>finish({success:false,error:e.stack}));
function finish(result){
  fs.writeFileSync(path.join(__dirname,'result.json'),JSON.stringify({...result,observations}));
  app.exit(result.success?0:1);
}
