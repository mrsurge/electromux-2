#!/usr/bin/env python3
"""Build standalone ARM64 R8 consumers against a local Maven Electromux AAR."""
import argparse
import io
from pathlib import Path
import shutil
import subprocess
from types import SimpleNamespace
from xml.etree import ElementTree as ET
import zipfile

from check_runtime_aar import check, verify
from package_runtime_aar import MAVEN_DEPS, external_class

FIXTURE = Path(__file__).resolve().parents[2] / 'spec/fixtures/electromux/aar-consumer'
PROFILES = {
    'java': (),
    'core': ('androidx.core:core:1.15.0',),
    'kotlin': ('org.jetbrains.kotlin:kotlin-stdlib:2.1.20',),
    'compose': ('androidx.core:core:1.15.0', 'org.jetbrains.kotlin:kotlin-stdlib:2.1.20',
                'androidx.activity:activity-compose:1.10.1'),
}


def prepare(project, profile):
    shutil.copytree(FIXTURE, project, ignore=shutil.ignore_patterns('build', '.gradle', 'local.properties'))
    build = project / 'build.gradle'
    script = build.read_text()
    for coordinate in PROFILES[profile]:
        script += f"\ndependencies {{ implementation '{coordinate}' }}\n"
    if profile in ('kotlin', 'compose'):
        props = project / 'gradle.properties'
        props.write_text(props.read_text().replace('android.builtInKotlin=false', 'android.builtInKotlin=true'))
        source = project / 'src/main/kotlin/org/electromux/consumer/Smoke.kt'
        source.parent.mkdir(parents=True, exist_ok=True)
        code = '''package org.electromux.consumer

fun runtimeActivity(): Class<*> = org.electromux.host.HostActivity::class.java
'''
        if profile == 'compose':
            script = script.replace('plugins {', """plugins {
    id 'org.jetbrains.kotlin.plugin.compose' version '2.2.10'""", 1)
            script += '\nandroid.buildFeatures.compose = true\n'
            code += '''
@androidx.compose.runtime.Composable
fun RuntimeLabel() {
    androidx.compose.foundation.text.BasicText(runtimeActivity().simpleName)
}
'''
            script += "\ndependencies { implementation 'androidx.compose.foundation:foundation:1.11.2' }\n"
        source.write_text(code)
    build.write_text(script)


def check_dependencies(aar):
    pom = ET.parse(aar.with_suffix('.pom'))
    coordinates = [':'.join(dep.findtext('{*}' + field) for field in ('groupId', 'artifactId', 'version'))
                   for dep in pom.findall('./{*}dependencies/{*}dependency')]
    check(tuple(coordinates) == MAVEN_DEPS, 'Expected a --maven-dependencies artifact')
    with zipfile.ZipFile(aar) as archive, zipfile.ZipFile(io.BytesIO(archive.read('classes.jar'))) as classes:
        names = classes.namelist()
        check(len(names) == len(set(names)), 'Duplicate class in runtime')
        # AndroidX 1.0.0 lacks this curve, and its helper has an incompatible ABI.
        curves = 'androidx/interpolator/view/animation/'
        expected = {curves + 'FastOutExtraSlowInInterpolator.class',
                    curves + 'ElectromuxLookupTableInterpolator.class'}
        check({name for name in names if external_class(name)} == expected,
              'Unexpected shared classes or missing private interpolator')
        check((curves + 'ElectromuxLookupTableInterpolator').encode() in
              classes.read(curves + 'FastOutExtraSlowInInterpolator.class'),
              'Curve does not reference its private helper')


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ('out', 'repository', 'assets', 'work'):
        parser.add_argument('--' + name, required=True, type=lambda value: Path(value).resolve())
    parser.add_argument('--version', required=True)
    parser.add_argument('--gradle', default='gradle')
    parser.add_argument('--profiles', nargs='+', choices=PROFILES, default=list(PROFILES))
    parser.add_argument('--without-demo', action='store_true')
    args = parser.parse_args()
    aar = (args.repository / 'io/github/mrsurge/electromux-runtime-arm64' / args.version /
           f'electromux-runtime-arm64-{args.version}.aar')
    check_dependencies(aar)
    for profile in args.profiles:
        project = args.work / profile
        prepare(project, profile)
        subprocess.run([args.gradle, '--max-workers=4', f'-PelectromuxRepo={args.repository}',
                        f'-PelectromuxVersion={args.version}', f'-PelectronAppAssets={args.assets}',
                        'checkReleaseDuplicateClasses', 'assembleRelease'], cwd=project, check=True)
        output = project / 'build'
        apk, = (output / 'outputs/apk/release').glob('*.apk')
        symbols, = (output / 'intermediates/runtime_symbol_list/release').rglob('R.txt')
        print(profile, verify(SimpleNamespace(out=args.out, aar=aar, apk=apk,
              electron_asar=args.assets / 'app.asar', consumer_symbols=symbols,
              without_demo=args.without_demo)), flush=True)


if __name__ == '__main__':
    main()
