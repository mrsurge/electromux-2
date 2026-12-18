#!/usr/bin/env python3
"""Run inside Termux to expose the installed APK's Node CLI; no Node required."""

import argparse
import hashlib
import os
from pathlib import Path
import shutil
import subprocess
import tempfile
import zipfile


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--prefix', type=Path, default=Path.home() / '.local')
    args = parser.parse_args()
    paths = subprocess.check_output(
        ['/system/bin/pm', 'path', 'org.electromux.termux'], text=True).splitlines()
    apk = Path(next(p.removeprefix('package:') for p in paths if p.endswith('/base.apk')))
    if os.getuid() != Path('/data/data/org.electromux.termux/files').stat().st_uid:
        parser.error('Run from the Termux installation sharing the host UID')
    with apk.open('rb') as stream:
        digest = hashlib.file_digest(stream, 'sha256').hexdigest()
    root = args.prefix.expanduser().resolve()
    versions = root / 'lib' / 'electromux-node'
    versions.mkdir(parents=True, exist_ok=True)
    # An APK update can change its installation path even for identical bytes.
    identity = digest + '-' + hashlib.sha256(os.fsencode(apk)).hexdigest()[:12]
    version = versions / identity
    if not version.exists():
        staging = Path(tempfile.mkdtemp(prefix='.staging-', dir=versions))
        try:
            with zipfile.ZipFile(apk) as package:
                for source, target in [
                    ('assets/electromux_node_launcher', 'electromux'),
                    ('assets/icudtl.dat', 'icudtl.dat'),
                    ('assets/snapshot_blob_64.bin', 'snapshot_blob.bin'),
                ]:
                    (staging / target).write_bytes(package.read(source))
                library = package.getinfo('lib/arm64-v8a/libelectromux.so')
                if library.compress_type == zipfile.ZIP_STORED:
                    runtime = str(apk) + '!/' + library.filename
                else:
                    # Android extracts compressed ARM64 libraries alongside base.apk.
                    installed = apk.parent / 'lib/arm64/libelectromux.so'
                    if not installed.is_file():
                        raise FileNotFoundError(f'Missing installed native library: {installed}')
                    runtime = str(installed)
            (staging / 'runtime.conf').write_text(runtime + '\n')
            (staging / 'resources').mkdir()
            (staging / 'electromux').chmod(0o700)
            staging.rename(version)
        finally:
            if staging.exists():
                shutil.rmtree(staging)
    commands = root / 'bin'
    commands.mkdir(parents=True, exist_ok=True)
    command = commands / 'electromux'
    if command.exists() and not command.is_symlink():
        parser.error(f'Refusing to replace existing file: {command}')
    with tempfile.TemporaryDirectory(prefix='.electromux-', dir=commands) as temp:
        link = Path(temp) / 'electromux'
        link.symlink_to(version / 'electromux')
        link.replace(command)
    print(f'Installed {command}\nAPK SHA-256: {digest}')
    print(f'Try: {command} --run-as-node --version')


if __name__ == '__main__':
    main()
