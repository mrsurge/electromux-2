const { app, BrowserWindow } = require('electron');
const path = require('node:path');

let window;
app.whenReady().then(async () => {
  window = new BrowserWindow();
  await window.loadFile(path.join(__dirname, 'index.html'));
  const passed = await window.webContents.executeJavaScript(`
    location.protocol === 'file:' &&
    location.pathname.includes('/app.asar/') &&
    document.body.dataset.loaded === 'yes' &&
    getComputedStyle(document.body).color === 'rgb(17, 34, 51)' &&
    document.images[0].naturalWidth === 16
  `);
  if (!passed) throw new Error('Packaged renderer assets failed');
  await window.webContents.executeJavaScript("document.body.textContent = 'ASAR renderer passed'");
  if (process.platform !== 'android') app.exit(0);
}).catch(error => {
  console.error(error);
  if (process.platform !== 'android') app.exit(1);
});
