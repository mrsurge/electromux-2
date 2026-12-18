const { app, BrowserWindow } = require('electron');
const fs = require('node:fs');
const path = require('node:path');
const { pathToFileURL } = require('node:url');

const manifestPath = path.join(__dirname, 'package.json');
const manifest = require(manifestPath);
const frost = manifest.electromux.stylesheet === 'frost-native.css';
const { themes, browserTokens } = require('./themes.cjs');
const theme = frost ? themes.frost : themes.slate;
process.env.ELECTROMUX_DEMO_NAME = frost ? 'Frost' : 'Slate';
process.env.ELECTROMUX_DEMO_CORNER_RADIUS = String(theme.radius);
const android = process.platform === 'android';
const fixtureURL = pathToFileURL(path.join(__dirname, 'index.html')).href;
const ownerURL = android ? 'file:///android_asset/index.html' : fixtureURL;
const pages = new Set([ownerURL, 'file:///android_asset/window_shell_demo.html',
  ...['picker_demo.html', 'presentation_demo_dialog.html'].map(file =>
    pathToFileURL(path.resolve(__dirname, '../../host-demo', file)).href)]);
const read = file => fs.readFileSync(path.join(__dirname, file), 'utf8');
const css = browserTokens(theme) + read('slate.css') + (frost ? read('frost.css') : '');
const menu = read('menu.js');
let switching = false;

function switchTheme() {
  if (switching) return;
  const marker = path.join(__dirname, '.restart-theme-demo');
  if (android && !fs.existsSync(path.join(__dirname, '.theme-launcher-ready')))
    throw new Error('Start the Android demo launcher before switching themes');
  switching = true;
  try {
    const next = { ...manifest, electromux: { ...manifest.electromux,
      stylesheet: frost ? 'slate-native.css' : 'frost-native.css' } };
    fs.writeFileSync(manifestPath + '.tmp', JSON.stringify(next, null, 2) + '\n');
    fs.renameSync(manifestPath + '.tmp', manifestPath);
    if (android) fs.writeFileSync(marker, '');
    else { app.relaunch(); app.quit(); }
  } catch (error) {
    switching = false;
    throw error;
  }
}

async function decorate(window) {
  const wc = window.webContents;
  const url = wc.getURL().split('?')[0];
  if (!pages.has(url)) return;
  const owner = url === ownerURL;
  await wc.executeJavaScript(`(() => {
    if (document.querySelector('#demo-theme-css')) return;
    const style = document.createElement('style');
    style.id = 'demo-theme-css';
    style.textContent = ${JSON.stringify(css)};
    document.head.append(style);
    document.body.classList.toggle('theme-owner', ${owner});
    document.body.classList.toggle('theme-workspace', ${android && (owner || url.endsWith('/window_shell_demo.html'))});
  })()`);
  if (!owner) return;
  // Keep the original menu model available through the demo's visibility checkbox.
  window.setMenuBarVisibility(false);
  const action = await wc.executeJavaScript(`(${menu})(${frost})`);
  if (action === 'switch' && !window.isDestroyed() && wc.getURL() === ownerURL)
    switchTheme();
}

app.on('browser-window-created', (_event, window) => {
  window.webContents.on('did-finish-load', () => {
    decorate(window).catch(error => console.error('Theme demo:', error.message));
  });
});
if (!android) app.whenReady().then(() => {
  const window = new BrowserWindow({ title: 'Theme demo' });
  window.loadFile(path.join(__dirname, 'index.html'));
});
