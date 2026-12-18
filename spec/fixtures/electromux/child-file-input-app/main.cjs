const { app, BrowserWindow, WebContentsView } = require('electron');

const page = label => 'data:text/html;charset=utf-8,' + encodeURIComponent(`
  <meta name="viewport" content="width=device-width, initial-scale=1">
  <title>${label}</title>
  <label>${label} ZIP <input type="file" accept=".zip,application/zip"></label>
  <p>Multiple <input type="file" multiple></p>
  <output>Waiting</output>
  <script>
    const output = document.querySelector('output');
    let count = 0;
    for (const input of document.querySelectorAll('input')) {
      input.oncancel = () => { output.value = ++count + ' cancel'; };
      input.onchange = () => {
        output.value = ++count + ' selected ' +
          Array.from(input.files, f => f.name + ' (' + f.size + ')').join(', ');
      };
    }
  </script>
`);

let owner;
app.whenReady().then(async () => {
  owner = new BrowserWindow({ width: 480, height: 600 });
  const pane = new WebContentsView();
  owner.contentView.addChildView(pane);
  pane.setBounds({ x: 0, y: 180, width: 350, height: 220 });
  await Promise.all([
    owner.loadURL(page('Owner')),
    pane.webContents.loadURL(page('Child'))
  ]);
});
