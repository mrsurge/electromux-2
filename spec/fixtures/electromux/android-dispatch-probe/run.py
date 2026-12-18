#!/usr/bin/env python3
# Runs already installed, isolated probe APKs; no input gestures.
from pathlib import Path
import subprocess,time,json,argparse
p=argparse.ArgumentParser()
p.add_argument('--serial',required=True)
p.add_argument('--output',required=True,type=Path)
a=p.parse_args()
b=a.output;b.mkdir(parents=True,exist_ok=True)
adb=['adb','-s',a.serial]
def call(*args):return subprocess.check_output(adb+list(args),text=True)
policies={key:call('shell','settings','get','global',key).strip() for key in ['hidden_api_policy','hidden_api_policy_pre_p_apps','hidden_api_policy_p_apps']}
(b/'hidden-api-policy.json').write_text(json.dumps(policies,indent=2)+'\n')
for variant in ['debug','release']:
 package='org.electromux.dispatchprobe.'+variant
 call('shell','am','force-stop',package)
 print(call('shell','am','start','-W','-n',package+'/org.electromux.dispatchprobe.ProbeActivity','--ez','runTests','true'),flush=True)
 pid=call('shell','pidof',package).strip();assert pid
 deadline=time.monotonic()+15;result=None
 while time.monotonic()<deadline:
  logs=call('logcat','-d','--pid='+pid,'-s','ElectromuxDispatchProbe:I','*:S')
  for line in logs.splitlines():
   if 'RESULT ' in line:result=json.loads(line.split('RESULT ',1)[1])
  if result is not None:break
  time.sleep(.25)
 (b/(variant+'-logcat.txt')).write_text(call('logcat','-d','--pid='+pid))
 assert result is not None,'No result for '+variant
 (b/(variant+'-result.json')).write_text(json.dumps(result,indent=2)+'\n')
 print(json.dumps(result),flush=True)
 assert result['success'] and result['outerLoopResumed'],result
 assert result['debuggable']==(variant=='debug')
 with (b/(variant+'-screen.png')).open('wb') as f:subprocess.run(adb+['exec-out','screencap','-p'],stdout=f,check=True)
