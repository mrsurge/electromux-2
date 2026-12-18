#!/usr/bin/env python3
"""Compare the local Maven artifact and Gradle consumer APK with the tested GN payload."""
import argparse
from collections import Counter
import hashlib
import json
from pathlib import Path
import zipfile

from package_runtime_aar import DEMO_ASSETS, consumer_rules


def digest(archive, name):
    with archive.open(name) as stream:
        return hashlib.file_digest(stream, 'sha256').hexdigest()


def check(condition, message):
    if not condition:
        raise ValueError(message)


def symbols(path):
    result = {}
    for line in path.read_text().splitlines():
        kind, category, name, value = line.split(maxsplit=3)
        result[kind, category, name] = value
    return result


def verify(args):
    target = 'gen/electron/shell/android/electromux_termux_apk'
    config = json.loads((args.out / (target + '.build_config.json')).read_text())
    with zipfile.ZipFile(args.out / config['apk_path']) as reference, \
            zipfile.ZipFile(args.aar) as aar, zipfile.ZipFile(args.apk) as apk:
        for archive in [reference, aar, apk]:
            duplicates = [name for name, count in Counter(archive.namelist()).items() if count > 1]
            check(not duplicates, f'Duplicate ZIP entries in {archive.filename}: {duplicates}')
        lib = 'lib/arm64-v8a/libelectromux.so'
        check([n for n in aar.namelist() if n.startswith('jni/')] ==
              ['jni/arm64-v8a/libelectromux.so'], 'Unexpected AAR native payload')
        check(aar.read('proguard.txt') == consumer_rules(), 'Runtime consumer rules differ')
        # Compose may contribute its own ARM64 shared libraries.
        check(all(n.startswith('lib/arm64-v8a/') for n in apk.namelist() if n.startswith('lib/')),
              'Unexpected APK ABI')
        native_hash = digest(reference, lib)
        check(native_hash == digest(aar, 'jni/arm64-v8a/libelectromux.so') == digest(apk, lib),
              'Native runtime differs from GN')
        assets = {n for n in reference.namelist() if n.startswith('assets/')}
        if args.without_demo:
            assets -= DEMO_ASSETS
        check(assets == {n for n in aar.namelist() if n.startswith('assets/')},
              'Unexpected AAR asset inventory')
        for name in assets:
            check(digest(reference, name) == digest(aar, name) == digest(apk, name), f'Asset mismatch: {name}')
            if reference.getinfo(name).compress_type == zipfile.ZIP_STORED:
                check(apk.getinfo(name).compress_type == zipfile.ZIP_STORED, f'Asset requires direct mapping: {name}')
        with args.electron_asar.open('rb') as stream:
            check(digest(apk, 'assets/app.asar') == hashlib.file_digest(stream, 'sha256').hexdigest(),
                  'Consumer-owned Electron app differs')
        check('assets/app.asar' not in aar.namelist(), 'Runtime artifact includes the consumer app')
    original = symbols(args.out / (target + '__compile_resources_R.txt'))
    linked = symbols(args.consumer_symbols)
    check(original.keys() <= linked.keys(), f'Missing linked resources: {original.keys() - linked.keys()}')
    return {'runtimeAssets': len(assets), 'nativeSHA256': native_hash, 'runtimeSymbols': len(original),
            'symbolsWithChangedValues': sum(value != linked[key] for key, value in original.items()),
            'appArchiveMatches': True}


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    for key in ('out', 'aar', 'apk', 'electron-asar', 'consumer-symbols'):
        parser.add_argument('--' + key, type=Path, required=True)
    parser.add_argument('--without-demo', action='store_true')
    print(json.dumps(verify(parser.parse_args()), indent=2))
