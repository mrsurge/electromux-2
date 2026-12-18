#!/usr/bin/env python3
"""Test Electron's real node_init/ASAR bootstrap through the Termux launcher."""

import argparse
import json
import os
from pathlib import Path
import subprocess


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--archive', type=Path, required=True,
                        help='Archive built by make_node_asar_fixture.mjs')
    parser.add_argument('--executable', type=Path,
                        default=Path.home() / '.local/bin/electromux')
    args = parser.parse_args()
    env = dict(os.environ)
    env.pop('NODE_OPTIONS', None)
    env.pop('ELECTRON_NO_ASAR', None)

    def run(*options, extra_env=None, code=0):
        result = subprocess.run([str(args.executable), '--run-as-node', *options],
                                env=env | (extra_env or {}), text=True,
                                capture_output=True, timeout=25)
        assert result.returncode == code, (result.returncode, result.stdout,
                                            result.stderr)
        return result.stdout.strip()

    archive = str(args.archive.absolute())
    report = json.loads(run(archive))
    assert report['success'] and report['electron'] == '45.2.3', report
    assert report['fork'] == 'asar-fork-ok', report
    assert json.loads(run(archive + '/main.cjs'))['success']
    run('-r', archive + '/module.cjs', '-e', 'console.log("preload-ok")')
    assert run('-e', "console.log(require(process.argv[1]))",
               archive + '/module.cjs') == '41'
    assert run('-e', "console.log(require('original-fs').statSync(process.argv[1]).isFile())",
               archive) == 'true'
    assert run('-e', "process.noAsar=true;try{require('fs').readFileSync(process.argv[1]);"
               "process.exitCode=2}catch(e){console.log(e.code)}",
               archive + '/payload.txt') in ('ENOTDIR', 'ENOENT')
    assert run('-e', "try{require('fs').readFileSync(process.argv[1]);"
               "process.exitCode=2}catch(e){console.log(e.code)}",
               archive + '/payload.txt', extra_env={'ELECTRON_NO_ASAR': '1'}
               ) in ('ENOTDIR', 'ENOENT')
    run(archive + '/missing.cjs', code=1)
    for option in ('--enable-fips', '--force-fips', '--openssl-config=/missing',
                   '--use-bundled-ca', '--use-openssl-ca'):
        run(option, '-e', 'process.exit(0)', code=9)
    assert run('-p', "process.execArgv.includes('--no-js-source-phase-imports')") == 'false'
    properties = json.loads(run('-e', "console.log(JSON.stringify({"
                          "resources:process.resourcesPath,"
                          "readOnly:!Object.getOwnPropertyDescriptor(process,'resourcesPath').writable,"
                          "chrome:process.versions.chrome,electron:process.versions.electron}))"))
    assert properties['readOnly'] and Path(properties['resources']).is_dir(), properties
    print(json.dumps({'success': True, 'archive_execution': report,
                      'packed_main_path': True, 'require_preload': True,
                      'original_fs': True, 'no_asar_switches': True,
                      'missing_entry_exit1': True, 'unsupported_flags_exit9': True,
                      'internal_v8_default_hidden_from_execArgv': True,
                      'process_properties': properties}, indent=2))


if __name__ == '__main__':
    main()
