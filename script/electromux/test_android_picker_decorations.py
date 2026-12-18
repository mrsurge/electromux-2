#!/usr/bin/env python3
"""Build/run disposable real-View picker-decoration checks.

Use --compile-only without device access. Device mode requires user authorization
for a temporary test APK; it never changes the host APK, app files, theme, or
animation settings and injects no touches/scrolls. It removes its test package.
"""
import argparse
import hashlib
import json
from pathlib import Path
import subprocess
import tempfile
import time
import zipfile

p = argparse.ArgumentParser(description=__doc__)
p.add_argument('--serial')
p.add_argument('--compile-only', action='store_true')
p.add_argument('--output', required=True, type=Path)
a = p.parse_args()
if not a.compile_only and not a.serial:
    p.error('--serial required unless --compile-only')
a.output.mkdir(parents=True, exist_ok=True)
root = Path(__file__).resolve().parents[2]
sdk = root.parent / 'third_party/android_sdk/public'
build = sdk / 'build-tools/37.0.0'
platform = sdk / 'platforms/android-37.0/android.jar'
adb = ['adb', '-s', a.serial] if a.serial else []
package = 'org.electromux.pickerdecorationtests'
activity = package + '/org.electromux.host.NativePickerDecorationTestActivity'
sources = [root / 'shell/android/java/org/electromux/host' / (name + '.java')
           for name in ['DialogGeometry', 'NativeDecoration', 'NativePickerStyle', 'NativePickerIcons', 'NativePickerMetadata', 'NativeStyle', 'NativeMenuStyle', 'NativeShadow', 'NativeTransition']]
sources += [root / 'spec/electromux/java/org/electromux/host/NativePickerDecorationTestActivity.java']
report = {'success': False, 'compileOnly': a.compile_only,
          'sourceSHA256': {str(s.relative_to(root)): hashlib.sha256(s.read_bytes()).hexdigest() for s in sources}}
installed = False

def shell(*args):
    return subprocess.check_output(adb + ['shell', *args], text=True).strip()

try:
    with tempfile.TemporaryDirectory(prefix='electromux-picker-decorations-') as directory:
        work = Path(directory)
        classes = work / 'classes'
        generated = work / 'generated'
        classes.mkdir(); generated.mkdir()
        resources = work / 'resources.zip'
        subprocess.run([str(build / 'aapt2'), 'compile', '--dir', str(root / 'shell/android/res'), '-o', str(resources)], check=True)
        manifest = work / 'AndroidManifest.xml'
        manifest.write_text(f'''<manifest xmlns:android="http://schemas.android.com/apk/res/android" package="{package}" android:versionCode="1" android:versionName="1">
<uses-sdk android:minSdkVersion="29" android:targetSdkVersion="37"/>
<application android:label="Picker decoration tests" android:debuggable="true" android:allowBackup="false" android:theme="@style/ElectromuxHostTheme">
<activity android:name="org.electromux.host.NativePickerDecorationTestActivity" android:exported="true"/>
</application></manifest>''')
        unsigned = work / 'unsigned.apk'
        subprocess.run([str(build / 'aapt2'), 'link', '-I', str(platform), '--manifest', str(manifest),
                        '--java', str(generated), '--custom-package', 'org.electromux.host', '-o', str(unsigned), str(resources)], check=True)
        subprocess.run(['javac', '-classpath', str(platform), '-d', str(classes),
                        *map(str, sources), *map(str, generated.rglob('*.java'))], check=True)
        dex = work / 'dex.jar'
        subprocess.run([str(build / 'd8'), '--lib', str(platform), '--min-api', '29', '--output', str(dex),
                        *map(str, classes.rglob('*.class'))], check=True)
        report['compilation'] = 'PASS'
        if a.compile_only:
            report['success'] = True
            print('Picker decoration real-View check compilation: PASS (not executed)', flush=True)
        else:
            assert 'package:' + package not in shell('pm', 'list', 'packages', package).splitlines(), 'Test package already exists'
            with zipfile.ZipFile(unsigned, 'a') as apk, zipfile.ZipFile(dex) as code:
                apk.writestr('classes.dex', code.read('classes.dex'))
            aligned = work / 'aligned.apk'
            subprocess.run([str(build / 'zipalign'), '-f', '4', str(unsigned), str(aligned)], check=True)
            key = work / 'disposable.jks'
            subprocess.run(['keytool', '-genkeypair', '-keystore', str(key), '-storepass', 'android', '-keypass', 'android',
                            '-alias', 'test', '-dname', 'CN=Disposable picker tests', '-keyalg', 'RSA', '-validity', '2'],
                           check=True, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
            apk = a.output / 'picker-decoration-tests.apk'
            subprocess.run([str(build / 'apksigner'), 'sign', '--ks', str(key), '--ks-pass', 'pass:android',
                            '--out', str(apk), str(aligned)], check=True)
            subprocess.run(adb + ['install', '-r', str(apk)], check=True)
            installed = True
            shell('am', 'start', '-W', '-n', activity)
            deadline = time.monotonic() + 30
            while time.monotonic() < deadline:
                read = subprocess.run(adb + ['shell', 'run-as', package, 'cat', 'files/result.json'],
                                      text=True, stdout=subprocess.PIPE, stderr=subprocess.DEVNULL)
                if read.returncode == 0:
                    report['checks'] = json.loads(read.stdout)
                    break
                time.sleep(.2)
            assert report.get('checks', {}).get('success'), report
            report['success'] = True
            print('Picker decoration real-View checks: PASS', flush=True)
finally:
    if installed:
        shell('am', 'force-stop', package)
        report['testPackageRemoved'] = shell('pm', 'uninstall', package) == 'Success'
        shell('am', 'start', '-n', 'org.electromux.termux/org.electromux.host.HostActivity')
    (a.output / 'qualification.json').write_text(json.dumps(report, indent=2) + '\n')
