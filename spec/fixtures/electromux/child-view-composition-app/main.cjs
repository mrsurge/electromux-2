const assert = require('node:assert/strict');
const path = require('node:path');
const { app, BrowserWindow, WebContentsView, ipcMain } = require('electron');

app.whenReady().then(async () => {
  const owner = new BrowserWindow({ frame: false, show: false });
  const popup = new BrowserWindow({ show: false });
  const pane = new WebContentsView();
  const extension = new WebContentsView({
    webPreferences: { sandbox: true, contextIsolation: true, nodeIntegration: false,
      preload: path.join(__dirname, 'preload.cjs') }
  });
  const contents = extension.webContents;
  ipcMain.handle('child-view:identity', event => {
    assert.equal(event.sender, contents);
    assert.equal(event.senderFrame, contents.mainFrame);
    return contents.id;
  });
  const root = owner.contentView;
  assert.equal(root, owner.contentView);
  const originalChildren = root.children;
  root.addChildView(pane);
  root.addChildView(extension);
  assert.deepEqual(root.children, [...originalChildren, pane, extension]);
  root.addChildView(extension, 0);
  assert.equal(root.children[0], extension);
  root.addChildView(extension);
  assert.deepEqual(root.children, [...originalChildren, pane, extension]);
  extension.setVisible(false);
  assert.equal(extension.getVisible(), false);
  extension.setVisible(true);
  pane.setBackgroundColor('#111315');
  pane.setBounds({ x: 0, y: 32, width: 240, height: 320 });
  const bounds = { x: 240, y: 32, width: 120, height: 320 };
  extension.setBounds(bounds);
  assert.deepEqual(extension.getBounds(), bounds);
  await contents.loadURL('data:text/html,<input id="entry">');
  await pane.webContents.loadURL('data:text/html,<title>App pane</title>');
  assert.equal(await pane.webContents.executeJavaScript('document.title'), 'App pane');
  assert.equal(await contents.executeJavaScript('paneProbe.identity()'), contents.id);
  const frame = contents.mainFrame;
  const nonce = await contents.executeJavaScript(
    "document.querySelector('#entry').value = String(Math.random())"
  );
  for (const [from, to] of [[root, popup.contentView], [popup.contentView, root]]) {
    from.removeChildView(extension);
    assert.ok(!from.children.includes(extension));
    to.addChildView(extension);
    extension.setBorderRadius(to === root ? 0 : 8);
    assert.deepEqual(extension.getBounds(), bounds);
    assert.ok(to.children.includes(extension));
    assert.equal(extension.webContents, contents);
    assert.equal(await contents.executeJavaScript('paneProbe.identity()'), contents.id);
    assert.equal(contents.mainFrame, frame);
    assert.equal(await contents.executeJavaScript("document.querySelector('#entry').value"), nonce);
  }
  root.removeChildView(extension);
  owner.destroy();
  popup.destroy();
  assert.equal(contents.isDestroyed(), false);
  contents.close();
  if (!pane.webContents.isDestroyed()) pane.webContents.close();
  console.log('PASS child view bounds, ordering, reparenting and detached document lifetime');
  app.exit(0);
}).catch(error => {
  console.error(error);
  app.exit(1);
});
