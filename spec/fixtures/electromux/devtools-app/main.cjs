// Exercise the bundled Eruda frontend and its own CDP connection.
const assert = require('node:assert/strict');
const fs = require('node:fs');
const path = require('node:path');
const { setTimeout: delay } = require('node:timers/promises');
const { app, BrowserWindow, WebContentsView } = require('electron');

async function waitFor(predicate) {
  for (let attempt = 0; attempt < 100; ++attempt) {
    if (await predicate()) return;
    await delay(100);
  }
  throw new Error('Inspector state did not settle');
}

async function inspect(wc, marker) {
  assert.equal(wc.isDevToolsOpened(), false);
  wc.openDevTools({ mode: 'detach' });
  const frontend = wc.devToolsWebContents;
  assert.ok(frontend);
  wc.openDevTools({ mode: 'detach' });
  assert.equal(wc.devToolsWebContents, frontend);
  await waitFor(() => frontend.getURL().includes('/inspector.html') && !frontend.isLoadingMainFrame());
  const evaluate = expression => frontend.executeJavaScript(
    '(async () => (await window.inspector.call("Runtime.evaluate", {expression:' +
    JSON.stringify(expression) + ',returnByValue:true})).result.value)()');
  await waitFor(() => frontend.executeJavaScript('!!document.querySelector("#eruda")?.shadowRoot?.querySelector(".eruda-console textarea")'));
  assert.equal(await evaluate('document.title'), marker);
  assert.equal(await evaluate('"é".repeat(80000).length'), 80000);
  await evaluate('console.log("persistent-console-marker")');
  await wc.loadURL('data:text/html,<title>next-document</title>');
  assert.equal(await evaluate('document.title'), 'next-document');
  await frontend.executeJavaScript('window.inspectorIdentity = "retained"');
  const utility = frontend.getOwnerBrowserWindow();
  const actionInHeader = name => frontend.executeJavaScript('window.inspector.call(' + JSON.stringify(name) + ')');
  assert.equal(utility.isAlwaysOnTop(), false);
  const state = win => JSON.parse(process._linkedBinding('electromux_window_surface_probe').windowDraggingState(win));
  const owner = wc.getOwnerBrowserWindow();
  const changes = [];
  utility.on('always-on-top-changed', (_event, value) => changes.push(value));
  await actionInHeader('pin');
  owner.focus();
  await waitFor(() => owner.isFocused());
  assert.ok(state(utility).stackIndex > state(owner).stackIndex);
  assert.equal(state(utility).titleBarVisible, false);
  assert.equal(utility.isAlwaysOnTop(), true);
  utility.setAlwaysOnTop(false);
  assert.deepEqual(changes,[true,false]);
  assert.ok(state(utility).stackIndex < state(owner).stackIndex);
  utility.focus();
  const originalHeight = utility.getBounds().height;
  await actionInHeader('collapse');
  assert.equal(utility.getBounds().height, 36);
  assert.equal(utility.isMinimized(), false);
  await actionInHeader('minimize');
  assert.equal(utility.isMinimized(), true);
  utility.restore();
  assert.equal(utility.getBounds().height, 36);
  await actionInHeader('collapse');
  assert.equal(utility.getBounds().height, originalHeight);
  for (const action of ['detach', 'collapse', 'collapse', 'detach']) {
    await frontend.executeJavaScript('window.inspector.call(' + JSON.stringify(action) + ')');
    assert.equal(wc.devToolsWebContents, frontend);
    assert.equal(await frontend.executeJavaScript('window.inspectorIdentity'), 'retained');
    assert.ok(await frontend.executeJavaScript('eruda.get("console")._logger.logs.some(log => log.args?.includes("persistent-console-marker"))'));
  }
  return frontend;
}

app.on('window-all-closed', () => {});
app.whenReady().then(async () => {
  const report = path.join(app.getPath('userData'), 'devtools-test.json');
  const steps = [];
  const write = (result) => fs.writeFileSync(report, JSON.stringify({ steps, ...result }));
  write({ pending: true });
  const timeout = setTimeout(() => write({ error: 'CDP qualification timed out' }), 180000);
  try {
    const manifest = path.join(__dirname,'vendor/plugins.json');
    const pluginNames = fs.existsSync(manifest) ? JSON.parse(fs.readFileSync(manifest,'utf8')) : ['timing'];
    const requestedPlugins = [];
    const server = require('node:http').createServer((req, res) => {
      const plugin = pluginNames.find(name => req.url === '/' + name + '.js');
      if (plugin) {
        requestedPlugins.push(plugin);
        res.setHeader('Content-Type','application/javascript; charset=utf-8');
        res.end(fs.readFileSync(path.join(__dirname,'vendor',plugin,'eruda-' + plugin + '.js')));
      } else if (req.url.split('?')[0] === '/body') {
        res.writeHead(201, {'Content-Type':'application/json'});
        res.end('{"target":"stock-response"}');
      } else {
        res.setHeader('Content-Type','text/html; charset=utf-8');
        res.end('<title>target marker</title><main id="target-only">target source marker</main>');
      }
    });
    await new Promise(resolve => server.listen(0,'127.0.0.1',resolve));
    const url = 'http://127.0.0.1:' + server.address().port + '/target';
    const compare = require('./eruda-parity.cjs');
    const main = new BrowserWindow();
    await main.loadURL(url);
    const stock = fs.readFileSync(path.resolve(process.resourcesPath,'../host-demo/eruda.js'),'utf8');
    await main.webContents.executeJavaScript(stock + '\n;eruda.init();eruda.show();void 0');
    await compare(main.webContents,main.webContents);
    steps.push('stock Eruda reference controls');
    write({pending:true});
    await main.loadURL(url);
    main.webContents.openDevTools();
    await compare(main.webContents,main.webContents.devToolsWebContents);
    steps.push('same controls in Electromux against the selected HTTP document');
    write({pending:true});
    // Deterministic offline copy of the exact npm plug-in selected by the
    // upstream snippet. Redirect only this test document's script insertion.
    let unexpectedPopups = 0;
    main.webContents.setWindowOpenHandler(() => { ++unexpectedPopups; return {action:'deny'}; });
    const inspector = main.webContents.devToolsWebContents;
    for (let visit = 0; visit < 2; visit++) {
      if (visit) {
        await main.loadURL(url + '?visit=2');
        assert.equal(main.webContents.devToolsWebContents, inspector);
        await compare(main.webContents, inspector);
        steps.push('same eight panels after target navigation');
      }
      await main.webContents.executeJavaScript(`(() => {
        window.pluginTestErrors = [];
        addEventListener('error',event => window.pluginTestErrors.push(String(event.error?.stack || event.message || event.target?.src)),true);
        const insert = Node.prototype.appendChild;
        Node.prototype.appendChild = function(child) {
          if (child.tagName === 'SCRIPT') {
            const url = new URL(child.src,location.href);
            const match = url.pathname.split('/').pop().match(/^eruda-([a-z]+)@/);
            if (url.hostname === 'cdn.jsdelivr.net' && match) child.src = location.origin + '/' + match[1] + '.js';
          }
          return insert.call(this, child);
        };
      })()`);
      const name = await inspector.executeJavaScript('window.inspector.call("runSnippet",{name:"Load Timing Plugin"}).catch(e => ({error:String(e)}))');
      assert.equal(name, 'timing', JSON.stringify(name));
      assert.equal(unexpectedPopups,0,'inspector never requested an application popup');
      await inspector.executeJavaScript('eruda.get("snippets").run("Load Timing Plugin");void 0');
      await waitFor(() => inspector.executeJavaScript('eruda.get("timing")?.active === true'));
      const findPane = () => main.contentView.children.find(v => v.webContents !== inspector &&
        (!v.webContents.getURL() || v.webContents.getURL().startsWith('blob:') || v.webContents.getURL() === 'about:blank'));
      // The tab activates before its bounds IPC attaches the native pane.
      await waitFor(findPane);
      const pane = findPane();
      assert.ok(pane,'plug-in has its own unprivileged native pane');
      const peerDebugger = pane.webContents.debugger;
      peerDebugger.attach();
      try {
        await waitFor(async () => (await peerDebugger.sendCommand('Runtime.evaluate', {
          expression:'!!document.querySelector("#eruda")?.shadowRoot?.querySelector(".eruda-timing") && typeof window.inspector === "undefined"'
        })).result.value);
      } finally { peerDebugger.detach(); }
      await inspector.executeJavaScript('window.inspector.call("detach")');
      assert.equal(pane.webContents.getOwnerBrowserWindow(), inspector.getOwnerBrowserWindow());
      await inspector.executeJavaScript('window.inspector.call("detach")');
      assert.equal(pane.webContents.getOwnerBrowserWindow(), main);
      for (const plugin of pluginNames.filter(name => name !== 'timing')) {
        const snippet = 'Load ' + plugin[0].toUpperCase() + plugin.slice(1) + ' Plugin';
        const opened = await inspector.executeJavaScript(
          'window.inspector.call("runSnippet",{name:' + JSON.stringify(snippet) + '}).catch(e=>({error:String(e)}))');
        if (opened !== plugin) {
          const errors = await main.webContents.executeJavaScript('window.pluginTestErrors');
          const globalType = await main.webContents.executeJavaScript('typeof window[' + JSON.stringify('eruda' + plugin[0].toUpperCase() + plugin.slice(1)) + ']');
          throw new Error(JSON.stringify({opened,plugin,requestedPlugins,errors,globalType}));
        }
        await inspector.executeJavaScript('eruda.get("snippets").run(' + JSON.stringify(snippet) + ');void 0');
        await waitFor(() => inspector.executeJavaScript('eruda.get(' + JSON.stringify(plugin) + ')?.active === true'));
        const panel = 'document.querySelector("#eruda").shadowRoot.querySelector(".eruda-' + plugin + '")';
        await waitFor(() => pane.webContents.executeJavaScript('Boolean(' + panel + '?.childElementCount)'));
        const inPane = expr => pane.webContents.executeJavaScript('(' + expr + ')(' + panel + ')');
        if (plugin === 'features') {
          await waitFor(() => inPane("el => el.querySelectorAll('a[href*=caniuse]').length > 10"));
        } else if (plugin === 'orientation') {
          // Sample the synchronous plug-in update before the real sensor can replace it.
          await waitFor(() => inPane(`el => {
            const target = window.opener;
            target.dispatchEvent(new target.DeviceOrientationEvent("deviceorientation",{alpha:123,beta:45,gamma:16}));
            return el.querySelector(".eruda-coordinates")?.textContent.includes("123");
          }`));
        } else if (plugin === 'touches') {
          const baseline = await inPane("el => el.querySelector('canvas').toDataURL()");
          await main.webContents.executeJavaScript(`(() => {
            const t = new Touch({identifier:1,target:document.body,clientX:40,clientY:50});
            window.dispatchEvent(new TouchEvent('touchstart',{touches:[t],changedTouches:[t]}));
          })()`);
          await waitFor(async () => (await inPane("el => el.querySelector('canvas').toDataURL()")) !== baseline);
        } else if (plugin === 'geolocation') {
          await waitFor(() => inPane("el => Boolean(el.querySelector('.eruda-info')?.textContent)"));
        } else if (plugin === 'vue') {
          await waitFor(() => inPane("el => Boolean(el.querySelector('iframe')?.contentDocument?.body?.childElementCount)"));
        } else if (plugin === 'benchmark') {
          const status = "el => el.querySelector('.eruda-status').textContent";
          const before = await inPane(status);
          await inPane("el => el.querySelector('.eruda-run').click()");
          await waitFor(async () => (await inPane(status)) !== before);
        }
        if (plugin === 'code') {
          await pane.webContents.executeJavaScript(`(() => {
            const el = ${panel};
            el.querySelector('.CodeMirror').CodeMirror.setValue('window.erudaCodeMarker = document.title');
            el.querySelector('.eruda-run').click();
          })()`);
          await waitFor(() => main.webContents.executeJavaScript('window.erudaCodeMarker === document.title'));
        }
        if (plugin === 'monitor') {
          for (const move of [false,true,true]) {
            if (move) await inspector.executeJavaScript('window.inspector.call("detach")');
            const count = await main.webContents.executeJavaScript('document.body.appendChild(document.createElement("span")); document.body.getElementsByTagName("*").length');
            await waitFor(() => pane.webContents.executeJavaScript('Number(' + panel + '.querySelector(".eruda-dom-nodes .luna-performance-monitor-value").textContent) === ' + count));
          }
          steps.push('Monitor samples target DOM after detach and redock');
        }
        steps.push('original target plug-in: ' + plugin);
        write({pending:true});
      }
      steps.push('unmodified target Timing plug-in, real guest UI, detached and docked');
      write({pending:true});
    }
    main.webContents.closeDevTools();
    const unsandboxed = new BrowserWindow({alwaysOnTop:true,webPreferences:{sandbox:false,contextIsolation:false}});
    assert.equal(unsandboxed.isAlwaysOnTop(),true);
    unsandboxed.setAlwaysOnTop(false);
    unsandboxed.webContents.setWindowOpenHandler(()=>{++unexpectedPopups;return {action:'deny'};});
    await unsandboxed.loadURL(url);
    await unsandboxed.webContents.executeJavaScript(`(() => {
      const insert=Node.prototype.appendChild;
      Node.prototype.appendChild=function(node){
        if(node.tagName==="SCRIPT" && node.src.includes("eruda-timing@2.0.1"))node.src=location.origin+"/timing.js";
        return insert.call(this,node);
      };
    })()`);
    unsandboxed.webContents.openDevTools();
    const secondInspector=unsandboxed.webContents.devToolsWebContents;
    await waitFor(()=>secondInspector.executeJavaScript('typeof inspector==="object"'));
    const secondName=await secondInspector.executeJavaScript('inspector.call("runSnippet",{name:"Load Timing Plugin"}).catch(e=>String(e))');
    assert.equal(secondName,'timing');
    assert.equal(unexpectedPopups,0);
    steps.push('original Timing plug-in on unsandboxed target with deny-all popup handler');
    write({pending:true});
    unsandboxed.destroy();
    server.close();
    await main.loadURL('data:text/html,<title>main-marker</title>');
    const extension = new WebContentsView();
    main.contentView.addChildView(extension);
    extension.setBounds({ x: 0, y: 30, width: 200, height: 220 });
    const child = extension.webContents;
    await child.loadURL('data:text/html,<title>extension-marker</title>');
    await inspect(main.webContents, 'main-marker');
    assert.equal(child.isDevToolsOpened(), false);
    main.webContents.closeDevTools();
    await waitFor(() => !main.webContents.isDevToolsOpened());
    steps.push('main target evaluation, navigation, history, reparent and close');
    const detached = new BrowserWindow();
    main.contentView.removeChildView(extension);
    detached.contentView.addChildView(extension);
    await inspect(child, 'extension-marker');
    assert.equal(detached.webContents.isDevToolsOpened(), false);
    await child.devToolsWebContents.executeJavaScript('document.querySelector("#close").click();void 0').catch(error => {
      if (!String(error).includes('disposed')) throw error;
    });
    await waitFor(() => !child.isDevToolsOpened());
    assert.equal(child.devToolsWebContents, null);
    steps.push('detached extension target, navigation, history, reparent and API close');
    const reopened = await inspect(child, 'next-document');
    detached.contentView.removeChildView(extension);
    child.close();
    await waitFor(() => reopened.isDestroyed());
    steps.push('reopen and teardown with inspected contents');
    write({ success: true });
  } catch (e) {
    write({ error: String(e.stack || e) });
  } finally {
    clearTimeout(timeout);
  }
});
