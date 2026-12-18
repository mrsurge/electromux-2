const { app, BrowserWindow } = require('electron');
const assert = require('node:assert/strict');
const fs = require('node:fs');
const http = require('node:http');
const path = require('node:path');
const { randomUUID } = require('node:crypto');

const android = process.platform === 'android';
const prefix = 'electromux-' + randomUUID();
const payload = Buffer.alloc(256 * 1024, 65);
const requests = [];
const cases = ['api', 'cancel', 'prevent', 'unknown', 'link'];
let win;
let server;
let log;
function report(event) {
  console.log(JSON.stringify(event));
  if (log) fs.appendFileSync(log, JSON.stringify(event) + '\n');
}
function fail(error) {
  report({ error: String(error.stack || error) });
  if (!android) app.exit(1);
}
process.on('uncaughtException', fail);
process.on('unhandledRejection', fail);

app.whenReady().then(async () => {
  const dir = app.getPath('userData');
  fs.mkdirSync(dir, { recursive: true });
  log = path.join(dir, 'download-test.jsonl');
  report({ prefix, android });
  server = http.createServer((req, res) => {
    if (req.url === '/') {
      res.writeHead(200, { 'Content-Type': 'text/html', 'Set-Cookie': 'test=present; Path=/' });
      return res.end('Running download checks…<a hidden download href="/link">Download</a>');
    }
    const kind = req.url.slice(1);
    if (!cases.includes(kind)) return res.writeHead(404).end();
    requests.push(kind);
    assert.equal(req.headers.cookie, 'test=present');
    if (kind !== 'link') assert.equal(req.headers['x-download-test'], kind);
    report({ request: kind, header: req.headers['x-download-test'], cookie: req.headers.cookie });
    res.writeHead(200, {
      'Content-Disposition': 'attachment; filename="' + prefix + '-' + kind + '.txt"',
      'Content-Type': 'text/plain', ...(kind === 'unknown' ? {} : { 'Content-Length': payload.length })
    });
    let sent = 0;
    const timer = setInterval(() => {
      res.write(payload.subarray(sent, sent + 8192));
      sent += 8192;
      if (sent === payload.length) res.end();
    }, kind === 'link' || kind === 'unknown' ? 180 : 45);
    res.once('close', () => clearInterval(timer));
  });
  await new Promise(resolve => server.listen(0, '127.0.0.1', resolve));
  const origin = 'http://127.0.0.1:' + server.address().port;
  win = new BrowserWindow({ width: 480, height: 480 });
  const wc = win.webContents;
  await win.loadURL(origin);
  for (const kind of cases) {
    const file = path.join(dir, prefix + '-' + kind + '.txt');
    report({ start: kind });
    await new Promise((resolve, reject) => {
      const timer = setTimeout(() => reject(new Error('timeout: ' + kind)), 20000);
      const finish = () => { clearTimeout(timer); resolve(); };
      wc.session.once('will-download', (event, item, sender) => {
        report({ will: kind, filename: item.getFilename(), total: item.getTotalBytes() });
        assert.equal(sender, wc);
        assert.equal(item.getFilename(), path.basename(file));
        if (kind !== 'unknown') assert.equal(item.getTotalBytes(), payload.length);
        else assert.ok(item.getTotalBytes() <= 0);
        if (kind === 'prevent') {
          event.preventDefault();
          return setTimeout(finish, 250);
        }
        if (!android || (kind !== 'link' && kind !== 'unknown')) {
          item.setSavePath(file);
          assert.equal(item.getSavePath(), file);
        }
        let progress = false;
        item.on('updated', () => {
          if (item.getReceivedBytes() > 0) progress = true;
        });
        item.once('done', (_, state) => {
          report({ done: kind, state, bytes: item.getReceivedBytes(), progress });
          assert.equal(state, kind === 'cancel' || kind === 'unknown' ? 'cancelled' : 'completed');
          if (kind === 'unknown') {
            assert.ok(progress); // Chromium clears the byte counter on cancellation.
          } else if (kind !== 'cancel') {
            assert.equal(item.getReceivedBytes(), payload.length);
            assert.ok(progress);
            if (!android || (kind !== 'link' && kind !== 'unknown')) {
              assert.deepEqual(fs.readFileSync(file), payload);
              fs.unlinkSync(file);
            }
          }
          finish();
        });
        if (kind === 'cancel') item.cancel();
        if (kind === 'unknown') setTimeout(() => item.cancel(), 2400);
        if (kind === 'api') {
          item.pause();
          assert.ok(item.isPaused());
          setTimeout(() => item.resume(), 180);
        }
      });
      if (kind === 'link') wc.executeJavaScript("document.querySelector('a').click()", true).catch(reject);
      else wc.downloadURL(origin + '/' + kind, { headers: { 'X-Download-Test': kind } });
    });
  }
  assert.deepEqual(requests, cases);
  report({ success: true });
  server.close();
  if (!android) app.exit(0);
}).catch(fail);
