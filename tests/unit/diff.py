#!/usr/bin/env python3
"""The per-function differential: the original function against the port's, on real states.

    build/venv/bin/python tests/unit/diff.py                 every function in SPECS
    build/venv/bin/python tests/unit/diff.py map_loc -v      one, printing every argument set

Each function runs twice from the same state, a checkpoint the oracle recorded
(tests/oracle):
  - the ORIGINAL, in an emulator over the flat link of dos-decomp's objects (tests/unit/emu.py,
    tests/unit/flat.py): the shipped code;
  - the PORT's, natively, from src/ (build/cmake/libport, built with CMake). The port runs on a
    copy of the original's memory (src/port/mem.h), so the state is the emulator's own: its
    1 MB is copied into the port's g_mem and DS set to the emulator's.
Compared: the return value (a far pointer by the linear address it reaches), and every byte of
the data segment and the map planes afterwards. A function agrees when every argument set agrees
on every state.

Needs: build/flat/FLAT.EXE (tests/unit/flat.py), recordings in build/oracle (decl_a and
selftest_a: tests/oracle/oracle.py), unicorn (tests/requirements.txt), CMake and a C++ compiler.
"""
import ctypes
import itertools
import os
import struct
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(os.path.dirname(HERE))
sys.path.insert(0, HERE)
sys.path.insert(0, os.path.join(ROOT, 'tests', 'oracle'))
import emu                              # noqa: E402
import oracle                           # noqa: E402

BUILD = os.path.join(ROOT, 'build', 'cmake')
LIB = os.environ.get('LOCKSTEP_LIB') or os.path.join(BUILD, 'libport.dylib' if sys.platform == 'darwin' else 'libport.so')
STATES = [('decl_a', (0, 10, 30)), ('selftest_a', (0, 200, 500))]


def units(rec):
    return range(min(struct.unpack_from('<h', rec['dgroup'], 0x5380 + 0x1c)[0], 40))


def xs(rec):
    return range(0, 58, 7)


def ys(rec):
    return range(0, 72, 9)


# name, convention, what it returns, an argument range per parameter (a function of the state)
SPECS = [
    ('job_of_building', 'cdecl', 'int', [lambda r: range(0, 32)]),
    ('unit_of_job', 'cdecl', 'int', [lambda r: range(-1, 30)]),
    ('job_of_unit', 'cdecl', 'int', [units]),
    ('check_gold', 'cdecl', 'long', [lambda r: range(4)]),
    ('get_cargo_amount', 'cdecl', 'int', [units, lambda r: range(6)]),
    ('set_cargo_amount', 'cdecl', 'void', [units, lambda r: range(6), lambda r: (0, 1, 100, 255, 256, -1)]),
    ('map_loc', 'cdecl', 'plane0', [xs, ys]),
    ('feature_loc', 'cdecl', 'plane1', [xs, ys]),
    ('continent_loc', 'cdecl', 'plane2', [xs, ys]),
    ('europe_bid_price', 'cdecl', 'int', [lambda r: range(16)]),
]


def build_lib():
    if os.environ.get('OPENCOL_PREBUILT'):     # the gate built it, and runs other checks on it now
        return
    os.makedirs(BUILD, exist_ok=True)
    subprocess.run(['cmake', '-S', ROOT, '-B', BUILD, '-DCMAKE_BUILD_TYPE=RelWithDebInfo'], check=True,
                   stdout=subprocess.DEVNULL)
    subprocess.run(['cmake', '--build', BUILD, '--target', 'port', '-j', '4'], check=True, stdout=subprocess.DEVNULL)


class Port:
    """The port's library: its memory (g_mem, DS) and its functions."""

    def __init__(self):
        self.lib = ctypes.CDLL(LIB)
        self.mem = (ctypes.c_uint8 * emu.MEM).in_dll(self.lib, 'g_mem')
        self.base = ctypes.addressof(self.mem)
        self.lib.mem_set_ds.argtypes = [ctypes.c_uint16]

    def load(self, m):
        """the emulator's whole memory, and its DS"""
        ctypes.memmove(self.mem, bytes(m.uc.mem_read(0, emu.MEM)), emu.MEM)
        self.lib.mem_set_ds(m.ds)
        self.lib.port_memory_changed()          # the 1 MB came in by bytes: the moved tables, the units' places
        self.ds = m.ds

    def dgroup(self, n=0xa8b0):
        return bytes(self.mem[self.ds * 16:self.ds * 16 + n])

    def planes(self, size):
        return [bytes(self.mem[(emu.PLANES + k * 0x100) * 16:(emu.PLANES + k * 0x100) * 16 + size]) for k in range(4)]

    def call(self, name, args, ret):
        f = getattr(self.lib, name)
        f.argtypes = [ctypes.c_int16] * len(args)
        f.restype = {'int': ctypes.c_int16, 'long': ctypes.c_int32, 'void': None, 'uint8_t': ctypes.c_uint8,
                     'int8_t': ctypes.c_int8, 'char': ctypes.c_int8}.get(ret, ctypes.c_void_p)
        v = f(*args)
        self.lib.port_memory_sync()             # the moved tables' projections, for the comparison
        if ret.startswith('plane'):
            return ('linear', v - self.base) if v else None
        return v


def original_result(m, ret, ax, dx):
    if ret == 'int':
        return ax - 0x10000 if ax & 0x8000 else ax
    if ret == 'long':
        v = dx << 16 | ax
        return v - 0x100000000 if v & 0x80000000 else v
    if ret == 'void':
        return None
    return ('linear', dx * 16 + ax) if dx or ax else None


def main(argv):
    only = [a for a in argv if not a.startswith('-')]
    verbose = '-v' in argv
    build_lib()
    port = Port()
    m = emu.Machine()
    states = []
    for name, picks in STATES:
        recs = oracle.checkpoints(os.path.join(oracle.BUILD, name))
        states += [(name, k, recs[k]) for k in picks if k < len(recs)]
    if not states:
        sys.exit('no recordings: run tests/oracle/oracle.py first (decl_a, selftest_a)')
    bad = 0
    for name, conv, ret, ranges in SPECS:
        if only and name not in only:
            continue
        n = fails = 0
        first = None
        for sname, k, rec in states:
            psize = len(rec['planes'][0]) if rec.get('planes') else 0
            for args in itertools.product(*[r(rec) for r in ranges]):
                m.reset()
                m.load_state(rec)
                port.load(m)
                ax, dx = m.call(name, args, conv)
                want = original_result(m, ret, ax, dx)
                want_dg, want_pl = m.dgroup(), m.planes(psize)
                got = port.call(name, args, ret)
                got_dg, got_pl = port.dgroup(), port.planes(psize)
                diff = [i for i in range(len(want_dg)) if want_dg[i] != got_dg[i]]
                pdiff = [k for k in range(4) if want_pl[k] != got_pl[k]]
                n += 1
                if want != got or diff or pdiff:
                    fails += 1
                    if first is None:
                        first = '%s#%d %s%r: original %r, port %r%s%s' % (
                            sname, k, name, tuple(args), want, got,
                            ('; data differs at DS:%04x' % diff[0]) if diff else '',
                            ('; plane %d differs' % pdiff[0]) if pdiff else '')
                if verbose:
                    print('  %s#%d %s%r -> %r / %r' % (sname, k, name, tuple(args), want, got))
        bad += bool(fails)
        print('%-20s %s  (%d calls on %d states)%s' % (
            name, 'agrees' if not fails else 'DIFFERS in %d' % fails, n, len(states),
            ('\n    first: ' + first) if first else ''))
    print('%d function(s) checked, %d differ' % (len([s for s in SPECS if not only or s[0] in only]), bad))
    return 1 if bad else 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
