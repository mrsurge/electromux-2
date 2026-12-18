// Run the same controls against unmodified in-page Eruda and a connected
// inspector. The caller supplies a fresh target document in each mode.
const assert = require('node:assert/strict');
const {setTimeout: delay} = require('node:timers/promises');

async function eventually(check, description) {
  for (let i = 0; i < 100; i++) {
    if (await check()) return;
    await delay(100);
  }
  throw new Error(description);
}

module.exports = async function comparePanelBehavior(target, frontend) {
  const ui = js => frontend.executeJavaScript(js);
  const page = js => target.executeJavaScript(js);
  const tab = name => ui('eruda.show(' + JSON.stringify(name) + ');void 0');
  const root = 'document.getElementById("eruda").shadowRoot';
  await eventually(() => ui('typeof eruda !== "undefined" && !!eruda.get("console")'), 'Console initialization');
  await tab('console');
  await ui('eruda.get("console").clear();void 0');
  await ui(`(() => {
    const panel = ${root}.querySelector('.eruda-console');
    panel.querySelector('textarea').value = 'globalThis.consoleEvalProof = document.title';
    panel.querySelector('.eruda-execute').click();
  })()`);
  await eventually(() => page('globalThis.consoleEvalProof === "target marker"'), 'Evaluate in target');
  await ui('eruda.get("console").config.set("lazyEvaluation",true);eruda.get("console").config.set("displayGetterVal",false);void 0');
  await page(`window.parityObject={marker:"before expansion"};parityObject.self=parityObject;
    window.getterReads=0;Object.defineProperty(parityObject,"sideEffect",{enumerable:true,get(){getterReads++;return "getter"}});
    console.log(parityObject);void 0`);
  await eventually(() => ui('eruda.get("console")._logger.logs.some(log=>log.container.querySelector(".luna-console-preview"))'), 'Stock object preview');
  await page('parityObject.marker="live-object-after-log";void 0');
  await ui(`eruda.get("console")._logger.logs.filter(log=>log.container.querySelector(".luna-console-preview")).at(-1).container.querySelector(".luna-console-preview").click();void 0`);
  await eventually(() => ui(`${root}.querySelector(".eruda-console").textContent.includes("live-object-after-log")`), 'Lazy expansion follows live cyclic object');
  assert.equal(await page('window.getterReads'),0,'getters stay disabled');
  await tab('network');
  const resource = '/body?request=' + Date.now();
  await page('fetch(' + JSON.stringify(resource) + ',{method:"POST",body:"request-marker"}).then(r=>r.text())');
  const request = () => ui(`(() => {
    const r = eruda.get('network').requests().find(r => r.done && r.url.endsWith(${JSON.stringify(resource)}));
    return r && [r.method,r.status,r.data,r.resTxt];
  })()`);
  await eventually(request, 'Record completed POST');
  assert.deepEqual(await request(), ['POST',201,'request-marker','{"target":"stock-response"}']);
  await tab('sources');
  await eventually(() => ui('eruda.get("sources")._data?.val?.includes("target source marker")'), 'Read page source');
  await tab('info');
  const url = await page('location.href');
  await eventually(() => ui(root + '.querySelector(".eruda-info").textContent.includes(' + JSON.stringify(url) + ')'), 'Target URL');
  await page('localStorage.setItem("target-test-key","stored-target-value");sessionStorage.setItem("target-session","session-target-value");document.cookie="targetCookie=cookieValue";void 0');
  await tab('resources');
  await eventually(() => ui(`['stored-target-value','session-target-value','cookieValue'].every(s => ${root}.querySelector('.eruda-resources').textContent.includes(s))`), 'Resource grids');
  await ui(root + '.querySelector(".eruda-local-storage .eruda-clear-storage").click()');
  await eventually(() => page('localStorage.getItem("target-test-key")===null'), 'Clear target local storage');
  await tab('elements');
  await eventually(() => ui('!!eruda.get("elements")._htmlEl.querySelector("#target-only")'), 'Target DOM tree');
  await ui(`(() => {
    const tool = eruda.get('elements');
    tool.select(tool._htmlEl.querySelector('#target-only'));
    ${root}.querySelector('.eruda-elements .eruda-delete-node').click();
  })()`);
  await eventually(() => page('!document.querySelector("#target-only")'), 'Remove selected target node');
  await tab('snippets');
  const originalOutline = await page('getComputedStyle(document.body).outlineStyle');
  await ui('eruda.get("snippets").run("Border All");void 0');
  await eventually(() => page('getComputedStyle(document.body).outlineStyle==="dashed" && parseFloat(getComputedStyle(document.body).outlineWidth)>0'), 'Apply Border All in target');
  await ui('eruda.get("snippets").run("Border All");void 0');
  await eventually(() => page('getComputedStyle(document.body).outlineStyle===' + JSON.stringify(originalOutline)), 'Restore original target outline ' + originalOutline);
  await tab('settings');
  const clickExecutionSetting = `(() => {
    const settings = ${root}.querySelector('.eruda-settings');
    const row = [...settings.querySelectorAll('.luna-setting-item')].find(item =>
      item.textContent.trim() === "Enable JavaScript Execution");
    row.querySelector('input').click();
  })()`;
  const readExecution = () => ui('eruda.get("console").config.get("jsExecution")');
  const before = await readExecution();
  await ui(clickExecutionSetting);
  assert.equal(await readExecution(), !before);
  await ui(clickExecutionSetting);
  assert.equal(await readExecution(), before);
};
