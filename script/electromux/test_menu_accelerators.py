#!/usr/bin/env python3
"""Drive the ordinary menu-accelerators-app fixture through OS key events.

Start Electron and the fixture first. --directory is the fixture result directory.
Use --x11 inside the same X session on Linux; for Android use --adb-serial plus
--ssh-host and --ssh-port to read/write through Termux. No touch input.
"""
import argparse
import json
import subprocess
import time
from pathlib import Path


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    transport = parser.add_mutually_exclusive_group(required=True)
    transport.add_argument('--x11', action='store_true')
    transport.add_argument('--adb-serial')
    parser.add_argument('--directory', required=True)
    parser.add_argument('--ssh-host')
    parser.add_argument('--ssh-port', type=int, default=11234)
    args = parser.parse_args()

    def read(name):
        if not args.ssh_host:
            path = Path(args.directory) / name
            return json.loads(path.read_text()) if path.exists() else None
        code = ('from pathlib import Path\n'
                f'p=Path({args.directory!r})/{name!r}\n'
                'print(p.read_text() if p.exists() else "null")\n')
        return json.loads(subprocess.check_output(
            ['ssh', '-o', 'BatchMode=yes', '-p', str(args.ssh_port),
             args.ssh_host, 'python -'], input=code, text=True))

    def ack(identifier):
        value = json.dumps({'id': identifier})
        if not args.ssh_host:
            (Path(args.directory) / 'ack.json').write_text(value)
            return
        code = (f'from pathlib import Path\np=Path({args.directory!r})/"ack.json"\n'
                f'p.write_text({value!r})\n')
        subprocess.run(['ssh', '-o', 'BatchMode=yes', '-p', str(args.ssh_port),
                        args.ssh_host, 'python -'], input=code, text=True, check=True)

    last = 0
    deadline = time.monotonic() + 120
    while time.monotonic() < deadline:
        result = read('result.json')
        if result is not None:
            print(json.dumps(result, indent=2))
            return 0 if result.get('success') else 1
        request = read('request.json')
        if not request or request['id'] == last:
            time.sleep(.05)
            continue
        key = request['key']
        if len(key) != 1 or not ('A' <= key <= 'Z') or request['modifiers'] != 10:
            raise ValueError('Only bounded Ctrl+Shift+A-Z fixture input is supported')
        if args.x11:
            window = subprocess.check_output(['xdotool', 'search', '--name',
                '^Electromux accelerator qualification$'], text=True).splitlines()[-1]
            subprocess.run(['xdotool', 'windowfocus', '--sync', window], check=True)
            subprocess.run(['xdotool', 'key', '--clearmodifiers', 'ctrl+shift+' + key.lower()], check=True)
        else:
            subprocess.run(['adb', '-s', args.adb_serial, 'shell', 'input', 'keycombination',
                '-t', '60', 'KEYCODE_CTRL_LEFT', 'KEYCODE_SHIFT_LEFT', 'KEYCODE_' + key], check=True)
        ack(request['id'])
        last = request['id']
    raise TimeoutError('No final fixture result')


if __name__ == '__main__':
    raise SystemExit(main())
