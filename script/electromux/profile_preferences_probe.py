#!/usr/bin/env python3
"""Verify existing AW profile preferences survive a process restart, then restore them."""

import argparse
import json
from pathlib import Path
import shlex
import subprocess
import sys
import time
import uuid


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
    control_path = directory + '/profile-pref-probe.json'

    def adb(*command):
        return subprocess.check_output(['adb', '-s', args.serial, *command],
                                       text=True, timeout=25)

    def remote(code):
        return subprocess.check_output(
            ['ssh', '-o', 'BatchMode=yes', '-o', 'ConnectTimeout=8',
             '-p', str(args.ssh_port), args.ssh_host, 'python -c ' + shlex.quote(code)],
            text=True, timeout=20)

    def control():
        return json.loads(remote('import pathlib,json; '
            f'p=pathlib.Path({control_path!r}); '
            'print(json.dumps(json.loads(p.read_text()) if p.exists() else None))'))

    def restart():
        adb('shell', 'am', 'force-stop', package)
        adb('shell', 'am', 'start', '-W', '-n', package + '/org.electromux.host.HostActivity')
        rows = adb('shell', 'ps', '-A', '-o', 'PID,NAME').splitlines()[1:]
        return int(next(row.split()[0] for row in rows
                        if row.split(maxsplit=1)[1] == package))

    def wait_report(pid, phase=None):
        last = None
        for _ in range(40):
            try:
                last = json.loads(remote('import pathlib,json; '
                    f'p=pathlib.Path({directory!r}); '
                    'print(json.dumps(json.loads((p/"result.json").read_text()) '
                    'if (p/"result.json").exists() else None))'))
                if (last and last['pid'] == pid and (phase is None or
                        last.get('profilePrefsProbe', {}).get('phase') == phase)):
                    assert last['nativeProfilePrefs']['sameProfilePrefService'], last
                    return last
            except (json.JSONDecodeError, subprocess.CalledProcessError):
                pass
            time.sleep(.25)
        raise AssertionError(f'No completed preference phase {phase!r} for PID {pid}')

    # Recover our own interrupted probe before beginning another one.
    pending = control()
    if pending:
        if pending['action'] == 'restore':
            wait_report(restart(), 'verified')
        elif pending['action'] == 'write':
            adb('shell', 'am', 'force-stop', package)
            remote(f'import pathlib; pathlib.Path({control_path!r}).unlink()')
        else:
            raise RuntimeError('Unknown preference probe control; no mutation performed')

    # Wait for ordinary initialization to finish before staging the write.
    adb('shell', 'am', 'start', '-W', '-n', package + '/org.electromux.host.HostActivity')
    rows = adb('shell', 'ps', '-A', '-o', 'PID,NAME').splitlines()[1:]
    pid = int(next(row.split()[0] for row in rows if row.split(maxsplit=1)[1] == package))
    wait_report(pid)

    expected = directory + '/downloads-probe-' + uuid.uuid4().hex
    payload = json.dumps({'action': 'write', 'expected': expected})
    remote('import pathlib; '
           f'p=pathlib.Path({control_path!r}); '
           f'p.write_text({payload!r})')
    completed = False
    try:
        written_pid = restart()
        written = wait_report(written_pid, 'written')
        assert written['profilePrefsProbe']['commitCompleted'], written
        restored_pid = restart()
        restored = wait_report(restored_pid, 'verified')
        assert restored_pid != written_pid
        assert restored['profilePrefsProbe']['survivedProcessRestart'], restored
        assert restored['profilePrefsProbe']['originalRestored'], restored
        assert control() is None
        completed = True
        child = Path(__file__).with_name('context_ownership_probe.py')
        with (args.output / 'recovery.log').open('w') as log:
            subprocess.run([sys.executable, str(child), '--serial', args.serial,
                '--ssh-host', args.ssh_host, '--ssh-port', str(args.ssh_port),
                '--preload-registry-test', '--output', str(args.output / 'recovery')],
                stdout=log, stderr=subprocess.STDOUT, check=True, timeout=120)
        result = {'success': True, 'write_pid': written_pid, 'reload_pid': restored_pid,
                  'same_profile_pref_service': True, 'survived_process_restart': True,
                  'original_restored': True,
                  'write': written['profilePrefsProbe'],
                  'reload': restored['profilePrefsProbe'],
                  'recovery': json.loads((args.output / 'recovery/result.json').read_text())}
        (args.output / 'result.json').write_text(json.dumps(result, indent=2) + '\n')
        print(json.dumps({key: value for key, value in result.items() if key != 'recovery'}))
    finally:
        if not completed:
            pending = control()
            if pending and pending['action'] == 'restore':
                wait_report(restart(), 'verified')
            elif pending and pending['action'] == 'write':
                # No original value was saved: Node never began the mutation.
                adb('shell', 'am', 'force-stop', package)
                remote(f'import pathlib; pathlib.Path({control_path!r}).unlink()')
                restart()


if __name__ == '__main__':
    main()
