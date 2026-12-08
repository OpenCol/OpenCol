"""The scripts' sandbox (src/port/script.cpp, docs/scripting.md): Lua runs, and nothing gets out.

Neither needs a game: these call the port library's script_* functions directly. A script runs and
gives its results back; every way out of the sandbox the docs name is refused; an endless loop
stops on the time limit and an allocation bomb on the memory cap, and the program (and the
state) goes on; the script's rng gives the same numbers for the same seed on every machine.

Also run on its own, on any build's library (tools/ci.py runs it on each of its builds):

    python3 tests/rules/test_script.py [path/to/libport.so]
"""
import ctypes
import os
import sys
import time

HERE = os.path.dirname(os.path.abspath(__file__))
OK, ERR_SYNTAX, ERR_BYTECODE, ERR_RUN, ERR_MEMORY, ERR_BUDGET, ERR_FUNCTION = range(7)
NIL, BOOLEAN, INTEGER, NUMBER, STRING, OTHER = range(6)


class Limits(ctypes.Structure):
    _fields_ = [('milliseconds', ctypes.c_uint32), ('memory', ctypes.c_uint32), ('print', ctypes.c_uint32)]


_LIB = None


def lib():
    global _LIB
    if _LIB is None:
        if 'LOCKSTEP_LIB' not in os.environ:
            sys.path.insert(0, HERE)
            from game import LIB
        else:
            LIB = os.environ['LOCKSTEP_LIB']
        L = ctypes.CDLL(LIB)
        L.script_new.restype = ctypes.c_void_p
        L.script_new.argtypes = [ctypes.POINTER(Limits), ctypes.c_uint64]
        L.script_close.argtypes = [ctypes.c_void_p]
        L.script_load.argtypes = [ctypes.c_void_p, ctypes.c_char_p, ctypes.c_char_p, ctypes.c_size_t]
        L.script_call.argtypes = [ctypes.c_void_p, ctypes.c_char_p, ctypes.POINTER(ctypes.c_int64), ctypes.c_int]
        L.script_results.argtypes = [ctypes.c_void_p]
        L.script_result_type.argtypes = [ctypes.c_void_p, ctypes.c_int]
        L.script_result_int.restype = ctypes.c_int64
        L.script_result_int.argtypes = [ctypes.c_void_p, ctypes.c_int]
        L.script_result_number.restype = ctypes.c_double
        L.script_result_number.argtypes = [ctypes.c_void_p, ctypes.c_int]
        L.script_result_string.restype = ctypes.c_char_p
        L.script_result_string.argtypes = [ctypes.c_void_p, ctypes.c_int]
        L.script_error.restype = ctypes.c_char_p
        L.script_error.argtypes = [ctypes.c_void_p]
        L.script_memory.restype = ctypes.c_size_t
        L.script_memory.argtypes = [ctypes.c_void_p]
        L.script_open_classic.argtypes = [ctypes.c_void_p]
        L.msc_rand_state.restype = ctypes.c_uint32
        L.log_tail = getattr(L, '_Z8log_tailPcji')       # (log.h is C++: its name mangled)
        L.log_tail.argtypes = [ctypes.c_char_p, ctypes.c_uint, ctypes.c_int]
        _LIB = L
    return _LIB


class Script:
    """a sandboxed state, as the game would make one"""

    def __init__(self, seed=0, milliseconds=0, memory=0, prints=0, classic=False):
        self.L = lib()
        self.s = self.L.script_new(ctypes.byref(Limits(milliseconds, memory, prints)), seed)
        assert self.s, 'script_new made no state'
        if classic:
            assert self.L.script_open_classic(self.s) == OK, self.error()

    def load(self, text, name='test.lua'):
        data = text.encode() if isinstance(text, str) else text
        return self.L.script_load(self.s, name.encode(), data, len(data))

    def call(self, name, *args):
        a = (ctypes.c_int64 * max(1, len(args)))(*args)
        return self.L.script_call(self.s, name.encode(), a, len(args))

    def results(self):
        out = []
        for i in range(self.L.script_results(self.s)):
            t = self.L.script_result_type(self.s, i)
            out.append(None if t == NIL else bool(self.L.script_result_int(self.s, i)) if t == BOOLEAN
                       else self.L.script_result_int(self.s, i) if t == INTEGER
                       else self.L.script_result_number(self.s, i) if t == NUMBER
                       else self.L.script_result_string(self.s, i).decode() if t == STRING else '<other>')
        return out

    def error(self):
        return self.L.script_error(self.s).decode()

    def run(self, text):
        """text's results; it must run"""
        rc = self.load(text)
        assert rc == OK, 'script failed (%d): %s' % (rc, self.error())
        return self.results()

    def close(self):
        self.L.script_close(self.s)
        self.s = None


def log_tail(n=20):
    buf = ctypes.create_string_buffer(16384)
    lib().log_tail(buf, len(buf), n)
    return buf.value.decode(errors='replace')


# ---- runs and results

def test_script_runs_and_returns_values():
    s = Script()
    assert s.run('return 1 + 2, "two", true, 2.5, nil, {}') == [3, 'two', True, 2.5, None, '<other>']
    # a global function and the returned table's, called with integers
    assert s.run('function add(a, b) return a + b end '
                 'return { mul = function(a, b) return a * b end, add = function() return "module" end }') \
        == ['<other>']
    assert s.call('mul', 6, 7) == OK and s.results() == [42]
    assert s.call('add', 1, 2) == OK and s.results() == ['module'], 'the returned table comes first'
    assert s.run('function sub(a, b) return a - b end') == []
    assert s.call('sub', 10, -5) == OK and s.results() == [15]
    assert s.call('nothing') == ERR_FUNCTION and 'no function nothing' in s.error()
    assert s.run('return string.format("%05d", 42), ("x"):rep(3), table.concat({1, 2}, ","), '
                 'math.floor(7 / 2), utf8.char(72, 105), #"abc"') == ['00042', 'xxx', '1,2', 3, 'Hi', 3]
    s.close()


def test_script_errors_say_where():
    s = Script()
    assert s.load('local x = nil\nreturn x.y', 'pangaea.lua') == ERR_RUN
    assert s.error().startswith('pangaea.lua:2: attempt to index'), s.error()
    assert '\n' not in s.error(), 'the player gets one line'
    assert 'stack traceback' in log_tail(), 'the log gets the stack'
    assert s.load('error("boom")', 'gen.lua') == ERR_RUN and s.error() == 'gen.lua:1: boom', s.error()
    assert s.load('error({})') == ERR_RUN and 'error object' in s.error()
    assert s.load('return +', 'bad.lua') == ERR_SYNTAX and s.error().startswith('bad.lua:1:'), s.error()
    assert s.run('return 5') == [5], 'the state goes on after errors'
    s.close()


def test_script_print_goes_to_the_log_capped():
    s = Script(prints=1000)
    s.run('print("hello", 1, nil, true)')
    assert 'script test.lua: hello\t1\tnil\ttrue' in log_tail(5), log_tail(5)
    s.run('print(string.rep("y", 1000))')
    line = [ln for ln in log_tail(5).split('\n') if 'yyy' in ln][-1]
    assert line.count('y') == 400, 'a line is cut at 400 bytes'
    s.run('for i = 1, 100 do print("line " .. i) end')
    tail = log_tail(200)
    assert 'its further print output is dropped' in tail
    assert 'script test.lua: line 1\n' in tail and 'line 100' not in tail, 'printed up to the limit'
    s.close()


# ---- the sandbox

def test_script_sandbox_has_no_way_out():
    s = Script()
    absent = ['io', 'os', 'require', 'package', 'debug', 'coroutine', 'load', 'loadfile', 'dofile',
              'collectgarbage', 'loadstring', 'module', 'string.dump', 'math.random', 'math.randomseed']
    for name in absent:
        assert s.run('return %s == nil' % name) == [True], '%s is reachable' % name
    # what a script would call, each an error
    for code in ('io.open("OPENCOL.INI")', 'os.execute("ls")', 'os.exit(1)', 'require("os")',
                 'load("return 1")()', 'loadfile("x.lua")', 'dofile("x.lua")', 'string.dump(print)',
                 '("").dump(print)', 'debug.getinfo(1)', 'debug.sethook()', 'collectgarbage("stop")',
                 'math.random(6)', 'coroutine.wrap(print)', 'package.loadlib("libc.so.6", "system")',
                 'getmetatable("").__index.dump(print)', 'getmetatable(rng).__index',
                 'setmetatable({}, {__gc = function() while true do end end})'):
        rc = s.load('return ' + code)
        assert rc == ERR_RUN, '%s ran (%d)' % (code, rc)
    # the strings' and the rng's metatables are hidden; the string methods still work
    assert s.run('return getmetatable(""), getmetatable(rng), ("ab"):upper()') == [False, False, 'AB']
    # nothing reaches a library table through what is left: _G holds only the five and the base
    names = s.run('local t = {} for k in pairs(_G) do t[#t + 1] = k end table.sort(t) '
                  'return table.concat(t, " ")')[0].split()
    assert set(names) <= {'_G', '_VERSION', 'assert', 'error', 'getmetatable', 'ipairs', 'math', 'next',
                          'pairs', 'pcall', 'print', 'rawequal', 'rawget', 'rawlen', 'rawset', 'rng',
                          'select', 'setmetatable', 'string', 'table', 'tonumber', 'tostring', 'type',
                          'utf8', 'warn', 'xpcall'}, names
    # a metatable without __gc is fine, as is a protected one refused as Lua refuses it
    assert s.run('local t = setmetatable({}, {__index = function() return 7 end}) return t.x') == [7]
    assert s.load('local t = setmetatable({}, {__metatable = 1}) setmetatable(t, {})') == ERR_RUN
    s.close()


def test_script_refuses_bytecode():
    s = Script()
    # a precompiled chunk's header (Lua 5.4's signature, version, format, the check data): refused
    # before a byte of it is read as code
    chunk = b'\x1bLua\x54\x00\x19\x93\r\n\x1a\n\x04\x08\x08' + b'\x00' * 64
    assert s.load(chunk, 'evil.luac') == ERR_BYTECODE, s.error()
    assert 'precompiled' in s.error()
    assert s.run('return 1') == [1]
    s.close()


def test_script_endless_loop_stops_on_the_time_limit():
    s = Script(milliseconds=200)
    t = time.perf_counter()
    assert s.load('while true do end', 'loop.lua') == ERR_BUDGET
    took = time.perf_counter() - t
    assert 'ran too long' in s.error() and '200 ms' in s.error(), s.error()
    assert 0.19 <= took < 3, 'stopped when its time was up, not before (%.3f s)' % took
    # caught by pcall, again and again: stopped all the same
    assert s.load('while true do pcall(function() while true do end end) end') == ERR_BUDGET
    assert s.load('local function f() return xpcall(f, f) end while true do f() end') == ERR_BUDGET
    # the budget is a run's: the state goes on, and a short run fits
    assert s.run('function f(n) local t = 0 for i = 1, n do t = t + i end return t end') == []
    assert s.call('f', 1000) == OK and s.results() == [500500]
    assert s.call('f', 10 ** 10) == ERR_BUDGET
    assert s.call('f', 10) == OK and s.results() == [55]
    s.close()


def test_script_allocation_bomb_stops_on_the_cap():
    s = Script(memory=8 << 20)
    assert s.load('local t = {} while true do t[#t + 1] = string.rep("x", 4096) .. #t end', 'bomb.lua') \
        == ERR_MEMORY
    assert s.error() == 'bomb.lua: the script needed more than 8 MB of memory', s.error()
    assert s.load('return string.rep("x", 1 << 30)') == ERR_MEMORY
    assert s.load('local t = {} for i = 1, 1e9 do t[i] = i end') == ERR_MEMORY
    assert s.run('return #string.rep("x", 1000)') == [1000], 'the state goes on'
    assert lib().script_memory(s.s) < 8 << 20
    s.close()
    # the default cap: 64 MB
    s = Script()
    assert s.load('local t = {} while true do t[#t + 1] = string.rep("x", 65536) .. #t end') == ERR_MEMORY
    assert 'more than 64 MB' in s.error()
    s.close()


def test_script_many_states_come_and_go():
    for i in range(200):
        s = Script(seed=i, milliseconds=5, memory=1 << 20)
        assert s.load('while true do end') == ERR_BUDGET
        s.close()


def test_script_time_limit_is_each_runs():
    """the limit is each run's own, from its start: runs that each take less pass, however many"""
    s = Script(milliseconds=300)
    assert s.run('function f(n) local t = 0 for i = 1, n do t = t + i end return t end') == []
    for _ in range(5):
        assert s.call('f', 2 * 10 ** 6) == OK
    s.close()


# ---- determinism

def pcg32_reference(seed):
    """script.cpp's generator, written again: pcg32_srandom_r(seed, "OpenCol"), XSH RR"""
    m = (1 << 64) - 1
    st = {'state': 0, 'inc': ((0x4f70656e436f6c << 1) | 1) & m}

    def nxt():
        old = st['state']
        st['state'] = (old * 6364136223846793005 + st['inc']) & m
        x = (((old >> 18) ^ old) >> 27) & 0xffffffff
        r = old >> 59
        return ((x >> r) | (x << ((-r) & 31))) & 0xffffffff
    nxt()
    st['state'] = (st['state'] + seed) & m
    nxt()

    def int_(lo, hi):
        b = hi - lo + 1
        if b == 1 << 32:
            return lo + nxt()
        t = ((1 << 32) - b) % b
        while True:
            r = nxt()
            if r >= t:
                return lo + r % b
    return int_


RNG_SCRIPT = '''
local t = {}
for i = 1, 8 do t[#t + 1] = rng:int(1, 1000000) end
for i = 1, 8 do t[#t + 1] = rng:int(-5, 5) end
for i = 1, 8 do t[#t + 1] = rng:chance(30) and 1 or 0 end
t[#t + 1] = rng:int(0, 0xffffffff)
t[#t + 1] = rng:int(-(1 << 62), -(1 << 62) + 0xfffffffe)
return table.concat(t, ",")
'''
# the same on every machine: seed 48213
RNG_48213 = ('877395,767892,872334,987379,697555,957527,292040,404364,'
             '-1,-1,-1,-5,1,-2,4,-2,'
             '0,0,1,0,0,0,1,0,'
             '1240453801,-4611686015943819745')


def test_script_rng_same_seed_same_numbers():
    s = Script(seed=48213)
    assert s.run(RNG_SCRIPT) == [RNG_48213]
    s.close()
    for seed in (0, 1, 0xffffffffffffffff, 1994):
        s = Script(seed=seed)
        got = [int(x) for x in s.run('local t = {} for i = 1, 50 do t[i] = rng:int(-100, 1000) end '
                                     'return table.concat(t, ",")')[0].split(',')]
        ref = pcg32_reference(seed)
        assert got == [ref(-100, 1000) for _ in range(50)], 'seed %d' % seed
        s.close()
    s = Script()
    for code in ('rng:int(5, 1)', 'rng:int(0, 1 << 33)', 'rng:int(1.5, 3)', 'rng:chance(101)', 'rng:chance(-1)',
                 'rng.int(1, 2)'):
        assert s.load(code) == ERR_RUN, code
    s.close()


def test_script_rng_leaves_rand_alone():
    """the script's draws are not the original's rand(): msc_rand_state is the same before and after"""
    L = lib()
    L.msc_rand_state.restype = ctypes.c_uint32
    before = L.msc_rand_state()
    s = Script(seed=7)
    s.run('for i = 1, 1000 do rng:int(1, 6) end')
    s.close()
    assert L.msc_rand_state() == before


def test_script_pairs_walks_the_same_in_every_state():
    """string hashes start from one seed (cmake/lua_user.h): two states, at different addresses,
    walk a table keyed by strings in the same order"""
    code = ('local t = {} for i = 1, 60 do t["k" .. i * 7919 % 1000] = i end '
            'local o = {} for k in pairs(t) do o[#o + 1] = k end return table.concat(o, " ")')
    orders = set()
    for i in range(4):
        s = Script()
        orders.add(s.run(code)[0])
        s.close()
    assert len(orders) == 1


# ---- classic: the original's generation calls, for a map generator (src/port/mapgen.h)

def test_classic_is_only_a_generators():
    """a script gets no `classic` unless it is opened for a map generator"""
    s = Script()
    assert s.run('return classic == nil') == [True]
    s.close()


def test_classic_c_integer_arithmetic():
    """C's arithmetic, where Lua's differs: 16- and 8-bit wraps, / and % towards zero, >> keeping
    the sign"""
    s = Script(classic=True)
    i16 = [32767, 32768, -32768, -32769, 65535, 65536, 0x12345, -1, -65537]
    assert s.run('local t = {} for _, v in ipairs({%s}) do t[#t + 1] = classic.i16(v) end '
                 'return table.concat(t, ",")' % ','.join(map(str, i16)))[0] \
        == '32767,-32768,-32768,32767,-1,0,9029,-1,-1'
    assert s.run('return classic.i8(127), classic.i8(128), classic.i8(-129), classic.i8(52), classic.i8(222)') \
        == [127, -128, 127, 52, -34], 'a 228-wide map\'s g_x_hi (222) is -34 in a byte'
    cases = [(7, 2), (-7, 2), (7, -2), (-7, -2), (-1, 3), (6, 3), (-6, 3), (-32768, 7), (5, -7)]
    code = ' '.join('t[#t + 1] = classic.div(%d, %d) t[#t + 1] = classic.mod(%d, %d)' % (a, b, a, b) for a, b in cases)
    got = s.run('local t = {} %s return table.concat(t, ",")' % code)[0]
    ref = []
    for a, b in cases:
        q = abs(a) // abs(b) * (1 if (a < 0) == (b < 0) else -1)
        ref += [q, a - q * b]
    assert got == ','.join(map(str, ref)), (got, ref)
    assert s.run('return classic.div(-7, 2), -7 // 2, classic.mod(-7, 2), -7 % 2') == [-3, -4, -1, 1], \
        'unlike Lua\'s floor division'
    assert s.run('return classic.sar(-1, 1), classic.sar(-7, 1), classic.sar(-8, 2), classic.sar(7, 1), '
                 'classic.sar(-32768, 15), classic.sar(-5, 0), classic.sar(math.mininteger, 63), -7 >> 1 > 0') \
        == [-1, -4, -2, 3, -1, -5, -1, True], 'arithmetic, unlike Lua\'s logical >>'
    for code in ('classic.div(1, 0)', 'classic.mod(1, 0)', 'classic.div(math.mininteger, -1)',
                 'classic.sar(1, 64)', 'classic.sar(1, -1)', 'classic.i16(1.5)', 'classic.div("x", 1)'):
        assert s.load('return ' + code) == ERR_RUN, code
    s.close()


def test_classic_game_calls_need_a_generator():
    """the map, the original's rand() and the game's calls: an error unless a generator runs in
    build_map; rand() untouched"""
    L = lib()
    s = Script(classic=True)
    before = L.msc_rand_state()
    for code in ('classic.rand_range(1, 6)', 'classic.get(0, 1, 1)', 'classic.set(0, 1, 1, 25)',
                 'classic.build_check()', 'classic.find_continents()', 'classic.water_access(5, 5)',
                 'classic.width()', 'classic.fill(1, 0)', 'classic.copy(3, 0)', 'classic.leave{}',
                 'classic.rivers_begin()', 'classic.per_area(512)'):
        assert s.load('return ' + code) == ERR_RUN, code
        assert 'only in a map generator' in s.error(), (code, s.error())
    assert L.msc_rand_state() == before
    assert s.run('return #classic.dir_dx + 1, #classic.ortho_dy + 1, #classic.ring_dx + 1, classic.ring_dy[21] ~= nil') \
        == [10, 6, 22, True], 'the direction tables, from 0 as the C indexes them'
    s.close()


def rand_range_reference(state, ranges):
    """Microsoft C's rand() and lib/random.cpp's rand_range, in Python: the values and the state"""
    out = []
    for lo, hi in ranges:
        state = (state * 214013 + 2531011) & 0xffffffff
        v = (state >> 16) & 0x7fff
        n = ((hi - lo + 1 + 0x8000) & 0xffff) - 0x8000          # (int16_t)((hi - lo) + 1)
        r = v * n                                                 # int32
        out.append((((r >> 15) + 0x8000) & 0xffff) - 0x8000 + lo)
        out[-1] = ((out[-1] + 0x8000) & 0xffff) - 0x8000
    return out, state


def test_classic_rand_range_is_the_originals():
    """classic.rand_range draws on rand()'s own state as rand_range does, and hands the state and
    the count of draws back when the generator ends (here the tests' session, mapgen_test_open)"""
    L = lib()
    calls = ctypes.c_uint32.in_dll(L, 'g_rand_calls')
    s = Script(classic=True)
    ranges = [(1, 6), (0, 1), (1, 64), (0, 99), (1, 32767), (0, 8), (-5, 5), (0, 0), (3, 1), (1, 4)] * 30
    start, calls0 = L.msc_rand_state(), calls.value
    L.mapgen_test_open()
    try:
        got = s.run('local t = {} for _, r in ipairs({%s}) do t[#t + 1] = classic.rand_range(r[1], r[2]) end '
                    'return table.concat(t, ",")' % ','.join('{%d,%d}' % r for r in ranges))[0]
        assert L.msc_rand_state() == start and calls.value == calls0, 'held by the generator while it runs'
        assert s.load('return classic.rand_range(1, 40000)') == ERR_RUN, 'a 16-bit integer'
        assert s.load('return classic.get(0, 1, 1)') == ERR_RUN, 'no map in the tests\' session'
    finally:
        L.mapgen_test_close()
    ref, end = rand_range_reference(start, ranges)
    assert [int(v) for v in got.split(',')] == ref
    assert L.msc_rand_state() == end, 'the state handed back'
    assert calls.value == calls0 + len(ranges), 'and the count of draws'
    s.close()


if __name__ == '__main__':
    if len(sys.argv) > 1:
        os.environ['LOCKSTEP_LIB'] = os.path.abspath(sys.argv[1])
    failed = 0
    for name in sorted(n for n in dir() if n.startswith('test_')):
        try:
            globals()[name]()
            print('%-50s ok' % name)
        except Exception as e:
            failed += 1
            print('%-50s FAILED: %s: %s' % (name, type(e).__name__, e))
    sys.stdout.flush()      # the summary last, after the log's warnings on stderr (tools/ci.py reads it)
    print('script tests: ok' if not failed else 'script tests: FAILED (%d)' % failed, file=sys.stderr)
    sys.exit(1 if failed else 0)
