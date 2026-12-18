// Exercise the real Node/libuv directory APIs with the runtime's allocator.
// Run with Electron's ELECTRON_RUN_AS_NODE=1 or Electromux --run-as-node.
const assert = require('node:assert/strict');
const fs = require('node:fs');
const fsp = require('node:fs/promises');
const os = require('node:os');
const path = require('node:path');
const {promisify} = require('node:util');

(async () => {
  const root = fs.mkdtempSync(path.join(os.tmpdir(), 'electromux-scandir-'));
  const names = ['alpha.txt', '.hidden', 'δ-file.txt', 'emoji-😀.txt'];
  const checks=[];
  try {
    for (const name of names) fs.writeFileSync(path.join(root,name),'probe');
    fs.mkdirSync(path.join(root,'nested'));
    fs.writeFileSync(path.join(root,'nested','child.txt'),'nested');
    fs.mkdirSync(path.join(root,'empty'));
    fs.symlinkSync(path.join(root,'nested'),path.join(root,'directory-link'));
    const expected=[...names,'nested','empty','directory-link'].sort();
    assert.deepEqual(fs.readdirSync(root).sort(),expected); checks.push('sync-names');
    assert.deepEqual((await fsp.readdir(root)).sort(),expected); checks.push('promise-names');
    assert.deepEqual((await promisify(fs.readdir)(root)).sort(),expected); checks.push('callback-names');
    assert.deepEqual((await fsp.readdir(root,{encoding:'buffer'})).map(x=>x.toString()).sort(),expected);
    checks.push('buffer-names');
    for (const read of [()=>fs.readdirSync(root,{withFileTypes:true}),()=>fsp.readdir(root,{withFileTypes:true})]) {
      const entries=await read();
      assert(entries.find(x=>x.name==='nested').isDirectory());
      assert(entries.find(x=>x.name==='alpha.txt').isFile());
      assert(entries.find(x=>x.name==='directory-link').isSymbolicLink());
    }
    checks.push('sync-promise-dirent-types');
    assert.deepEqual(fs.readdirSync(path.join(root,'empty')),[]);
    assert.deepEqual(await fsp.readdir(path.join(root,'empty')),[]);checks.push('empty');
    await assert.rejects(fsp.readdir(path.join(root,'missing')),{code:'ENOENT'});
    await assert.rejects(fsp.readdir(path.join(root,'alpha.txt')),{code:'ENOTDIR'});
    assert.throws(()=>fs.readdirSync(path.join(root,'missing')),{code:'ENOENT'});checks.push('errors');
    assert((await fsp.readdir(root,{recursive:true})).includes(path.join('nested','child.txt')));
    checks.push('recursive');
    const many=path.join(root,'many');fs.mkdirSync(many);
    for(let i=0;i<257;i++)fs.writeFileSync(path.join(many,String(i)),String(i));
    for(let i=0;i<32;i++) {
      assert.equal((await fsp.readdir(many,{withFileTypes:true})).length,257);
      assert.equal(fs.readdirSync(many).length,257);
    }
    checks.push('growth-and-repeated-cleanup');
    console.log(JSON.stringify({success:true,node:process.versions.node,checks}));
  } finally {
    fs.rmSync(root,{recursive:true,force:true});
  }
})().catch(error=>{console.error(error);process.exitCode=1;});
