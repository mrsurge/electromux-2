#!/usr/bin/env python3
"""Measure a Frost modal over its owner before interacting with the child (portrait Pixel)."""
import argparse
from io import BytesIO
import json
from pathlib import Path
import statistics
import subprocess
import time
import urllib.request

from PIL import Image

from test_android_blur_detach import connect, evaluate


def capture(adb, output, name):
    data = subprocess.check_output(adb + ['exec-out', 'screencap', '-p'])
    (output / (name + '.png')).write_bytes(data)
    with Image.open(BytesIO(data)) as image:
        y = image.height // 5
        row = list(image.convert('L').crop((50, y, image.width - 50, y + 1)).getdata())
    contrast = statistics.median(abs(a - b) for a, b in zip(row, row[6:]))
    return {'luminance': statistics.mean(row), 'stripeContrast': contrast}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--serial', required=True)
    parser.add_argument('--output', type=Path, required=True)
    args = parser.parse_args()
    args.output.mkdir(parents=True, exist_ok=True)
    adb = ['adb', '-s', args.serial]
    pid_cmd = adb + ['shell', 'pidof', 'org.electromux.termux']
    pid = subprocess.check_output(pid_cmd, text=True).strip()
    port = subprocess.check_output(adb + ['forward', 'tcp:0', 'localabstract:webview_devtools_remote_' + pid], text=True).strip()
    try:
        owner = connect(port, 'file:///android_asset/index.html')
        try:
            assert evaluate(owner, "document.querySelector('h1').textContent === 'Frost'")
            assert evaluate(owner, """(async () => {
              const s = await presentationOwner.inspect();
              return !s.child && !s.picker && !document.querySelector('#backdrop-test-pattern');
            })()""")
            evaluate(owner, """(() => {
              const grid = document.createElement('div');
              grid.id = 'backdrop-test-pattern';
              Object.assign(grid.style, {position:'fixed', inset:0, zIndex:2147483647,
                pointerEvents:'none', background:'repeating-linear-gradient(90deg,#222 0 3px,#ddd 3px 6px)'});
              document.body.append(grid);
              return true;
            })()""")
            time.sleep(.3)
            results = {'owner': capture(adb, args.output, 'owner')}
            base = results['owner']
            assert base['stripeContrast'] > 100, base
            for button in ['presentation-centered', 'presentation-instant', 'blur-modal', 'fs-picker', 'presentation-raised']:
                picker = button == 'fs-picker'
                evaluate(owner, f"document.getElementById('{button}').click();true")
                deadline = time.monotonic() + 5
                while not evaluate(owner, """(async () => {
                    const s = await presentationOwner.inspect(); return !!(s.child || s.picker)?.visible;
                })()"""):
                    if time.monotonic() >= deadline:
                        raise RuntimeError(f'{button} did not show')
                    time.sleep(.025)
                # No child eval, focus call or touch before the screenshot.
                results[button] = capture(adb, args.output, button)
                with urllib.request.urlopen(f'http://localhost:{port}/json/list', timeout=3) as response:
                    targets = json.load(response)
                basename = 'picker_demo.html' if picker else 'presentation_demo_dialog.html'
                child_url = next(t['url'] for t in targets if t['url'].endswith('/host-demo/' + basename))
                child = connect(port, child_url)
                try:
                    cancel = '.te-fp-btn-cancel' if picker else '#cancel'
                    evaluate(child, f"document.querySelector('{cancel}').click();true")
                finally:
                    child.close()
                time.sleep(.5)
            results['closed'] = capture(adb, args.output, 'closed')
            (args.output / 'results.json').write_text(json.dumps(results, indent=2) + '\n')
            for name, sample in results.items():
                if name in ('owner', 'closed', 'presentation-raised'):
                    assert abs(sample['luminance'] - base['luminance']) < 4, (name, sample)
                    assert sample['stripeContrast'] >= base['stripeContrast'] * .9, (name, sample)
                else:
                    assert sample['luminance'] < base['luminance'] * .8, (name, sample)
                    assert sample['stripeContrast'] < base['stripeContrast'] * .2, (name, sample)
            assert subprocess.check_output(pid_cmd, text=True).strip() == pid
            print(json.dumps(results))
        finally:
            try:
                evaluate(owner, "document.querySelector('#backdrop-test-pattern')?.remove();true")
            finally:
                owner.close()
    finally:
        subprocess.run(adb + ['forward', '--remove', 'tcp:' + port], check=True)


if __name__ == '__main__':
    main()
