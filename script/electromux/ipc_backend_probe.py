#!/usr/bin/env python3
"""Verify the staged Android native IPC probe; this does not test ipcRenderer JS."""
import argparse
from collections import Counter
import json
from pathlib import Path
import shlex
import subprocess
import time
import urllib.request

import websocket


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--serial', required=True)
    parser.add_argument('--ssh-host', required=True)
    parser.add_argument('--ssh-port', type=int, default=11234)
    parser.add_argument('--port', type=int, default=19228)
    parser.add_argument('--output', type=Path, required=True)
    parser.add_argument('--result-path', default=(
        '/data/user/0/org.electromux.termux/app_webview/Default/'
        'electromux-ipc-backend-test/result.json'))
    args = parser.parse_args()
    args.output.mkdir(parents=True, exist_ok=True)
    package = 'org.electromux.termux'

    def adb(*command):
        return subprocess.check_output(['adb', '-s', args.serial, *command],
                                       text=True, timeout=25)

    pid = int(next(line.split()[0] for line in
                   adb('shell', 'ps', '-A', '-o', 'PID,NAME').splitlines()[1:]
                   if line.split(maxsplit=1)[1] == package))
    reference_socket = None
    reference_url = None
    forwarded = False
    request_id = 0

    def cdp(method, params):
        nonlocal request_id
        request_id += 1
        reference_socket.send(json.dumps({'id': request_id, 'method': method,
                                          'params': params}))
        deadline = time.monotonic() + 6
        while time.monotonic() < deadline:
            reply = json.loads(reference_socket.recv())
            if reply.get('id') == request_id:
                assert 'error' not in reply, reply
                assert not reply.get('result', {}).get('errorText'), reply
                return reply
        raise TimeoutError('Reference-page test navigation timed out')

    try:
        deadline = time.monotonic() + 70
        result = None
        while time.monotonic() < deadline:
            read = subprocess.run(
                ['ssh', '-o', 'BatchMode=yes', '-o', 'ConnectTimeout=8',
                 '-p', str(args.ssh_port), args.ssh_host,
                 'cat ' + shlex.quote(args.result_path)],
                text=True, capture_output=True, timeout=12)
            if read.returncode == 0:
                try:
                    candidate = json.loads(read.stdout)
                except json.JSONDecodeError:
                    candidate = {}
                if candidate.get('pid') == pid:
                    result = candidate
                    if result['phase'] == 'reference-ready' and not forwarded:
                        adb('forward', f'tcp:{args.port}',
                            f'localabstract:webview_devtools_remote_{pid}')
                        forwarded = True
                        pages = json.load(urllib.request.urlopen(
                            f'http://127.0.0.1:{args.port}/json/list', timeout=3))
                        reference = next(page for page in pages
                                         if page['url'] == 'file:///android_asset/index.html')
                        reference_url = reference['url']
                        reference_socket = websocket.create_connection(
                            reference['webSocketDebuggerUrl'],
                            suppress_origin=True, timeout=5)
                        # CDP is external negative-test orchestration only. The
                        # request and rejection use native ElectronApiIPC Mojo.
                        cdp('Page.navigate', {'url': result['referenceProbeUrl']})
                    if result['phase'] in ('complete', 'failed'):
                        break
            time.sleep(.5)
        else:
            raise TimeoutError(f'Native IPC fixture did not complete: {result}')
        (args.output / 'fixture.json').write_text(json.dumps(result, indent=2) + '\n')
        assert result['success'], result
        logs = adb('logcat', '-d', '-t', '6000')
        (args.output / 'logcat.log').write_text(logs)
        lines = logs.splitlines()
        for key in ('deniedChild', 'deniedReference'):
            info = result[key]
            assert any('ElectromuxIpcProbe phase=disconnected' in line and
                       f"pid={info['rendererPid']}" in line and
                       f"token={info['token']}".lower() in line.lower()
                       for line in lines), (key, info)
        expected = Counter((item['rendererPid'], item['token'], channel)
                           for item in result['rounds'] for channel in item['replies'])
        for (renderer_pid, token, channel), count in expected.items():
            observed = sum('ElectromuxIpcProbe phase=reply' in line and
                           f'pid={renderer_pid}' in line and
                           f'token={token}'.lower() in line.lower() and
                           f'channel={channel}' in line for line in lines)
            assert observed >= count, (renderer_pid, token, channel, observed, count)
        result.update(negativeNativeDisconnectsVerified=True,
                      positiveNativeRepliesVerified=True)
        (args.output / 'result.json').write_text(json.dumps(result, indent=2) + '\n')
        print(json.dumps(result, indent=2))
    finally:
        try:
            if reference_socket:
                try:
                    if reference_url:
                        cdp('Page.navigate', {'url': reference_url})
                finally:
                    reference_socket.close()
        finally:
            if forwarded:
                adb('forward', '--remove', f'tcp:{args.port}')


if __name__ == '__main__':
    main()
