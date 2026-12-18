const { app, BrowserWindow, WebContentsView } = require('electron');
const fs = require('node:fs');
const path = require('node:path');
app.whenReady().then(async () => {
  const file = path.join(app.getPath('userData'),'title-region.json');
  const html = fs.readFileSync(path.join(__dirname,'page.html'),'utf8');
  const page = kind => 'data:text/html;charset=utf-8,' + encodeURIComponent(html.replace('<body>', '<body data-kind="' + kind + '">'));
  fs.writeFileSync(file,JSON.stringify({phase:'creating window'}));
  const owner = new BrowserWindow({ frame:false, width:400, height:440,
    presentationHints:{role:'document', presentation:'floating'} });
  owner.removeMenu();
  await owner.loadURL(page('Owner'));
  const pane = new WebContentsView();
  pane.setBounds({x:0,y:140,width:300,height:220});
  owner.contentView.addChildView(pane);
  await pane.webContents.loadURL(page('Pane'));
  owner.focus();
  const probe = process._linkedBinding('electromux_window_surface_probe');
  setInterval(async () => {
    const counts = await Promise.all([owner.webContents,pane.webContents].map(w => w.executeJavaScript('document.querySelector("button").textContent')));
    const data = {bounds:owner.getBounds(),pinned:owner.isAlwaysOnTop(), counts,state:JSON.parse(probe.windowDraggingState(owner))};
    fs.writeFileSync(file+'.tmp', JSON.stringify(data));
    fs.renameSync(file+'.tmp', file);
  },400);
}).catch(error => fs.writeFileSync(path.join(app.getPath('userData'),'title-region.json'),JSON.stringify({error:String(error.stack)})));
