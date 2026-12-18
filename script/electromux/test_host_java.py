#!/usr/bin/env python3
"""Run pure Java production policy tests with the pinned Chromium JDK and JUnit."""
from pathlib import Path
import os
import subprocess
import tempfile

root = Path(__file__).resolve().parents[2]
deps = root.parent / 'third_party'
jdk = deps / 'jdk/current/bin'
junit = deps / 'junit/src/src/main/java'
hamcrest = deps / 'hamcrest/cipd/lib/hamcrest-core.jar'
production = root / 'shell/android/java'
suite = root / 'spec/electromux/java'
tests = [suite / 'org/electromux/host/DialogGeometryTest.java']
runner = 'org.junit.runner.JUnitCore'
with tempfile.TemporaryDirectory(prefix='electromux-host-junit-') as directory:
    subprocess.run([jdk / 'javac', '-d', directory, '-cp', hamcrest,
                    '-sourcepath', os.pathsep.join(map(str, (production, suite, junit))),
                    junit / 'org/junit/runner/JUnitCore.java', *tests], check=True)
    names = ['.'.join(test.relative_to(suite).with_suffix('').parts) for test in tests]
    subprocess.run([jdk / 'java', '-cp', directory + os.pathsep + str(hamcrest),
                    runner, *names], check=True)
