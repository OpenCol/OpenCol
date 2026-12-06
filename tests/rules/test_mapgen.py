"""The New World's generator, chosen (src/port/mapgen.h): build_map(0)'s block by another generator.

The proof that the generators' interface hands everything in and out: the original's block run as
a generator through it ("classic-cpp") leaves the same 1 MB of memory (the data segment, rand()'s
state, the clock, the DOS_LOCALs' leftovers), the same four planes and the same count of rand()
calls as the original's block run as build_map runs it, for every one of the 243 CUSTOMIZE
choices, several rand() states, at 58 x 72 and on a bigger map. Then the Lua side: classic's
rand_range draws the original's numbers and hands rand() back, leave and rivers_end put their
values where the original keeps them, and a script that fails leaves the original's New World.

build_map_block (map/generate.cpp) runs the block alone, on build_map's DOS_LOCALs, so that the
memory is compared where the block ends, before build_map's rest writes over its leftovers.
"""
import ctypes
import itertools
import os

from game import Game

DEMO = dict(seed=0x0101, args='-D -D -C:N')


def lib(g):
    L = g.lib
    L.mapgen_use.argtypes = [ctypes.c_char_p]
    L.mapgen_using.restype = ctypes.c_char_p
    L.msc_rand_state.restype = ctypes.c_uint32
    L.msc_srand.argtypes = [ctypes.c_uint16]
    L.mapgen_planes_copy.argtypes = [ctypes.c_void_p]
    L.mapgen_last_block.argtypes = [ctypes.POINTER(ctypes.c_uint32)] * 4
    return L


class Bench:
    """the game paused, its memory kept, to run the block again and again from the same state"""

    def __init__(self, g):
        self.g, self.L = g, lib(g)
        self.calls = ctypes.c_uint32.in_dll(self.L, 'g_rand_calls')
        g.dg.g_demo_slide = 10          # build_check reads the clock and shows no demo slide
        self.mem = bytes(g.mem)
        self.calls0 = self.calls.value

    def run(self, generator, choice, seed, whole=False):
        """the memory, the planes, rand()'s state and its count after the block (or the whole
        build_map(0)) by generator, from the kept memory, with these choices and rand() seeded"""
        g, L = self.g, self.L
        ctypes.memmove(ctypes.addressof(g.mem), self.mem, len(self.mem))
        self.calls.value = self.calls0
        for i, c in enumerate(choice):
            g.dg.g_custom_choice[i] = c
        L.msc_srand(seed)
        assert L.mapgen_use(generator.encode()) == 0, generator
        if whole:
            g.call('build_map', 0)
        else:
            g.call('build_map_block')
        L.mapgen_use(None)
        w, h = g.dg.g_map_size.w, g.dg.g_map_size.h
        planes = (ctypes.c_uint8 * (4 * w * h))()
        L.mapgen_planes_copy(planes)
        return bytes(g.mem), bytes(planes), L.msc_rand_state(), self.calls.value

    def last_block(self):
        v = [ctypes.c_uint32() for _ in range(4)]
        self.L.mapgen_last_block(*[ctypes.byref(x) for x in v])
        return [x.value for x in v]


def first_difference(a, b, ds):
    i = next(k for k in range(len(a)) if a[k] != b[k])
    return 'at %#x (DS:%04x): %02x, not %02x' % (i, (i - ds) & 0xffff, b[i], a[i])


def same(bench, choice, seed, whole=False, generator='classic-cpp'):
    ds = bench.g.dg._base
    want = bench.run('original', choice, seed, whole)
    got = bench.run(generator, choice, seed, whole)
    what = (generator, choice, seed, 'build_map' if whole else 'the block')
    assert got[1] == want[1], ('the planes differ', what)
    assert got[2] == want[2], ('rand()\'s state differs', what)
    assert got[3] == want[3], ('the count of rand() calls differs', what, got[3], want[3])
    assert got[0] == want[0], ('the memory differs', what, first_difference(want[0], got[0], ds))
    return want


def every_choice(bench, seeds):
    n = 0
    for seed in seeds:
        for choice in itertools.product(range(3), repeat=5):
            same(bench, choice, seed)
            n += 1
    for k, seed in enumerate(seeds):                 # and build_map(0) whole, a few times
        same(bench, (k % 3, (k + 1) % 3, 2, k % 3, 1), seed, whole=True)
    return n


def test_mapgen_classic_cpp_is_the_original_at_58x72():
    """the original's block through the interface: the same New World, memory and rand() for the
    243 choices and six rand() states"""
    with Game(**DEMO) as g:
        assert g.run_to(kind=2)
        assert (g.dg.g_map_size.w, g.dg.g_map_size.h) == (58, 72)
        bench = Bench(g)
        assert every_choice(bench, [1, 0x0101, 1994, 0x2a2a, 0x7fff, 31337 & 0x7fff]) == 6 * 243
        s_in, c_in, s_out, c_out = bench.last_block()
        assert c_out - c_in > 1000 and s_out != s_in, 'the block draws (hundreds of numbers)'


def test_mapgen_classic_cpp_is_the_original_on_a_bigger_map():
    """the same at 120 x 150: 18,000 squares, the planes outside the 1 MB, the amounts scaled"""
    with Game(**DEMO) as g:
        assert g.run_to(kind=2)
        assert g.set_map(120, 150)
        g.dg.g_map_size.w, g.dg.g_map_size.h = 120, 150
        g.dg.g_map_cells = 120 * 150
        assert g.call('allocate_map_memory', 0) == 0
        assert g.dg.g_plane0[0] >= 0xfff0, 'native planes'
        assert every_choice(Bench(g), [0x0101, 4242]) == 2 * 243


def lua(g, name, text):
    path = os.path.join(g.write, name)
    open(path, 'w').write(text)
    return path


def rand_range_reference(state, ranges):
    out = []
    for lo, hi in ranges:
        state = (state * 214013 + 2531011) & 0xffffffff
        v = (state >> 16) & 0x7fff
        n = ((hi - lo + 1 + 0x8000) & 0xffff) - 0x8000
        out.append(((((v * n) >> 15) + lo + 0x8000) & 0xffff) - 0x8000)
    return out, state


RANGES = [(1, 64), (1, 4), (0, 99), (0, 1), (1, 10), (0, 8), (1, 32767), (0, 3)] * 25

RAND_SCRIPT = '''
local ranges = {%s}
function generate(w, h, c0, c1, c2, c3, c4)
  assert(w == classic.width() and h == classic.height() and c3 == classic.choice(3))
  for i, r in ipairs(ranges) do
    local v = classic.rand_range(r[1], r[2])
    classic.set(0, (i - 1) %% w, (i - 1) // w, v)
    if i %% 7 == 0 then classic.build_check() end
    if i %% 11 == 0 then classic.water_access(10, 10) end
  end
  local c = {c0, c1, c2, c3, c4}
  for i = 0, 4 do classic.set(1, i, 0, c[i + 1]) end
  classic.set(1, 5, 0, classic.per_area(300) %% 256)
  classic.find_continents()
  classic.set(1, 6, 0, classic.region_size(0) %% 256)
end
''' % ','.join('{%d,%d}' % r for r in RANGES)


def test_mapgen_lua_draws_the_originals_numbers():
    """a script's classic.rand_range draws what rand_range would, from rand()'s state where the
    block begins, between calls into the game; the state and the count handed back at its end"""
    with Game(**DEMO) as g:
        assert g.run_to(kind=2)
        bench = Bench(g)
        path = lua(g, 'draws.lua', RAND_SCRIPT)
        choice = (2, 0, 1, 2, 1)
        _, planes, state, calls = bench.run(path, choice, 0x1234)
        s_in, c_in, s_out, c_out = bench.last_block()
        values, end = rand_range_reference(s_in, RANGES)
        n = len(RANGES)
        assert list(planes[:n]) == [v & 0xff for v in values], 'the original\'s numbers'
        assert s_out == end and c_out - c_in == n, 'rand() and its count handed back'
        w, h = 58, 72
        assert list(planes[w * h:w * h + 5]) == list(choice), 'the choices passed in'
        assert planes[w * h + 5] == 300 & 0xff, 'per_area at 58 x 72: the original\'s amount'
        assert bench.run('original', choice, 0x1234)[2] != state, 'not the original\'s block'


def test_mapgen_lua_leaves_what_the_original_leaves():
    """leave writes the generator's globals (g_x_lo .. g_y_hi as bytes) and build_map's x; rivers_begin
    and rivers_end put do_rivers' move and ni below x, where do_rivers keeps them"""
    with Game(**DEMO) as g:
        assert g.run_to(kind=2)
        bench = Bench(g)
        path = lua(g, 'leave.lua', '''
function generate()
  classic.rivers_begin()
  classic.build_check()
  classic.rivers_end(0x1234, 0x0505)
  classic.leave{land_count = 1234, x_lo = 3, x_hi = 200, y_lo = 5, y_hi = 66, x = 0x7a7b}
  assert(not pcall(classic.leave, {land_count = 1}), 'every field')
  assert(not pcall(classic.rivers_end, 1, 2), 'no frame to end')
  assert(not pcall(classic.get, 0, 59, 0) and not pcall(classic.get, 0, 0, -2), 'past the reach')
  classic.set(3, -1, -1, 7)    -- the original's reach: a row before and a square past
  assert(classic.get(3, -1, -1) == 7 and classic.get(3, 58, 72) ~= nil)
  assert(not pcall(classic.get, 2, 1, 1), 'plane 2 is not the generator\\'s')
end
''')
        mem = bench.run(path, (1, 1, 1, 1, 1), 1)[0]
        assert (g.dg.g_land_count, g.dg.g_x_lo, g.dg.g_x_hi, g.dg.g_y_lo, g.dg.g_y_hi) == (1234, 3, -56, 5, 66)
        ds = g.dg._base
        at = mem.find(b'\x05\x05\x34\x12\x7b\x7a', ds, ds + 0x10000)
        assert at >= 0, 'ni, move and build_map\'s x, one after the other on the original\'s stack'


def test_mapgen_lua_that_fails_leaves_the_originals_world():
    """a script that stops with an error (after drawing) leaves the original's New World, from rand()
    as the block found it, the memory the same"""
    with Game(**DEMO) as g:
        assert g.run_to(kind=2)
        bench = Bench(g)
        broken = lua(g, 'broken.lua', 'function generate() for i = 1, 50 do classic.rand_range(1, 6) end '
                                      'classic.set(0, 5, 5, 1) error("broken") end')
        same(bench, (0, 1, 2, 1, 1), 0x0101, generator=broken)
        missing = os.path.join(g.write, 'missing.lua')
        same(bench, (2, 2, 2, 2, 1), 0x0101, generator=missing)
        nofunc = lua(g, 'nofunc.lua', 'local x = 1')
        same(bench, (1, 0, 1, 0, 1), 0x0101, generator=nofunc)


def test_mapgen_chosen_by_name():
    """OPENCOL_MAP_GENERATOR, or mapgen_use in its place; a name that is no generator changes
    nothing"""
    with Game(**DEMO) as g:
        L = lib(g)
        os.environ['OPENCOL_MAP_GENERATOR'] = 'classic-cpp'
        try:
            assert L.mapgen_using() == b'classic-cpp'
            os.environ['OPENCOL_MAP_GENERATOR'] = 'MAPGEN/pangaea/generator.lua'
            assert L.mapgen_using() == b'MAPGEN/pangaea/generator.lua'
            os.environ['OPENCOL_MAP_GENERATOR'] = 'nonsense'
            assert L.mapgen_using() == b'original'
            assert L.mapgen_use(b'') == 0 and L.mapgen_using() == b'original'
            assert L.mapgen_use(b'nonsense') == 1 and L.mapgen_using() == b'original'
            assert L.mapgen_use(b'classic-cpp') == 0 and L.mapgen_using() == b'classic-cpp'
        finally:
            del os.environ['OPENCOL_MAP_GENERATOR']
            L.mapgen_use(None)
        assert L.mapgen_using() == b'original'
