#!/usr/bin/env python3
"""Opt-in device qualification; stages owned fixtures and restores the original app.

Requires an installed Electromux Termux APK, adb, Termux SSH/Python and an unlocked
device. No injected touches. Picker cases cancel by destroying their real Electron owner.
"""
import argparse
import base64
import hashlib
import json
from pathlib import Path
import subprocess
import time

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument('--serial', required=True)
parser.add_argument('--ssh', required=True, help='user@host')
parser.add_argument('--port', default='11234')
parser.add_argument('--output', type=Path, required=True)
parser.add_argument('--styles-only', action='store_true')
parser.add_argument('--only', choices=['picker-style','picker-interaction','native-dialog','sync-files'])
parser.add_argument('--geometry-only',action='store_true',help='Only inspect styled path row/IME in both themes')
args = parser.parse_args()
args.output.mkdir(parents=True, exist_ok=True)
repo = Path(__file__).resolve().parents[2]
adb = ['adb', '-s', args.serial]
ssh = ['ssh', '-o', 'BatchMode=yes', '-o', 'ConnectTimeout=8', '-p', args.port, args.ssh, 'python -']
package = 'org.electromux.termux'

def remote(code):
    return subprocess.check_output(ssh, input=code, text=True)

def shell(*command):
    return subprocess.check_output(adb+['shell', *command], text=True)

def restart():
    shell('am', 'force-stop', package)
    shell('am', 'start', '-n', package+'/org.electromux.host.HostActivity')

prefix = '''from pathlib import Path
import json, hashlib, base64, shutil
r=Path('/data/data/org.electromux.termux/files/node-runtime/resources')
a=r/'app'; b=r/'picker-style-qualification-original'
def hashes(root):
 assert root.is_dir() and not root.is_symlink()
 paths=list(root.rglob('*'))
 assert not any(p.is_symlink() for p in paths)
 return {str(p.relative_to(root)):hashlib.sha256(p.read_bytes()).hexdigest() for p in paths if p.is_file()}
'''
old_theme = shell('cmd', 'uimode', 'night').strip().split()[-1]
assert old_theme in ('yes', 'no', 'auto', 'custom'), old_theme
# A custom schedule is not edited; command restoration reselects the same mode.
before = json.loads(remote(prefix+'print(json.dumps(hashes(a)))'))
(args.output/'original-app-hashes.json').write_text(json.dumps(before, indent=2)+'\n')
shell('am', 'force-stop', package)
remote(prefix+'assert not b.exists()\na.rename(b)\n')
active_hashes = None
results = {}
try:
    cases = [('picker-style', 'no'), ('picker-style', 'yes'),
             ('picker-interaction', 'no'), ('picker-interaction', 'yes')]
    if not args.styles_only:
        cases += [('native-dialog', old_theme), ('sync-files', old_theme)]
    if args.geometry_only: cases = [case for case in cases if case[0] == 'picker-interaction']
    if args.only: cases = [case for case in cases if case[0] == args.only]
    for name, theme in cases:
        label = name+'-'+theme
        source = repo/'spec/fixtures/electromux'/f'{name}-app'
        files = {str(p.relative_to(source)):p.read_bytes() for p in source.rglob('*') if p.is_file()}
        manifest = json.loads(files.get('package.json', b'{}'))
        manifest.update(name='electromux-'+name+'-test', version='1.0.0', main='main.cjs')
        # Exercise the existing result/lifecycle fixtures with styling enabled too.
        config = dict(manifest.get('electromux', {}))
        config['stylesheet'] = 'native.css'
        manifest['electromux'] = config
        manifest['nativeStyleTestHoldMs'] = 5000
        files['native.css'] = (repo/'spec/fixtures/electromux/picker-style-app/native.css').read_bytes()
        files['package.json'] = json.dumps(manifest).encode()
        expected = {n:hashlib.sha256(v).hexdigest() for n,v in files.items()}
        payload = {n:base64.b64encode(v).decode() for n,v in files.items()}
        previous = json.dumps(active_hashes)
        remote(prefix+f'previous=json.loads({previous!r})\n'+'''
if previous is not None:
 assert hashes(a)==previous
 shutil.rmtree(a)
else: assert not a.exists()
a.mkdir()
'''+f'payload={payload!r}\n'+'''
for name,value in payload.items():
 p=a/name;p.parent.mkdir(parents=True,exist_ok=True);p.write_bytes(base64.b64decode(value))
''')
        active_hashes = expected
        marker = int(remote('import time;print(time.time_ns())'))
        shell('cmd', 'uimode', 'night', theme)
        restart()
        if name == 'picker-interaction':
            output = args.output/(label+'-result.json')
            with (args.output/(label+'.log')).open('w') as log:
                command = ['python3',str(repo/'script/electromux/test_android_picker_interaction.py'),
                    '--serial',args.serial,'--output',str(output)]
                if args.geometry_only: command.append('--geometry-only')
                code = subprocess.run(command,stdout=log,stderr=subprocess.STDOUT).returncode
            data = json.loads(output.read_text()) if output.exists() else None
            assert code == 0 and data and data.get('success'), (label,data)
            results[label] = data
            print(label+': PASS',flush=True)
            shell('am','force-stop',package)
            continue
        deadline = time.monotonic()+55
        captured = set()
        data = None
        while time.monotonic() < deadline:
            query = f'''
from pathlib import Path
import json
root=Path('/data/data/org.electromux.termux')
def fresh(filename):
 p=next(iter(root.glob('*/*/electromux-{name}-test/'+filename)),None)
 return json.loads(p.read_text()) if p and p.stat().st_mtime_ns>{marker} else None
print(json.dumps({{'result':fresh('result.json'),'progress':fresh('progress.json')}}))
'''
            state = json.loads(remote(query))
            if state['result'] is not None:
                data = state['result']; break
            progress = state.get('progress')
            if name == 'picker-style' and progress and progress['name'] not in captured:
                time.sleep(.4)
                png = subprocess.check_output(adb+['exec-out','screencap','-p'])
                after_capture = json.loads(remote(query))
                if after_capture.get('progress') == progress and after_capture.get('result') is None:
                    (args.output/f'{label}-{progress["name"]}.png').write_bytes(png)
                    captured.add(progress['name'])
            time.sleep(.15)
        (args.output/f'{label}-result.json').write_text(json.dumps(data, indent=2)+'\n')
        assert data is not None and data.get('success'), (label, data)
        results[label] = data
        print(label+': PASS', flush=True)
        shell('am', 'force-stop', package)
finally:
    shell('am', 'force-stop', package)
    if active_hashes is not None:
        remote(prefix+f'expected={active_hashes!r}\nassert hashes(a)==expected\nshutil.rmtree(a)\nassert b.is_dir()\nb.rename(a)\n')
    else:
        remote(prefix+'assert not a.exists()\nb.rename(a)\n')
    after = json.loads(remote(prefix+'print(json.dumps(hashes(a)))'))
    assert before == after, 'Original app contents changed'
    shell('cmd', 'uimode', 'night', old_theme)
    restart()
    results['originalAppRestoredByteIdentical'] = True
    results['restoredNightMode'] = old_theme
    (args.output/'qualification.json').write_text(json.dumps(results, indent=2)+'\n')
print('Original app and system theme restored.', flush=True)
