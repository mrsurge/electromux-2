const { app, BrowserWindow, WebContentsView } = require('electron');
const assert = require('node:assert/strict');
const fs = require('node:fs');
const path = require('node:path');
const delay = ms => new Promise(resolve => setTimeout(resolve, ms));
const samples = [];
async function test() {
  const win = new BrowserWindow({ frame: false });
  await win.loadURL('about:blank');
  const pane = new WebContentsView();
  win.contentView.addChildView(pane);
  function fit() {
    const [width, height] = win.getContentSize();
    pane.setBounds({ x: 0, y: 40, width, height: height - 40 });
  }
  fit();
  win.on('resize', fit);
  const html = '<meta name="viewport" content="width=device-width,initial-scale=1"><footer style="position:fixed;bottom:0">Footer</footer>';
  await pane.webContents.loadURL('data:text/html,' + encodeURIComponent(html));
  const peer = new BrowserWindow({ width: 320, height: 320 });
  // The Android reference host can also open its bundled demo during startup.
  await delay(1000);
  for (const other of BrowserWindow.getAllWindows()) {
    if (other !== win && other !== peer) other.hide();
  }
  const sample = async () => ({
    outer: win.getBounds(),
    client: win.getContentSize()[1],
    footer: await pane.webContents.executeJavaScript('document.querySelector("footer").getBoundingClientRect().bottom')
  });
  // Establish the starting pane geometry, then rely entirely on Electron events.
  fit();
  async function settled(predicate) {
    let state;
    for (let i = 0; i < 80; i++) {
      state = await sample();
      if (predicate(state) && Math.abs(state.client - 40 - state.footer) <= 1) return state;
      await delay(50);
    }
    throw Error('Geometry did not settle: ' + JSON.stringify(state));
  }
  const two = await settled(() => true);
  samples.push(two);
  peer.hide();
  const one = await settled(s => s.client > two.client);
  samples.push(one);
  peer.show();
  samples.push(await settled(s => s.client === two.client));
  peer.destroy();
  samples.push(await settled(s => s.client === one.client));
  for (const s of samples) assert.deepEqual(s.outer, two.outer);
}
app.whenReady().then(test).then(() => finish(true), err => finish(false, err.stack));
function finish(success, error) {
  fs.writeFileSync(path.join(__dirname, 'result.json'), JSON.stringify({ success, samples, error }));
  app.exit(success ? 0 : 1);
}
