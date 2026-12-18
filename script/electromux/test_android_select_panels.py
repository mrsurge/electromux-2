#!/usr/bin/env python3
"""Qualify select panel geometry with guarded fixture/CSS staging.

Uses actual Electron fixture focus IPC, showPicker, keyboard Back/End and native
hierarchy/screenshots. No automated touch/swipe/scroll gestures. Restores the
original dropdown directory, theme and display size on success. On failure it
keeps the exact scene for inspection; --restore performs guarded restoration.
"""
import argparse
import base64
import hashlib
import json
from pathlib import Path
import re
import subprocess
import time
import urllib.request
import uuid
import xml.etree.ElementTree as ET
import websocket

p = argparse.ArgumentParser(description=__doc__)
p.add_argument('--serial', required=True)
p.add_argument('--ssh', required=True)
p.add_argument('--port', default='11234')
p.add_argument('--output', type=Path, required=True)
p.add_argument('--restore', action='store_true')
p.add_argument('--profile', choices=['none', 'margin-only', 'down', 'up', 'large', 'maximum', 'shadow-limit'])
a = p.parse_args()
a.output.mkdir(parents=True, exist_ok=True)
repo = Path(__file__).resolve().parents[2]
adb = ['adb', '-s', a.serial]
ssh = ['ssh', '-o', 'BatchMode=yes', '-o', 'ConnectTimeout=8', '-p', a.port, a.ssh, 'python', '-']
package = 'org.electromux.termux'
url = 'file:///data/data/org.electromux.termux/files/node-runtime/resources/app/dropdown/index.html'
sock = None
forward = None
request = 0
xml_path = '/data/local/tmp/select-panels-' + uuid.uuid4().hex + '.xml'
state_file = a.output / 'state.json'
prefix = '''from pathlib import Path
import json,hashlib,shutil,base64
r=Path('/data/data/org.electromux.termux/files/node-runtime/resources')
d=r/'app/dropdown';b=r/'select-panel-qualification-original'
def hashes(p):
 assert p.is_dir() and not p.is_symlink()
 assert not any(f.is_symlink() for f in p.rglob('*'))
 return {str(f.relative_to(p)):hashlib.sha256(f.read_bytes()).hexdigest() for f in p.rglob('*') if f.is_file()}
'''

def shell(*args):
    return subprocess.check_output(adb + ['shell', *args], text=True).strip()

def remote(code):
    return subprocess.check_output(ssh, input=code, text=True).strip()

def save():
    state_file.write_text(json.dumps(state, indent=2) + '\n')

def disconnect():
    global sock, forward
    if sock:
        sock.close(); sock = None
    if forward:
        subprocess.run(adb + ['forward', '--remove', 'tcp:' + forward], check=True)
        forward = None

def evaluate(code):
    global request
    request += 1
    sock.send(json.dumps({'id': request, 'method': 'Runtime.evaluate', 'params': {
        'expression': code, 'awaitPromise': True, 'returnByValue': True, 'userGesture': True}}))
    while True:
        value = json.loads(sock.recv())
        if value.get('id') == request:
            assert 'error' not in value and 'exceptionDetails' not in value['result'], value
            return value['result']['result'].get('value')

def connect():
    global forward, sock, request
    pid = shell('pidof', package)
    assert pid.isdigit(), 'Host process is absent'
    forward = subprocess.check_output(adb + ['forward', 'tcp:0', 'localabstract:webview_devtools_remote_' + pid], text=True).strip()
    deadline = time.monotonic() + 25
    target = None
    while time.monotonic() < deadline:
        try:
            targets = json.load(urllib.request.urlopen('http://127.0.0.1:' + forward + '/json/list', timeout=3))
        except (OSError, ValueError):
            targets = []
        target = next((t for t in targets if t.get('url') == url), None)
        if target:
            break
        time.sleep(.15)
    assert target, targets
    sock = websocket.create_connection(target['webSocketDebuggerUrl'], suppress_origin=True, timeout=12)
    request = 0
    deadline = time.monotonic() + 15
    while time.monotonic() < deadline:
        if evaluate('!!window.selectFixture?.focus && !!document.getElementById("browser-single")'):
            break
        time.sleep(.1)
    else:
        raise AssertionError('Fixture preload/DOM not ready')
    for _ in range(30):
        focus = evaluate('selectFixture.focus()')
        if focus['focused']:
            time.sleep(.15)
            return pid
        time.sleep(.1)
    raise AssertionError(('Fixture did not focus', focus))

def tree(name):
    shell('uiautomator', 'dump', xml_path)
    value = shell('cat', xml_path)
    (a.output / (name + '.xml')).write_text(value)
    return ET.fromstring(value)

def bounds(node):
    return list(map(int, re.findall(r'-?\d+', node.get('bounds', ''))))

def capture(name):
    with (a.output / (name + '.png')).open('wb') as output:
        subprocess.run(adb + ['exec-out', 'screencap', '-p'], stdout=output, check=True)

def restore():
    disconnect()
    shell('am', 'force-stop', package)
    result = json.loads(remote(prefix + f'state={state!r}\n' + '''
assert hashes(d)==state['activeDropdown']
assert hashes(b)==state['originalDropdown']
shutil.rmtree(d);b.rename(d)
assert hashes(r/'app')==state['originalApp']
for n,h in state['backups'].items():assert hashes(r/n)==h
print(json.dumps({'appAndBackupsRestored':True}))
'''))
    old_size = state['displaySize']
    override = re.search(r'Override size: (\d+x\d+)', old_size)
    shell('wm', 'size', override.group(1) if override else 'reset')
    shell('cmd', 'uimode', 'night', state['theme'])
    assert shell('wm', 'size') == state['displaySize']
    assert shell('wm', 'density') == state['displayDensity']
    state['restored'] = result
    save()
    shell('am', 'start', '-n', package + '/org.electromux.host.HostActivity')
    print('Original combined app, three backups, display size/density and theme restored.', flush=True)

if a.restore:
    state = json.loads(state_file.read_text())
    assert not state.get('restored'), 'Already restored'
    restore()
    raise SystemExit(0)
assert not state_file.exists(), 'Use a fresh output directory; --restore recovers an existing run'
state = {'theme': shell('cmd', 'uimode', 'night').split()[-1],
         'displaySize': shell('wm', 'size'), 'displayDensity': shell('wm', 'density')}
assert state['theme'] in ('yes', 'no', 'auto', 'custom')
original = json.loads(remote(prefix + '''print(json.dumps({'originalApp':hashes(r/'app'),
 'originalDropdown':hashes(d),'backups':{n:hashes(r/n) for n in ['striped-demo-retired','menu-spacing-qualification-original','menu-manual-review-original']}}))'''))
state.update(original)
state['activeDropdown'] = state['originalDropdown']
state['restored'] = None
save()
shell('am', 'force-stop', package)
remote(prefix + 'assert not b.exists()\nshutil.copytree(d,b)\n')
source = repo / 'spec/fixtures/electromux/browser-select-styling-app'
source_files = {str(f.relative_to(source)): f.read_bytes() for f in source.rglob('*') if f.is_file()}
base_css = source_files['native.css'].decode()
profiles = [
    ('none', 'box-shadow:none;margin:0;', 'yes', False),
    ('margin-only', 'margin:11px 17px 23px 29px;', 'yes', False),
    ('down', 'box-shadow:12px 8px 6px 0 #000a;margin:11px 17px 23px 29px;', 'yes', False),
    ('up', 'box-shadow:-10px -12px 10px 1px #0009;margin:7px 13px 19px 5px;', 'no', False),
    ('large', 'box-shadow:0 24px 48px 12px #000a;margin:96px;', 'yes', False),
    ('maximum', 'box-shadow:0 0 64px 64px #000a;margin:256px;', 'yes', False),
    ('shadow-limit', 'box-shadow:0 0 64px 64px #000a;margin:0;', 'yes', False),
]
if a.profile: profiles = [profile for profile in profiles if profile[0] == a.profile]
report = {'success': False, 'cases': {}, 'profiles': profiles, 'fixtureFocusUsesRealIPC': True}
try:
    for profile, declarations, theme, phone_only in profiles:
        for tablet in ([False] if phone_only else [False, True]):
            disconnect()
            shell('am', 'force-stop', package)
            if tablet:
                shell('wm', 'size', '1600x2400')
            else:
                override = re.search(r'Override size: (\d+x\d+)', state['displaySize'])
                shell('wm', 'size', override.group(1) if override else 'reset')
            shell('cmd', 'uimode', 'night', theme)
            files = dict(source_files)
            css_base = re.sub(r'box-shadow\s*:[^;]*;', '', base_css) if profile == 'margin-only' else base_css
            files['native.css'] = (css_base + '\nbrowser-select-panel {' + declarations + '}\n').encode()
            payload = {n: base64.b64encode(v).decode() for n, v in files.items()}
            remote(prefix + f'expected={state["activeDropdown"]!r}\npayload={payload!r}\n' + '''
assert hashes(d)==expected
shutil.rmtree(d);d.mkdir()
for n,v in payload.items():
 p=d/n;p.parent.mkdir(parents=True,exist_ok=True);p.write_bytes(base64.b64decode(v))
''')
            state['activeDropdown'] = {n: hashlib.sha256(v).hexdigest() for n, v in files.items()}
            state['activeProfile'] = {'profile': profile, 'tablet': tablet, 'theme': theme}
            save()
            shell('am', 'start', '-n', package + '/org.electromux.host.HostActivity')
            pid = connect()
            positions = ['top', 'bottom'] if tablet else ['single', 'multiple-long']
            for position in positions:
                name = profile + ('-tablet-' if tablet else '-phone-') + position
                multiple = position == 'multiple-long'
                code = '''(() => {
 const s=document.getElementById(MULTIPLE?'browser-multiple':'browser-single');
 s.style.cssText='position:fixed;left:40px;width:220px;z-index:999999;';
 s.style.top=POSITION==='bottom'?(innerHeight-110)+'px':'30px';
 s.options[0].text='EMX geometry anchor';
 if(MULTIPLE)for(let i=0;i<80;i++)s.add(new Option('Extra '+i+' · café 日本語','extra-'+i));
 window.panelQualificationSelect=s;
 return {rect:s.getBoundingClientRect().toJSON(),height:innerHeight,ratio:devicePixelRatio,
 values:[...s.selectedOptions].map(o=>o.value)};
})()'''.replace('MULTIPLE', 'true' if multiple else 'false').replace('POSITION', json.dumps(position))
                page = evaluate(code)
                assert 0 <= page['rect']['top'] < page['rect']['bottom'] <= page['height'], page
                anchor_tree = tree(name + '-anchor')
                candidates = [n for n in anchor_tree.iter('node') if n.get('text') == 'EMX geometry anchor']
                assert candidates, ('HTML anchor absent from focused native tree', page)
                anchor = bounds(candidates[-1])
                evaluate('panelQualificationSelect.showPicker();true')
                time.sleep(.4)
                native = tree(name)
                capture(name)
                lists = [n for n in native.iter('node') if n.get('class') == 'android.widget.ListView']
                assert len(lists) == 1, ('Native popup missing/ambiguous', name)
                panel = bounds(lists[0])
                window = bounds(native.find('node'))
                row = next((n for n in native.iter('node') if n.get('text') == 'EMX geometry anchor'
                            and n.get('class') in ('android.widget.TextView', 'android.widget.CheckedTextView')), None)
                assert row is not None, ('First native option absent', name)
                parents = {child: parent for parent in native.iter() for child in parent}
                touch_row = row
                while touch_row in parents and parents[touch_row] is not lists[0]:
                    touch_row = parents[touch_row]
                result = {'page': page, 'anchor': anchor, 'list': panel, 'window': window, 'pid': pid,
                          'optionLabel': bounds(row), 'option': bounds(touch_row), 'passed': False}
                report['cases'][name] = result
                minimum_touch = round(48 * page['ratio']) - 1
                assert result['option'][2] - result['option'][0] >= minimum_touch, ('Option touch width collapsed', name, result)
                assert result['option'][3] - result['option'][1] >= minimum_touch, ('Option touch height collapsed', name, result)
                if tablet:
                    margin = [0, 0, 0, 0] if profile in ('none', 'shadow-limit') else ([256, 256, 256, 256] if profile == 'maximum' else [11, 17, 23, 29] if profile in ('down', 'margin-only')
                              else [7, 13, 19, 5] if profile == 'up' else [96, 96, 96, 96])
                    gap = panel[1] - anchor[3] if position == 'top' else anchor[1] - panel[3]
                    expected = round(margin[0 if position == 'top' else 2] * page['ratio'])
                    result['anchorGap'] = {'actual': gap, 'expected': expected}
                    assert abs(gap - expected) <= 3, ('Border/anchor gap mismatch', name, result)
                    insets = [panel[0] - window[0], panel[1] - window[1], window[2] - panel[2], window[3] - panel[3]]
                    result['shadowInsets'] = insets
                    if profile == 'none':
                        assert all(abs(v) <= 1 for v in insets), result
                    elif profile == 'down':
                        assert insets[0] == 0 and insets[1] == 0 and insets[2] > 0 and insets[3] > 0, result
                    elif profile == 'up':
                        assert insets[0] > 0 and insets[1] > 0 and insets[2] == 0 and insets[3] == 0, result
                if multiple:
                    buttons = {n.get('resource-id'): bounds(n) for n in native.iter('node')
                               if n.get('resource-id') in ('android:id/button1', 'android:id/button2')}
                    result['buttons'] = buttons
                    assert len(buttons) == 2, ('OK/Cancel missing', name, result)
                    for rectangle in buttons.values():
                        assert rectangle[0] >= window[0] and rectangle[1] >= window[1] and rectangle[2] <= window[2] and rectangle[3] <= window[3], ('Footer outside window', name, result)
                        assert rectangle[2] - rectangle[0] >= minimum_touch and rectangle[3] - rectangle[1] >= minimum_touch, ('Footer touch target collapsed', name, result)
                    # The first key can establish ListView focus from touch mode.
                    shell('input', 'keyevent', 'KEYCODE_MOVE_END')
                    shell('input', 'keyevent', 'KEYCODE_MOVE_END')
                    scrolled = tree(name + '-end')
                    assert any('Extra 79' in n.get('text', '') for n in scrolled.iter('node')), ('List did not reach end', name)
                    after_buttons = {n.get('resource-id'): bounds(n) for n in scrolled.iter('node')
                                     if n.get('resource-id') in buttons}
                    assert after_buttons == buttons, ('List scrolling moved header/footer', name, result, after_buttons)
                    result['listEndFooterStable'] = True
                result['passed'] = True
                shell('input', 'keyevent', 'KEYCODE_BACK')
                values = evaluate('[...panelQualificationSelect.selectedOptions].map(o=>o.value)')
                assert values == page['values'], ('Back changed selected values', name, values, page)
                assert shell('pidof', package) == pid, 'Host restarted unexpectedly'
                print(name + ': PASS', flush=True)
                (a.output / 'qualification.json').write_text(json.dumps(report, indent=2) + '\n')
    report['success'] = True
    restore()
except Exception as error:
    report['error'] = str(error)
    report['leftForInspection'] = True
    capture('failure-scene')
    state['leftForInspection'] = True
    save()
    raise
finally:
    disconnect()
    shell('rm', '-f', xml_path)
    (a.output / 'qualification.json').write_text(json.dumps(report, indent=2) + '\n')
