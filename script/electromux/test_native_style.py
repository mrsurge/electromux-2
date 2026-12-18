#!/usr/bin/env python3
"""Build/run the dependency-light native CSS contract tests on the host."""
import argparse
import concurrent.futures
import pathlib
import subprocess
import tempfile

parser = argparse.ArgumentParser()
parser.add_argument('--sanitize', action='store_true')
args = parser.parse_args()
root = pathlib.Path(__file__).resolve().parents[2]
lexbor = root / 'third_party/lexbor/source'
flags = ['-O1', '-g', '-fno-omit-frame-pointer', '-fsanitize=address,undefined'] if args.sanitize else ['-O2']
with tempfile.TemporaryDirectory(prefix='electromux-css-test-') as directory:
    build = pathlib.Path(directory)
    sources = sorted(lexbor.rglob('*.c'))
    objects = [build / f'{i}.o' for i in range(len(sources))]
    def compile_one(pair):
        source, obj = pair
        subprocess.run(['cc', '-std=c99', '-D_DEFAULT_SOURCE', '-DLEXBOR_STATIC',
                        '-I'+str(lexbor), *flags, '-c', str(source), '-o', str(obj)], check=True)
    with concurrent.futures.ThreadPoolExecutor(max_workers=7) as pool:
        list(pool.map(compile_one, zip(sources, objects)))
    executable = build / 'test'
    subprocess.run(['c++', '-std=c++20', '-DLEXBOR_STATIC', '-I'+str(root),
                    '-I'+str(lexbor), *flags, str(root/'shell/android/native_style.cc'),
                    str(root/'spec/electromux/native_style_test.cc'), *map(str, objects),
                    '-lm', '-o', str(executable)], check=True)
    demo = root / 'spec/fixtures/electromux/theme-demo-app'
    subprocess.run([str(executable), str(demo/'slate-native.css'), str(demo/'frost-native.css')], check=True)
