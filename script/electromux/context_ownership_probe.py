#!/usr/bin/env python3
"""Verify the opt-in AW context factory across native view replacement."""

import argparse
import json
import re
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
    parser.add_argument('--ssh-port', default=11234, type=int)
    parser.add_argument('--output', type=Path, required=True)
    parser.add_argument('--cookie-test', action='store_true',
                        help='Verify real Electron cookie notifications on the AW context')
    parser.add_argument('--ui-node-test', action='store_true',
                        help='Verify UI-task/libuv wakeup and Node continuity across recovery')
    parser.add_argument('--cookie-binding-test', action='store_true',
                        help='Also verify real native Cookies promises and change events')
    parser.add_argument('--preload-registry-test', action='store_true',
                        help='Verify shared native Session preload validation and recovery')
    parser.add_argument('--session-core-test', action='store_true',
                        help='Verify actual native Session core identity on the default AW context')
    parser.add_argument('--session-network-test', action='store_true',
                        help='Verify cache/connection diagnostics; stage the one-shot marker before launch')
    parser.add_argument('--browser-app-test', action='store_true',
                        help='Verify the ordinary Session/bootstrap app through Activity/renderer recovery')
    parser.add_argument('--borrowed-web-contents-test', action='store_true',
                        help='Also verify the internal native WebContents ownership probe')
    parser.add_argument('--window-surfaces-test', action='store_true',
                        help='Verify native AW surface creation, presentation and owner teardown')
    parser.add_argument('--history-test', action='store_true',
                        help='Verify actual programmatic navigationHistory and restore')
    parser.add_argument('--navigation-order-test', action='store_true',
                        help='Verify queued navigation survives the previous page stop')
    parser.add_argument('--frame-lifetime-test', action='store_true',
                        help='Verify actual WebFrameMain identity and disposal')
    parser.add_argument('--frame-events-test', action='store_true',
                        help='Verify frame-created, dom-ready and lazy frame access')
    parser.add_argument('--web-contents-init-test', action='store_true',
                        help='Verify original WebContents JS initialization and creation ordering')
    parser.add_argument('--renderer-client-test', action='store_true',
                        help='Match AW renderer extension callbacks to actual frame tokens/PIDs')
    parser.add_argument('--electron-frame-test', action='store_true',
                        help='Verify actual ElectronFrame script round trips and lifetime rejection')
    parser.add_argument('--load-file-test', action='store_true',
                        help='Verify the ordinary load-file app and Node continuity through recovery')
    parser.add_argument('--browser-window-test', action='store_true',
                        help='Verify public native BrowserWindow/WebContents navigation core')
    parser.add_argument('--base-window-test', action='store_true',
                        help='Verify the actual public native BaseWindow binding')
    parser.add_argument('--window-lifecycle-test', action='store_true',
                        help='Also verify actual native WindowList/close observers on AW surfaces')
    args = parser.parse_args()
    app_fixture = (args.load_file_test or args.history_test or
                   args.navigation_order_test or args.frame_lifetime_test or
                   args.frame_events_test or args.web_contents_init_test or args.renderer_client_test or
                   args.electron_frame_test)
    if app_fixture:
        args.browser_app_test = True
    if args.window_lifecycle_test:
        args.window_surfaces_test = True
    if sum((args.load_file_test, args.history_test, args.navigation_order_test,
            args.frame_lifetime_test, args.frame_events_test, args.web_contents_init_test,
            args.renderer_client_test, args.electron_frame_test)) > 1:
        parser.error('Choose one app fixture')
    if app_fixture and (args.browser_window_test or args.base_window_test or
                               args.window_surfaces_test or args.borrowed_web_contents_test):
        parser.error('Choose one app or window fixture')
    if args.browser_window_test and (args.base_window_test or args.window_surfaces_test):
        parser.error('Choose one window fixture')
    if args.base_window_test and args.window_surfaces_test:
        parser.error('Choose the BaseWindow or raw-surface fixture')
    if (args.window_surfaces_test or args.base_window_test or args.browser_window_test) and args.borrowed_web_contents_test:
        parser.error('Surface creation and single-view ownership diagnostics require separate runs')
    if args.window_surfaces_test or args.base_window_test or args.browser_window_test:
        args.browser_app_test = True
    if args.borrowed_web_contents_test:
        args.browser_app_test = True
    if args.session_network_test:
        args.session_core_test = True
    if args.session_core_test:
        args.preload_registry_test = True
    if args.preload_registry_test:
        args.cookie_binding_test = True
    if args.cookie_binding_test:
        args.ui_node_test = True
        args.cookie_test = True
    if args.browser_app_test and args.ui_node_test:
        parser.error('Browser app mode replaces the diagnostic Node entry; choose one mode')
    args.output.mkdir(parents=True, exist_ok=True)
    package = 'org.electromux.termux'

    def adb(*command):
        return subprocess.check_output(['adb', '-s', args.serial, *command],
                                       text=True, timeout=25)

    def state():
        return json.loads(subprocess.check_output(
            ['ssh', '-o', 'BatchMode=yes', '-o', 'ConnectTimeout=8',
             '-p', str(args.ssh_port), args.ssh_host,
             'cat /data/data/org.electromux.termux/files/context-ownership.json'],
            text=True, timeout=15))

    def host_pid():
        return int(next(line.split()[0] for line in
                        adb('shell', 'ps', '-A', '-o', 'PID,NAME').splitlines()[1:]
                        if line.split(maxsplit=1)[1] == package))

    def node_state():
        code = ('import json,pathlib; '
                'p=pathlib.Path("/data/data/org.electromux.termux/files/node-runtime"); '
                'print(json.dumps({n:json.loads((p/n).read_text()) for n in '
                '["result.json","heartbeat.json","ui-loop.json"]}))')
        return json.loads(subprocess.check_output(
            ['ssh', '-o', 'BatchMode=yes', '-o', 'ConnectTimeout=8',
             '-p', str(args.ssh_port), args.ssh_host, 'python -c ' + shlex.quote(code)],
            text=True, timeout=15))

    def wait_for(predicate, read=state):
        last = None
        for _ in range(30):
            try:
                last = read()
            except (json.JSONDecodeError, subprocess.CalledProcessError) as error:
                last = str(error)
                time.sleep(.25)
                continue
            if predicate(last):
                return last
            time.sleep(.25)
        raise AssertionError(last)

    pid = host_pid()
    before = wait_for(lambda value: value['pid'] == pid)
    assert before['awOwnsWebContents'] and before['usesDefaultContext'], before
    assert before['contextsCreated'] == 1, before
    assert not before['electronSessionImplemented'], before
    app_fixture_before = None
    if app_fixture:
        stem = ('electron-frame' if args.electron_frame_test else
                'renderer-client' if args.renderer_client_test else
                'web-contents-init' if args.web_contents_init_test else
                'frame-events' if args.frame_events_test else
                'frame-lifetime' if args.frame_lifetime_test else
                'navigation-order' if args.navigation_order_test else
                'history' if args.history_test else 'load-file')
        app_fixture_path = before['contextPath'] + '/electromux-' + stem + '-test/result.json'

        def app_fixture_state():
            code = 'import pathlib; print(pathlib.Path(' + repr(app_fixture_path) + ').read_text())'
            return json.loads(subprocess.check_output(
                ['ssh', '-o', 'BatchMode=yes', '-o', 'ConnectTimeout=8',
                 '-p', str(args.ssh_port), args.ssh_host,
                 'python -c ' + shlex.quote(code)], text=True, timeout=15))

        app_fixture_before = wait_for(lambda value: value.get('pid') == pid and
                               value.get('phase') in ('complete', 'failed'), app_fixture_state)
        assert app_fixture_before['success'], app_fixture_before
        keys = ('roundTrips', 'structuredClone', 'largePayload', 'asyncAndErrors',
                'isolatedWorlds', 'navigationInvalidatesReply', 'destructionInvalidatesReply',
                'referenceDenied') if args.electron_frame_test else (
                'upstreamPageJavaScript', 'nativeFrames', 'defaultSession') if args.renderer_client_test else (
                'originalJsInitialization', 'creationOrdering', 'nativeLookupIdentity',
                'destroyedIdentity') if args.web_contents_init_test else (
                'lazyFrameAccessor', 'childCreatedBeforeDomReady', 'mainFrameDomReady',
                'staleAccessorSafe', 'destroyedFramesInvalidated') if args.frame_events_test else (
                'identity', 'frameTree', 'childDisposal', 'navigationSwap',
                'windowDisposal') if args.frame_lifetime_test else (
                'unsupportedSchemeRejected', 'immediateDestructionRejected') if args.navigation_order_test else (
                'nativeHistory', 'restorePromises', 'serializedPageState',
                'validationAndRemoval', 'clearAndOffsets') if args.history_test else (
                'originalHelperSemantics', 'relativeResources', 'fileFailureAndRecovery', 'rendererJavaScript')
        assert all(app_fixture_before[key] for key in keys), app_fixture_before
        if args.navigation_order_test:
            assert app_fixture_before['iterations'] == 100, app_fixture_before
    renderer_hooks = None
    if args.renderer_client_test:
        def renderer_events():
            events = []
            for line in adb('logcat', '-d', '-v', 'brief', '-t', '20000').splitlines():
                match = re.search(r'ElectromuxAwRenderer phase=(\S+) pid=(\d+)(?: token=([0-9A-Fa-f]+))?', line)
                if match:
                    events.append({'phase': match[1], 'pid': int(match[2]),
                                   'token': (match[3] or '').lower()})
            return events

        events = renderer_events()
        for frame in app_fixture_before['frames']:
            assert any(e['phase'] == 'thread-start' and e['pid'] == frame['rendererPid']
                       for e in events), (frame, events)
            for phase in ('frame-created', 'document-start'):
                assert any(e['phase'] == phase and e['pid'] == frame['rendererPid'] and
                           e['token'] == frame['token'].lower() for e in events), (frame, phase, events)
        renderer_hooks = {'frame_callbacks_verified': True, 'before': events}
    browser_app_before = None
    window_snapshots = []
    if args.window_surfaces_test or args.base_window_test or args.browser_window_test:
        diagnostic = ('browser-windows' if args.browser_window_test else
                      'base-windows' if args.base_window_test else 'window-surfaces')
        window_path = before['contextPath'] + '/electromux-' + diagnostic + '-test/result.json'

        def window_state():
            code = 'import pathlib; print(pathlib.Path(' + repr(window_path) + ').read_text())'
            return json.loads(subprocess.check_output(
                ['ssh', '-o', 'BatchMode=yes', '-o', 'ConnectTimeout=8',
                 '-p', str(args.ssh_port), args.ssh_host,
                 'python -c ' + shlex.quote(code)], text=True, timeout=15))

        initial_windows = wait_for(lambda value: value.get('pid') == pid and
                                  value.get('phase') == 'await-owner-teardown', window_state)
        assert initial_windows['success'], initial_windows
        keys = ('preReadyRejected', 'readyWithActivity', 'actualBaseWindow',
                'nativeCloseEvents', 'identity', 'ownerCascade', 'gcPinned', 'unreferencedGC') if args.base_window_test else (
                'preReadyRejected', 'readyWithActivity', 'rendererJavaScript',
                'ownerCascade', 'showHideStable', 'destroyOnce')
        if args.browser_window_test:
            keys = ('preReadyRejected', 'readyWithActivity', 'actualBrowserWindow',
                    'actualJsInit', 'rendererJavaScript', 'sessionIdentity',
                    'nativeCloseEvents', 'ownerCascade', 'navigationPromises', 'gcPinned')
        assert all(initial_windows[key] for key in keys), initial_windows
        window_snapshots.append(initial_windows)
    borrowed_snapshots = []
    if args.borrowed_web_contents_test:
        borrowed_path = before['contextPath'] + '/electromux-web-contents-test/result.json'

        def borrowed_state():
            code = 'import pathlib; print(pathlib.Path(' + repr(borrowed_path) + ').read_text())'
            return json.loads(subprocess.check_output(
                ['ssh', '-o', 'BatchMode=yes', '-o', 'ConnectTimeout=8',
                 '-p', str(args.ssh_port), args.ssh_host,
                 'python -c ' + shlex.quote(code)], text=True, timeout=15))

        def check_borrowed(previous=None):
            value = wait_for(lambda result: result.get('pid') == pid and
                             result.get('success') and len(result.get('activeIds', [])) == 1 and
                             (previous is None or (previous['activeIds'][0] in result['destroyed'] and
                              result['activeIds'][0] != previous['activeIds'][0])), borrowed_state)
            assert value['gcPinned'] and value['mixedWrapperRejection'], value
            assert value['stableLookup'] and value['sessionIdentity'], value
            borrowed_snapshots.append(value)
            return value

        borrowed_before = check_borrowed()
    if args.browser_app_test:
        result_path = before['contextPath'] + '/electromux-bootstrap-test/result.json'

        def browser_app_state():
            code = ('import json,pathlib; print(pathlib.Path(' + repr(result_path) +
                    ').read_text())')
            return json.loads(subprocess.check_output(
                ['ssh', '-o', 'BatchMode=yes', '-o', 'ConnectTimeout=8',
                 '-p', str(args.ssh_port), args.ssh_host,
                 'python -c ' + shlex.quote(code)], text=True, timeout=15))

        browser_app_before = wait_for(
            lambda value: value.get('pid') == pid and value.get('success'), browser_app_state)
        assert all(browser_app_before[key] for key in ('ordinaryElectronApp',
            'actualApp', 'readyPromise', 'sessionCreatedOnce', 'stableDefaultSession',
            'actualSessionInit', 'preloadRegistry', 'sessionFetch', 'netFetch',
            'protocolHandle', 'httpFetch', 'chromiumSessionCookies')), browser_app_before
        assert not browser_app_before['browserWindow'], browser_app_before
        assert not browser_app_before['rendererIpc'], browser_app_before
    node_before = None
    if args.ui_node_test:
        node_before = wait_for(lambda value: all(v['pid'] == pid for v in value.values()),
                               node_state)
        assert node_before['result.json']['executionThread'] == 'browser-ui', node_before
        assert node_before['result.json']['nativeAddon'] == 'napi-ok', node_before
        assert node_before['ui-loop.json']['success'], node_before
        assert node_before['ui-loop.json']['nativeUiTask'], node_before
        assert node_before['ui-loop.json']['promiseAndNextTick'], node_before
        if args.cookie_binding_test:
            binding = node_before['result.json']['nativeCookies']
            assert all(binding[key] for key in ('success', 'promise', 'getSetRemove',
                       'flushStore', 'invalidUrlRejected', 'eventEmitter')), binding
            assert any(not item['removed'] for item in binding['changedEvents']), binding
            assert any(item['removed'] for item in binding['changedEvents']), binding
        if args.preload_registry_test:
            registry = node_before['result.json']['nativePreloads']
            assert all(registry[key] for key in ('success', 'validation', 'urlFilters',
                       'originFallback', 'workerScopeMatching', 'generatedId',
                       'legacyValidation', 'idempotentAttach', 'unregister')), registry
            assert not registry['scriptsExecuted'], registry
            ids = node_before['heartbeat.json']['preloadIds']
            assert registry['sentinel'] in ids and len(ids) == registry['expectedCount'], ids
        if args.session_core_test:
            session = node_before['result.json']['nativeSession']
            assert all(session[key] for key in ('success', 'actualNativeClass',
                'stableIdentity', 'stableCookies', 'persistentDefaultProfile',
                'storagePath', 'constructorRejected')), session
            assert not session['browserBootstrap'], session
            assert node_before['heartbeat.json']['sessionStable'], node_before
            assert node_before['heartbeat.json']['sessionCookiesStable'], node_before
        if args.session_network_test:
            network = node_before['result.json']['nativeSessionNetwork']
            assert all(network[key] for key in ('success', 'promise',
                'flushStorageData', 'clearCache', 'closeAllConnections')), network
            assert network['cacheSize'] >= 0 and network['clearedSize'] >= 0, network
    if args.cookie_test:
        assert before.get('electronCookieNotifier'), before
        port = int(adb('forward', 'tcp:0', f'localabstract:webview_devtools_remote_{pid}').strip())
        connection = None
        cookie = 'electromux-session-probe-' + uuid.uuid4().hex
        try:
            pages = json.load(urllib.request.urlopen(f'http://127.0.0.1:{port}/json/list', timeout=5))
            page = next(page for page in pages if page['url'] == 'file:///android_asset/index.html')
            connection = websocket.create_connection(page['webSocketDebuggerUrl'],
                                                       suppress_origin=True, timeout=10)

            def cdp(identifier, method, params):
                connection.send(json.dumps({'id': identifier, 'method': method, 'params': params}))
                while True:
                    reply = json.loads(connection.recv())
                    if reply.get('id') == identifier:
                        assert 'error' not in reply, reply
                        return reply.get('result', {})

            result = cdp(1, 'Network.setCookie', {
                'name': cookie, 'value': 'owned-diagnostic',
                'url': 'https://electromux-session.test/', 'secure': True})
            assert result.get('success'), result
        finally:
            if connection:
                try:
                    cdp(2, 'Network.deleteCookies', {
                        'name': cookie, 'url': 'https://electromux-session.test/'})
                finally:
                    connection.close()
            adb('forward', '--remove', f'tcp:{port}')
    adb('shell', 'am', 'start', '-W', '--activity-clear-top', '-n',
        package + '/org.electromux.host.HostActivity')
    recreated = wait_for(lambda value: value['pid'] == pid and
                         value['surfaceId'] != before['surfaceId'])
    if args.borrowed_web_contents_test:
        borrowed_recreated = check_borrowed(borrowed_before)
    if args.window_surfaces_test or args.base_window_test or args.browser_window_test:
        recreated_windows = wait_for(lambda value: value.get('phase') == 'complete', window_state)
        assert recreated_windows['success'] and recreated_windows['activityTeardown'], recreated_windows
        assert recreated_windows['recreatedFactory'], recreated_windows
        if args.window_lifecycle_test:
            assert all(recreated_windows.get(key) for key in ('nativeWindowLifecycle',
                'nativeWindowList', 'nativeCloseCancellation', 'nativeForcedDestruction')), recreated_windows
        window_snapshots.append(recreated_windows)
    if args.cookie_test:
        assert recreated['cookieChangeEvents'] > before['cookieChangeEvents'], recreated
    probe = Path(__file__).with_name('renderer_recovery_probe.py')
    with (args.output / 'renderer-recovery.log').open('w') as log:
        subprocess.run([sys.executable, str(probe), '--serial', args.serial,
                        '--output', str(args.output / 'renderer-recovery')],
                       stdout=log, stderr=subprocess.STDOUT, check=True, timeout=90)
    recovered = wait_for(lambda value: value['pid'] == pid and
                         value['surfaceId'] != recreated['surfaceId'])
    if args.renderer_client_test:
        renderer_recovery = json.loads((args.output / 'renderer-recovery' / 'recovery-result.json').read_text())
        def sandbox_pids(snapshot):
            return {int(row['pid']) for row in snapshot['processes'] if ':sandboxed_process' in row['name']}
        replacement_pids = sandbox_pids(renderer_recovery['after']) - sandbox_pids(renderer_recovery['before'])
        assert replacement_pids, renderer_recovery
        events = renderer_events()
        for renderer_pid in replacement_pids:
            for phase in ('thread-start', 'frame-created', 'document-start'):
                assert any(e['pid'] == renderer_pid and e['phase'] == phase for e in events), (renderer_pid, phase, events)
        renderer_hooks.update({'replacement_renderers': sorted(replacement_pids), 'after': events})
    if args.borrowed_web_contents_test:
        check_borrowed(borrowed_recreated)
    assert host_pid() == pid
    for value in (recreated, recovered):
        assert value['contextId'] == before['contextId'], value
        assert value['contextPath'] == before['contextPath'], value
        assert value['contextsCreated'] == 1, value
        assert value['awOwnsWebContents'] and value['usesDefaultContext'], value
    result = {'success': True, 'before': before, 'after_activity_recreation': recreated,
              'after_renderer_recovery': recovered, 'same_context': True,
              'distinct_replacement_web_contents': True,
              'real_electron_cookie_notifications': args.cookie_test,
              'real_electron_cookie_binding': args.cookie_binding_test,
              'native_session_preload_registry': args.preload_registry_test,
              'native_session_core': args.session_core_test,
              'native_session_network': args.session_network_test,
              'ordinary_electron_browser_app': args.browser_app_test,
              'electron_browser_window_implemented': False}
    if args.borrowed_web_contents_test:
        result['borrowed_web_contents'] = borrowed_snapshots
    if renderer_hooks is not None:
        result['renderer_client_hooks'] = renderer_hooks
    if args.window_surfaces_test or args.base_window_test or args.browser_window_test:
        final_windows = window_state()
        assert final_windows['pid'] == pid and final_windows['success'], final_windows
        assert final_windows['ticks'] >= recreated_windows['ticks'], final_windows
        window_snapshots.append(final_windows)
        result['browser_windows' if args.browser_window_test else
               'base_windows' if args.base_window_test else 'window_surfaces'] = window_snapshots
        result['native_browser_window_core'] = args.browser_window_test
    if args.browser_app_test:
        browser_app_after = wait_for(lambda value: value.get('pid') == pid and
                                    value.get('ticks', 0) > browser_app_before['ticks'],
                                    browser_app_state)
        assert browser_app_after['success'], browser_app_after
        assert browser_app_after['sessionCreatedOnce'], browser_app_after
        result['browser_app'] = {'before': browser_app_before, 'after': browser_app_after,
                                 'same_environment_after_recovery': True}
    if args.ui_node_test:
        node_after = wait_for(lambda value:
                             value['heartbeat.json']['ticks'] >
                             node_before['heartbeat.json']['ticks'], node_state)
        assert all(v['pid'] == pid for v in node_after.values()), node_after
        assert (node_before['result.json']['startedAt'] ==
                node_after['result.json']['startedAt']), node_after
        if args.preload_registry_test:
            assert (node_before['heartbeat.json']['preloadIds'] ==
                    node_after['heartbeat.json']['preloadIds']), node_after
        if args.session_core_test:
            assert node_after['heartbeat.json']['sessionStable'], node_after
            assert node_after['heartbeat.json']['sessionCookiesStable'], node_after
        result['ui_node'] = {'before': node_before, 'after': node_after,
                             'same_environment_after_recovery': True}
    if app_fixture:
        app_fixture_after = wait_for(lambda value: value.get('pid') == pid and
                              (args.navigation_order_test or
                               value.get('ticks', 0) > app_fixture_before['ticks']), app_fixture_state)
        assert app_fixture_after['success'], app_fixture_after
        key = ('electron_frame' if args.electron_frame_test else
               'renderer_client_app' if args.renderer_client_test else
               'web_contents_init' if args.web_contents_init_test else
               'frame_events' if args.frame_events_test else
               'frame_lifetime' if args.frame_lifetime_test else
               'navigation_order' if args.navigation_order_test else
               'navigation_history' if args.history_test else 'load_file')
        result[key] = {'before': app_fixture_before, 'after': app_fixture_after}
    (args.output / 'result.json').write_text(json.dumps(result, indent=2) + '\n')
    print(json.dumps(result, indent=2))


if __name__ == '__main__':
    main()
