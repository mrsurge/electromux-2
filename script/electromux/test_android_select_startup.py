#!/usr/bin/env python3
"""Record phone select opening; reject late translation after full width is reached.

Requires adb, websocket-client, Pillow and PyAV (av), the installed select CSS
fixture, and an unlocked device. Uses showPicker/Back only; no touch/scroll input,
app staging, display/theme changes, or APK installation. Native opening scale/fade
is allowed; full-width card centers must remain within 2 physical pixels.
"""
import argparse
import json
from pathlib import Path
import subprocess
import time
import urllib.request
import uuid
import xml.etree.ElementTree as ET
import av
import websocket

p = argparse.ArgumentParser(description=__doc__)
p.add_argument('--serial', required=True)
p.add_argument('--output', type=Path, required=True)
p.add_argument('--package', default='org.electromux.termux')
p.add_argument('--page-url', default='file:///data/data/org.electromux.termux/files/node-runtime/resources/app/dropdown/index.html')
a = p.parse_args()
a.output.mkdir(parents=True, exist_ok=True)
adb = ['adb', '-s', a.serial]
port = None
sock = None
request = 0
opened = False
report = {'success': False, 'pageURL': a.page_url, 'cases': {}, 'scope': 'Phone select initial-to-settled card translation with the purple reference CSS'}
xml_path = '/data/local/tmp/select-startup-' + uuid.uuid4().hex + '.xml'

def shell(*args):
    return subprocess.check_output(adb + ['shell', *args], text=True).strip()

def evaluate(code):
    global request
    request += 1
    sock.send(json.dumps({'id': request, 'method': 'Runtime.evaluate', 'params': {
        'expression': code, 'returnByValue': True, 'userGesture': True}}))
    while True:
        value = json.loads(sock.recv())
        if value.get('id') == request:
            assert 'error' not in value and 'exceptionDetails' not in value['result'], value
            return value['result']['result'].get('value')

def analyze(video):
    records = []
    with av.open(str(video)) as container:
        for index, frame in enumerate(container.decode(video=0)):
            image = frame.to_image().convert('RGB')
            pixels = image.load()
            y = round(image.height * 1000 / 2244)
            # Both native panel and selected-row purples survive H.264 quantization.
            # Ignore background/UI and early fade frames without a broad purple card.
            xs = [x for x in range(image.width) if pixels[x, y][2] > pixels[x, y][0] + 8
                  and pixels[x, y][2] > pixels[x, y][1] + 12 and pixels[x, y][0] >= pixels[x, y][1]]
            if xs and max(xs) - min(xs) > image.width * .5:
                left, right = min(xs), max(xs) + 1
                records.append({'frame': index, 'time': float(frame.time), 'left': left,
                                'right': right, 'width': right - left, 'center': (left + right) / 2})
    assert len(records) >= 3, 'No measurable phone popup; inspect video before attributing a failure'
    final_width = records[-1]['width']
    full = [r for r in records if abs(r['width'] - final_width) <= 2]
    assert len(full) >= 3, 'Not enough full-width frames'
    centers = [r['center'] for r in full]
    return {'frames': records, 'fullWidthCenterRange': max(centers) - min(centers),
            'finalWidth': final_width, 'finalCenter': centers[-1], 'fullWidthFrames': len(full)}

try:
    pid = shell('pidof', a.package)
    assert pid.isdigit(), 'Launch the host first'
    report['pid'] = pid
    port = subprocess.check_output(adb + ['forward', 'tcp:0', 'localabstract:webview_devtools_remote_' + pid], text=True).strip()
    deadline = time.monotonic() + 20
    target = None
    while time.monotonic() < deadline:
        try:
            targets = json.load(urllib.request.urlopen('http://127.0.0.1:' + port + '/json/list', timeout=3))
        except (OSError, ValueError):
            targets = []
        target = next((t for t in targets if t.get('url') == a.page_url), None)
        if target:
            break
        time.sleep(.2)
    assert target, ('Target page missing', targets)
    sock = websocket.create_connection(target['webSocketDebuggerUrl'], suppress_origin=True, timeout=10)
    deadline = time.monotonic() + 15
    while not evaluate('!!document.getElementById("browser-multiple")'):
        assert time.monotonic() < deadline, 'Select controls did not load'
        time.sleep(.1)
    original = evaluate('({single:document.getElementById("browser-single").value,multiple:[...document.getElementById("browser-multiple").selectedOptions].map(o=>o.value)})')
    for name in ('single', 'multiple'):
        remote = '/data/local/tmp/select-startup-' + uuid.uuid4().hex + '.mp4'
        record = subprocess.Popen(adb + ['shell', 'screenrecord', '--time-limit', '4', '--bit-rate', '24M', remote],
                                  stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
        try:
            time.sleep(.65)
            evaluate('document.getElementById("browser-' + name + '").showPicker();true')
            opened = True
            log, _ = record.communicate(timeout=12)
            assert record.returncode == 0, log.decode(errors='replace')
            video = a.output / (name + '.mp4')
            subprocess.run(adb + ['pull', remote, str(video)], stdout=subprocess.PIPE, check=True)
            shell('uiautomator', 'dump', xml_path)
            tree = shell('cat', xml_path)
            (a.output / (name + '.xml')).write_text(tree)
            assert any(n.get('class') == 'android.widget.CheckedTextView' for n in ET.fromstring(tree).iter('node')), 'Native phone popup missing'
            shell('input', 'keyevent', 'KEYCODE_BACK')
            opened = False
            assert shell('pidof', a.package) == pid, 'Host exited unexpectedly'
            result = analyze(video)
            report['cases'][name] = result
            assert result['fullWidthCenterRange'] <= 2, ('Late card translation', name, result)
            print(name + ' opening-to-settled card alignment: PASS', flush=True)
        finally:
            if record.poll() is None:
                record.terminate()
                record.wait(timeout=5)
            shell('rm', '-f', remote)
    restored = evaluate('({single:document.getElementById("browser-single").value,multiple:[...document.getElementById("browser-multiple").selectedOptions].map(o=>o.value)})')
    assert original == restored, 'Back changed selected values'
    report['selectionPreserved'] = True
    report['success'] = True
except Exception as error:
    report['error'] = str(error)
    raise
finally:
    try:
        if opened:
            shell('uiautomator', 'dump', xml_path)
            tree = ET.fromstring(shell('cat', xml_path))
            if any(n.get('class') == 'android.widget.CheckedTextView' for n in tree.iter('node')):
                shell('input', 'keyevent', 'KEYCODE_BACK')
    finally:
        if sock:
            sock.close()
        if port:
            subprocess.run(adb + ['forward', '--remove', 'tcp:' + port], check=True)
        shell('rm', '-f', xml_path)
        (a.output / 'result.json').write_text(json.dumps(report, indent=2) + '\n')
