#!/usr/bin/env python3
"""Exercise the packaged Node CLI inside Termux, without an Activity or Node install."""

import argparse
import json
import mmap
import os
from pathlib import Path
import signal
import shutil
import subprocess
import tempfile
import zipfile


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--executable', type=Path,
                        default=Path.home() / '.local/bin/electromux')
    parser.add_argument('--addon', type=Path, required=True)
    args = parser.parse_args()
    executable = str(args.executable.absolute())
    env = dict(os.environ)
    env.pop('ELECTRON_RUN_AS_NODE', None)
    env.pop('NODE_OPTIONS', None)
    checks = {}

    def run(*options, code=0, stdin=None, extra_env=None, cwd=None, mode=True):
        command = [executable] + (['--run-as-node'] if mode else []) + list(options)
        result = subprocess.run(command, input=stdin, text=True, capture_output=True,
                                env=env | (extra_env or {}), cwd=cwd, timeout=25)
        assert result.returncode == code, (command, result.returncode,
                                            result.stdout, result.stderr)
        return result

    assert run('--version').stdout.strip() == 'v24.22.2'
    checks['version'] = 'v24.22.2'
    assert run('--version', mode=False, code=2).stderr.startswith('Usage:')
    assert run('--version', mode=False,
               extra_env={'ELECTRON_RUN_AS_NODE': '1'}).stdout.strip() == 'v24.22.2'
    checks['selectors'] = 'explicit argument and environment; missing selector rejected'
    assert run('-p', '6 * 7').stdout.strip() == '42'
    assert run(stdin="console.log('stdin ✓')").stdout.strip() == 'stdin ✓'
    assert 'cli-stderr' in run('-e', "console.error('cli-stderr');process.exitCode=23",
                               code=23).stderr
    run('-e', "throw new Error('expected failure')", code=1)
    checks['stdio_eval_exit'] = 'passed, including exit23 and uncaught error'
    assert run('--input-type=module', '-e',
               "import {basename} from 'node:path';console.log(basename('/a/b'))"
               ).stdout.strip() == 'b'
    checks['esm'] = 'passed'
    addon = run('-e', 'console.log(require(process.argv[1]).status)',
                str(args.addon.absolute())).stdout.strip()
    assert addon == 'napi-ok', addon
    checks['native_addon'] = addon

    # Patch a disposable copy of the library, never the installed APK. This
    # verifies the real fuse gate independently of the selector in the loader.
    with tempfile.TemporaryDirectory(prefix='electromux-fuse-') as temp:
        directory = Path(temp)
        launcher = args.executable.resolve()
        library_location = (launcher.parent / 'runtime.conf').read_text().strip()
        apk, member = library_location.split('!/', 1)
        library = directory / 'libelectromux.so'
        with zipfile.ZipFile(apk) as package, package.open(member) as source:
            with library.open('wb') as target:
                shutil.copyfileobj(source, target)
        sentinel = b'dL7pKGdnNz796PbbjQWNKmHXBZaB9tsX'
        with library.open('r+b') as stream, mmap.mmap(stream.fileno(), 0) as data:
            position = data.find(sentinel)
            assert position >= 0 and data.find(sentinel, position + 1) == -1
            offset = position + len(sentinel)
            assert data[offset] == 1 and data[offset + 2] == ord('1')
            data[offset + 2] = ord('0')
        test_launcher = directory / 'electromux'
        shutil.copy2(launcher, test_launcher)
        (directory / 'runtime.conf').write_text(str(library) + '\n')
        result = subprocess.run([str(test_launcher), '--run-as-node', '--version'],
                                env=env, text=True, capture_output=True, timeout=20)
        assert result.returncode == 1 and 'runAsNode fuse is disabled' in result.stderr, (
            result.returncode, result.stdout, result.stderr)
        checks['disabled_run_as_node_fuse'] = 'rejected before Node startup'
        with library.open('r+b') as stream, mmap.mmap(stream.fileno(), 0) as data:
            data[offset + 2] = ord('1')
            data[offset + 4] = ord('0')  # node_options is fuse index2.
        for name in ('icudtl.dat', 'snapshot_blob.bin'):
            (directory / name).symlink_to(launcher.parent / name)
        (directory / 'resources').mkdir()
        result = subprocess.run([str(test_launcher), '--run-as-node', '-p', '6*7'],
                                env=env | {'NODE_OPTIONS': '--require=/missing-node-options.cjs'},
                                text=True, capture_output=True, timeout=20)
        assert result.returncode == 0 and result.stdout.strip() == '42', (
            result.returncode, result.stdout, result.stderr)
        checks['disabled_node_options_fuse'] = 'NODE_OPTIONS ignored'

    with tempfile.TemporaryDirectory(prefix='electromux-cli-') as temp:
        directory = Path(temp)
        script = directory / 'script with spaces.cjs'
        script.write_text("console.log(JSON.stringify({args:process.argv.slice(2),"
                          "cwd:process.cwd(),env:process.env.ELECTROMUX_TEST_VALUE,"
                          "exec:process.execPath}))")
        result = json.loads(run(str(script), 'one argument', '--flag', cwd=temp,
                                extra_env={'ELECTROMUX_TEST_VALUE': 'env passed'}).stdout)
        assert result['args'] == ['one argument', '--flag'], result
        assert result['cwd'] == str(directory.resolve()), result
        assert result['env'] == 'env passed', result
        assert os.path.samefile(result['exec'], executable), result
        checks['argv_cwd_env_execPath'] = result
        child = directory / 'child.cjs'
        child.write_text("process.send({message:'fork-ok',exec:process.execPath});"
                         "process.disconnect()")
        parent = directory / 'parent.cjs'
        parent.write_text("const {fork,spawnSync}=require('node:child_process');"
                          "const r=spawnSync(process.execPath,['-p','21*2'],{encoding:'utf8'});"
                          "require('node:assert/strict').equal(r.stdout.trim(),'42');"
                          "require('node:assert/strict').equal(r.status,0);"
                          "const c=fork(process.argv[2],[],{silent:true});"
                          "let message;c.on('message',m=>message=m);"
                          "c.on('error',e=>{throw e});"
                          "c.on('exit',code=>{require('node:assert/strict').equal(code,0);"
                          "require('node:assert/strict').equal(message.message,'fork-ok');"
                          "console.log(JSON.stringify(message))})")
        checks['fork_ipc_and_spawn'] = json.loads(run(str(parent), str(child)).stdout)

    # A startup marker ensures termination tests a running runtime, not loader startup.
    process = subprocess.Popen([executable, '--run-as-node', '-e',
                                "console.log('ready');setInterval(()=>{},1000)"],
                               env=env, text=True, stdout=subprocess.PIPE,
                               stderr=subprocess.PIPE)
    try:
        import select
        assert select.select([process.stdout], [], [], 20)[0], 'startup timed out'
        assert process.stdout.readline().strip() == 'ready'
        process.send_signal(signal.SIGTERM)
        process.communicate(timeout=10)
        assert process.returncode in (-signal.SIGTERM, 128 + signal.SIGTERM)
        checks['sigterm'] = process.returncode
    finally:
        if process.poll() is None:
            process.kill()
            process.communicate()
    print(json.dumps({'success': True, 'checks': checks}, indent=2))


if __name__ == '__main__':
    main()
