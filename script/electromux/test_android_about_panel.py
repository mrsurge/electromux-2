#!/usr/bin/env python3
"""Test staged about-panel-app via real IPC, OS Back and native UI inspection."""
import argparse,json,subprocess,time,urllib.request
from pathlib import Path
import websocket
p=argparse.ArgumentParser();p.add_argument('--serial',required=True);p.add_argument('--output',type=Path,required=True);a=p.parse_args()
adb=['adb','-s',a.serial];port=None;ws=None;seq=0
report={'success':False,'checks':[]}
def cmd(*args):return subprocess.check_output(adb+list(args),text=True).strip()
def evaluate(code):
 global seq
 seq+=1;ws.send(json.dumps({'id':seq,'method':'Runtime.evaluate','params':{'expression':code,'awaitPromise':True,'returnByValue':True}}))
 while True:
  r=json.loads(ws.recv())
  if r.get('id')==seq:
   assert 'exceptionDetails' not in r['result'],r
   return r['result']['result'].get('value')
def xml():
 cmd('shell','uiautomator','dump','/data/local/tmp/electromux-about.xml')
 return cmd('shell','cat','/data/local/tmp/electromux-about.xml')
def back():cmd('shell','input','keyevent','KEYCODE_BACK');time.sleep(.3)
def shot(name):
 with a.output.with_name(a.output.stem+'-'+name+'.png').open('wb') as f:subprocess.run(adb+['exec-out','screencap','-p'],stdout=f,check=True)
try:
 pid=cmd('shell','pidof','org.electromux.termux');port=cmd('forward','tcp:0','localabstract:webview_devtools_remote_'+pid)
 for _ in range(60):
  try:
   targets=json.load(urllib.request.urlopen('http://127.0.0.1:'+port+'/json/list',timeout=2));target=next((t for t in targets if t.get('title')=='About panel qualification'),None)
   if target:break
  except OSError:pass
  time.sleep(.2)
 assert target
 ws=websocket.create_connection(target['webSocketDebuggerUrl'],suppress_origin=True,timeout=20)
 for mode in ['yes','no']:
  cmd('shell','cmd','uimode','night',mode);time.sleep(1)
  for kind in ['default','custom','role']:
   r=evaluate('aboutTest.show('+json.dumps(kind)+')');assert r['shown'];time.sleep(.3)
   tree=xml()
   expected=['About fixture 日本語','1.2.3','Copyright © fixture','https://example.com','Alpha','Beta'] if kind!='default' else ['electromux-session-bootstrap-test','1.0.0']
   for text in expected:assert text in tree,(kind,text,tree)
   shot(mode+'-'+kind);report['checks'].append(mode+'-'+kind+'-native-metadata')
   if mode=='yes' and kind=='role':
    cmd('shell','cmd','uimode','night','no');time.sleep(1);assert 'About fixture 日本語' not in xml();report['checks'].append('activity-recreation-dismisses-panel')
    cmd('shell','cmd','uimode','night','yes');time.sleep(1)
   else:back();assert 'About fixture 日本語' not in xml()
 report['success']=True
except Exception as e:
 report['error']=repr(e);raise
finally:
 a.output.write_text(json.dumps(report,indent=2)+'\n')
 if ws:ws.close()
 if port:cmd('forward','--remove','tcp:'+port)
 cmd('shell','cmd','uimode','night','yes')
