#!/usr/bin/env python3
"""Run real Android drawable regression checks without launching/touching the app."""
import argparse
from pathlib import Path
import subprocess
import tempfile
import uuid

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument('--serial')
parser.add_argument('--compile-only', action='store_true', help='Compile the Android checks without running on a device')
args = parser.parse_args()
if not args.compile_only and not args.serial:
    parser.error('--serial is required unless --compile-only')
root = Path(__file__).resolve().parents[2]
sdk = root.parent/'third_party/android_sdk/public'
android = sdk/'platforms/android-37.0/android.jar'
adb = ['adb', '-s', args.serial]
remote = '/data/local/tmp/electromux-transition-test-'+uuid.uuid4().hex+'.jar'
with tempfile.TemporaryDirectory(prefix='electromux-transition-') as directory:
    work = Path(directory)
    classes = work/'classes'
    classes.mkdir()
    subprocess.run(['javac', '-classpath', str(android), '-d', str(classes),
                    str(root/'shell/android/java/org/electromux/host/NativeTransition.java'),
                    str(root/'shell/android/java/org/electromux/host/DialogGeometry.java'),
                    str(root/'shell/android/java/org/electromux/host/NativeShadow.java'),
                    str(root/'spec/electromux/java/org/electromux/host/NativeTransitionDrawableTest.java')], check=True)
    dex = work/'test.jar'
    subprocess.run([str(sdk/'build-tools/37.0.0/d8'), '--lib', str(android),
                    '--min-api', '29', '--output', str(dex), *map(str, classes.rglob('*.class'))], check=True)
    if args.compile_only:
        print('Android drawable regression compilation: PASS')
        raise SystemExit(0)
    try:
        subprocess.run(adb+['push', str(dex), remote], check=True)
        subprocess.run(adb+['shell', 'env', 'CLASSPATH='+remote, 'app_process', '/system/bin',
                            'org.electromux.host.NativeTransitionDrawableTest'], check=True)
    finally:
        subprocess.run(adb+['shell', 'rm', '-f', remote], check=True)
