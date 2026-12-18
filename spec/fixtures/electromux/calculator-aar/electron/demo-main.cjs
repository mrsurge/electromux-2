const { app } = require('electron');
const fs = require('node:fs');
const path = require('node:path');
const {pathToFileURL} = require('node:url');
const css = fs.readFileSync(path.join(__dirname, 'calculator-demo.css'), 'utf8');
const demos = new Set(['file:///android_asset/index.html', 'file:///android_asset/window_shell_demo.html',
  ...['presentation_demo_dialog.html','picker_demo.html'].map(name =>
    pathToFileURL(path.join(process.resourcesPath, '../host-demo', name)).href)]);
app.on('browser-window-created', (_event, win) => {
  win.webContents.on('did-finish-load', () => {
    if (!demos.has(win.webContents.getURL().split('?')[0])) return;
    win.webContents.executeJavaScript(`(() => {
      const style = document.createElement('style'); style.id = 'calculator-demo-theme';
      style.textContent = ${JSON.stringify(css)}; document.head.append(style);
    })()`).catch(error => console.warn('Calculator demo theme:', error.message));
  });
});
require('./app.js');
