const { app, session } = require('electron');
const assert = require('node:assert/strict');

app.whenReady().then(() => {
  const partition = 'electromux-preload-registry-baseline';
  const registry = session.fromPartition(partition);
  const filePath = '/tmp/electromux-unexecuted-preload.cjs';
  const register = options => registry.registerPreloadScript({
    type: 'frame', filePath, ...options
  });
  const id = register({
    id: 'frame', matches: ['https://electromux-preload.test/*'],
    matchOriginAsFallback: true
  });
  assert.equal(id, 'frame');
  assert.throws(() => register({ id }), /existing ID/);
  assert.throws(() => register({ filePath: 'relative.cjs' }), /absolute path/);
  assert.throws(() => register({ matches: [] }), /must not be empty/);
  assert.throws(() => register({ includeGlobs: [] }), /must not be empty/);
  assert.throws(() => register({ matches: ['not-a-pattern'] }), /Invalid URL pattern/);
  assert.throws(() => register({
    matches: ['https://electromux-preload.test/path'], matchOriginAsFallback: true
  }), /path must be/);
  assert.equal(registry.getPreloadScripts().length, 1);
  assert.deepEqual(session.fromPartition(partition).getPreloadScripts(),
                   registry.getPreloadScripts());
  registry.unregisterPreloadScript(id);
  assert.equal(registry.getPreloadScripts().length, 0);
  assert.throws(() => registry.unregisterPreloadScript('missing'), /non-existing ID/);
  console.log('ELECTROMUX_PRELOAD_REGISTRY_BASELINE ' + JSON.stringify({
    success: true, electron: process.versions.electron, validation: true,
    registration: true, unregister: true, repeatedLookup: true,
    modifiedDesktopBinary: false
  }));
  app.exit(0);
}).catch(error => {
  console.error(error);
  app.exit(1);
});
