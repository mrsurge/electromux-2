#!/usr/bin/env python3
"""Exercise Frost popup and floating-title teardown on a running, unlocked theme demo."""
import argparse
import json
import subprocess
import time
import urllib.request

import websocket


def evaluate(sock, expression):
    sock.send(json.dumps({'id': 1, 'method': 'Runtime.evaluate', 'params': {
        'expression': expression, 'awaitPromise': True, 'returnByValue': True}}))
    while True:
        message = json.loads(sock.recv())
        if message.get('id') == 1:
            assert 'error' not in message and 'exceptionDetails' not in message['result'], message
            return message['result']['result'].get('value')


def connect(port, url):
    deadline = time.monotonic() + 12
    while time.monotonic() < deadline:
        targets = json.load(urllib.request.urlopen(f'http://localhost:{port}/json/list', timeout=3))
        for target in targets:
            if target.get('url') == url:
                return websocket.create_connection(target['webSocketDebuggerUrl'], suppress_origin=True, timeout=15)
        time.sleep(.1)
    raise RuntimeError(f'Missing demo target {url}')


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--serial', required=True)
    args = parser.parse_args()
    adb = ['adb', '-s', args.serial]
    pid_command = adb + ['shell', 'pidof', 'org.electromux.termux']
    pid = subprocess.check_output(pid_command, text=True).strip()
    port = subprocess.check_output(adb + ['forward', 'tcp:0', 'localabstract:webview_devtools_remote_' + pid], text=True).strip()
    try:
        page = connect(port, 'file:///android_asset/index.html')
        try:
            assert evaluate(page, "document.querySelector('h1').textContent") == 'Frost'
            assert not evaluate(page, '(async()=>!!(await presentationOwner.inspect()).floatingWindow)()')
            counts = evaluate(page, '''(async () => {
              const start = (await presentationOwner.inspect()).contextMenu;
              for (let i = 0; i < 40; i++) {
                await presentationOwner.contextMenu({x:32,y:150});
                await new Promise(resolve => setTimeout(resolve,[0,16,32,80][i%4]));
                await presentationOwner.closeContextMenu();
              }
              await new Promise(resolve => setTimeout(resolve,250));
              const end = (await presentationOwner.inspect()).contextMenu;
              return [end.shows-start.shows,end.closes-start.closes,end.callbacks-start.callbacks];
            })()''')
            assert counts == [40, 40, 40], counts
            for _ in range(6):
                result = evaluate(page, 'presentationOwner.openSecondWindow(true)')
                assert result['reused'] is False, result
                child = connect(port, 'file:///android_asset/window_shell_demo.html?floating=1')
                try:
                    assert evaluate(child, "!!document.getElementById('close')")
                    evaluate(child, "setTimeout(()=>document.getElementById('close').click(),10);true")
                finally:
                    child.close()
                deadline = time.monotonic() + 5
                while evaluate(page, '(async()=>!!(await presentationOwner.inspect()).floatingWindow)()'):
                    if time.monotonic() >= deadline:
                        raise RuntimeError('Floating window did not retire')
                    time.sleep(.05)
            time.sleep(.3)
            assert subprocess.check_output(pid_command, text=True).strip() == pid
            print(json.dumps({'pid': pid, 'menuShowCloseCallbackCounts': counts, 'floatingWindowsClosed': 6}))
        finally:
            page.close()
    finally:
        subprocess.run(adb + ['forward', '--remove', 'tcp:' + port], check=True)


if __name__ == '__main__':
    main()
