const { app, BrowserWindow } = require('electron');
const assert = require('node:assert/strict');
const fs = require('node:fs');
const path = require('node:path');
const probe = process._linkedBinding('electromux_window_surface_probe');
const radius = win => {
  const s = JSON.parse(probe.windowDraggingState(win));
  return Math.round(1000 * s.cornerRadiusPx / s.density) / 1000;
};
const results = {};
async function test() {
  const normal = require('./package.json').electromux?.stylesheet ? 20 : 12;
  const owner = new BrowserWindow({ frame: false });
  for (const [label, options, hint, expected] of [
    ['default', {}, undefined, normal], ['rounded', {roundedCorners:true}, undefined, normal],
    ['square', {roundedCorners:false}, undefined, 0], ['hint', {roundedCorners:false}, 22, 22],
    ['zeroHint', {roundedCorners:true}, 0, 0],
  ]) {
    const hints = { role: 'document', presentation: 'floating' };
    if (hint !== undefined) hints.android = {cornerRadius: hint};
    const win = new BrowserWindow({ frame: false, ...options, presentationHints: hints });
    assert.equal(radius(win), expected);
    win.maximize();
    assert.equal(radius(win), 0);
    win.unmaximize();
    assert.equal(radius(win), expected);
    results[label] = expected;
    win.destroy();
  }
  for (const [label, options, expected] of [
    ['childDefault', {}, 12], ['childSquare', {roundedCorners:false}, 0],
    ['childOverride', {roundedCorners:false,presentationHints:{role:'dialog',android:{cornerRadius:18}}}, 18],
  ]) {
    const win = new BrowserWindow({parent: owner, modal:true, frame:false, ...options});
    const actual = radius(win);
    // Rounded role-dialog compositor coverage includes a one-physical-pixel diagonal guard.
    assert(actual >= expected && actual < expected + 2);
    results[label] = actual;
    win.destroy();
  }
}
app.whenReady().then(test).then(() => finish(true), err => finish(false, err.stack));
function finish(success, error) {
  fs.writeFileSync(path.join(__dirname,'result.json'), JSON.stringify({success,results,error}));
  app.exit(success ? 0 : 1);
}
