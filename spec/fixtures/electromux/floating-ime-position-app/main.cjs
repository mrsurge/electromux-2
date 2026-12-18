const { app, BrowserWindow } = require('electron');
const fs = require('node:fs');
const path = require('node:path');

app.whenReady().then(async () => {
  const w = new BrowserWindow({
    width: 300, height: 250, frame: false,
    presentationHints: { role: 'document', presentation: 'floating' },
  });
  w.removeMenu();
  const html = '<meta name="viewport" content="width=device-width,initial-scale=1">' +
    '<style>body{margin:0;background:white}header{app-region:drag;padding:16px;background:lightblue}input{margin:12px}</style>' +
    '<header>Position fixture title</header><input aria-label="Position fixture input" placeholder="Position fixture input">';
  await w.loadURL('data:text/html,' + encodeURIComponent(html));
  const home = app.getPath('userData');
  setTimeout(() => {
    w.show();
    w.focus();
    w.setBounds({ x: 40, y: 825, width: 300, height: 250 });
    const report = path.join(home, 'ime-position.json');
    setInterval(() => {
      fs.writeFileSync(report + '.tmp', JSON.stringify(w.getBounds()));
      fs.renameSync(report + '.tmp', report);
    }, 200);
  }, 1200);
});
