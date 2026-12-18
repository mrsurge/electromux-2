const { app } = require('electron');
const assert = require('node:assert/strict');
const fs = require('node:fs/promises');
const path = require('node:path');

async function sample() {
  const query = target => app.checkAndroidStorageAccess(target);
  const dir = await fs.mkdtemp(path.join(__dirname, 'storage-'));
  try {
    const file = path.join(dir, 'sample');
    const leaf = path.join(dir, 'new');
    await fs.writeFile(file, 'original');
    await fs.symlink(leaf, path.join(dir, 'link'));
    const targets = { file, directory: dir, leaf, nested: leaf + '/new',
      dangling: path.join(dir, 'link'), denied: '/data/system/packages.xml',
      expired: '/.electromux-documents/unknown' };
    const rows = {};
    for (const [name, target] of Object.entries(targets)) rows[name] = await query(target);
    assert.deepEqual(rows.file, {kind:'file', readable:true, writable:true, canCreate:false});
    assert.deepEqual(rows.directory, {...rows.file, kind:'directory'});
    assert.deepEqual(rows.leaf, {kind:'missing', readable:false, writable:false, canCreate:true});
    for (const name of ['nested', 'dangling', 'denied', 'expired']) {
      assert.equal(rows[name].canCreate, false);
      assert.equal(rows[name].writable, false);
      assert.equal(rows[name].readable, false);
    }
    assert.equal(rows.expired.kind, 'unknown-document');
    assert.equal(await fs.readFile(file, 'utf8'), 'original');
    await assert.rejects(fs.stat(leaf), {code:'ENOENT'});
    for (const value of [null, '', 'relative', 'content://provider/item', '/x\x00y'])
      await assert.rejects(query(value));
    return rows;
  } finally {
    await fs.rm(dir, {recursive:true, force:true});
  }
}

app.whenReady().then(async () => {
  const request = path.join(__dirname, 'request');
  const result = path.join(__dirname, 'result.json');
  for (;;) {
    try {
      await fs.unlink(request);
      const report = await sample().catch(error => ({ error: error.stack }));
      await fs.writeFile(result + '.tmp', JSON.stringify(report));
      await fs.rename(result + '.tmp', result);
    } catch (error) {
      if (error.code !== 'ENOENT') throw error;
    }
    await new Promise(resolve => setTimeout(resolve, 150));
  }
});
