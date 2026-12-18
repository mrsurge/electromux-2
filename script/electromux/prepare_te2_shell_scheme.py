#!/usr/bin/env python3
"""Prepare the scheme-only fixture from a built TE2 desktop_client/electron checkout."""
import argparse
from pathlib import Path
import re
import shutil

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument('electron_dir', type=Path)
parser.add_argument('destination', type=Path, help='new staging directory')
args = parser.parse_args()
dist = args.electron_dir / 'dist'
source = (dist / 'main.cjs').read_text()


def section(first, last):
    start = source.index(first)
    return source[start:source.index(last, start)]


registration = re.search(r'^import_\w+\.protocol\.registerSchemesAsPrivileged\(\[', source, re.M)
if not registration:
    parser.error('Cannot locate the shell scheme registration in dist/main.cjs')

pieces = [
    section('var MIME_TYPES = {', '\n};') + '\n};',
    *[next(line for line in source.splitlines() if line.startswith('var '+name+' = "'))
      for name in ['SHELL_SCHEME', 'SHELL_HOST']],
    section(registration[0], '\n]);') + '\n]);',
    section('function shellRendererRoot()', '\n}') + '\n}',
    section('async function localShellResponse(request)', '\n}') + '\n}',
    'module.exports = localShellResponse;',
]
# esbuild renumbers imports when unrelated modules change. Resolve the names
# used by these extracted functions from the same generated bundle.
aliases = sorted(set(re.findall(r'\bimport_\w+(?=\.)', '\n'.join(pieces))))
module_imports = dict(re.findall(r'^var (import_\w+) = require\("([^"]+)"\);$', source, re.M))
imports = []
for alias in aliases:
    module = module_imports.get(alias)
    if module not in {'electron', 'node:path', 'node:fs/promises'}:
        parser.error(f'Unexpected shell handler dependency: {alias} ({module})')
    imports.append(f'var {alias} = require("{module}");')
out = args.destination
fixture = Path(__file__).resolve().parents[2] / 'spec/fixtures/electromux/te2-shell-scheme-app'
shutil.copytree(fixture, out)
(out / 'te2-handler.cjs').write_text('\n'.join(imports + pieces)+'\n')
assets = out / 'dist/renderer'
assets.mkdir(parents=True)
shutil.copyfile(dist / 'shell-preload.cjs', out / 'dist/shell-preload.cjs')
for name in ['index.html', 'index.js', 'index.css']:
    shutil.copyfile(dist / 'renderer' / name, assets / name)
