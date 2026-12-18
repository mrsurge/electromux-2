#!/usr/bin/env python3
"""Opt-in device qualification; stages owned fixtures and restores the original app.

Requires an installed Electromux Termux APK, adb, Termux SSH/Python and an unlocked
device. No injected touches. Native CSS cases cancel through public AbortSignal.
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
parser.add_argument('--window-chrome', action='store_true', help='Run the two-window chrome fixture in both themes')
parser.add_argument('--modal-backdrop', action='store_true', help='Compare declared and undeclared modal backdrops')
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
a=r/'app'; b=r/'native-style-qualification-original'
def hashes(root):
 assert root.is_dir() and not root.is_symlink()
 paths=list(root.rglob('*'))
 assert not any(p.is_symlink() for p in paths)
 return {str(p.relative_to(root)):hashlib.sha256(p.read_bytes()).hexdigest() for p in paths if p.is_file()}
'''
def chrome_pixels(directory, label, dark):
    from PIL import Image, ImageChops
    def bounds(image, color):
        rgb = bytes.fromhex(color)
        masks = [band.point(lambda v, expected=c: 255 if v == expected else 0)
                 for band, c in zip(image.split(), rgb)]
        box = ImageChops.multiply(ImageChops.multiply(masks[0], masks[1]), masks[2]).getbbox()
        assert box, (label, color)
        return box
    def top_inset(image, color):
        # Compare the first solid pixel on the top scanline with the left
        # edge of the first face. Insets inside Android buttons are excluded.
        left, top, right, bottom = bounds(image, color)
        rgb = tuple(bytes.fromhex(color))
        return next(x - left for x in range(left, right) if image.getpixel((x, top)) == rgb)

    buttons = {}
    for stage in ('floating', 'document', 'refocused', 'two-floating', 'maximized', 'restored'):
        with Image.open(directory / f'{label}-{stage}.png') as png:
            image = png.convert('RGB')
        bounds(image, '182434' if dark else '223344')
        bounds(image, '364e76' if dark else '23486a')
        bounds(image, '495a70')
        buttons[stage] = bounds(image, '398777' if dark else '137563')
        bounds(image, 'fcd4ef')  # title control text
        bounds(image, 'e3ffdc')  # selected task button text
        bounds(image, 'f6e4af')  # other task button text
        if stage in ('floating', 'refocused', 'two-floating', 'restored'):
            left, top, right, bottom = bounds(image, 'db9061' if dark else 'd78353')
            if stage != 'floating':
                behind = bytes.fromhex('eeccaa' if stage == 'refocused' else 'aaccee')
                for x in (left, right - 1):
                    for y in (top, bottom - 1):
                        assert image.getpixel((x, y)) == tuple(behind), (label, stage, x, y)
        if stage == 'refocused':
            panel = bounds(image, 'db9061' if dark else 'd78353')
            idle_title = top_inset(image.crop((0, 0, image.width, panel[1])), '495a70')
            active_title = top_inset(image.crop(panel), '495a70')
            strip = top_inset(image, '182434' if dark else '223344')
            idle_button = top_inset(image, '526374')
            active_button = top_inset(image, '398777' if dark else '137563')
            assert idle_title == 0 < idle_button < active_title < strip < active_button, (
                label, idle_title, idle_button, active_title, strip, active_button)
        if stage == 'maximized':
            assert image.getpixel((0, image.height // 2)) == (187, 238, 170)
        if stage == 'two-floating':
            bounds(image, '868d99')
    assert buttons['floating'] == buttons['refocused']
    assert buttons['document'][2] <= buttons['floating'][0]
    return buttons

def backdrop_pixels(directory, label, declared):
    from PIL import Image, ImageChops, ImageStat
    def edge_strength(image):
        gray = image.convert('L')
        a = gray.crop((1, 0, gray.width, gray.height))
        b = gray.crop((0, 0, gray.width - 1, gray.height))
        return ImageStat.Stat(ImageChops.difference(a, b)).mean[0]
    measurements = {}
    for stage in ('owner', 'nonmodal', 'modal', 'hidden', 'reshown', 'closed'):
        with Image.open(directory / f'{label}-{stage}.png') as png:
            image = png.convert('RGB')
        width, height = image.size
        page = image.crop((30, int(height * .64), width-30, int(height * .77)))
        title = image.crop((int(width * .012), int(height * .076), int(width * .28), int(height * .097)))
        child = image.crop((int(width * .35), int(height * .54), int(width * .65), int(height * .57)))
        rgb = ImageStat.Stat(page).mean
        measurements[stage] = dict(page=edge_strength(page), title=edge_strength(title),
                                   child=edge_strength(child), tint=rgb[2]-rgb[0])
    base = measurements['owner']
    for stage in ('nonmodal', 'hidden', 'closed'):
        for region in ('page', 'title'):
            assert abs(measurements[stage][region] - base[region]) < 1, (label, stage, measurements)
    for stage in ('modal', 'reshown'):
        sample = measurements[stage]
        assert sample['child'] >= .95 * measurements['nonmodal']['child'] > 10
        if declared:
            assert sample['tint'] > 10 and sample['page'] < .5 * base['page']
            assert sample['title'] < .15 * base['title']
        else:
            assert abs(sample['tint']) < 1
            assert .6 < sample['page'] / base['page'] < .8  # Existing Android modal dim.
    return measurements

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
    cases = [('native-style', 'no'), ('native-style', 'yes')]
    if not args.styles_only:
        cases += [('native-dialog', old_theme), ('sync-message', old_theme),
                  ('browser-dialog', old_theme)]
    if args.window_chrome:
        cases = [('window-chrome', 'no'), ('window-chrome', 'yes')]
    if args.modal_backdrop:
        cases = [('modal-backdrop', 'no'), ('modal-backdrop', 'yes')]
    for name, theme in cases:
        label = name+'-'+theme
        source = repo/'spec/fixtures/electromux'/f'{name}-app'
        files = {str(p.relative_to(source)):p.read_bytes() for p in source.rglob('*') if p.is_file()}
        manifest = json.loads(files.get('package.json', b'{}'))
        manifest.update(name='electromux-'+name+'-test', version='1.0.0', main='main.cjs')
        # Exercise the existing result/lifecycle fixtures with styling enabled too.
        manifest['electromux'] = {'stylesheet':'native.css'}
        manifest['nativeStyleTestHoldMs'] = 5000
        if name not in ('window-chrome', 'modal-backdrop'):
            files['native.css'] = (repo/'spec/fixtures/electromux/native-style-app/native.css').read_bytes()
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
        deadline = time.monotonic() + (150 if args.window_chrome or args.modal_backdrop else 55)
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
            if name in ('native-style', 'window-chrome', 'modal-backdrop') and progress and progress['name'] not in captured:
                time.sleep(.4)
                png = subprocess.check_output(adb+['exec-out','screencap','-p'])
                after_capture = json.loads(remote(query))
                if after_capture.get('progress') == progress and after_capture.get('result') is None:
                    (args.output/f'{label}-{progress["name"]}.png').write_bytes(png)
                    captured.add(progress['name'])
                    if args.window_chrome or args.modal_backdrop:
                        remote(query + f'''
p=next(root.glob('*/*/electromux-{name}-test/progress.json'))
assert json.loads(p.read_text()) == ''' + repr(progress) + '''
tmp=p.with_name('capture-ack.tmp')
tmp.write_text(p.read_text())
tmp.replace(p.with_name('capture-ack.json'))
''')
            time.sleep(.15)
        (args.output/f'{label}-result.json').write_text(json.dumps(data, indent=2)+'\n')
        assert data is not None and data.get('success'), (label, data)
        if args.window_chrome:
            data["activeButtonPixelBounds"] = chrome_pixels(args.output, label, theme == "yes")
        if args.modal_backdrop:
            data["backdropPixels"] = backdrop_pixels(args.output, label, theme == "yes")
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
