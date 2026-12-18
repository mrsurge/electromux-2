#!/usr/bin/env python3
"""Qualify native menu CSS using existing API/key drivers; restore the original app.

Requires explicit authorization for OS keyboard input, an unlocked device and
Termux SSH. Does not inject touch/scroll gestures. APK must already be installed.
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
parser.add_argument('--ssh', required=True)
parser.add_argument('--port', default='11234')
parser.add_argument('--output', type=Path, required=True)
parser.add_argument('--only', choices=['menu-navigation','native-menu','menu-icons','menu-lifetime','menu-roles'])
parser.add_argument('--cleanup-delay', type=float, default=0,
                    help='Seconds to hold menu states before cleanup (0..10)')
args = parser.parse_args()
if not 0 <= args.cleanup_delay <= 10:
    parser.error('--cleanup-delay must be between 0 and 10 seconds')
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
import json,hashlib,base64,shutil
r=Path('/data/data/org.electromux.termux/files/node-runtime/resources')
a=r/'app'; b=r/'menu-style-qualification-original'
def hashes(root):
 assert root.is_dir() and not root.is_symlink()
 paths=list(root.rglob('*'));assert not any(p.is_symlink() for p in paths)
 return {str(p.relative_to(root)):hashlib.sha256(p.read_bytes()).hexdigest() for p in paths if p.is_file()}
'''
old_theme = shell('cmd', 'uimode', 'night').strip().split()[-1]
assert old_theme in ('yes', 'no', 'auto', 'custom')
before = json.loads(remote(prefix+'print(json.dumps(hashes(a)))'))
(args.output/'original-app-hashes.json').write_text(json.dumps(before, indent=2)+'\n')
shell('am', 'force-stop', package)
remote(prefix+'assert not b.exists()\na.rename(b)\n')
active = None
results = {}
try:
    cases = [('menu-navigation','no',True), ('menu-navigation','yes',True),
             ('native-menu',old_theme,False), ('menu-icons',old_theme,True),
             ('menu-lifetime',old_theme,True), ('menu-roles',old_theme,True)]
    if args.only: cases = [case for case in cases if case[0] == args.only]
    for name, theme, styled in cases:
        label = name+'-'+theme+('-styled' if styled else '-defaults')
        source = repo/'spec/fixtures/electromux'/f'{name}-app'
        files = {str(p.relative_to(source)):p.read_bytes() for p in source.rglob('*') if p.is_file()}
        manifest = json.loads(files.get('package.json', b'{}'))
        manifest.update(name='electromux-'+name+'-test',version='1.0.0',main='main.cjs')
        if styled:
            manifest.update(electromux={'stylesheet':'native.css'},electromuxMenuStyleFixture=True)
            files['native.css'] = (repo/'spec/fixtures/electromux/native-menu-style-app/native.css').read_bytes()
        files['package.json'] = json.dumps(manifest).encode()
        expected = {n:hashlib.sha256(v).hexdigest() for n,v in files.items()}
        payload = {n:base64.b64encode(v).decode() for n,v in files.items()}
        remote(prefix+f'previous={active!r}\n'+'''
if previous is not None:
 assert hashes(a)==previous
 shutil.rmtree(a)
else: assert not a.exists()
a.mkdir()
'''+f'payload={payload!r}\n'+'''
for name,value in payload.items():
 p=a/name;p.parent.mkdir(parents=True,exist_ok=True);p.write_bytes(base64.b64decode(value))
''')
        active = expected
        if name == 'menu-lifetime':
            remote("from pathlib import Path\nroot=Path('/data/data/org.electromux.termux')\nfor directory in root.glob('*/*/electromux-menu-lifetime-test'):\n for name in ('activity-ready','activity-done'):\n  p=directory/name\n  if p.exists():\n   assert p.is_file() and not p.is_symlink()\n   p.unlink()\n")
        marker = int(remote('import time;print(time.time_ns())'))
        shell('cmd','uimode','night',theme)
        restart()
        if name == 'menu-navigation':
            output = args.output/(label+'.json')
            with (args.output/(label+'.log')).open('w') as log:
                code = subprocess.run(['python3',str(repo/'script/electromux/test_android_menu_navigation.py'),
                        '--serial',args.serial,'--output',str(output),
                        '--cleanup-delay',str(args.cleanup_delay)],stdout=log,stderr=subprocess.STDOUT).returncode
            data = json.loads(output.read_text()) if output.exists() else None
            assert code == 0 and data and data.get('success'), (label,data)
            menu = data['final']['presentation']['menu']
            for variant, background in [('light',0xffe2e8f0),('dark',0xff20242c)]:
                assert menu['barStyle'][variant][0]['background'] == background
            item = menu['items'][0]['items'][0]['nativeStyle']
            assert item['light'][0]['color'] == 0xff202124
            assert item['dark'][0]['color'] == 0xffe5e7eb
            assert item['dark'][2]['color'] == 0xffffffff
            for variant in ('light', 'dark'):
                assert item[variant][0]['margin'] == [2, 4, 2, 4]
                assert item[variant][2]['margin'] == item[variant][0]['margin']
                assert 'shadow' in item[variant][2]
                assert menu['items'][0]['nativeStyle'][variant][0]['margin'] == [1, 3, 1, 3]
            data['resolvedThemeDescriptorsValidated'] = True
            output.write_text(json.dumps(data,indent=2)+'\n')
        else:
            deadline = time.monotonic()+50
            data = None
            query = f'''
from pathlib import Path
p=next(iter(Path('/data/data/org.electromux.termux').glob('*/*/electromux-{name}-test/result.json')),None)
print(p.read_text() if p and p.stat().st_mtime_ns>{marker} else 'null')
'''
            recreated = False
            while time.monotonic()<deadline:
                if name == 'menu-lifetime' and not recreated:
                    ready = remote("from pathlib import Path\np=next(iter(Path('/data/data/org.electromux.termux').glob('*/*/electromux-menu-lifetime-test/activity-ready')),None)\nprint('ready' if p and p.stat().st_mtime_ns>"+str(marker)+" else 'waiting')").strip()
                    if ready == 'ready':
                        shell('cmd','uimode','night','no' if theme == 'yes' else 'yes')
                        time.sleep(1)
                        remote("from pathlib import Path\np=next(Path('/data/data/org.electromux.termux').glob('*/*/electromux-menu-lifetime-test/activity-ready'))\nassert p.read_text()=='ready'\np.with_name('activity-done').write_text('done')")
                        recreated = True
                data = json.loads(remote(query))
                if data is not None: break
                time.sleep(.2)
            (args.output/(label+'.json')).write_text(json.dumps(data,indent=2)+'\n')
            assert data and data.get('success'), (label,data)
        results[label] = data
        print(label+': PASS',flush=True)
        time.sleep(args.cleanup_delay)
        shell('am','force-stop',package)
finally:
    shell('am','force-stop',package)
    if active is not None:
        remote(prefix+f'expected={active!r}\nassert hashes(a)==expected\nshutil.rmtree(a)\nassert b.is_dir()\nb.rename(a)\n')
    else:
        remote(prefix+'assert not a.exists()\nb.rename(a)\n')
    after = json.loads(remote(prefix+'print(json.dumps(hashes(a)))'))
    assert before == after,'Original app changed'
    shell('cmd','uimode','night',old_theme)
    restart()
    results['originalAppRestoredByteIdentical'] = True
    results['restoredNightMode'] = old_theme
    (args.output/'qualification.json').write_text(json.dumps(results,indent=2)+'\n')
print('Original app and theme restored.',flush=True)
