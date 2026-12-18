const { app, Notification, nativeImage } = require('electron');
const assert = require('node:assert/strict');
const fs = require('node:fs/promises');
const path = require('node:path');

app.whenReady().then(async () => {
  const live = new Map();
  const events = [];
  const iconPath = path.join(__dirname, 'content.png');
  const pixels = Buffer.alloc(32 * 32 * 4);
  for (let i = 0; i < pixels.length; i += 4) {
    pixels[i] = 225;
    pixels[i + 3] = 255;
  }
  const image = nativeImage.createFromBitmap(pixels, {width:32, height:32});
  assert.equal(image.isEmpty(), false);
  await fs.writeFile(iconPath, image.toPNG());
  const request = path.join(__dirname, 'request');
  const result = path.join(__dirname, 'result.json');
  for (;;) {
    let action;
    try { action = (await fs.readFile(request, 'utf8')).trim(); }
    catch (error) { if (error.code !== 'ENOENT') throw error; }
    if (action !== undefined) {
      await fs.unlink(request);
      let row;
      try {
        if (action === 'show') {
          assert.equal(Notification.isSupported(), true);
          for (const [kind, icon] of [['omitted', undefined], ['path', iconPath], ['nativeImage', image]]) {
            const opts = {title:'Electromux test · '+kind, body:'Delivery · café 日本語'};
            if (icon !== undefined) opts.icon = icon;
            const n = new Notification(opts);
            live.set(kind, n);
            for (const event of ['show','close','click','failed'])
              n.on(event, (_, reason) => events.push({kind, event, reason}));
            n.show();
          }
        } else if (action === 'close') {
          for (const n of live.values()) n.close();
          await fs.unlink(iconPath);
        } else assert.equal(action,'inspect');
        row = {events, eligibility:await app.checkAndroidNotificationDelivery('electromux.default')};
      } catch (error) { row = {error:error.stack}; }
      await fs.writeFile(result+'.tmp', JSON.stringify(row));
      await fs.rename(result+'.tmp', result);
    }
    await new Promise(resolve => setTimeout(resolve, 150));
  }
});
