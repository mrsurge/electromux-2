#!/usr/bin/env python3
"""Exercise a staged picker-interaction-app with authorized OS keys; no touch/scroll.

Uses public Electron/HTML calls and read-only Android accessibility snapshots.
The staging runner owns app/theme restoration. This driver owns its ADB forward.
"""
import argparse
import json
import re
from pathlib import Path
import subprocess
import time
import traceback
import urllib.request
import uuid
import xml.etree.ElementTree as ET
import websocket

parser=argparse.ArgumentParser(description=__doc__)
parser.add_argument('--serial',required=True)
parser.add_argument('--output',type=Path,required=True)
parser.add_argument('--geometry-only',action='store_true')
args=parser.parse_args()
adb=['adb','-s',args.serial]
report={'success':False,'checks':[],'screenshots':[]}
port=None;sock=None;request=0
owned='/data/local/tmp/electromux-picker-'+uuid.uuid4().hex+'.xml'
def command(*values):
 return subprocess.check_output(adb+list(values),text=True).strip()
def evaluate(code):
 global request
 request+=1;sock.send(json.dumps({'id':request,'method':'Runtime.evaluate','params':{'expression':code,'returnByValue':True,'awaitPromise':True,'userGesture':True}}))
 while True:
  value=json.loads(sock.recv())
  if value.get('id')==request:
   assert 'error' not in value,value
   assert 'exceptionDetails' not in value['result'],value
   return value['result']['result'].get('value')
def xml():
 command('shell','uiautomator','dump',owned)
 return ET.fromstring(command('shell','cat',owned))
def key(name):
 command('shell','input','keyevent','KEYCODE_'+name);time.sleep(.2)
def wait_text(text,present=True,seconds=10):
 end=time.monotonic()+seconds
 while time.monotonic()<end:
  tree=xml()
  found=any(text.casefold() in node.get('text','').casefold() for node in tree.iter('node'))
  if found==present:return tree
 raise AssertionError('Native text visibility: '+text+' expected '+str(present))
def focus(predicate):
 for _ in range(22):
  tree=xml()
  if any(node.get('focused')=='true' and predicate(node) for node in tree.iter('node')):return
  key('TAB')
 raise AssertionError('Could not focus requested native control using Tab')
def button(label):
 focus(lambda node:node.get('class')=='android.widget.Button' and node.get('text','').casefold()==label.casefold())
def capture(name):
 p=args.output.with_name(args.output.stem+'-'+name+'.png')
 p.write_bytes(subprocess.check_output(adb+['exec-out','screencap','-p']))
 report['screenshots'].append(str(p))
def geometry():
 button('Go');key('ENTER')
 end=time.monotonic()+10
 ime=''
 while time.monotonic()<end:
  ime=command('shell','dumpsys','input_method')
  if re.search(r'mInputShown=true',ime) and re.search(r'mIsInputViewShown=true',ime):break
  time.sleep(.2)
 assert 'mInputShown=true' in ime and 'mIsInputViewShown=true' in ime,'Keyboard was not shown'
 tree=xml()
 nodes=list(tree.iter('node'))
 field=next(node for node in nodes if node.get('class')=='android.widget.EditText'
            and 'electromux-picker-interaction-test/entries' in node.get('text',''))
 action=next(node for node in nodes if node.get('content-desc')=='Navigate to path')
 def bounds(node):return list(map(int,re.findall(r'-?\d+',node.get('bounds',''))))
 f=bounds(field);a=bounds(action)
 assert len(f)==4 and len(a)==4,(f,a)
 assert abs((f[1]+f[3])-(a[1]+a[3]))<=2,(f,a)
 assert abs((f[3]-f[1])-(a[3]-a[1]))<=2,(f,a)
 assert action.get('text','')=='','Navigation still uses a text glyph'
 assert a[2]-a[0]>=a[3]-a[1]-2,(f,a)
 footer=[node for node in nodes if node.get('class')=='android.widget.Button'
         and node.get('text','').casefold() in ('cancel','open')]
 assert len(footer)==2
 windows=command('shell','dumpsys','window','windows')
 imeTop=None
 for block in re.split(r'\n  Window #',windows)[1:]:
  if ' InputMethod}:' not in block.split('\n')[0] or 'mHasSurface=true' not in block:continue
  content=re.search(r'mGivenContentInsets=\[(-?\d+),(-?\d+)\]',block)
  frame=re.search(r'Frames:.*?frame=\[(-?\d+),(-?\d+)\]',block)
  if content and frame:imeTop=int(content[2])+int(frame[2])
 footerBounds=[bounds(node) for node in footer]
 if imeTop is not None:assert all(rect[3]<=imeTop for rect in footerBounds),(footerBounds,imeTop)
 report['geometry']={'field':f,'iconButton':a,'footer':footerBounds,'imeTop':imeTop,
  'keyboardShown':True,'nativeIconHasNoText':True}
 report['checks'].append('path-field-icon-border-box-height-and-center-match-with-ime')
 capture('path-ime-alignment')
 key('BACK');time.sleep(.4)
 if evaluate('window.nativeResult') is None:key('BACK')
 value=result();assert value['result']=={'canceled':True,'filePaths':[]},value
 report['checks'].append('path-ime-picker-cancel-original-result')
def result():
 end=time.monotonic()+10
 while time.monotonic()<end:
  value=evaluate('window.nativeResult')
  if value is not None:
   assert 'error' not in value,value
   return value
  time.sleep(.15)
 raise AssertionError('No Electron dialog result')
try:
 pid=command('shell','pidof','org.electromux.termux');assert pid.isdigit(),pid
 port=command('forward','tcp:0','localabstract:webview_devtools_remote_'+pid)
 end=time.monotonic()+15;target=None
 while time.monotonic()<end:
  try:
   pages=json.load(urllib.request.urlopen('http://127.0.0.1:'+port+'/json/list',timeout=2))
   target=next((page for page in pages if page.get('title')=='Picker styling interaction'),None)
  except OSError:pass
  if target:break
  time.sleep(.15)
 assert target,'Fixture target unavailable'
 sock=websocket.create_connection(target['webSocketDebuggerUrl'],suppress_origin=True,timeout=10)
 assert evaluate("typeof require")=='undefined'
 evaluate("openNative('open')")
 wait_text('Picker interaction open');capture('navigation')
 if args.geometry_only:
  geometry()
 else:
  focus(lambda node:node.get('class')=='android.widget.Spinner');key('ENTER')
  wait_text('All files');capture('filter-popup')
  key('DPAD_DOWN');key('DPAD_DOWN');key('ENTER');wait_text('beta.bin')
  report['checks'].append('native-filter-popup-keyboard-change-reloads-list')
  key('BACK');value=result();assert value['result']=={'canceled':True,'filePaths':[]},value
  report['checks'].append('filtered-open-cancel-original-result')
  evaluate("openNative('save')");wait_text('Picker interaction save')
  button('Save');key('ENTER');wait_text('Replace file?');capture('overwrite')
  key('BACK');wait_text('Replace file?',False)
  wait_text('Picker interaction save')
  report['checks'].append('overwrite-back-cancels-only-nested-prompt')
  button('Save');key('ENTER');wait_text('Replace file?')
  button('Replace');key('ENTER');value=result()
  assert value['result']['canceled'] is False and value['result']['filePath'].startswith('/') and value['sameSelectedFile'],value
  assert value['originalBytes']=='unchanged overwrite fixture\n',value
  report['overwriteResult']=value
  report['checks'].append('overwrite-confirm-original-path-no-picker-write')
  for name in ['single','multiple']:
   evaluate('document.getElementById('+json.dumps(name)+').click();true')
   wait_text('Choose file');capture('browser-'+name)
   key('BACK');wait_text('Choose file',False)
   assert evaluate('document.getElementById('+json.dumps(name)+').files.length')==0
   assert evaluate('document.title')=='Picker styling interaction'
   report['checks'].append('managed-browser-'+name+'-styled-chooser-cancel-owner-alive')
 report['success']=True
except Exception:
 report['error']=traceback.format_exc()
 try:
  capture('failure')
  report['failureHierarchy']=ET.tostring(xml(),encoding='unicode')
 except Exception:pass
finally:
 if sock:sock.close()
 if port:command('forward','--remove','tcp:'+port)
 command('shell','rm','-f',owned)
 args.output.write_text(json.dumps(report,indent=2)+'\n')
print(json.dumps(report))
raise SystemExit(0 if report['success'] else 1)
