#!/usr/bin/env python3
"""Cold-start the bundled IPC demo, then finish/reopen its Activity in one process.

Requires adb and websocket-client. Stops the selected app; never injects touches.
"""
import argparse
import json
from pathlib import Path
import subprocess
import time
import urllib.request
import uuid

import websocket


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--serial', required=True)
    parser.add_argument('--package', default='org.electromux.termux')
    parser.add_argument('--activity', default='org.electromux.host.HostActivity')
    parser.add_argument('--reopens', type=int, default=5)
    parser.add_argument('--output', type=Path, required=True)
    args = parser.parse_args()
    if not 1 <= args.reopens <= 20:
        parser.error('--reopens must be between 1 and 20')

    def adb(*command):
        return subprocess.check_output(['adb', '-s', args.serial, *command],
                                       text=True, timeout=30).strip()

    component = args.package + '/' + args.activity
    report = {'success': False, 'package': args.package, 'warmReopens': []}
    port = None

    def pages():
        with urllib.request.urlopen(f'http://127.0.0.1:{port}/json/list', timeout=3) as response:
            return json.load(response)

    def evaluate(page, expression):
        connection = websocket.create_connection(page['webSocketDebuggerUrl'],
                                                  suppress_origin=True, timeout=4)
        try:
            connection.send(json.dumps({'id': 1, 'method': 'Runtime.evaluate', 'params': {
                'expression': expression, 'awaitPromise': True, 'returnByValue': True}}))
            while True:
                reply = json.loads(connection.recv())
                if reply.get('id') == 1:
                    if 'error' in reply or 'exceptionDetails' in reply.get('result', {}):
                        raise RuntimeError(reply)
                    return reply['result']['result'].get('value')
        finally:
            connection.close()

    def owner():
        deadline = time.monotonic() + 25
        while time.monotonic() < deadline:
            try:
                for page in pages():
                    if page['url'] != 'file:///android_asset/index.html':
                        continue
                    state = evaluate(page, 'window.presentationOwner?.inspect()')
                    if state and state['owner'] and state['owner']['visible']:
                        return page, state
            except (OSError, ValueError, RuntimeError, websocket.WebSocketException):
                pass  # Retired targets and new renderer sockets can overlap during teardown.
            time.sleep(.1)
        raise TimeoutError('No visible genuine IPC owner after Activity launch')

    try:
        adb('shell', 'am', 'force-stop', args.package)
        report['coldLaunch'] = adb('shell', 'am', 'start', '-W', '-n', component)
        browser_pid = adb('shell', 'pidof', args.package)
        report['browserPID'] = browser_pid
        port = adb('forward', 'tcp:0', 'localabstract:webview_devtools_remote_' + browser_pid)
        page, state = owner()
        report['coldOwner'] = state
        for iteration in range(args.reopens):
            previous = state['owner']
            marker = uuid.uuid4().hex
            evaluate(page, 'window.__demoStartupMarker=' + json.dumps(marker))
            started = time.monotonic()
            launch = adb('shell', 'am', 'start', '-W', '-f', '0x10008000', '-n', component)
            page, state = owner()
            assert adb('shell', 'pidof', args.package) == browser_pid, 'Browser process restarted'
            assert state['owner']['id'] != previous['id'], 'Old logical window reused after terminal finish'
            assert state['owner']['contentsId'] != previous['contentsId'], 'Old contents reused'
            assert evaluate(page, 'typeof window.__demoStartupMarker') == 'undefined', 'Old document retained'
            assert not evaluate(page, "!!document.querySelector('#enable-ipc')"), 'Manual IPC mode returned'
            report['warmReopens'].append({'iteration': iteration + 1, 'launch': launch,
                'elapsedSeconds': round(time.monotonic() - started, 3), 'previous': previous,
                'current': state})
        report['success'] = True
    except Exception as error:
        report['error'] = str(error)
        try:
            report['pagesOnFailure'] = pages()
        except Exception:
            pass
        raise
    finally:
        args.output.parent.mkdir(parents=True, exist_ok=True)
        args.output.write_text(json.dumps(report, indent=2) + '\n')
        if port is not None:
            adb('forward', '--remove', 'tcp:' + port)
    print(json.dumps({'success': True, 'browserPID': browser_pid,
                      'warmReopens': len(report['warmReopens'])}))


if __name__ == '__main__':
    main()
