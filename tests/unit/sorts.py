#!/usr/bin/env python3
"""sort_16x16 and sort_pairs_by_key (assembly in the original) against the original, on random
arrays with many equal keys: the order of equal keys decides what the AI picks.

    build/venv/bin/python tests/unit/sorts.py [N]
"""
import ctypes
import os
import random
import struct
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import emu                              # noqa: E402
import diff                             # noqa: E402
from unicorn.x86_const import (UC_X86_REG_AX, UC_X86_REG_SP, UC_X86_REG_CS, UC_X86_REG_IP, UC_X86_REG_DS,  # noqa: E402
                               UC_X86_REG_ES, UC_X86_REG_SS, UC_X86_REG_BP, UC_X86_REG_SI, UC_X86_REG_DI,
                               UC_X86_REG_BX, UC_X86_REG_CX, UC_X86_REG_DX)

PAY, KEY = 0xb000, 0xb100               # the arrays, in DGROUP on both sides


def original(m, name, n, payload, keys, keysize):
    uc, ds = m.uc, m.ds
    uc.mem_write(ds * 16 + PAY, bytes(payload))
    uc.mem_write(ds * 16 + KEY, b''.join(struct.pack('<H' if keysize == 2 else '<B', k) for k in keys))
    cs, ip = m.address(name, 'fastcall')
    sp = m.img.stack_top & ~1
    # _fastcall (int n AX, char far *payload, key far *key): the far pointers pushed in order
    for w in (ds, PAY, ds, KEY, emu.STOP, 0):
        sp -= 2
        uc.mem_write(ds * 16 + sp, struct.pack('<H', w))
    for r, v in ((UC_X86_REG_DS, ds), (UC_X86_REG_ES, ds), (UC_X86_REG_SS, ds), (UC_X86_REG_SP, sp),
                 (UC_X86_REG_AX, n), (UC_X86_REG_BX, 0), (UC_X86_REG_CX, 0), (UC_X86_REG_DX, 0),
                 (UC_X86_REG_BP, 0), (UC_X86_REG_SI, 0), (UC_X86_REG_DI, 0), (UC_X86_REG_CS, cs), (UC_X86_REG_IP, ip)):
        uc.reg_write(r, v)
    uc.emu_start(cs * 16 + ip, emu.STOP * 16, count=1_000_000)
    return bytes(uc.mem_read(ds * 16 + PAY, n)), bytes(uc.mem_read(ds * 16 + KEY, n * keysize))


def main(argv):
    trials = int(argv[0]) if argv else 2000
    diff.build_lib()
    port = diff.Port()
    m = emu.Machine()
    bad = 0
    rng = random.Random(1)
    for name, keysize in (('sort_16x16', 2), ('sort_pairs_by_key', 1)):
        f = getattr(port.lib, name)
        f.argtypes = [ctypes.c_int16, ctypes.c_void_p, ctypes.c_void_p]
        fails = 0
        for t in range(trials):
            n = rng.choice([1, 2, 3, 5, 8, 16, 16, 16])
            payload = list(range(n))
            rng.shuffle(payload)
            span = rng.choice([2, 3, 5, 50, 0x8000 if keysize == 2 else 200, 0xffff if keysize == 2 else 255])
            keys = [rng.randrange(span + 1) for _ in range(n)]
            m.reset()
            want = original(m, name, n, payload, keys, keysize)
            pbuf = (ctypes.c_uint8 * 16)(*payload)
            kbuf = (ctypes.c_uint8 * 32)(*b''.join(struct.pack('<H' if keysize == 2 else '<B', k) for k in keys))
            f(n, ctypes.addressof(pbuf), ctypes.addressof(kbuf))
            got = (bytes(pbuf)[:n], bytes(kbuf)[:n * keysize])
            if want != got:
                fails += 1
                if fails <= 3:
                    print('  %s n=%d keys %s payload %s:\n    original %s\n    port     %s' % (
                        name, n, keys, payload, want[0].hex(' '), got[0].hex(' ')))
        print('%-18s %s (%d sorts)' % (name, 'agrees' if not fails else 'DIFFERS in %d' % fails, trials))
        bad += fails
    return 1 if bad else 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
