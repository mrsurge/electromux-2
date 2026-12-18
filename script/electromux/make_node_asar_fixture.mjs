// Build a small archive with the repository's pinned @electron/asar dependency.
import { createPackage } from '@electron/asar';
import { mkdtemp, writeFile, rm } from 'node:fs/promises';
import { tmpdir } from 'node:os';
import { join, resolve } from 'node:path';

if (process.argv.length !== 3) throw new Error('Usage: node make_node_asar_fixture.mjs OUTPUT.asar');
const directory = await mkdtemp(join(tmpdir(), 'electromux-asar-'));
try {
  const files = {
    'package.json': JSON.stringify({ main: 'main.cjs' }),
    'payload.txt': 'asar-message\n',
    'module.cjs': 'module.exports = 41;',
    'child.cjs': "process.send({message:'asar-fork-ok',version:process.versions.electron});process.disconnect();",
    'main.cjs': `
      const assert = require('node:assert/strict');
      const fs = require('node:fs');
      const path = require('node:path');
      const {fork} = require('node:child_process');
      (async () => {
        const payload = path.join(__dirname, 'payload.txt');
        assert.equal(fs.readFileSync(payload, 'utf8'), 'asar-message\\n');
        assert.equal(await fs.promises.readFile(payload, 'utf8'), 'asar-message\\n');
        assert.equal(require('./module.cjs'), 41);
        assert(fs.statSync(payload).isFile());
        assert(fs.readdirSync(__dirname).includes('payload.txt'));
        const child = fork(path.join(__dirname, 'child.cjs'), [], {silent:true, env:{...process.env, ELECTRON_RUN_AS_NODE:''}});
        let message;
        child.on('message', value => { message = value; });
        child.on('error', error => { throw error; });
        child.on('exit', code => {
          assert.equal(code, 0);
          assert.equal(message.message, 'asar-fork-ok');
          assert.equal(message.version, process.versions.electron);
          console.log(JSON.stringify({success:true, electron:process.versions.electron,
            chrome:process.versions.chrome, resourcesPath:process.resourcesPath,
            filesystem:'sync/async/stat/readdir', require:'packed module', fork:message.message}));
        });
      })().catch(error => {console.error(error); process.exitCode=1;});
    `
  };
  await Promise.all(Object.entries(files).map(([name, content]) => writeFile(join(directory, name), content)));
  await createPackage(directory, resolve(process.argv[2]));
} finally {
  await rm(directory, { recursive: true, force: true });
}
