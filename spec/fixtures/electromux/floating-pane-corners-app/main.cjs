const { app, BrowserWindow, WebContentsView } = require('electron');
const fs = require('node:fs');
const path = require('node:path');

const page = color => 'data:text/html,' + encodeURIComponent(
  '<meta name="viewport" content="width=device-width,initial-scale=1">' +
  '<style>html { background:' + color + '; }</style>');

app.whenReady().then(async () => {
  const dir = app.getPath('userData');
  const framed = fs.existsSync(path.join(dir, 'clip-framed'));
  const background = new BrowserWindow({ frame: false });
  background.removeMenu();
  await background.loadURL(page('#ff00ff'));
  const owner = new BrowserWindow({
    frame: framed, width: 300, height: 280,
    presentationHints: { role: 'document', presentation: 'floating', android: { cornerRadius: 28 } },
  });
  owner.removeMenu();
  await owner.loadURL(page('#00ff00'));
  const pane = new WebContentsView();
  owner.contentView.addChildView(pane);
  await pane.webContents.loadURL(page('#0000ff'));
  const control = path.join(dir, 'clip-mode');
  const probe = process._linkedBinding('electromux_window_surface_probe');
  let last;
  setInterval(() => {
    const mode = fs.existsSync(control) ? fs.readFileSync(control, 'utf8').trim() : 'flush';
    if (mode === last) return;
    last = mode;
    background.show();
    background.focus();
    owner.show();
    owner.focus();
    if (mode === 'filled') owner.maximize();
    else if (owner.isMaximized()) owner.unmaximize();
    const [width, height] = owner.getContentSize();
    const inset = { inset: 55, partial: 3 }[mode] || 0;
    pane.setBounds({ x: inset, y: 45, width: width - 2 * inset, height: Math.max(1, height - 45 - inset) });
    pane.setVisible(mode !== 'owner');
    const state = JSON.parse(probe.windowDraggingState(owner));
    fs.writeFileSync(path.join(dir, 'clip-state'), JSON.stringify({ op: mode, width, height, bounds: owner.getBounds(), state }));
  }, 350);
});
