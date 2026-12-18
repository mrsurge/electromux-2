#!/usr/bin/env python3
"""Exercise the bundled background-session controls; the operator taps notification Stop."""
import argparse
import json
from pathlib import Path
import subprocess
import time

from test_android_blur_detach import connect, evaluate

PACKAGE = 'org.electromux.termux'
ACTIVITY = PACKAGE + '/org.electromux.host.HostActivity'
SERVICE = 'org.electromux.host.HostSessionService'


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--serial', required=True)
    parser.add_argument('--output', type=Path, required=True)
    args = parser.parse_args()
    adb = ['adb', '-s', args.serial]

    def shell(*command):
        return subprocess.check_output([*adb, 'shell', *command], text=True)

    def observe(label, foreground, awake):
        deadline = time.monotonic() + 8
        while True:
            services = shell('dumpsys', 'activity', 'services', PACKAGE)
            power = shell('dumpsys', 'power')
            active = SERVICE in services and 'isForeground=true' in services
            held = any('PARTIAL_WAKE_LOCK' in line and "'Electromux:UserSession'" in line
                       for line in power.splitlines())
            if (active, held) == (foreground, awake):
                checks[label] = {'foregroundService': active, 'cpuLock': held}
                break
            if time.monotonic() >= deadline:
                raise AssertionError((label, active, held, services[:3000]))
            time.sleep(.15)

    checks = {}
    pid = shell('pidof', PACKAGE).strip()
    port = subprocess.check_output([*adb, 'forward', 'tcp:0', 'localabstract:webview_devtools_remote_'+pid],
                                   text=True).strip()
    page = None
    owns = False
    try:
        page = connect(port, 'file:///android_asset/index.html')

        def action(name, awake=False):
            return evaluate(page, 'presentationOwner.session('+json.dumps(name)+','+json.dumps(awake)+')')

        assert action('inspect') == {'active': False, 'awake': False}
        assert action('start') == {'active': True, 'awake': False}
        owns = True
        observe('default', True, False)
        duplicate = evaluate(page, "presentationOwner.session('start').then(()=>'',e=>String(e))")
        assert 'already' in duplicate, duplicate
        assert action('awake', True)['awake']
        observe('awake', True, True)
        assert not action('awake', False)['awake']
        observe('sleep-allowed', True, False)
        assert action('awake', True)['awake']
        shell('input', 'keyevent', 'HOME')
        time.sleep(1)
        background = evaluate(page, "presentationOwner.session('start').then(()=>'',e=>String(e))")
        assert 'resumed Activity' in background, background
        observe('after-home', True, True)
        shell('am', 'start', '--activity-reorder-to-front', '-W', '-n', ACTIVITY)
        assert shell('pidof', PACKAGE).strip() == pid
        assert action('inspect') == {'active': True, 'awake': True}
        assert not action('stop')['active']
        observe('app-stop', False, False)
        assert action('start')['active']
        assert action('awake', True)['awake']
        observe('before-notification-stop', True, True)
        shell('cmd', 'statusbar', 'expand-notifications')
        print('READY: tap Stop on Electromux background session', flush=True)
        deadline = time.monotonic() + 600
        while action('inspect')['active']:
            if time.monotonic() > deadline:
                raise TimeoutError('Waiting for notification Stop')
            time.sleep(.5)
        observe('notification-stop', False, False)
        assert evaluate(page, "JSON.parse(document.querySelector('#presentation-result').textContent).reason") == 'stop'
        owns = False
        args.output.write_text(json.dumps({'pid': pid, 'checks': checks, 'manualStop': True}, indent=2)+'\n')
    finally:
        try:
            if page and owns:
                evaluate(page, "presentationOwner.session('stop')")
        finally:
            if page:
                page.close()
            shell('cmd', 'statusbar', 'collapse')
            subprocess.run([*adb, 'forward', '--remove', 'tcp:'+port], check=True)


if __name__ == '__main__':
    main()
