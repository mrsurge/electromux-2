#!/usr/bin/env python3
"""Qualify staged menu-navigation-app using OS keys and read-only native state.

Requires explicit device-test authorization. Does not inject taps or gestures.
Stage the fixture separately; this driver owns/removes only its own ADB forward.
"""
import argparse
import http.client
import json
from pathlib import Path
import subprocess
import time
import traceback
import urllib.request
import websocket


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--serial', required=True)
    parser.add_argument('--output', type=Path, required=True)
    parser.add_argument('--cleanup-delay', type=float, default=0,
                        help='Seconds to hold menus before dismissing/activating them (0..10)')
    args = parser.parse_args()
    if not 0 <= args.cleanup_delay <= 10:
        parser.error('--cleanup-delay must be between 0 and 10 seconds')
    adb = ['adb', '-s', args.serial]
    report = {'success': False, 'checks': []}
    sock = None
    port = None
    request_id = 0

    def command(*values):
        return subprocess.check_output(adb + list(values), text=True).strip()

    def evaluate(code):
        nonlocal request_id
        request_id += 1
        sock.send(json.dumps({'id': request_id, 'method': 'Runtime.evaluate', 'params': {
            'expression': code, 'awaitPromise': True, 'returnByValue': True}}))
        while True:
            value = json.loads(sock.recv())
            if value.get('id') == request_id:
                assert 'error' not in value, value
                result = value['result']
                assert 'exceptionDetails' not in result, result
                return result['result'].get('value')

    def state():
        return evaluate('menuNavigationTest.inspect()')

    def panes(value):
        return value['presentation'].get('contextMenuPresentation', {}).get('keyboardPanes', [])

    def wait(predicate):
        deadline = time.monotonic() + 8
        while time.monotonic() < deadline:
            value = state()
            if predicate(value):
                return value
            time.sleep(.08)
        raise AssertionError(value)

    def key(name):
        if name in ('DPAD_LEFT', 'ESCAPE', 'ENTER', 'NUMPAD_ENTER', 'BACK'):
            time.sleep(args.cleanup_delay)
        command('shell', 'input', 'keyevent', 'KEYCODE_' + name)
        time.sleep(.12)

    def focus(label, depth=1):
        return wait(lambda value: len(panes(value)) == depth and panes(value)[-1]['focusedLabel'] == label)

    def open_menu(kind='normal'):
        evaluate('menuNavigationTest.open(' + json.dumps(kind) + ')')
        return wait(lambda value: len(panes(value)) == 1)

    def closed():
        return wait(lambda value: not panes(value) and value['focused'])

    def check(name):
        report['checks'].append(name)

    def capture(suffix):
        path = args.output.with_name(args.output.stem + '-' + suffix + '.png')
        with path.open('wb') as out:
            subprocess.run(adb + ['exec-out', 'screencap', '-p'], stdout=out, check=True)
        report.setdefault('screenshots', []).append(str(path))

    try:
        pid = command('shell', 'pidof', 'org.electromux.termux')
        assert pid.isdigit(), pid
        port = command('forward', 'tcp:0', 'localabstract:webview_devtools_remote_' + pid)
        deadline = time.monotonic() + 12
        target = None
        targets = []
        while time.monotonic() < deadline:
            try:
                with urllib.request.urlopen('http://127.0.0.1:' + port + '/json/list', timeout=2) as response:
                    targets = json.load(response)
            except (OSError, http.client.HTTPException):
                time.sleep(.1)
                continue
            target = next((t for t in targets if t.get('title') == 'Electromux menu navigation qualification'), None)
            if target:
                break
            time.sleep(.1)
        assert target, targets
        sock = websocket.create_connection(target['webSocketDebuggerUrl'], suppress_origin=True, timeout=10)
        time.sleep(.5)
        evaluate('menuNavigationTest.close()')
        wait(lambda value: not panes(value))
        original = state()
        open_menu()
        key('DPAD_DOWN'); focus('First')
        key('DPAD_DOWN'); value = focus('Check'); assert panes(value)[0]['eligibleRows'] == 5
        check('down-skips-disabled-hidden-separator')
        key('MOVE_HOME'); focus('First'); key('DPAD_UP'); focus('Radio B')
        key('DPAD_DOWN'); focus('First'); key('MOVE_END'); focus('Radio B')
        key('DPAD_RIGHT'); assert len(panes(state())) == 1
        check('wrap-home-end-right-on-leaf')
        key('MOVE_HOME'); key('DPAD_DOWN'); key('DPAD_DOWN'); focus('More   ▸')
        key('DPAD_RIGHT'); focus('Nested', 2)
        key('DPAD_DOWN'); focus('Deeper   ▸', 2); key('DPAD_RIGHT'); focus('Deep leaf', 3)
        capture('nested-focus')
        key('DPAD_LEFT'); focus('Deeper   ▸', 2); key('ESCAPE'); focus('More   ▸')
        check('right-enters-deep-submenus-left-escape-restore-parent')
        key('DPAD_RIGHT'); focus('Nested', 2); key('ENTER'); value = closed()
        assert value['actions'][-1]['id'] == 'nested' and value['actions'][-1]['accelerator']
        assert value['actions'][-1]['owner'] == value['window']
        assert value['callbacks'] == original['callbacks'] + 1 and value['closes'] == original['closes'] + 1
        check('enter-activates-once-original-owner-keyboard-event-and-completion')
        before = value
        open_menu(); key('ESCAPE'); value = closed()
        assert value['actions'] == before['actions'] and value['callbacks'] == before['callbacks'] + 1
        check('root-escape-restores-owner-without-command')
        open_menu(); key('DPAD_DOWN'); key('DPAD_DOWN'); focus('Check')
        time.sleep(args.cleanup_delay)
        command('shell', 'input', 'keycombination', '-t', '60', 'KEYCODE_CTRL_LEFT', 'KEYCODE_ENTER')
        value = closed(); assert value['actions'][-1]['id'] == 'check' and value['actions'][-1]['checked']
        assert value['actions'][-1]['control'] and value['actions'][-1]['accelerator']
        check('checkbox-original-state-and-keyboard-modifiers')
        open_menu(); key('MOVE_END'); key('NUMPAD_ENTER'); value = closed()
        assert value['actions'][-1]['id'] == 'radio-b' and value['actions'][-1]['checked']
        check('radio-and-numpad-enter')
        open_menu('long'); key('MOVE_END'); value = focus('Long item 44')
        value = wait(lambda v: panes(v)[0].get('focusedRowVisible') and panes(v)[0]['scrollY'] > 0)
        capture('long-menu-end')
        key('DPAD_UP'); focus('Long item 42'); key('MOVE_HOME'); focus('Long item 0')
        wait(lambda v: panes(v)[0].get('focusedRowVisible'))
        key('MOVE_END'); key('ENTER'); value = closed(); assert value['actions'][-1]['id'] == 'long-44'
        check('long-menu-focus-scrolls-and-skips-disabled')
        open_menu('disabled'); before = state(); key('DPAD_DOWN'); key('ENTER')
        value = state(); assert panes(value)[0]['eligibleRows'] == 0 and value['actions'] == before['actions']
        key('ESCAPE'); closed(); check('disabled-only-menu-does-not-activate')
        open_menu(); key('DPAD_DOWN'); before = state()
        time.sleep(args.cleanup_delay)
        evaluate('menuNavigationTest.mutate()'); value = wait(lambda v: not panes(v))
        assert value['actions'] == before['actions']; check('model-update-retires-keyboard-pane')
        open_menu(); key('MOVE_HOME'); key('DPAD_DOWN'); key('DPAD_DOWN'); key('DPAD_RIGHT'); focus('Nested', 2)
        key('BACK'); focus('More   ▸'); key('BACK'); closed(); check('android-back-closes-one-level')
        report['final'] = state()
        report['success'] = True
    except Exception:
        report['error'] = traceback.format_exc()
        if sock:
            try:
                report['failureState'] = state()
                capture('failure')
            except Exception:
                pass
    finally:
        if sock:
            sock.close()
        if port:
            command('forward', '--remove', 'tcp:' + port)
        args.output.write_text(json.dumps(report, indent=2) + '\n')
    print(json.dumps({'success': report['success'], 'checks': report['checks'], 'error': report.get('error')}))
    return 0 if report['success'] else 1


if __name__ == '__main__':
    raise SystemExit(main())
