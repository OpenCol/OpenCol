#!/usr/bin/env python3
"""The map editor's global names, prefixed for opencol: src/mapedit/prefix.h.

    cmake --build build/cmake --target mapedit-prefix      (runs this on the editor's objects)
    python3 tools/mapedit_prefix.py OBJECT... > src/mapedit/prefix.h

The editor (src/mapedit, copied from OpenCol/mapedit) is 1994 code like the game, with the
same run-time and many of the same names (timer_install, mouse_show, msc_itoa ...). Built into opencol, each of its
globals is renamed mapedit_NAME by a #define in prefix.h, which embed.h puts before every
source of it. The names are what the editor's objects define (nm), compiled without the
prefix (CMake's mapedit_scan), and the host interface its platform layer provides
(src/mapedit/platform/host.h), which opencol implements (src/mapedit/host.cpp). Run it again
when the editor's code changes: a name it misses is a link error (defined twice), not a
silent mix-up.
"""
import os
import re
import subprocess
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
HOST_H = os.path.join(ROOT, 'src', 'mapedit', 'platform', 'host.h')


def defined(obj):
    out = subprocess.run(['nm', '-g', '-P', obj], capture_output=True, text=True, check=True).stdout
    names = set()
    for line in out.splitlines():
        parts = line.split()
        if len(parts) < 2 or parts[1] in ('U', 'u', 'v', 'w'):
            continue
        name = parts[0]
        if sys.platform == 'darwin' and name.startswith('_'):
            name = name[1:]         # Mach-O's C names start with an underscore
        names.add(name)
    return names


def main(objs):
    names = set()
    for o in objs:
        names |= defined(o)
    # the host interface: implemented by opencol, called by the editor
    text = re.sub(r'/\*.*?\*/', '', open(HOST_H).read(), flags=re.S)
    names |= set(re.findall(r'\b(host_[a-z_0-9]+)\b', text))
    names = sorted(n for n in names if re.fullmatch(r'[A-Za-z_]\w*', n) and not n.startswith('mapedit_'))
    print('/* prefix.h -- the map editor\'s global names, renamed for opencol (embed.h).')
    print(' * Made by tools/mapedit_prefix.py; do not edit. */')
    print('#ifndef OPENCOL_MAPEDIT_PREFIX_H')
    print('#define OPENCOL_MAPEDIT_PREFIX_H')
    for n in names:
        print('#define %s mapedit_%s' % (n, n))
    print('#endif')
    print('%d names' % len(names), file=sys.stderr)
    return 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
