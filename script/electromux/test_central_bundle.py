#!/usr/bin/env python3
"""Verify the layout, metadata and signatures of a local Electromux Central ZIP."""
import argparse
import hashlib
import io
from pathlib import Path
import tempfile
from xml.etree import ElementTree as ET
import zipfile

from central_bundle import ARTIFACTS, DIGESTS, validate, verify
from package_runtime_aar import ARTIFACT, GROUP, MAVEN_DEPS, pom


def require(condition, message):
    if not condition:
        raise ValueError(message)


def check_bundle(archive, version, fingerprint):
    validate(version, fingerprint)
    prefix = Path(*GROUP.split('.')) / ARTIFACT / version
    stem = f'{ARTIFACT}-{version}'
    files = [stem + suffix for suffix in ARTIFACTS]
    expected = {(prefix / (name + extra)).as_posix() for name in files
                for extra in ('', '.asc', *('.' + d for d in DIGESTS))}
    with tempfile.TemporaryDirectory() as directory, zipfile.ZipFile(archive) as z:
        require(sorted(z.namelist()) == sorted(expected), 'Incorrect or duplicate Central entries')
        z.extractall(directory)
        root = Path(directory) / prefix
        for name in files:
            verify(root / name, fingerprint)
        xml = (root / (stem + '.pom')).read_text()
        require(xml == pom(version, MAVEN_DEPS), 'POM differs from the runtime contract')
        project = ET.fromstring(xml)
        for field in ('name', 'description', 'url', 'licenses/license/name', 'developers/developer/name',
                      'scm/url', 'scm/connection', 'scm/developerConnection'):
            require(project.findtext('./{*}' + field.replace('/', '/{*}')), f'Missing POM {field}')
        with zipfile.ZipFile(root / (stem + '-sources.jar')) as sources:
            require('org/electromux/host/HostActivity.java' in sources.namelist(), 'Missing host source')
            require('androidx/interpolator/view/animation/ElectromuxLookupTableInterpolator.java'
                    in sources.namelist(), 'Missing modified interpolator source')
        with zipfile.ZipFile(root / (stem + '-javadoc.jar')) as docs:
            for name in ('index.html', 'org/electromux/host/HostActivity.html', 'guides/AAR.md'):
                require(docs.getinfo(name).file_size > 0, f'Missing documentation for {name}')
        with zipfile.ZipFile(root / (stem + '.aar')) as aar:
            require('assets/app.asar' not in aar.namelist(), 'Unexpected application payload')
            with zipfile.ZipFile(io.BytesIO(aar.read('classes.jar'))) as classes:
                require('org/electromux/host/HostActivity.class' in classes.namelist(), 'Missing host')
            print('ARM64 SHA256', hashlib.sha256(aar.read('jni/arm64-v8a/libelectromux.so')).hexdigest())


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('archive', type=Path)
    parser.add_argument('--version', required=True)
    parser.add_argument('--signing-key', required=True)
    args = parser.parse_args()
    check_bundle(args.archive, args.version, args.signing_key)
    print('Central ZIP local verification passed')
