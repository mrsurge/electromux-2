"""Build a signed local Central Portal archive. No key creation or uploads."""
import hashlib
import os
from pathlib import Path
import re
import shutil
import subprocess
import tempfile
import zipfile

ROOT = Path(__file__).resolve().parents[2]
DIGESTS = ('md5', 'sha1', 'sha256', 'sha512')
ARTIFACTS = ('.aar', '.pom', '-sources.jar', '-javadoc.jar')


def validate(version, fingerprint):
    if not re.fullmatch(r'[0-9][A-Za-z0-9_.-]*', version) or version.upper().endswith('-SNAPSHOT'):
        raise ValueError('Central requires a release version')
    if not re.fullmatch(r'(?:[A-Fa-f0-9]{40}|[A-Fa-f0-9]{64})', fingerprint):
        raise ValueError('Specify the full OpenPGP fingerprint')


def jar(path, entries):
    with zipfile.ZipFile(path, 'x') as archive:
        for name, data in sorted(entries.items()):
            archive.writestr(zipfile.ZipInfo(name), data, compress_type=zipfile.ZIP_DEFLATED)


def companions(out, work, release, stem):
    java = ROOT / 'shell/android/java'
    sources = [(out / line).resolve() for line in
               (out / 'gen/electron/shell/android/host_java.sources').read_text().splitlines()]
    files = {p.relative_to(java).as_posix(): p.read_bytes() for p in sources}
    # The packager compiles the two modified AndroidX inputs in this scratch directory.
    for p in (work / 'interpolator').glob('*.java'):
        files['androidx/interpolator/view/animation/' + p.name] = p.read_bytes()
    notices = {'META-INF/LICENSE': (ROOT / 'LICENSE').read_bytes()}
    with zipfile.ZipFile(release / (stem + '.aar')) as aar:
        with aar.open('classes.jar') as src, (work / 'api.jar').open('wb') as dst:
            shutil.copyfileobj(src, dst)
        for name in aar.namelist():
            if name.startswith('assets/') and name.endswith(('_LICENSE', '_NOTICE')):
                notices['META-INF/' + Path(name).name] = aar.read(name)
    jar(release / (stem + '-sources.jar'), files | notices)
    docs = work / 'docs'
    classpath = [work / 'api.jar',
                 ROOT.parent / 'third_party/android_sdk/public/platforms/android-37.0/android.jar',
                 out / 'obj/third_party/androidx/androidx_core_core_java.ijar.jar',
                 out / 'lib.java/third_party/androidx/androidx_annotation_annotation_jvm_java.filtered.jar',
                 ROOT.parent / 'third_party/kotlin_stdlib/cipd/kotlin-stdlib-jdk8.jar']
    subprocess.run([ROOT.parent / 'third_party/jdk/current/bin/javadoc', '-quiet', '-notimestamp',
                    '-Xdoclint:none', '-encoding', 'UTF-8', '-d', docs, '-classpath',
                    os.pathsep.join(map(str, classpath)), *sources], check=True)
    files = {p.relative_to(docs).as_posix(): p.read_bytes() for p in docs.rglob('*') if p.is_file()}
    for p in (ROOT / 'docs/electromux/guides').glob('*.md'):
        files['guides/' + p.name] = p.read_bytes()
    jar(release / (stem + '-javadoc.jar'), files | notices)


def checksum(path, algorithm):
    with path.open('rb') as stream:
        return hashlib.file_digest(stream, lambda: hashlib.new(algorithm, usedforsecurity=False)).hexdigest()


def verify(path, key):
    result = subprocess.run(['gpg', '--batch', '--no-auto-key-retrieve', '--status-fd=1',
                             '--verify', str(path) + '.asc', path],
                            capture_output=True, text=True)
    valid = [line.split() for line in result.stdout.splitlines()
             if line.startswith('[GNUPG:] VALIDSIG ')]
    if result.returncode or len(valid) != 1 or key.upper() not in (valid[0][2], valid[0][-1]):
        raise ValueError(f'Signature verification failed for {path.name}')
    for algorithm in DIGESTS:
        if Path(str(path) + '.' + algorithm).read_text() != checksum(path, algorithm):
            raise ValueError(f'{algorithm} mismatch for {path.name}')


def bundle(out, work, release, stem, prefix, target, key):
    if target.exists():
        raise FileExistsError(target)
    companions(out, work, release, stem)
    entries = []
    for suffix in ARTIFACTS:
        path = release / (stem + suffix)
        signature = release / (path.name + '.asc')
        subprocess.run(['gpg', '--armor', '--detach-sign', '--digest-algo', 'SHA256',
                        '--local-user', key, '--output', signature, path], check=True)
        entries.extend([path, signature])
        for algorithm in DIGESTS:
            sidecar = release / (path.name + '.' + algorithm)
            sidecar.write_text(checksum(path, algorithm))
            entries.append(sidecar)
    target.parent.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(dir=target.parent) as tmp:
        archive = Path(tmp) / 'bundle.zip'
        with zipfile.ZipFile(archive, 'x') as z:
            for path in entries:
                z.write(path, (prefix / path.name).as_posix())
        if archive.stat().st_size > 1_000_000_000:
            raise ValueError('Bundle exceeds 1 GB')
        # Verify the exact upload bytes independently of the local repository.
        with zipfile.ZipFile(archive) as z:
            z.extractall(tmp)
        for suffix in ARTIFACTS:
            verify(Path(tmp) / prefix / (stem + suffix), key)
        os.link(archive, target)  # Publish only a complete ZIP, without replacing an existing one.
