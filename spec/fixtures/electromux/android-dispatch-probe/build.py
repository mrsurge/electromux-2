#!/usr/bin/env python3
"""Build unsigned standalone probe APKs with local SDK tools; no Gradle/network."""
import argparse
from pathlib import Path
import subprocess
import zipfile

p = argparse.ArgumentParser()
p.add_argument('--sdk', required=True, type=Path)
p.add_argument('--java-home', required=True, type=Path)
p.add_argument('--output', required=True, type=Path)
a = p.parse_args()
src = Path(__file__).resolve().parent
out = a.output.resolve()
out.mkdir(parents=True, exist_ok=True)
tools = a.sdk / 'build-tools/37.0.0'
android = a.sdk / 'platforms/android-37.0/android.jar'
classes = out / 'classes'
classes.mkdir(exist_ok=True)
subprocess.run([str(a.java_home / 'bin/javac'), '-source', '17', '-target', '17',
                '-classpath', str(android), '-d', str(classes), str(src / 'ProbeActivity.java')], check=True)
dex = out / 'dex'
dex.mkdir(exist_ok=True)
subprocess.run([str(a.java_home / 'bin/java'), '-cp', str(tools / 'lib/d8.jar'),
                'com.android.tools.r8.D8', '--min-api', '29', '--lib', str(android),
                '--output', str(dex), *map(str, sorted(classes.rglob('*.class')))], check=True)
for variant in ['debug', 'release']:
    manifest = out / f'{variant}-AndroidManifest.xml'
    manifest.write_text(f'''<manifest xmlns:android="http://schemas.android.com/apk/res/android"
        package="org.electromux.dispatchprobe.{variant}" android:versionCode="1" android:versionName="1">
      <uses-sdk android:minSdkVersion="29" android:targetSdkVersion="37"/>
      <application android:label="Dispatcher probe {variant}" android:debuggable="{str(variant == 'debug').lower()}"
          android:allowBackup="false" android:theme="@android:style/Theme.Material.Light.NoActionBar">
        <activity android:name="org.electromux.dispatchprobe.ProbeActivity" android:exported="true">
          <intent-filter><action android:name="android.intent.action.MAIN"/>
            <category android:name="android.intent.category.LAUNCHER"/></intent-filter>
        </activity>
      </application>
    </manifest>''')
    apk = out / f'dispatch-probe-{variant}-unsigned.apk'
    subprocess.run([str(tools / 'aapt2'), 'link', '-I', str(android),
                    '--manifest', str(manifest), '-o', str(apk)], check=True)
    with zipfile.ZipFile(apk, 'a', compression=zipfile.ZIP_DEFLATED) as z:
        z.write(src / 'CHROMIUM_LICENSE', 'assets/CHROMIUM_LICENSE')
        for f in sorted(dex.glob('*.dex')):
            z.write(f, f.name)
    print(apk)
