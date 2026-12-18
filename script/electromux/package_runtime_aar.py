#!/usr/bin/env python3
"""Publish the built ARM64 GN runtime to a local Maven directory for alpha qualification."""
import argparse
import hashlib
import json
from pathlib import Path
import re
import shutil
import subprocess
import tempfile
from xml.dom import minidom
from xml.etree import ElementTree as ET
import zipfile

GROUP = 'io.github.mrsurge'
ARTIFACT = 'electromux-runtime-arm64'
NAMESPACE = 'org.electromux.runtime'
ANDROID = '{http://schemas.android.com/apk/res/android}'
TARGET = 'electromux_termux_apk'
ELECTRON = Path(__file__).resolve().parents[2]
ET.register_namespace('android', ANDROID[1:-1])


def manifest(out, config):
    root = ET.parse(out / config['merged_android_manifest']).getroot()
    root.set('package', NAMESPACE)
    del root.attrib[ANDROID + 'sharedUserId']
    app = root.find('application')
    for attr in ('name', 'extractNativeLibs', 'label', 'theme', 'usesCleartextTraffic'):
        app.attrib.pop(ANDROID + attr, None)
    for activity in app.findall('activity'):
        if activity.get(ANDROID + 'name') == 'org.electromux.host.HostActivity':
            app.remove(activity)  # The consumer supplies its launcher and theme.
    for provider in app.findall('provider'):
        key = ANDROID + 'authorities'
        provider.set(key, provider.attrib[key].replace(config['package_name'] + '.', '${applicationId}.'))
    return ET.tostring(root, encoding='utf-8', xml_declaration=True)


def resource_bridge(gen, work):
    # GN's package-specific R classes inherit these non-final nested classes.
    # Leave that ABI intact and bind every field to AGP's final linked symbol.
    with zipfile.ZipFile(gen / (TARGET + '__compile_resources.srcjar')) as jar:
        original = jar.read('gen/base_module/R.java').decode()
    stub = work / 'stub/R.java'
    bridge = work / 'bridge/R.java'
    for source in (stub, bridge):
        source.parent.mkdir()
    stub.write_text(original.replace('package gen.base_module;', 'package ' + NAMESPACE + ';'))
    category = None
    lines = []
    for line in original.splitlines():
        nested = re.search(r'public static class (\w+)', line)
        if nested:
            category = nested[1]
        field = re.fullmatch(r'(\s*public static int(?:\[\])? (\w+)) = .*;', line)
        if field:
            line = f'{field[1]} = {NAMESPACE}.R.{category}.{field[2]};'
        lines.append(line)
    bridge.write_text('\n'.join(lines))
    classes = work / 'compiled'
    subprocess.run([str(ELECTRON.parent / 'third_party/jdk/current/bin/javac'),
                    '--release', '8', '-d', str(classes), str(stub), str(bridge)], check=True)
    return classes


def consumer_rules():
    paths = (ELECTRON.parent / 'third_party/jni_zero/proguard.flags',
             ELECTRON.parent / 'build/android/chromium_annotations.flags',
             ELECTRON / 'shell/android/consumer-rules.pro')
    return '\n'.join(path.read_text() for path in paths).encode()


# Public AndroidX counterparts for Chromium's snapshot inputs. Keep this
# separate from the bundled profile until device compatibility is established.
MAVEN_DEPS = (
    'com.google.android.gms:play-services-auth-api-phone:18.3.1',
    'com.google.android.gms:play-services-base:18.11.0',
    'com.google.android.gms:play-services-basement:18.12.0',
    'com.google.android.gms:play-services-clearcut:17.0.0',
    'com.google.android.gms:play-services-flags:18.1.0',
    'com.google.android.gms:play-services-identity-credentials:16.0.0-alpha12',
    'com.google.android.gms:play-services-location:21.4.0',
    'com.google.android.gms:play-services-phenotype:17.0.0',
    'com.google.android.gms:play-services-tasks:18.4.1',
    'com.google.android.gms:play-services-vision:20.1.3',
    'com.google.android.gms:play-services-vision-common:19.1.3',
    'com.google.protobuf:protobuf-javalite:4.36.2',
    'org.jetbrains.kotlin:kotlin-stdlib:2.3.0',
    'org.jetbrains.kotlinx:kotlinx-coroutines-play-services:1.10.2',
    'org.jetbrains.kotlinx:kotlinx-coroutines-android:1.11.0',
    'org.jetbrains.kotlinx:kotlinx-serialization-core-jvm:1.7.3',
    'com.google.guava:guava:33.7.1-android',
    'org.jspecify:jspecify:1.0.1',
    'androidx.activity:activity:1.13.0',
    'androidx.annotation:annotation:1.11.0',
    'androidx.appcompat:appcompat:1.8.0',
    'androidx.collection:collection:1.7.0',
    'androidx.concurrent:concurrent-futures:1.3.0',
    'androidx.core:core:1.20.0',
    'androidx.core:core-animation:1.0.0',
    'androidx.core:core-viewtree:1.0.0',
    'androidx.documentfile:documentfile:1.1.0',
    'androidx.drawerlayout:drawerlayout:1.2.0',
    'androidx.emoji2:emoji2:1.7.0',
    'androidx.fragment:fragment:1.9.2',
    'androidx.lifecycle:lifecycle-process:2.11.1',
    'androidx.navigationevent:navigationevent:1.2.0',
    'androidx.recyclerview:recyclerview:1.4.0',
    'androidx.savedstate:savedstate:1.5.0',
    'androidx.startup:startup-runtime:1.2.0',
    'androidx.tracing:tracing:2.0.5',
)


def external_class(name):
    # Include GN-generated AndroidX R classes. AGP generates their replacements.
    # Keep Chromium's JavaScript sandbox and ad services bindings.
    if name.startswith(('androidx/javascriptengine/', 'androidx/privacysandbox/')):
        return False
    return name.startswith((
        'androidx/', 'android/support/', 'kotlin/', 'kotlinx/', '_COROUTINE/',
        'org/jetbrains/annotations/', 'org/intellij/lang/annotations/', 'org/jspecify/',
        'com/google/android/gms/', 'com/google/firebase/', 'com/google/protobuf/',
        'com/google/common/', 'com/google/thirdparty/publicsuffix/',
        'com/google/errorprone/annotations/', 'com/google/j2objc/annotations/',
    ))


def pom(version, dependencies):
    project = ET.Element('project', xmlns='http://maven.apache.org/POM/4.0.0')
    for key, value in [('modelVersion', '4.0.0'), ('groupId', GROUP), ('artifactId', ARTIFACT),
                       ('version', version), ('packaging', 'aar')]:
        ET.SubElement(project, key).text = value
    url = 'https://github.com/mrsurge/electromux-2'
    ET.SubElement(project, 'name').text = 'Electromux ARM64 Runtime'
    ET.SubElement(project, 'description').text = 'Electron runtime for ARM64 Android applications.'
    ET.SubElement(project, 'url').text = url
    license_info = ET.SubElement(ET.SubElement(project, 'licenses'), 'license')
    ET.SubElement(license_info, 'name').text = 'MIT License'
    ET.SubElement(license_info, 'url').text = 'https://opensource.org/license/mit/'
    ET.SubElement(license_info, 'distribution').text = 'repo'
    developer = ET.SubElement(ET.SubElement(project, 'developers'), 'developer')
    ET.SubElement(developer, 'id').text = 'mrsurge'
    ET.SubElement(developer, 'name').text = 'Sergio Perez'
    ET.SubElement(developer, 'url').text = 'https://github.com/mrsurge'
    scm = ET.SubElement(project, 'scm')
    ET.SubElement(scm, 'connection').text = f'scm:git:{url}.git'
    ET.SubElement(scm, 'developerConnection').text = 'scm:git:ssh://git@github.com/mrsurge/electromux-2.git'
    ET.SubElement(scm, 'url').text = url
    if dependencies:
        deps = ET.SubElement(project, 'dependencies')
        for coordinate in dependencies:
            dep = ET.SubElement(deps, 'dependency')
            for key, value in zip(('groupId', 'artifactId', 'version'), coordinate.split(':'), strict=True):
                ET.SubElement(dep, key).text = value
    ET.indent(project)
    return ET.tostring(project, encoding='unicode') + '\n'


def add_interpolator(result, work):
    # Chromium vendors a discontinued interpolator. AndroidX 1.0.0 provides
    # the other curves and a binary-incompatible LookupTableInterpolator.
    # Compile the missing curve from the same checkout, renaming its helper
    # in a scratch copy so neither class shadows the published helper.
    package = Path('androidx/interpolator/view/animation')
    sources = (ELECTRON.parent / 'third_party/androidx/local_modifications/interpolator'
               / 'java/src' / package)
    scratch = work / 'interpolator'
    scratch.mkdir()
    inputs = []
    for name in ('FastOutExtraSlowInInterpolator', 'LookupTableInterpolator'):
        source = sources / (name + '.java')
        text = source.read_text()
        if 'LookupTableInterpolator' not in text:
            raise ValueError(f'Unexpected interpolator implementation: {source}')
        target = scratch / source.name.replace('LookupTableInterpolator', 'ElectromuxLookupTableInterpolator')
        target.write_text(text.replace('LookupTableInterpolator', 'ElectromuxLookupTableInterpolator'))
        inputs.append(str(target))
    sdk = ELECTRON.parent / 'third_party/android_sdk/public/platforms/android-37.0/android.jar'
    subprocess.run([str(ELECTRON.parent / 'third_party/jdk/current/bin/javac'),
                    '--release', '8', '-classpath', str(sdk), '-d', str(scratch), *inputs], check=True)
    for path in sorted((scratch / package).glob('*.class')):
        result.writestr(entry(path.relative_to(scratch).as_posix()), path.read_bytes())


def classes_jar(out, config, gen, work, maven_dependencies):
    compiled = resource_bridge(gen, work)
    dest = work / 'classes.jar'
    seen = {}
    with zipfile.ZipFile(dest, 'w', zipfile.ZIP_DEFLATED) as result:
        for dex in config['all_dex_files']:
            if not dex.startswith('obj/') or not dex.endswith('.dex.jar'):
                raise ValueError(f'Unknown GN dex input: {dex}')
            params = out / ('gen/' + dex.removeprefix('obj/').removesuffix('.dex.jar') + '.params.json')
            jar = out / json.loads(params.read_text())['processed_jar_path']
            with zipfile.ZipFile(jar) as src:
                for name in src.namelist():
                    if not name.endswith('.class') or name.startswith(('gen/base_module/R$', 'META-INF/')) or name in ('gen/base_module/R.class', 'module-info.class'):
                        continue
                    if maven_dependencies and external_class(name):
                        continue
                    data = src.read(name)
                    digest = hashlib.sha256(data).digest()
                    if name in seen:
                        if seen[name] != digest:
                            raise ValueError(f'Conflicting runtime class: {name} in {jar}')
                        continue
                    seen[name] = digest
                    result.writestr(entry(name), data)
        if maven_dependencies:
            add_interpolator(result, work)
        for f in sorted((compiled / 'gen/base_module').glob('*.class')):
            result.writestr(entry(f.relative_to(compiled).as_posix()), f.read_bytes())
    return dest


def fold_shared_attributes(files):
    # AndroidX and Chromium may declare the same attr inside separate styleables.
    # AGP accepts one definition and any number of references within an AAR.
    definitions = {}
    for path, data in files.items():
        if not path.startswith('res/values') or b'<attr ' not in data:
            continue
        doc = minidom.parseString(data)
        changed = False
        for attr in doc.getElementsByTagName('attr'):
            name = attr.getAttribute('name')
            if ':' in name or (attr.attributes.length == 1 and not attr.getElementsByTagName('*')):
                continue
            key = (Path(path).parent, name)
            signature = (sorted(attr.attributes.items()),
                         [node.toxml() for node in attr.childNodes if node.nodeType == node.ELEMENT_NODE])
            if key not in definitions:
                definitions[key] = signature
                continue
            if definitions[key] != signature:
                raise ValueError(f'Incompatible definitions of {name} in {path}')
            if attr.parentNode.tagName == 'declare-styleable':
                ref = doc.createElement('attr')
                ref.setAttribute('name', name)
                attr.parentNode.replaceChild(ref, attr)
            else:
                attr.parentNode.removeChild(attr)
            changed = True
        if changed:
            files[path] = doc.toxml(encoding='utf-8')


def entry(name):
    info = zipfile.ZipInfo(name)
    info.compress_type = zipfile.ZIP_DEFLATED
    info.external_attr = 0o100644 << 16
    return info


def resources(out, gen):
    config = json.loads((gen / (TARGET + '.res.build_config.json')).read_text())
    files = {}
    for index, archive in enumerate(config['dependency_zips'] + config['dependency_zip_overlays']):
        with zipfile.ZipFile(out / archive) as src:
            for entry in src.infolist():
                if entry.is_dir():
                    continue
                folder, name = entry.filename.split('/')[-2:]
                if folder.startswith('values'):
                    name = f'gn_{index}_{name}'
                files[f'res/{folder}/{name}'] = src.read(entry)
    fold_shared_attributes(files)
    return files


DEMO_ASSETS = {
    'assets/' + name for name in (
        'index.html', 'presentation_demo_main.cjs', 'presentation_demo_preload.cjs',
        'presentation_demo_dialog.html', 'presentation_owner_preload.cjs',
        'window_shell_demo.html', 'window_shell_preload.cjs', 'picker_demo.html',
        'picker_demo_preload.cjs', 'te2_file_picker.js', 'window_surface_probe.html',
    )
}


def publish(out, repo, version, without_demo=False, maven_dependencies=False,
            central_bundle=None, signing_key=None):
    if central_bundle:
        from central_bundle import validate, bundle
        validate(version, signing_key or '')
        if not (without_demo and maven_dependencies):
            raise ValueError('Central runtime requires --without-demo and --maven-dependencies')
    gen = out / 'gen/electron/shell/android'
    config = json.loads((gen / (TARGET + '.build_config.json')).read_text())
    dest = repo / Path(*GROUP.split('.')) / ARTIFACT / version
    dest.parent.mkdir(parents=True, exist_ok=True)
    if dest.exists():
        raise FileExistsError(f'Already published locally: {dest}')
    stem = f'{ARTIFACT}-{version}'
    with tempfile.TemporaryDirectory(dir=dest.parent) as tmp:
        work = Path(tmp)
        release = work / 'release'
        release.mkdir()
        with zipfile.ZipFile(release / (stem + '.aar'), 'w', zipfile.ZIP_DEFLATED, compresslevel=1) as aar:
            aar.writestr(entry('AndroidManifest.xml'), manifest(out, config))
            aar.writestr(entry('proguard.txt'), consumer_rules())
            aar.writestr(entry('classes.jar'), classes_jar(out, config, gen, work, maven_dependencies).read_bytes())
            aar.writestr(entry('R.txt'), (gen / (TARGET + '__compile_resources_R.txt')).read_bytes())
            for name, data in resources(out, gen).items():
                aar.writestr(entry(name), data)
            with zipfile.ZipFile(out / config['apk_path']) as apk:
                libs = [n for n in apk.namelist() if n.startswith('lib/')]
                if libs != ['lib/arm64-v8a/libelectromux.so']:
                    raise ValueError(f'Unexpected GN APK native payload: {libs}')
                for name in libs + [n for n in apk.namelist() if n.startswith('assets/')]:
                    if without_demo and name in DEMO_ASSETS:
                        continue
                    with apk.open(name) as src, aar.open(entry(name.replace('lib/', 'jni/', 1) if name in libs else name), 'w') as dst:
                        shutil.copyfileobj(src, dst)
        dependencies = MAVEN_DEPS if maven_dependencies else ()
        (release / (stem + '.pom')).write_text(pom(version, dependencies))
        metadata = {
            'dependencies': dependencies,
            'bundledReferenceDemo': not without_demo,
            'sourceRevision': subprocess.check_output(['git', 'rev-parse', 'HEAD'], cwd=ELECTRON, text=True).strip(),
            'workingTreeDirty': bool(subprocess.check_output(['git', 'status', '--porcelain'], cwd=ELECTRON)),
            'gnArgs': (out / 'args.gn').read_text(),
            'gnTarget': TARGET,
            'sourceApkSha256': hashlib.sha256((out / config['apk_path']).read_bytes()).hexdigest(),
            'aarSha256': hashlib.sha256((release / (stem + '.aar')).read_bytes()).hexdigest(),
        }
        (release / (stem + '-build.json')).write_text(json.dumps(metadata, indent=2) + '\n')
        if central_bundle:
            bundle(out, work, release, stem, dest.relative_to(repo), central_bundle, signing_key)
        release.rename(dest)
    print(dest / (stem + '.aar'))


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--out', type=Path, required=True)
    parser.add_argument('--repository', type=Path, required=True)
    parser.add_argument('--version', required=True)
    parser.add_argument("--without-demo", action="store_true", help="Omit the Electromux reference application assets")
    parser.add_argument('--maven-dependencies', action='store_true',
                        help='Experimental Gradle-resolved dependencies instead of bundled classes')
    parser.add_argument('--central-bundle', type=Path, help='Write a signed Central Portal upload ZIP')
    parser.add_argument('--signing-key', help='Full OpenPGP fingerprint for the local GPG signer')
    args = parser.parse_args()
    if bool(args.central_bundle) != bool(args.signing_key):
        parser.error('--central-bundle and --signing-key must be used together')
    if not re.fullmatch(r'[0-9][\w.-]*', args.version):
        parser.error('Supply a Maven version beginning with a digit')
    publish(args.out.resolve(), args.repository.resolve(), args.version, args.without_demo, args.maven_dependencies,
            args.central_bundle, args.signing_key)
