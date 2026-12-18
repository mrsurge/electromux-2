#!/usr/bin/env python3
"""Build a disposable real-View APK from NativeTransition; measure and restore settings.

Requires explicit user authorization for temporary APK install and global animator
scale changes. No Electromux/Termux files, host APK, touches or scrolls are changed.
"""
import argparse
import hashlib
import json
from pathlib import Path
import subprocess
import tempfile
import time
import zipfile

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument('--serial', required=True)
parser.add_argument('--output', type=Path, required=True)
args = parser.parse_args()
args.output.mkdir(parents=True, exist_ok=True)
root = Path(__file__).resolve().parents[2]
sdk = root.parent/'third_party/android_sdk/public'
platform = sdk/'platforms/android-37.0/android.jar'
build = sdk/'build-tools/37.0.0'
adb = ['adb', '-s', args.serial]
package = 'org.electromux.transitiontests'
activity = package+'/org.electromux.host.NativeTransitionTestActivity'
def call(*parts, **kwargs):
    return subprocess.check_output(list(map(str, parts)), text=True, **kwargs).strip()
def shell(*parts):
    return call(*adb, 'shell', *parts)
assert int(shell('getprop', 'ro.build.version.sdk')) >= 33, 'Test harness requires public ValueAnimator.getDurationScale (API 33+)'
assert 'package:'+package not in shell('pm', 'list', 'packages', package).splitlines(), 'Refusing to overwrite an existing test package'
old_scale = shell('settings', 'get', 'global', 'animator_duration_scale')
report = {'success': False, 'originalAnimatorScale': old_scale, 'runs': {}, 'hostAPKChanged': False}
installed = False
sources = [root/'shell/android/java/org/electromux/host/NativeTransition.java',
           root/'spec/electromux/java/org/electromux/host/NativeTransitionTestActivity.java']
report['sourceSHA256'] = {str(p.relative_to(root)):hashlib.sha256(p.read_bytes()).hexdigest() for p in sources}
try:
    with tempfile.TemporaryDirectory(prefix='electromux-transition-timing-') as directory:
        work = Path(directory)
        classes = work/'classes'
        classes.mkdir()
        manifest = work/'AndroidManifest.xml'
        manifest.write_text('''<manifest xmlns:android="http://schemas.android.com/apk/res/android" package="org.electromux.transitiontests" android:versionCode="1" android:versionName="1">
<uses-sdk android:minSdkVersion="33" android:targetSdkVersion="37"/>
<application android:label="Electromux transition tests" android:debuggable="true" android:allowBackup="false" android:theme="@android:style/Theme.Material.Light.NoActionBar">
<activity android:name="org.electromux.host.NativeTransitionTestActivity" android:exported="true"/>
</application></manifest>''')
        subprocess.run(['javac', '-classpath', str(platform), '-d', str(classes), *map(str, sources)], check=True)
        dex = work/'dex.jar'
        subprocess.run([str(build/'d8'), '--lib', str(platform), '--min-api', '33', '--output', str(dex),
                        *map(str, classes.rglob('*.class'))], check=True)
        unsigned = work/'unsigned.apk'
        subprocess.run([str(build/'aapt2'), 'link', '-I', str(platform), '--manifest', str(manifest), '-o', str(unsigned)], check=True)
        with zipfile.ZipFile(unsigned, 'a') as apk, zipfile.ZipFile(dex) as code:
            apk.writestr('classes.dex', code.read('classes.dex'))
        aligned = work/'aligned.apk'
        subprocess.run([str(build/'zipalign'), '-f', '4', str(unsigned), str(aligned)], check=True)
        key = work/'disposable.jks'
        subprocess.run(['keytool', '-genkeypair', '-keystore', str(key), '-storepass', 'android', '-keypass', 'android',
                        '-alias', 'test', '-dname', 'CN=Disposable Electromux transition test', '-keyalg', 'RSA',
                        '-validity', '2'], check=True, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        apk = args.output/'transition-tests.apk'
        subprocess.run([str(build/'apksigner'), 'sign', '--ks', str(key), '--ks-pass', 'pass:android',
                        '--out', str(apk), str(aligned)], check=True)
        report['testAPKBytes'] = apk.stat().st_size
        report['testAPKSHA256'] = hashlib.sha256(apk.read_bytes()).hexdigest()
        subprocess.run(adb+['install', '-r', str(apk)], check=True)
        installed = True
        for scale in (1, 2, 0):
            shell('am', 'force-stop', package)
            shell('run-as', package, 'rm', '-f', 'files/result.json')
            shell('settings', 'put', 'global', 'animator_duration_scale', str(scale))
            assert float(shell('settings', 'get', 'global', 'animator_duration_scale')) == scale
            shell('am', 'start', '-W', '-n', activity, '--ef', 'scale', str(scale))
            deadline = time.monotonic()+100
            result = None
            while time.monotonic() < deadline:
                read = subprocess.run(adb+['shell', 'run-as', package, 'cat', 'files/result.json'], text=True,
                                      stdout=subprocess.PIPE, stderr=subprocess.DEVNULL)
                if read.returncode == 0:
                    result = json.loads(read.stdout)
                    break
                time.sleep(.3)
            assert result is not None, 'No test result at scale '+str(scale)
            report['runs'][str(scale)] = result
            (args.output/('scale-'+str(scale)+'.json')).write_text(json.dumps(result, indent=2)+'\n')
            print('scale '+str(scale)+': '+('PASS' if result['success'] else 'FAIL'), flush=True)
            assert result['success'], result
        report['success'] = True
finally:
    if installed:
        shell('am', 'force-stop', package)
        report['testPackageRemoved'] = shell('pm', 'uninstall', package) == 'Success'
    # Reset WindowManager/framework cached scaling before restoring an absent key.
    if old_scale == 'null':
        shell('settings', 'put', 'global', 'animator_duration_scale', '1.0')
        shell('settings', 'delete', 'global', 'animator_duration_scale')
    else:
        shell('settings', 'put', 'global', 'animator_duration_scale', old_scale)
    report['restoredAnimatorScale'] = shell('settings', 'get', 'global', 'animator_duration_scale')
    assert report['restoredAnimatorScale'] == old_scale
    report['hostRestoreLaunch'] = shell('am', 'start', '-n', 'org.electromux.termux/org.electromux.host.HostActivity')
    (args.output/'qualification.json').write_text(json.dumps(report, indent=2)+'\n')
    print('Animation scale restored; test APK removed; Electromux foreground restored.', flush=True)
