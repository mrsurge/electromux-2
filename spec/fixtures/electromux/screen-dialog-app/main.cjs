const {app, BrowserWindow, screen} = require('electron');
const assert = require('node:assert/strict');
const fs = require('node:fs');
const path = require('node:path');

const result = {};
async function test() {
  const owner = new BrowserWindow({width: 420, height: 480, frame: false});
  await owner.loadURL('about:blank');
  const bounds = owner.getBounds();
  const display = screen.getDisplayMatching(bounds);
  assert(screen.getAllDisplays().some(item => item.id === display.id));
  assert(display.scaleFactor > 0 && display.workArea.width > 0 && display.workArea.height > 0);
  assert(bounds.width > 0 && bounds.height > 0);
  const child = new BrowserWindow({parent: owner, modal: true, frame: false, show: false,
    width: 200, height: 150});
  const target = {x: bounds.x + 20, y: bounds.y + 30, width: 230, height: 170};
  child.setBounds(target);
  await child.loadURL('data:text/html,<meta name="viewport" content="width=device-width,initial-scale=1">');
  const dimensions = await Promise.race([
    child.webContents.executeJavaScript('new Promise(resolve => requestAnimationFrame(() => resolve([innerWidth, innerHeight])))'),
    new Promise((_, reject) => setTimeout(() => reject(Error('Hidden modal missed its first frame')), 5000))
  ]);
  assert(dimensions.every(n => n > 0));
  assert.equal(child.isVisible(), false);
  result.hiddenFrame = dimensions;
  child.show();
  assert.deepEqual(child.getBounds(), target);
  child.setBounds({height: 160});
  assert.deepEqual(child.getBounds(), {...target, height: 160});
  assert.deepEqual(owner.getBounds(), bounds);
  Object.assign(result, {owner: bounds, workArea: display.workArea, child: child.getBounds()});
}
app.whenReady().then(test).then(() => finish(true), error => {
  result.error = error.stack;
  finish(false);
});
function finish(success) {
  fs.writeFileSync(path.join(__dirname, 'result.json'), JSON.stringify({...result, success}));
  app.exit(success ? 0 : 1);
}
