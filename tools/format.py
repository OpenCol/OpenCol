#!/usr/bin/env python3
"""The port's code in one layout: clang-format, with the repository's .clang-format.

    python3 tools/format.py [--check] [FILE...]      every file of the port by default

The port's files are src/game, src/port, src/platform, src/main, src/include and src/features.
src/mapedit (OpenCol/mapedit's code, ORIGIN.md) and third_party keep the layout of where they came
from.
--check changes nothing: it lists the files clang-format would change and exits 1 if any, 2
without the clang-format it needs.

clang-format's layout differs between its versions, so the check needs the version tools/ci.py uses
(VERSION below): `pip install clang-format==23.1.2`, or Homebrew's llvm of that version. A
layout change is a change of whitespace only: the compiled code stays the same.
"""
import os
import re
import shutil
import subprocess
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
DIRS = ('src/game', 'src/port', 'src/platform', 'src/main', 'src/include', 'src/features')
VERSION = '23.1'


def files():
    return sorted(os.path.join(d, f) for top in DIRS for d, _, fs in os.walk(os.path.join(ROOT, top))
                  for f in fs if f.endswith(('.cpp', '.h')))


def main(argv):
    check = '--check' in argv
    paths = [os.path.abspath(p) for p in argv if p != '--check'] or files()
    exe = os.environ.get('CLANG_FORMAT') or shutil.which('clang-format')
    if not exe:
        print('no clang-format (pip install clang-format==%s.2)' % VERSION)
        return 2
    version = subprocess.run([exe, '--version'], capture_output=True, text=True).stdout
    m = re.search(r'version (\d+\.\d+)', version)
    if not m or m.group(1) != VERSION:
        print('clang-format %s, not %s: its layout may differ (pip install clang-format==%s.2)'
              % (m.group(1) if m else '?', VERSION, VERSION))
        if check:
            return 2
    if not check:
        subprocess.run([exe, '-i'] + paths, check=True)
        return 0
    bad = []
    for p in paths:
        out = subprocess.run([exe, p], capture_output=True).stdout
        if out != open(p, 'rb').read():
            bad.append(os.path.relpath(p, ROOT))
    for p in bad:
        print('to format: %s' % p)
    print('%d of %d files to format' % (len(bad), len(paths)))
    return 1 if bad else 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
