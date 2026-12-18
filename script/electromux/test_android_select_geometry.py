#!/usr/bin/env python3
"""Compare native select row bounds with settled screen pixels.

Requires the installed dark/light native-select CSS fixture, an unlocked device,
and permission for programmatic showPicker plus Back (no taps/swipes/scrolls).
Does not stage apps, alter themes/display settings, or install an APK.
"""
import argparse
import json
from pathlib import Path
import re
import subprocess
import time
import urllib.request
import uuid
import xml.etree.ElementTree as ET
import websocket
from PIL import Image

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
previous = None
opened = False
report = {'success': False, 'captures': [], 'scope': 'Settled phone single-select paint/layout alignment; not full select qualification'}
xml_path = '/data/local/tmp/electromux-select-geometry-' + uuid.uuid4().hex + '.xml'

def shell(*args):
    return subprocess.check_output(adb + ['shell', *args], text=True).strip()

def evaluate(code):
    global request
    request += 1
    sock.send(json.dumps({'id': request, 'method': 'Runtime.evaluate', 'params': {
        'expression': code, 'userGesture': True, 'awaitPromise': True, 'returnByValue': True}}))
    while True:
        value = json.loads(sock.recv())
        if value.get('id') == request:
            assert 'error' not in value and 'exceptionDetails' not in value['result'], value
            return value['result']['result'].get('value')

def hierarchy(name):
    shell('uiautomator', 'dump', xml_path)
    text = shell('cat', xml_path)
    (a.output / (name + '.xml')).write_text(text)
    return ET.fromstring(text)

def bounds(node):
    return list(map(int, re.findall(r'-?\d+', node.get('bounds', ''))))

try:
    pid = shell('pidof', a.package)
    assert pid.isdigit(), 'Launch the host and native-dropdown fixture first'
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
    assert target, ('Native-dropdown fixture missing', targets)
    sock = websocket.create_connection(target['webSocketDebuggerUrl'], suppress_origin=True, timeout=10)
    deadline = time.monotonic() + 15
    while time.monotonic() < deadline:
        if evaluate('!!document.getElementById("browser-single")'):
            break
        time.sleep(.1)
    else:
        raise AssertionError('Native-dropdown document did not finish loading')
    previous = evaluate('document.getElementById("browser-single").value')
    evaluate('document.getElementById("browser-single").value="alpha";document.getElementById("browser-single").showPicker();true')
    opened = True
    theme = shell('cmd', 'uimode', 'night').split()[-1]
    assert theme in ('yes', 'no'), 'Use an explicit light/dark theme for pixel comparison'
    color = (75, 56, 102) if theme == 'yes' else (221, 208, 244)
    report['theme'] = theme
    report['expectedSelectedRGB'] = color
    for index in range(2):
        time.sleep(1.2)
        name = 'settled-' + str(index + 1)
        tree = hierarchy(name)
        row = next((n for n in tree.iter('node') if n.get('text') == 'Alpha'
                    and n.get('class') == 'android.widget.CheckedTextView'), None)
        assert row is not None and row.get('checked') == 'true', 'Phone Alpha popup must be open/checked'
        native = bounds(row)
        window = bounds(tree.find('node'))
        with (a.output / (name + '.png')).open('wb') as out:
            subprocess.run(adb + ['exec-out', 'screencap', '-p'], stdout=out, check=True)
        image = Image.open(a.output / (name + '.png')).convert('RGB').crop(tuple(window))
        mask = Image.new('L', image.size)
        mask.putdata([255 if pixel == color else 0 for pixel in image.getdata()])
        box = mask.getbbox()
        assert box, ('Selected palette absent', color)
        painted = [box[0] + window[0], box[1] + window[1], box[2] + window[0], box[3] + window[1]]
        delta = [painted[i] - native[i] for i in range(4)]
        capture = {'name': name, 'nativeAlphaBounds': native, 'paintedAlphaBounds': painted,
                   'edgeDelta': delta, 'windowBounds': window}
        report['captures'].append(capture)
        assert all(abs(d) <= 1 for d in delta), ('Paint/layout mismatch', capture)
        assert shell('pidof', a.package) == pid, 'Host restarted unexpectedly'
    assert report['captures'][0]['nativeAlphaBounds'] == report['captures'][1]['nativeAlphaBounds'], 'Popup moved after settling'
    report['success'] = True
    print('Native select settled pixel/layout alignment: PASS', flush=True)
except Exception as error:
    report['error'] = str(error)
    raise
finally:
    try:
        if opened:
            # Only send Back if a phone select popup is still the native window.
            tree = hierarchy('cleanup-state')
            if any(n.get('class') == 'android.widget.CheckedTextView' for n in tree.iter('node')):
                shell('input', 'keyevent', 'KEYCODE_BACK')
        if previous is not None and sock:
            evaluate('document.getElementById("browser-single").value=' + json.dumps(previous) + ';true')
    finally:
        if sock:
            sock.close()
        if port:
            subprocess.run(adb + ['forward', '--remove', 'tcp:' + port], check=True)
        shell('rm', '-f', xml_path)
        (a.output / 'result.json').write_text(json.dumps(report, indent=2) + '\n')
