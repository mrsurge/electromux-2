#!/usr/bin/env python3
"""Test native app permission checks through live WebView queries and request batches."""
import argparse
import json
from pathlib import Path
import shlex
import subprocess
import sys
import time
import urllib.request
import uuid
import websocket


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--serial', required=True)
    parser.add_argument('--ssh-host', required=True)
    parser.add_argument('--ssh-port', type=int, default=11234)
    parser.add_argument('--output', type=Path, required=True)
    args = parser.parse_args()
    args.output.mkdir(parents=True, exist_ok=True)
    package = 'org.electromux.termux'
    directory = '/data/data/org.electromux.termux/files/node-runtime'

    def adb(*command):
        return subprocess.check_output(['adb', '-s', args.serial, *command],
                                       text=True, timeout=25)

    def remote(code):
        return subprocess.check_output(['ssh', '-o', 'BatchMode=yes', '-o', 'ConnectTimeout=8',
            '-p', str(args.ssh_port), args.ssh_host, 'python -c ' + shlex.quote(code)],
            text=True, timeout=20)

    def read(name):
        return json.loads(remote('import pathlib,json; '
            f'p=pathlib.Path({(directory + "/" + name)!r}); '
            'print(p.read_text() if p.exists() else "null")'))

    def send(mode, requests=False):
        generation = uuid.uuid4().hex
        payload = json.dumps({'generation': generation, 'mode': mode, 'requests': requests})
        remote('import pathlib; '
            f'p=pathlib.Path({(directory + "/permission-probe.json")!r}); '
            f't=p.with_suffix(".tmp"); t.write_text({payload!r}); t.replace(p)')
        return generation

    def wait(generation, predicate=lambda value: True):
        last = None
        deadline = time.monotonic() + 40
        while time.monotonic() < deadline:
            try:
                last = read('permission-probe-result.json')
                if last and last.get('generation') == generation:
                    assert 'error' not in last, last
                    if predicate(last):
                        return last
            except (json.JSONDecodeError, subprocess.CalledProcessError):
                pass
            time.sleep(.25)
        raise AssertionError(last)

    rows = adb('shell', 'ps', '-A', '-o', 'PID,NAME').splitlines()[1:]
    pid = int(next(row.split()[0] for row in rows if row.split(maxsplit=1)[1] == package))
    report = read('result.json')
    assert report['pid'] == pid and report['nativePermissionChecks']['success'], report
    port = int(adb('forward', 'tcp:0', f'localabstract:webview_devtools_remote_{pid}'))
    connection = None
    identifier = 0

    def query():
        nonlocal identifier
        identifier += 1
        expression = ('Promise.all(["accelerometer","notifications"].map(async name=>'
                      '({name,state:(await navigator.permissions.query({name})).state})))')
        connection.send(json.dumps({'id': identifier, 'method': 'Runtime.evaluate',
            'params': {'expression': expression, 'awaitPromise': True, 'returnByValue': True}}))
        while True:
            reply = json.loads(connection.recv())
            if reply.get('id') == identifier:
                assert 'error' not in reply and 'exceptionDetails' not in reply['result'], reply
                return {item['name']: item['state'] for item in reply['result']['result']['value']}

    stages = {}
    try:
        pages = json.load(urllib.request.urlopen(f'http://127.0.0.1:{port}/json/list', timeout=5))
        page = next(p for p in pages if p['url'] == 'file:///android_asset/index.html')
        connection = websocket.create_connection(page['webSocketDebuggerUrl'],
                                                   suppress_origin=True, timeout=15)
        for mode in ('none', 'allow', 'deny-sensors', 'none'):
            generation = send(mode)
            status = wait(generation)
            renderer = query()
            expected = 'denied' if mode == 'deny-sensors' else 'granted'
            assert renderer == {'accelerometer': expected, 'notifications': 'denied'}, renderer
            assert status['sensors'] == expected and status['notifications'] == 'denied', status
            assert status['audio'] == 'prompt', status
            entry = {'renderer': renderer, 'status': status}
            if mode != 'none':
                entry['attribution'] = wait(generation, lambda value: value['sawCurrentDocument'])
                request = wait(send(mode, True))
                assert request['request']['results'] == [expected, 'granted', 'denied'], request
                assert request['request']['callbacks'] == 1, request
                entry['mixed_request'] = request
            stages[mode] = entry
    finally:
        if connection:
            connection.close()
        adb('forward', '--remove', f'tcp:{port}')
        try:
            clean = wait(send('none'))
            assert clean['mode'] == 'none'
        except Exception:
            # Probe handlers are process-local; restart after removing controls
            # if a failed pending diagnostic prevents a normal cleanup ack.
            adb('shell', 'am', 'force-stop', package)
            raise
        finally:
            remote('import pathlib; '
                f'p=pathlib.Path({directory!r}); '
                '[(p/n).unlink(missing_ok=True) for n in '
                '["permission-probe.json","permission-probe-result.json"]]')
            adb('shell', 'am', 'start', '-W', '-n', package + '/org.electromux.host.HostActivity')

    child = Path(__file__).with_name('context_ownership_probe.py')
    with (args.output / 'recovery.log').open('w') as log:
        subprocess.run([sys.executable, str(child), '--serial', args.serial,
            '--ssh-host', args.ssh_host, '--ssh-port', str(args.ssh_port),
            '--preload-registry-test', '--output', str(args.output / 'recovery')],
            stdout=log, stderr=subprocess.STDOUT, check=True, timeout=120)
    result = {'success': True, 'pid': pid, 'native_callback_fixture': True,
              'javascript_session_handler': False, 'stages': stages,
              'handler_cleared': True,
              'recovery': json.loads((args.output / 'recovery/result.json').read_text())}
    (args.output / 'result.json').write_text(json.dumps(result, indent=2) + '\n')
    print(json.dumps({'success': True, 'pid': pid, 'handler_cleared': True}))


if __name__ == '__main__':
    main()
