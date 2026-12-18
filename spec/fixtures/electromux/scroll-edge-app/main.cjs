const { app, BrowserWindow } = require('electron');
const fs = require('node:fs');
const path = require('node:path');

app.whenReady().then(async () => {
  const win = new BrowserWindow({frame:false});
  win.removeMenu();
  const html = fs.readFileSync(path.join(__dirname,'index.html'),'utf8');
  await win.loadURL('data:text/html;charset=utf-8,' + encodeURIComponent(html));
  setTimeout(() => { win.show(); win.focus(); }, 800);
});
