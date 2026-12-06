#!/usr/bin/env python3
"""The original code, linked flat: dos-decomp's objects without overlays, for an emulator.

    python3 tests/unit/flat.py --msc PATH/TO/MSC6 --exe PATH/TO/VICEROY.EXE   -> build/flat/FLAT.EXE, FLAT.MAP

Every function in dos-decomp compiles to the shipped bytes, and its build checks that every
fixup reaches the address the shipped program's does. Linked in the original order but with
no overlay groups, the whole program is resident: running one function needs no overlay
manager, no thunks, no DOS. The game's data lands at its shipped offsets (the order is the
original's), so a checkpoint of the original's data segment can be loaded as it is. Only the
C run-time library's own data sits elsewhere, after the game's uninitialised data.

The objects come from decomp/build (python3 decomp/tools/build.py --no-link makes them), the
assembly modules from the player's EXE (decomp/tools/asm_from_exe.py).
"""
import json
import os
import re
import shutil
import subprocess
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
DECOMP = os.path.join(ROOT, 'decomp')
sys.path.insert(0, os.path.join(DECOMP, 'tools'))
import asm_from_exe                     # noqa: E402
import build                            # noqa: E402

OUT = os.path.join(ROOT, 'build', 'flat')


def link(msc, exe):
    """Link FLAT.EXE; returns its path."""
    shutil.rmtree(OUT, ignore_errors=True)
    os.makedirs(OUT)
    mods = build.modules()
    for o, mod in mods:
        obj = os.path.join(build.BUILD, 'obj', o, o + '.OBJ')
        if not os.path.exists(obj):
            path, log = build.compile_module(msc, o, mod)
            if not path:
                sys.exit('%s does not compile: %s' % (mod, log[-500:]))
            obj = path
        shutil.copy(obj, os.path.join(OUT, o + '.OBJ'))
    asm_from_exe.cut(exe, OUT)
    for src, o in (('bss.asm', 'GBSS'), ('rtlstub.asm', 'RTLSTUB')):
        subprocess.run(['nasm', '-f', 'obj', '-o', os.path.join(OUT, o + '.OBJ'),
                        os.path.join(DECOMP, 'src', src)], check=True)
    byname = {mod: o for o, mod in mods}
    items = []
    for line in open(os.path.join(DECOMP, 'link', 'order.txt')):
        line = line.split('#')[0].strip()
        if not line:
            continue
        if line.startswith('asm '):
            items.append('ASM' + line.split()[1].upper())
            continue
        # an overlay group's modules, in their order, resident like the rest
        for item in line.strip('()').split():
            items.append(byname.get(item) or {'bss': 'GBSS', 'rtlstub': 'RTLSTUB'}[item])
    lk = build.TARGET['link']
    rsp = '+\n'.join(items) + '\nFLAT.EXE\nFLAT.MAP\n' + ' '.join(lk['libraries']) + ';\n'
    open(os.path.join(OUT, 'LINK.RSP'), 'w', newline='\r\n').write(rsp)
    build.dosbox(msc, OUT, ['LINK %s @LINK.RSP > LINK.TXT' % lk['options']])
    msgs = open(os.path.join(OUT, 'LINK.TXT'), errors='replace').read()
    errors = [l for l in msgs.splitlines() if 'error' in l.lower()]
    exe_out = os.path.join(OUT, 'FLAT.EXE')
    if errors or not os.path.exists(exe_out):
        sys.exit('LINK failed:\n' + '\n'.join(errors[:20]))
    return exe_out


def main(argv):
    def opt(name):
        return argv[argv.index(name) + 1] if name in argv else None
    msc = opt('--msc') or os.environ.get('MSC6')
    exe = opt('--exe') or os.environ.get('VICEROY_EXE')
    if not msc or not exe:
        sys.exit(__doc__)
    out = link(msc, exe)
    print('%s: %d bytes' % (out, os.path.getsize(out)))
    return 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
