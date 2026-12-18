# Copyright (c) 2026 Electromux contributors.
# Use of this source code is governed by the MIT license in Electron's root LICENSE file.
import json, subprocess, time, urllib.request, websocket
from pathlib import Path
import argparse
import uuid
parser = argparse.ArgumentParser(description="Crash only the host's isolated renderer; verify recovery without touch input.")
parser.add_argument('--serial', required=True)
parser.add_argument('--package', default='org.electromux.termux')
parser.add_argument('--port', type=int, default=19227)
parser.add_argument('--output', type=Path, required=True)
parser.add_argument('--crash-mode', choices=['adb', 'cdp'], default='adb')
args = parser.parse_args()
SERIAL = args.serial
PKG = args.package
PORT = args.port
OUT = args.output
OUT.mkdir(parents=True, exist_ok=True)

def adb(*args):
    return subprocess.check_output(['adb', '-s', SERIAL, *args], text=True, timeout=20).strip()

def processes():
    lines = adb('shell', 'ps', '-A', '-o', 'USER,PID,PPID,NAME').splitlines()[1:]
    rows = [dict(zip(['uid', 'pid', 'ppid', 'name'], s.split(maxsplit=3))) for s in lines]
    return [r for r in rows if r['name'] == PKG or r['name'].startswith(PKG + ':')]

def page_eval(expression, await_promise=False):
    pages = json.load(urllib.request.urlopen(f'http://127.0.0.1:{PORT}/json/list', timeout=3))
    page = next((p for p in pages if p['url'] == 'file:///android_asset/index.html'))
    reply_timeout = 10 if await_promise else 3
    w = websocket.create_connection(page['webSocketDebuggerUrl'], suppress_origin=True, timeout=reply_timeout)
    try:
        deadline = time.monotonic() + reply_timeout
        w.send(json.dumps({'id': 1, 'method': 'Runtime.evaluate', 'params': {
            'expression': expression, 'returnByValue': True, 'awaitPromise': await_promise}}))
        while True:
            if time.monotonic() >= deadline:
                raise TimeoutError('DevTools evaluation reply timed out')
            r = json.loads(w.recv())
            if r.get('id') == 1:
                assert 'exceptionDetails' not in r.get('result', {}), r
                return r['result']['result'].get('value')
    finally:
        w.close()

def state():
    return json.loads(page_eval("JSON.stringify({ready:document.readyState,storage:document.querySelector('#storage')?.textContent,items:document.querySelectorAll('#items p').length,persisted:localStorage.getItem('renderer-recovery-probe'),oldContext:window.__recoveryProbe||null})"))
rows = processes()
host = next((r for r in rows if r['name'] == PKG))
child = next((r for r in rows if ':sandboxed_process' in r['name']))
assert child['uid'] != host['uid'] and child['pid'] != host['pid'], rows
adb('forward', f'tcp:{PORT}', f"localabstract:webview_devtools_remote_{host['pid']}")
storage_marker = 'survived-' + uuid.uuid4().hex
# LocalStorage.setItem updates a renderer cache before its asynchronous Put.
# A peer localStorage event is delivered from the backend's KeyChanged observer,
# unlike reading the writer's cache. Wait for that acknowledgement before killing
# the renderer, so this tests recovery rather than loss of an in-flight write.
storage_acknowledged = page_eval(r"""(async()=>{
    const peerFrame=document.createElement('iframe');
    peerFrame.hidden=true;document.body.appendChild(peerFrame);
    let timer;
    try {
        const peer=peerFrame.contentWindow;
        void peer.localStorage.length;
        const acknowledged=new Promise((resolve,reject)=>{
            peer.addEventListener('storage',event=>{
                if(event.key==='renderer-recovery-probe' && event.newValue===MARKER_LITERAL)
                    resolve(true);
            });
            timer=setTimeout(()=>reject(new Error('Storage backend acknowledgement timed out')),5000);
        });
        localStorage.setItem('renderer-recovery-probe',MARKER_LITERAL);
        await acknowledged;window.__recoveryProbe='oldrenderer';return true;
    } finally {clearTimeout(timer);peerFrame.remove();}
})()""".replace('MARKER_LITERAL', json.dumps(storage_marker)), await_promise=True)
assert storage_acknowledged is True
before = {'processes': rows, 'page': state()}
print('BEFORE ' + json.dumps(before), flush=True)
if args.crash_mode == 'adb':
    crash = adb('shell', 'am', 'crash', '--user', '0', child['pid'])
    print('ADB_CRASH ' + crash, flush=True)
else:
    pages = json.load(urllib.request.urlopen(f'http://127.0.0.1:{PORT}/json/list', timeout=3))
    target = next((p for p in pages if p['url'] == 'file:///android_asset/index.html'))
    w = websocket.create_connection(target['webSocketDebuggerUrl'], suppress_origin=True, timeout=3)
    try:
        w.send(json.dumps({'id': 2, 'method': 'Page.crash'}))
        try:
            w.recv()
        except (websocket.WebSocketException, OSError):
            pass
    finally:
        w.close()
    print('CDP native Page.crash sent through ADB-forwarded socket', flush=True)
after = None
errors = []
recovery_deadline = time.monotonic() + 45
while time.monotonic() < recovery_deadline:
    try:
        rows = processes()
        assert any((r['pid'] == host['pid'] for r in rows)), 'host process exited'
        replacement = next((r for r in rows if ':sandboxed_process' in r['name'] and r['pid'] != child['pid']))
        page = state()
        if page['ready'] == 'complete' and page['storage'] == 'Storage: ok' and (page['items'] == 100):
            assert page['persisted'] == storage_marker and page['oldContext'] is None, page
            after = {'processes': rows, 'page': page}
            break
    except Exception as e:
        errors.append(str(e))
    time.sleep(0.25)
r = {'method': args.crash_mode, 'before': before, 'after': after,
     'storage_backend_acknowledged': storage_acknowledged,
     'host_survived': after is not None, 'renderer_replaced': after is not None,
     'last_errors': errors[-3:]}
(OUT / 'recovery-result.json').write_text(json.dumps(r, indent=2) + '\n')
print(json.dumps(r), flush=True)
assert after is not None, r
page_eval("localStorage.removeItem('renderer-recovery-probe'); true")
