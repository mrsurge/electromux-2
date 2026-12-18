const {app, BrowserWindow, session} = require('electron');
const assert = require('node:assert/strict');
const fs = require('node:fs');
const http = require('node:http');
const path = require('node:path');

async function test() {
  let sequence = 0;
  const seen = [];
  const server = http.createServer((request, response) => {
    if (request.url.startsWith('/inspect?')) {
      seen.push(request.headers['x-partition-test'] ?? null);
      response.writeHead(200, {'Content-Type': 'application/json', 'Cache-Control': 'no-store',
                               'X-Partition-Response': 'original'});
      response.end('{}');
    } else {
      response.writeHead(200, {'Content-Type':'text/html'});
      response.end('<title>Header fixture</title>');
    }
  });
  await new Promise((resolve, reject) => server.once('error', reject).listen(0, '127.0.0.1', resolve));
  try {
    const origin = 'http://127.0.0.1:' + server.address().port;
    const partition = 'persist:electromux-header-check';
    const named = new BrowserWindow({webPreferences:{partition}});
    const other = new BrowserWindow({});
    const hook = session.fromPartition(partition).webRequest;
    assert.equal(named.webContents.session.webRequest, hook);
    for (const window of [named, other]) await window.loadURL(origin);
    const calls = [];
    const filter = {urls:[origin + '/inspect*']};
    hook.onBeforeSendHeaders(filter, (details, done) => {
      calls.push(['request', details.resourceType]);
      done({requestHeaders:{...details.requestHeaders, 'X-Partition-Test':'named'}});
    });
    hook.onHeadersReceived(filter, (details, done) => {
      calls.push(['response', details.resourceType]);
      const headers = {...details.responseHeaders};
      for (const key of Object.keys(headers))
        if (key.toLowerCase() === 'x-partition-response') delete headers[key];
      done({responseHeaders:{...headers, 'X-Partition-Response':['modified']}});
    });
    async function fetchHeader(win) {
      return win.webContents.executeJavaScript(
          'fetch("/inspect?' + (++sequence) + '").then(r => r.headers.get("x-partition-response"))');
    }
    assert.equal(await fetchHeader(named), 'modified');
    assert.equal(await fetchHeader(other), 'original');
    hook.onBeforeSendHeaders(null);
    hook.onHeadersReceived(null);
    assert.equal(await fetchHeader(named), 'original');
    assert.deepEqual(seen, ['named', null, null]);
    assert.deepEqual(calls, [['request','xhr'], ['response','xhr']]);
    return {seen, calls};
  } finally { server.close(); }
}
function finish(result) {
  fs.writeFileSync(path.join(__dirname,'result.json'),JSON.stringify(result));
  app.exit(result.success ? 0 : 1);
}
app.whenReady().then(test).then(data => finish({success:true,...data}),
                               error => finish({success:false,error:error.stack}));
