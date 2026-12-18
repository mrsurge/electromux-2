"""Prepare payload and launcher icon from the installed dependencies of the pinned calculator."""
from pathlib import Path
import argparse
import hashlib
import json
import shutil
import subprocess
import zipfile

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument('checkout', type=Path)
parser.add_argument('output', type=Path)
args = parser.parse_args()
root = args.checkout.resolve()
pin = '1bd90d3adb449a94bdff3dec04d01884fe335546'
if subprocess.check_output(['git', 'rev-parse', 'HEAD'], cwd=root, text=True).strip() != pin:
    parser.error('Expected calculator 1.1.4 at ' + pin)
src = root / 'app'
if not (src / 'node_modules/@electron/remote/package.json').is_file():
    parser.error('Install calculator runtime dependencies under app/node_modules')
assets = args.output / 'assets'
assets.mkdir(parents=True, exist_ok=True)
icon = args.output / 'res/mipmap-xxxhdpi/calculator.png'
icon.parent.mkdir(parents=True, exist_ok=True)
shutil.copyfile(root / 'assets/icon.png', icon)
archive = assets / 'calculator.zip'
with zipfile.ZipFile(archive, 'w', zipfile.ZIP_DEFLATED) as out:
    for file in sorted(src.rglob('*')):
        name = file.relative_to(src)
        if not file.is_file() or '.bin' in name.parts or str(name) == 'package.json':
            continue
        if not file.resolve().is_relative_to(src):
            raise ValueError(name)
        out.write(file, str(name))
    package = json.loads((src / 'package.json').read_text())
    package.update(main='demo-main.cjs', electromux={'stylesheet':'calculator-native.css'})
    out.writestr('package.json', json.dumps(package, indent=2))
    for file in sorted(Path(__file__).with_name('electron').iterdir()):
        out.write(file, file.name)
(assets / 'calculator.sha256').write_text(hashlib.sha256(archive.read_bytes()).hexdigest()+'\n')
