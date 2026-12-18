#!/usr/bin/env python3
"""Measure menu shadow/margin layout and opaque floating backing; restore app/theme.

Uses actual Electron fixtures, native hierarchy bounds, screenshots and keyboard
input. No automated taps/scrolls. --manual-input holds the final scene for a user
tap; a successful counter change must arrive over genuine Electron IPC.
"""
import argparse
import base64
import hashlib
import json
from pathlib import Path
import re
import subprocess
import time
import uuid
import urllib.request
import xml.etree.ElementTree as ET
import websocket
from PIL import Image

p=argparse.ArgumentParser(description=__doc__)
p.add_argument('--serial',required=True);p.add_argument('--ssh',required=True);p.add_argument('--port',default='11234')
p.add_argument('--output',required=True,type=Path);p.add_argument('--manual-input',action='store_true')
p.add_argument('--input-only',action='store_true',help='Only stage/check the input-under-shadow scene')
p.add_argument('--bar-anchor-only',action='store_true',help='Check actual native File dropdown anchoring, then restore')
p.add_argument('--manual-bar',action='store_true',help='Wait for a user File tap rather than Tab navigation')
p.add_argument('--keep-open',action='store_true',help='After success leave this owned fixture/menu active, with restoration metadata')
p.add_argument('--manual-wait',type=int,default=3600,help='Manual tap wait in seconds (default one hour)')
a=p.parse_args()
if not 0 < a.manual_wait <= 3600:p.error('--manual-wait must be 1..3600 seconds')
if a.keep_open and not (a.bar_anchor_only and a.manual_bar):p.error('--keep-open requires --bar-anchor-only --manual-bar')
if a.manual_input and a.bar_anchor_only:p.error('--manual-input and --bar-anchor-only are separate scenes')
a.output.mkdir(parents=True,exist_ok=True)
repo=Path(__file__).resolve().parents[2];adb=['adb','-s',a.serial]
ssh=['ssh','-o','BatchMode=yes','-o','ConnectTimeout=8','-p',a.port,a.ssh,'python','-']
package='org.electromux.termux';port=None;sock=None;request=0;active=None
xml_path='/data/local/tmp/electromux-menu-spacing-'+uuid.uuid4().hex+'.xml'
report={'success':False,'cases':{},'checks':[],'inputOnly':a.input_only}
def shell(*args):return subprocess.check_output(adb+['shell',*args],text=True).strip()
def remote(code):return subprocess.check_output(ssh,input=code,text=True).strip()
prefix="""from pathlib import Path
import json,hashlib,base64,shutil
r=Path('/data/data/org.electromux.termux/files/node-runtime/resources')
a=r/'app';b=r/'menu-spacing-qualification-original'
def hashes(p):
 assert p.is_dir() and not p.is_symlink()
 paths=list(p.rglob('*'));assert not any(f.is_symlink() for f in paths)
 return {str(f.relative_to(p)):hashlib.sha256(f.read_bytes()).hexdigest() for f in paths if f.is_file()}
"""
old_theme=shell('cmd','uimode','night').split()[-1];assert old_theme in ('yes','no','auto','custom')
before=json.loads(remote(prefix+'print(json.dumps(hashes(a)))'))
(a.output/'original-app-hashes.json').write_text(json.dumps(before,indent=2)+'\n')
def disconnect():
 global port,sock
 if sock:sock.close();sock=None
 if port:subprocess.run(adb+['forward','--remove','tcp:'+port],check=True);port=None

def connect():
 global port,sock,request
 pid=shell('pidof',package);assert pid.isdigit(),pid
 port=subprocess.check_output(adb+['forward','tcp:0','localabstract:webview_devtools_remote_'+pid],text=True).strip()
 end=time.monotonic()+20;target=None
 while time.monotonic()<end:
  try:
   targets=json.load(urllib.request.urlopen('http://127.0.0.1:'+port+'/json/list',timeout=2))
   target=next((t for t in targets if t.get('title')=='Menu spacing main'),None)
   if target:break
  except OSError:pass
  time.sleep(.15)
 assert target,'No menu spacing renderer'
 sock=websocket.create_connection(target['webSocketDebuggerUrl'],suppress_origin=True,timeout=12);request=0

def evaluate(code):
 global request
 request+=1;sock.send(json.dumps({'id':request,'method':'Runtime.evaluate','params':{'expression':code,'awaitPromise':True,'returnByValue':True}}))
 while True:
  value=json.loads(sock.recv())
  if value.get('id')==request:
   assert 'error' not in value and 'exceptionDetails' not in value['result'],value
   return value['result']['result'].get('value')

def state():return evaluate('spacingTest.inspect()')
def wait(fn,seconds=10):
 end=time.monotonic()+seconds
 while time.monotonic()<end:
  s=state()
  if fn(s):return s
  time.sleep(.15)
 raise AssertionError(s)
def tree():
 shell('uiautomator','dump',xml_path)
 return ET.fromstring(shell('cat',xml_path))
def bounds(node):return list(map(int,re.findall(r'-?\d+',node.get('bounds',''))))
def geometry(title):
 root=tree();parents={c:n for n in root.iter() for c in n}
 labels=[n for n in root.iter('node') if n.get('text')==title]
 assert labels,('Native owner title absent',title)
 label=min(labels,key=lambda n:bounds(n)[1])
 owner=parents[label]
 while not any(n.get('class')=='android.widget.HorizontalScrollView' for n in owner.iter('node')):
  owner=parents[owner]
 bar=min((n for n in owner.iter('node') if n.get('class')=='android.widget.HorizontalScrollView'),key=lambda n:bounds(n)[1])
 assert bounds(bar)[1]>=bounds(label)[3]-2,('Menu must be below owner title',bounds(bar),bounds(label))
 candidates=[n for n in root.iter('node') if n.get('text','').startswith('Input under shadow')]
 assert candidates,'HTML input button absent from native hierarchy'
 b=bounds(bar)
 button=min(candidates,key=lambda n:abs(bounds(n)[1]-b[3])+abs(bounds(n)[0]-b[0]))
 return {'owner':bounds(owner),'bar':bounds(bar),'button':bounds(button),'title':bounds(label)}
def capture(name):
 path=a.output/(name+'.png')
 with path.open('wb') as out:subprocess.run(adb+['exec-out','screencap','-p'],stdout=out,check=True)
 return path

def stage(css):
 global active
 disconnect();shell('am','force-stop',package)
 source=repo/'spec/fixtures/electromux/menu-spacing-app'
 files={str(f.relative_to(source)):f.read_bytes() for f in source.rglob('*') if f.is_file()};files['native.css']=css.encode()
 payload={n:base64.b64encode(v).decode() for n,v in files.items()}
 code=prefix+f'previous={active!r}\n'+"""
if previous is None:
 assert not a.exists()
else:
 assert hashes(a)==previous
 shutil.rmtree(a)
a.mkdir()
"""+f'payload={payload!r}\n'+"""for name,value in payload.items():
 p=a/name;p.parent.mkdir(parents=True,exist_ok=True);p.write_bytes(base64.b64decode(value))
"""
 remote(code);active={n:hashlib.sha256(v).hexdigest() for n,v in files.items()}
 shell('am','start','-n',package+'/org.electromux.host.HostActivity');connect()
 evaluate('spacingTest.focus()');wait(lambda s:s['main']['focused']);time.sleep(.3)

base_css='''menu-bar {background-color:#334455;padding:2px 4px;margin:0;}
menu-panel {background-color:#e5eef8;color:#202124;padding:6px;border-radius:8px;margin:0;}
menu-item {font-size:16px;padding:10px 14px;color:#202124;}
menu-item.bar {color:white;} menu-item:focus {background-color:#9bbbe0;}
'''
profiles={'none':'menu-bar {box-shadow:none;} menu-panel {box-shadow:none;}',
 'center':'menu-bar {box-shadow:0 0 6px 0 #0009;} menu-panel {box-shadow:0 0 6px 0 #0009;}',
 'down':'menu-bar {box-shadow:0 8px 6px 0 #0009;} menu-panel {box-shadow:0 8px 6px 0 #0009;}',
 'margin':'menu-bar {box-shadow:0 8px 6px 0 #0009;margin:4px 8px 12px 16px;} menu-panel {box-shadow:0 8px 6px 0 #0009;margin:3px 5px 7px 9px;}'}
shell('am','force-stop',package);remote(prefix+'assert not b.exists()\na.rename(b)\n')
try:
 for theme in (() if a.input_only or a.bar_anchor_only else ('no','yes')):
  shell('cmd','uimode','night',theme)
  baseline=None
  for profile,css in profiles.items():
   assert 'mWakefulness=Awake' in shell('dumpsys','power'),'Device must be unlocked/awake'
   stage(base_css+css)
   g=geometry('Menu spacing main');s=state();density=s['main']['presentation']['density'];bar=g['bar'];view=s['main']['page']
   item={'geometry':g,'state':s}
   if profile=='none':baseline=item
   else:
    b=baseline['geometry']['bar'];v=baseline['state']['main']['page']
    assert abs((bar[3]-bar[1])-(b[3]-b[1]))<=2,(profile,g,baseline)
    if profile!='margin':
     assert bar==b and view['height']==v['height'],('Shadow changed layout',profile,item,baseline)
    else:
     assert abs((bar[0]-b[0])-round(16*density))<=2,(profile,item)
     assert abs((b[2]-bar[2])-round(8*density))<=2,(profile,item)
     assert abs((v['height']-view['height'])-16)<=2,('Margin did not change viewport independently',item,baseline)
   evaluate('spacingTest.popup()');ps=wait(lambda s:len(s['main']['presentation'].get('contextMenuPresentation',{}).get('keyboardPanes',[]))==1)
   pane=ps['main']['presentation']['contextMenuPresentation']['keyboardPanes'][0]
   outer=pane['outerBounds'];insets=pane['shadowInsets'];margin=pane['margin']
   border=[outer[0]+insets[0],outer[1]+insets[1],outer[2]-insets[2],outer[3]-insets[3]]
   expected=[g['button'][0]+round(40*density)+margin[0],g['button'][1]+round(80*density)+margin[1]]
   assert abs(border[0]-expected[0])<=2 and abs(border[1]-expected[1])<=2,('Popup border anchor shifted',border,expected,pane,g)
   item['popup']={'pane':pane,'border':border,'expectedAnchor':expected}
   capture(theme+'-'+profile+'-popup');evaluate('spacingTest.close()');wait(lambda s:not s['main']['presentation'].get('contextMenuPresentation',{}).get('paneCount'))
   before_refresh=s['main']['page'];nonce=before_refresh['nonce']
   for _ in range(4):evaluate('spacingTest.refresh()')
   wait(lambda s:s['revision']==4);time.sleep(.2)
   refreshed=geometry('Menu spacing main');after=state()
   assert refreshed['bar']==bar and after['main']['page']['height']==view['height'] and after['main']['page']['nonce']==nonce,('Model refresh moved bar/content',refreshed,item,after)
   item['refreshGeometry']=refreshed
   image=Image.open(capture(theme+'-'+profile+'-bar')).convert('RGB')
   if profile=='down':
    button=g['button'];x=button[2]-round(20*density)
    top=image.getpixel((x,button[1]+round(2*density)));bottom=image.getpixel((x,button[3]-round(3*density)))
    assert sum(bottom)-sum(top)>60,('Shadow not painted over white content',top,bottom,g)
    item['overlayPixels']={'top':top,'bottom':bottom}
   if profile=='margin':
    evaluate('spacingTest.floating()');wait(lambda s:s['floating'] and s['floating']['focused']);time.sleep(.3)
    fg=geometry('Menu spacing floating');floating=state();image=Image.open(capture(theme+'-floating')).convert('RGB')
    values=[]
    for geom in [g,fg]:
     x=geom['bar'][0]-round(8*density)
     for dy in (4,18,30):
      pixel=image.getpixel((x,geom['bar'][1]+round(dy*density)));values.append(pixel)
      assert max(pixel)-min(pixel)<=5,('Underlying stripe visible through owner menu margin',pixel,geom)
    item['floating']={'geometry':fg,'state':floating,'backingPixels':values}
    evaluate("spacingTest['destroy-floating']()");wait(lambda s:s['floating'] is None and s['main']['focused'])
   report['cases'][theme+'-'+profile]=item
   print(theme+' '+profile+': PASS',flush=True)
 report['checks']=[] if a.input_only or a.bar_anchor_only else ['shadow-does-not-change-bar-or-viewport-layout','explicit-margin-independent-layout','popup-border-anchor-independent-shadow','four-model-refreshes-no-spacing-growth','bar-shadow-paints-over-web-content','floating-and-main-menu-margins-opaque']
 # A final zero-margin scene has a shadow covering the entire white input row.
 stage(base_css+'menu-bar {box-shadow:0 24px 8px 0 #0009;margin:0;} menu-panel {box-shadow:none;}')
 manual_geometry=geometry('Menu spacing main');manual_state=state()
 shadow_bottom=manual_state['main']['presentation']['menuPresentation']['barShadowInsets'][3]
 assert manual_geometry['button'][3] <= manual_geometry['bar'][3]+shadow_bottom, 'Input row not covered by shadow extent'
 report['inputScene']={'geometry':manual_geometry,'shadowBottom':shadow_bottom}
 capture('input-under-shadow')
 if a.bar_anchor_only:
  evaluate('spacingTest.focus()')
  target=None
  for _ in range(24):
   root=tree();parents={c:n for n in root.iter() for c in n}
   label=min((n for n in root.iter('node') if n.get('text')=='Menu spacing main'),key=lambda n:bounds(n)[1])
   owner=parents[label]
   while not any(n.get('class')=='android.widget.HorizontalScrollView' for n in owner.iter('node')):owner=parents[owner]
   native_bar=min((n for n in owner.iter('node') if n.get('class')=='android.widget.HorizontalScrollView'),key=lambda n:bounds(n)[1])
   target=next((n for n in native_bar.iter('node') if n.get('text')=='File' and (a.manual_bar or n.get('focused')=='true')),None)
   if target is not None:break
   shell('input','keyevent','KEYCODE_TAB');time.sleep(.12)
  assert target is not None,'Fixture native File did not receive keyboard focus'
  anchor=bounds(target)
  if a.manual_bar:
   (a.output/'manual-bar-ready.json').write_text(json.dumps({'instruction':'Tap native File below Menu spacing main; '+('the dropdown will stay open after capture.' if a.keep_open else 'the runner will capture its anchor and restore the review fixture.'),'anchor':anchor},indent=2)+'\n')
   report['beforeManualBar']={'pid':shell('pidof',package),'main':state()['main']}
   print('MANUAL BAR READY',flush=True)
  else:shell('input','keyevent','KEYCODE_ENTER')
  opened=wait(lambda s:len(s['main']['presentation']['menuPresentation']['keyboardPanes'])==1,seconds=a.manual_wait if a.manual_bar else 10)
  pane=opened['main']['presentation']['menuPresentation']['keyboardPanes'][0]
  outer=pane['outerBounds'];insets=pane['shadowInsets'];margin=pane['margin']
  border=[outer[0]+insets[0],outer[1]+insets[1],outer[2]-insets[2],outer[3]-insets[3]]
  assert abs(border[0]-(anchor[0]+margin[0]))<=2 and abs(border[1]-(anchor[3]+margin[1]))<=2,('Native bar dropdown anchor',anchor,border,pane)
  report['nativeBarAnchor']={'anchor':anchor,'popupBorder':border,'pane':pane}
  capture('native-bar-dropdown')
  if a.manual_bar:
   before_bar=report['beforeManualBar']
   assert shell('pidof',package)==before_bar['pid'] and opened['main']['id']==before_bar['main']['id'] and opened['main']['page']['nonce']==before_bar['main']['page']['nonce'],'Window/process changed during native File tap'
  if not a.keep_open:
   shell('input','keyevent','KEYCODE_ESCAPE')
   wait(lambda s:not s['main']['presentation']['menuPresentation']['keyboardPanes'])
  report['checks'].append('actual-native-file-dropdown-border-anchor')
  report['nativeBarAnchor']['activation']='user-tap' if a.manual_bar else 'OS-keyboard'
 # Actual DOM keyboard activation below the shadow, returning over genuine IPC.
 if not a.bar_anchor_only:
  evaluate('spacingTest.focus()');evaluate("document.getElementById('under-shadow').focus();true")
  start=state()['pings'];shell('input','keyevent','KEYCODE_ENTER');wait(lambda s:s['pings']==start+1)
  report['checks'].append('keyboard-input-under-shadow-genuine-ipc')
 if a.manual_input:
  ready={'startingCount':state()['pings'],'instruction':'Tap Input under shadow in the first white row immediately beneath the native menu bar.'}
  (a.output/'manual-ready.json').write_text(json.dumps(ready,indent=2)+'\n');print('MANUAL INPUT READY',flush=True)
  observed=wait(lambda s:s['pings']>ready['startingCount'],seconds=a.manual_wait)
  event=observed['main']['page']['lastInput']
  assert event['trusted'] and event['pointerType']=='touch', ('Manual input must be an actual trusted touch',event)
  report['manualInput']={'start':ready['startingCount'],'end':observed['pings'],'documentCount':observed['main']['page']['count'],'event':event}
  report['checks'].append('physical-input-under-shadow-genuine-ipc')
 report['success']=True
except Exception as error:
 import traceback
 report['error']=traceback.format_exc()
 try:
  capture('failure')
  (a.output/'failure-hierarchy.xml').write_text(ET.tostring(tree(),encoding='unicode'))
  (a.output/'failure-state.json').write_text(json.dumps(state(),indent=2)+'\n')
 except Exception:pass
 raise
finally:
 disconnect()
 subprocess.run(adb+['shell','rm','-f',xml_path],check=True)
 if a.keep_open and report['success']:
  report['leftOpenForReview']=True
  report['restorationBackup']='menu-spacing-qualification-original'
  report['originalAppSHA256']=before
  report['stagedAppSHA256']=active
  assert json.loads(remote(prefix+'print(json.dumps(hashes(b)))'))==before
  assert json.loads(remote(prefix+'print(json.dumps(hashes(a)))'))==active
  report['originalBackupVerified']=True
  report['pidAfterTest']=shell('pidof',package)
  print('Test passed; fixture/menu left open. No force-stop or automatic restore.',flush=True)
 else:
  shell('am','force-stop',package)
  remote(prefix+f'expected={active!r}\n'+"""
assert b.is_dir()
if expected is not None:
 assert hashes(a)==expected
 shutil.rmtree(a)
else:assert not a.exists()
b.rename(a)
""")
  assert json.loads(remote(prefix+'print(json.dumps(hashes(a)))'))==before
  shell('cmd','uimode','night',old_theme)
  report['originalAppRestoredByteIdentical']=True;report['restoredNightMode']=old_theme
  shell('am','start','-n',package+'/org.electromux.host.HostActivity')
  print('Original app and theme restored.',flush=True)
 (a.output/'qualification.json').write_text(json.dumps(report,indent=2)+'\n')
