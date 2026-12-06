"""Classic (Lua), MAPGEN/classic/generator.lua: the original's New World generator in Lua, proven the
same as the C++ (src/game/map/generate.cpp) for every CUSTOMIZE choice.

For each of the 243 choices x 20 rand() seeds, at 58 x 72 and at 120 x 150, build_map(0)'s block
runs twice from the same memory: once the original's C++ (generate_new_world), once the Lua
through OPENCOL_MAP_GENERATOR's interface (src/port/mapgen.h). After each, these must be the same:

- the four planes, square for square;
- rand()'s state and the count of its calls (g_rand_calls);
- g_land_count, g_x_lo, g_x_hi, g_y_lo, g_y_hi (and the two kept whole for a bigger map),
  g_region_size, and the DOS_LOCALs' leftovers (build_map's x; do_rivers' move and ni, which the
  block's later build_check calls write over, as in the original): all of them in the 1 MB of the
  original's memory, which is compared whole.

The first difference is reported by square, plane and value (or by its address in the data
segment). A few whole build_map(0)s are compared too.

No game is needed. The data segment is a stand-in: an empty program with the literals the port
checks (LIT_AT) and direction tables written in, which is all the block reads from it. With the
game (COLONIZE_DIR, tests/rules/run.py), test_classic_lua_with_the_games_tables runs the same
comparison on the original's own data segment as well.

Also run on its own, on any build's library:

    python3 tests/rules/test_mapgen_lua.py [path/to/libport.so]
"""
import ast
import concurrent.futures
import ctypes
import glob
import itertools
import multiprocessing
import os
import re
import struct
import sys
import tempfile
import time

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(os.path.dirname(HERE))
LUA = os.path.join(ROOT, 'MAPGEN', 'classic', 'generator.lua')
SEEDS = [1, 0x0101, 1994, 0x2a2a, 0x7fff, 31337 & 0x7fff, 2, 3, 42, 100, 255, 256, 1000, 4242,
         9999, 12345, 16384, 20000, 30000, 32766]
CHOICES = list(itertools.product(range(3), repeat=5))
PSP = 0x08a3
DGROUP_SEG = 0x1b5a                     # src/port/mem.h
# the direction tables (DS:00a8..): the original's come from VICEROY.EXE; these stand in, with the
# shapes the code needs: 8 directions from north clockwise and a 9th that stays (rand_range(0, 8)),
# the 4 straight ones, and the 20 squares of the ring around a square (the 5 x 5 without its middle
# and its corners)
DIR = [(0, -1), (1, -1), (1, 0), (1, 1), (0, 1), (-1, 1), (-1, 0), (-1, -1), (0, 0), (0, 0)]
ORTHO = [(0, -1), (1, 0), (0, 1), (-1, 0), (0, 0), (0, 0)]
RING = [(0, -1), (1, -1), (1, 0), (1, 1), (0, 1), (-1, 1), (-1, 0), (-1, -1),
        (-1, -2), (0, -2), (1, -2), (2, -1), (2, 0), (2, 1), (1, 2), (0, 2), (-1, 2), (-2, 1),
        (-2, 0), (-2, -1), (0, 0), (0, 0)]


def library():
    if 'LOCKSTEP_LIB' in os.environ:
        return os.environ['LOCKSTEP_LIB']
    return os.path.join(ROOT, 'build', 'cmake', 'libport.dylib' if sys.platform == 'darwin' else 'libport.so')


def dgroup_offsets():
    """every global's offset in the data segment (src/include/dgroup.h's DG_AT)"""
    text = open(os.path.join(ROOT, 'src', 'include', 'dgroup.h')).read()
    return {m[0]: int(m[1], 16) for m in re.findall(r'DG_AT\((\w+), (0x[0-9a-f]+)\)', text)}


def fixed_literals():
    """the literals the port finds at a fixed offset (LIT_AT, tools/literals.py): (bytes, offset)"""
    out = []
    pat = re.compile(r'LIT_AT\(("(?:[^"\\]|\\.)*"), (0x[0-9a-f]+)\)')
    for f in glob.glob(os.path.join(ROOT, 'src', '**', '*.[ch]*'), recursive=True):
        for lit, off in pat.findall(open(f, encoding='latin-1').read()):
            out.append((ast.literal_eval(lit).encode('latin-1') + b'\0', int(off, 16)))
    return out


def stand_in_exe(path):
    """an empty DOS program as big as the original's load module up to the end of its data segment"""
    image = DGROUP_SEG * 16 + 0x10000
    size = image + 32
    hdr = struct.pack('<2s13H', b'MZ', size % 512, (size + 511) // 512, 0, 2, 0x1000, 0xffff,
                      0, 0, 0, 0, 0, 0x1c, 0) + b'\0' * 4
    with open(path, 'wb') as f:
        f.write(hdr + bytes(image))


class World:
    """the port's library with a map of w x h and nothing else: build_map(0) or its block alone, run
    again and again from the same memory"""

    def __init__(self, w, h):
        self.w, self.h = w, h
        self.L = L = ctypes.CDLL(library())
        L.port_load.argtypes = [ctypes.c_char_p, ctypes.c_uint16, ctypes.c_uint16]
        L.port_set_map.argtypes = [ctypes.c_int16, ctypes.c_int16]
        L.mapgen_use.argtypes = [ctypes.c_char_p]
        L.mapgen_planes_copy.argtypes = [ctypes.c_void_p]
        L.msc_srand.argtypes = [ctypes.c_uint16]
        L.msc_rand_state.restype = ctypes.c_uint32
        L.build_map.argtypes = [ctypes.c_int16]
        L.log_tail = getattr(L, '_Z8log_tailPcji')       # (log.h is C++)
        L.log_tail.argtypes = [ctypes.c_char_p, ctypes.c_uint, ctypes.c_int]
        exe = os.path.join(tempfile.mkdtemp(prefix='opencol-mapgen-'), 'STANDIN.EXE')
        stand_in_exe(exe)
        assert L.port_load(exe.encode(), PSP, 0xa000) == 0, 'the stand-in program loads'
        self.mem = (ctypes.c_uint8 * 0x110000).in_dll(L, 'g_mem')
        self.ds = ctypes.c_uint16.in_dll(L, 'g_ds').value * 16
        self.at = dgroup_offsets()
        for text, off in fixed_literals():
            ctypes.memmove(ctypes.addressof(self.mem) + self.ds + off, text, len(text))
        for name, table in (('g_dir_dx', DIR), ('g_ortho_dx', ORTHO), ('g_ring_dx', RING)):
            dy = name.replace('_dx', '_dy')
            for i, (x, y) in enumerate(table):
                self.mem[self.ds + self.at[name] + i] = x & 0xff
                self.mem[self.ds + self.at[dy] + i] = y & 0xff
        L.mem_snapshot_initial()                # the literals are the program's own
        assert L.port_set_map(w, h), 'a map of %d x %d' % (w, h)
        self.i16('g_map_size', w)
        self.i16('g_map_size', h, 1)
        ctypes.c_int32.from_address(self.addr('g_map_cells')).value = w * h
        self.i16('g_no_map_file', 1)
        assert L.allocate_map_memory(0) == 0, 'the planes'
        assert L.pool_init() == 0, 'the work buffer (map_find_continents)'
        L.build_quiet(1)                        # build_check: no screen, no keys
        L.port_memory_changed()
        self.calls = ctypes.c_uint32.in_dll(L, 'g_rand_calls')
        self.x_hi = ctypes.c_int16.in_dll(L, 'g_x_hi_native')
        self.y_hi = ctypes.c_int16.in_dll(L, 'g_y_hi_native')
        L.msc_srand(1)                          # once first: the port's literal copies made
        L.build_map(0)
        L.port_memory_sync()
        self.snapshot = bytes(self.mem)
        self.calls0 = self.calls.value
        self.natives0 = (self.x_hi.value, self.y_hi.value)

    def addr(self, name):
        return ctypes.addressof(self.mem) + self.ds + self.at[name]

    def i16(self, name, v, i=0):
        ctypes.c_int16.from_address(self.addr(name) + 2 * i).value = v

    def run(self, generator, choice, seed, whole=False):
        """(memory, planes, rand()'s state, its count, g_x_hi and g_y_hi whole) after the block, or
        build_map(0) whole, by generator from the snapshot"""
        L = self.L
        ctypes.memmove(ctypes.addressof(self.mem), self.snapshot, len(self.snapshot))
        self.calls.value = self.calls0
        self.x_hi.value, self.y_hi.value = self.natives0
        for i, c in enumerate(choice):
            self.i16('g_custom_choice', c, i)
        L.port_memory_changed()
        L.msc_srand(seed)
        assert L.mapgen_use(generator.encode()) == 0, generator
        if whole:
            L.build_map(0)
        else:
            L.build_map_block()
        L.mapgen_use(None)
        L.port_memory_sync()
        planes = (ctypes.c_uint8 * (4 * self.w * self.h))()
        L.mapgen_planes_copy(planes)
        return (bytes(self.mem), bytes(planes), L.msc_rand_state(), self.calls.value,
                (self.x_hi.value, self.y_hi.value))

    def global_at(self, off):
        """the data segment's global at off, by its name: 'g_land_count+1'"""
        best = max((o, n) for n, o in self.at.items() if o <= off)
        if off == best[0]:
            return best[1]
        return '%s+%d' % (best[1], off - best[0]) if off - best[0] < 64 else 'the stack area, or past the globals'

    def difference(self, want, got):
        """the first difference between the C++'s result and the Lua's, in words; None if none"""
        w, h = self.w, self.h
        if got[1] != want[1]:
            k = next(i for i in range(len(want[1])) if want[1][i] != got[1][i])
            plane, sq = divmod(k, w * h)
            return 'plane %d, square %d,%d: the C++ has %#04x, the Lua %#04x' % (
                plane, sq % w, sq // w, want[1][k], got[1][k])
        if got[2:4] != want[2:4]:
            return 'rand(): the C++ leaves state %#010x after %d calls, the Lua %#010x after %d' % (
                want[2], want[3], got[2], got[3])
        if got[4] != want[4]:
            return 'g_x_hi, g_y_hi: the C++ leaves %s, the Lua %s' % (want[4], got[4])
        if got[0] != want[0]:
            k = next(i for i in range(len(want[0])) if want[0][i] != got[0][i])
            where = ('DS:%04x, %s' % (k - self.ds, self.global_at(k - self.ds))
                     if self.ds <= k < self.ds + 0x10000 else '%05x' % k)
            return 'memory at %s: the C++ has %#04x, the Lua %#04x' % (where, want[0][k], got[0][k])
        return None

    def compare(self, choice, seed, whole=False, script=LUA):
        want = self.run('original', choice, seed, whole)
        got = self.run(script, choice, seed, whole)
        diff = self.difference(want, got)
        what = 'choices %s, seed %d%s' % (''.join(map(str, choice)), seed, ', build_map whole' if whole else '')
        return None if diff is None else '%s: %s' % (what, diff)

    def log_tail(self):
        buf = ctypes.create_string_buffer(4096)
        self.L.log_tail(buf, len(buf), 40)
        return buf.value.decode('latin-1')


def _compare_seeds(args):
    """in a process of its own (the port is one per process): every choice for these seeds; the
    first difference found (or None), the maps compared, and the seconds in the C++ and the Lua"""
    w, h, seeds, whole = args
    world = World(w, h)
    n, t_cpp, t_lua = 0, 0.0, 0.0
    for seed in seeds:
        for choice in CHOICES:
            t0 = time.perf_counter()
            want = world.run('original', choice, seed, whole)
            t1 = time.perf_counter()
            got = world.run(LUA, choice, seed, whole)
            t2 = time.perf_counter()
            t_cpp, t_lua, n = t_cpp + t1 - t0, t_lua + t2 - t1, n + 1
            diff = world.difference(want, got)
            if diff:
                return 'choices %s, seed %d: %s' % (''.join(map(str, choice)), seed, diff), n, t_cpp, t_lua
    return None, n, t_cpp, t_lua


def compare_everything(w, h, seeds, whole=False):
    """every choice x seeds, spread over processes; asserts on the first difference"""
    jobs = max(1, min(int(os.environ.get('OPENCOL_GATE_JOBS') or os.cpu_count() or 1), len(seeds), 8))
    parts = [(w, h, seeds[i::jobs], whole) for i in range(jobs)]
    ctx = multiprocessing.get_context('spawn')
    with concurrent.futures.ProcessPoolExecutor(jobs, mp_context=ctx) as pool:
        results = list(pool.map(_compare_seeds, parts))
    for diff, _, _, _ in results:
        assert diff is None, diff
    n = sum(r[1] for r in results)
    t_cpp, t_lua = sum(r[2] for r in results), sum(r[3] for r in results)
    print('  %d x %d: %d maps the same; a map takes %.1f ms in C++, %.1f ms in Lua'
          % (w, h, n, 1000 * t_cpp / n, 1000 * t_lua / n), file=sys.stderr)
    return n


def test_classic_lua_is_the_original_at_58x72():
    """the New World's size: every choice x 20 seeds"""
    assert compare_everything(58, 72, SEEDS) == 243 * len(SEEDS)


def test_classic_lua_is_the_original_on_a_bigger_map():
    """120 x 150 (the amounts scaled, the planes outside the 1 MB, g_y_hi past a byte): every
    choice x 20 seeds"""
    assert compare_everything(120, 150, SEEDS) == 243 * len(SEEDS)


def test_classic_lua_is_the_original_in_build_map_whole():
    """build_map(0) whole (the frame, the continents, the Pacific, the start squares after the
    block), every choice for two seeds, at both sizes"""
    for w, h in ((58, 72), (120, 150)):
        assert compare_everything(w, h, SEEDS[:2], whole=True) == 243 * 2


def test_classic_lua_runs_and_the_comparison_sees_a_change():
    """the Lua really runs (a script that fails would leave the original's world, and pass), and
    one changed number in it is found: by square, by rand() or by the memory"""
    world = World(58, 72)
    assert world.compare((1, 1, 1, 1, 1), 1994) is None
    assert 'map generator' not in world.log_tail(), world.log_tail()
    text = open(LUA).read()
    tmp = tempfile.mkdtemp(prefix='opencol-mapgen-')

    def changed(old, new):
        assert old in text, old
        path = os.path.join(tmp, 'changed%d.lua' % len(os.listdir(tmp)))
        open(path, 'w').write(text.replace(old, new, 1))
        return world.compare((1, 1, 1, 1, 1), 1994, script=path)

    d = changed('mask = 5                            -- savannah', 'mask = 4')
    assert d and 'plane 0' in d, d
    d = changed('local r = rand_range(1, 10)', 'local r = rand_range(1, 10) rand_range(0, 1)')
    assert d, 'one draw more'
    d = changed('land_count = land_count,', 'land_count = land_count + 1,')
    assert d and 'g_land_count' in d, d
    d = changed('x = i16(x)}', 'x = i16(x + 1)}')
    assert d and 'memory at DS:' in d, d


def test_classic_lua_manifest():
    """the script's manifest: id classic, its name, version and API"""
    sys.path.insert(0, HERE)
    from test_script import Script
    s = Script(classic=True)            # the script reads the table classic as it loads
    chunk = 'local m = (function()\n%s\nend)()\nreturn m.id, m.name, m.version, m.api, type(m.generate)' % open(LUA).read()
    assert s.load(chunk, 'generator.lua') == 0, s.error()
    assert s.results() == ['classic', 'Classic (Lua)', '1.0.0', 1, 'function']
    s.close()


def test_classic_lua_with_the_games_tables():
    """with the game (tests/rules/run.py, COLONIZE_DIR): the same on the original's own data segment,
    every choice for three seeds and build_map(0) whole (test_mapgen.py's bench)"""
    if not os.environ.get('COLONIZE_DIR'):
        print('  (no game: COLONIZE_DIR unset, skipped)', file=sys.stderr)
        return
    sys.path.insert(0, HERE)
    from game import Game
    from test_mapgen import DEMO, Bench, same
    with Game(**DEMO) as g:
        assert g.run_to(kind=2)
        bench = Bench(g)
        for seed in SEEDS[:3]:
            for choice in CHOICES:
                same(bench, choice, seed, generator=LUA)
        for k, seed in enumerate(SEEDS[:3]):
            same(bench, (k % 3, (k + 1) % 3, 2, k % 3, 1), seed, whole=True, generator=LUA)


if __name__ == '__main__':
    if len(sys.argv) > 1:
        os.environ['LOCKSTEP_LIB'] = os.path.abspath(sys.argv[1])
    failed = 0
    for name in sorted(n for n in dir() if n.startswith('test_')):
        t = time.time()
        try:
            globals()[name]()
            print('%-60s ok (%.0f s)' % (name, time.time() - t))
        except Exception as e:
            failed += 1
            print('%-60s FAILED: %s: %s' % (name, type(e).__name__, e))
        sys.stdout.flush()
    print('mapgen lua tests: ok' if not failed else 'mapgen lua tests: FAILED (%d)' % failed, file=sys.stderr)
    sys.exit(1 if failed else 0)
