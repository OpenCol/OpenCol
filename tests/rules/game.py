"""A game, run on the port, that a rules test can stop, read, change and call into.

    g = Game(seed=0x0101, args='-D -D -C:N')    # the debug demo: four computer players
    g.run_to(turn=20, kind=2, nation=1)          # pause at the start of France's turn 20
    u = g.unit(g.game_record().unit_count - 1)
    u.type, u.x                                  # fields by their names in records.h
    u.orders = ORDERS_FORTIFY                    # the game's memory, written
    g.call('get_combat', 3, 1)                   # a game function, called while it waits
    g.finish()

The port runs in a thread of its own and calls back at every checkpoint (kind 1: the natives'
turns, once a turn; kind 2: a nation's turn begins; kind 3: an input step, with a key script);
run_to() lets it run to the first checkpoint that matches, and the test does its work while the
game waits there. The game's state is the original's memory, read through the records' layouts
(layout.py): `g.dg` is the data segment (struct Dgroup), every global a field of it.

Nothing here ships a saved game: a test starts from a seeded new game (the debug demo, or a
key script that sets one up) and changes what it needs.
"""
import ctypes
import os
import re
import shutil
import struct
import sys
import tempfile
import threading

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(os.path.dirname(HERE))
sys.path.insert(0, os.path.join(ROOT, 'tests', 'oracle'))
sys.path.insert(0, os.path.join(ROOT, 'tools'))
import oracle                           # noqa: E402  (parse_script)
import gamesrc                          # noqa: E402  (the functions' declarations)
import layout                           # noqa: E402

BUILD = os.path.join(ROOT, 'build', 'cmake')
LIB = os.environ.get('LOCKSTEP_LIB') or os.path.join(BUILD, 'libport.dylib' if sys.platform == 'darwin' else 'libport.so')
# the square index (src/port/tables.h) checked against the original's scan at every question: the
# raised games here create, delete, move and load units across the original's 301
os.environ.setdefault('OPENCOL_INDEX_CHECK', '1')
os.environ.setdefault('OPENCOL_TABLE_CHECK', '1')     # the side tables follow the original's tables
os.environ.setdefault('OPENCOL_PROJECTION_TRAP', '1')  # nothing reads a moved table's projection by address
QUESTIONS = os.path.join(ROOT, 'src', 'port', 'questions.h')
CHECKPOINT = ctypes.CFUNCTYPE(None, ctypes.c_int, ctypes.c_uint32)
CTYPES = {'void': None, 'int8_t': ctypes.c_int8, 'uint8_t': ctypes.c_uint8, 'char': ctypes.c_char,
          'int16_t': ctypes.c_int16, 'uint16_t': ctypes.c_uint16, 'int32_t': ctypes.c_int32,
          'uint32_t': ctypes.c_uint32}
POINTERS = re.compile(r'^(far_ptr|near_ptr|code_ptr)<')
_RECORDS = None


def records():
    global _RECORDS
    if _RECORDS is None:
        _RECORDS = layout.records()
    return _RECORDS


class View:
    """a record in the game's memory: its fields by name, read and written in place"""

    def __init__(self, mem, base, fields, name):
        object.__setattr__(self, '_mem', mem)
        object.__setattr__(self, '_base', base)            # where the record's offsets count from
        object.__setattr__(self, '_fields', fields)
        object.__setattr__(self, '_name', name)

    def __repr__(self):
        return '<%s at %#x>' % (self._name, self._base)

    def __dir__(self):
        return list(self._fields)

    def _field(self, name):
        f = self._fields.get(name)
        if f is None:
            raise AttributeError('%s has no field %s' % (self._name, name))
        return f

    def __getattr__(self, name):
        return value(self._mem, self._base, self._field(name))

    def __setattr__(self, name, v):
        f = self._field(name)
        t, dims = layout.array_dims(f.type)
        if dims or t not in layout.SCALARS:
            raise TypeError('%s.%s is %s: set its elements or fields' % (self._name, name, f.type))
        fmt, n = layout.SCALARS[t]
        struct.pack_into('<' + fmt, self._mem, self._base + f.offset, v)


class Array:
    """an array field: its elements by index (a scalar, a record's View, or a row)"""

    def __init__(self, mem, addr, elem, dims):
        self._mem, self._addr, self._elem, self._dims = mem, addr, elem, dims
        self._stride = elem_size(elem) * prod(dims[1:])

    def __len__(self):
        return self._dims[0]

    def __getitem__(self, i):
        if not 0 <= i < self._dims[0]:
            raise IndexError(i)
        a = self._addr + i * self._stride
        if len(self._dims) > 1:
            return Array(self._mem, a, self._elem, self._dims[1:])
        if self._elem in layout.SCALARS:
            fmt, _ = layout.SCALARS[self._elem]
            return struct.unpack_from('<' + fmt, self._mem, a)[0]
        if self._elem in records():
            return View(self._mem, a, records()[self._elem].fields, self._elem)
        return bytes(self._mem[a:a + elem_size(self._elem)])

    def __setitem__(self, i, v):
        if len(self._dims) > 1 or self._elem not in layout.SCALARS:
            raise TypeError('set the elements of a %s, not the %s' % (self._elem, 'row' if len(self._dims) > 1 else 'record'))
        fmt, _ = layout.SCALARS[self._elem]
        struct.pack_into('<' + fmt, self._mem, self._addr + i * self._stride, v)

    def __iter__(self):
        return (self[i] for i in range(len(self)))


def prod(xs):
    n = 1
    for x in xs:
        n *= x
    return n


def elem_size(t):
    if t in layout.SCALARS:
        return layout.SCALARS[t][1]
    if t.startswith(('far_ptr<', 'code_ptr<')):
        return 4
    if t.startswith('near_ptr<'):
        return 2
    return records()[t].size


def value(mem, base, f):
    t, dims = layout.array_dims(f.type)
    if POINTERS.match(t) and not dims:          # the pointer the original stored: (segment, offset)
        if t.startswith('near_ptr<'):
            return struct.unpack_from('<H', mem, base + f.offset)[0]
        off, seg = struct.unpack_from('<HH', mem, base + f.offset)
        return seg, off
    if f.children:                              # a struct or union inside the record
        return View(mem, base, f.children, f.name)
    if dims:
        return Array(mem, base + f.offset, t, dims)
    if t in layout.SCALARS:
        fmt, _ = layout.SCALARS[t]
        return struct.unpack_from('<' + fmt, mem, base + f.offset)[0]
    if t in records():
        return View(mem, base + f.offset, records()[t].fields, t)
    return bytes(mem[base + f.offset:base + f.offset + elem_size(t)])


class Decision(ctypes.Structure):
    """a question the player was asked and its answer (src/port/decisions.h, struct Decision)"""
    _fields_ = [('question', ctypes.c_int16), ('nation', ctypes.c_int16), ('party', ctypes.c_int16),
                ('unit', ctypes.c_int16), ('colony', ctypes.c_int16), ('goods', ctypes.c_int16),
                ('amount', ctypes.c_int32), ('answer', ctypes.c_int16), ('number', ctypes.c_int16),
                ('by', ctypes.c_int16), ('turn', ctypes.c_int16), ('text', ctypes.c_char * 32)]


class _Constants:
    """the game's named numbers (src/include/game/*.h): C.UNIT_SOLDIERS, C.JOB_SOLDIER, ..."""

    def __init__(self):
        self._v = {}
        d = os.path.join(ROOT, 'src', 'include', 'game')
        for f in sorted(os.listdir(d)):
            for m in re.finditer(r'^#define\s+([A-Z][A-Z0-9_]*)\s+\(?(-?(?:0x[0-9a-fA-F]+|\d+))\)?\s*(?:/\*.*)?$',
                                 open(os.path.join(d, f)).read(), re.M):
                self._v[m.group(1)] = int(m.group(2), 0)
        for f in sorted(os.listdir(d)):         # a name for another name: UNIT_SHIP_FIRST is UNIT_CARAVEL
            for m in re.finditer(r'^#define\s+([A-Z][A-Z0-9_]*)\s+([A-Z][A-Z0-9_]*)\s*(?:/\*.*)?$',
                                 open(os.path.join(d, f)).read(), re.M):
                if m.group(2) in self._v:
                    self._v[m.group(1)] = self._v[m.group(2)]

        # the questions the game asks the player (src/port/questions.h): C.Q_TAX_RAISE, ...
        self._v['Q_MESSAGE'] = 0
        for m in re.finditer(r'\bQ\((Q_\w+), (\d+), DECIDE_\w+\)', open(QUESTIONS).read()):
            self._v[m.group(1)] = int(m.group(2))

    def __getattr__(self, name):
        try:
            return self._v[name]
        except KeyError:
            raise AttributeError('no constant %s in src/include/game' % name)

    def question(self, number):
        """a question's name by its number"""
        return next((n for n, v in self._v.items() if n.startswith('Q_') and v == number), str(number))


C = _Constants()


def signatures():
    """{function: (return type, [parameter types])} from the subsystems' headers"""
    out = {}
    for line in gamesrc.declarations():
        m = re.match(r'\s*([\w ]+?)\s*\b(\w+)\((.*)\);', line)
        if not m:
            continue
        params = [] if m.group(3).strip() in ('void', '') else \
            [re.sub(r'\s*\b\w+$', '', p.strip()) for p in m.group(3).split(',')]
        out[m.group(2)] = (m.group(1).strip(), params)
    return out


class Game:
    def __init__(self, seed, args='-C:N', script=None, declare=False, allai=False, game=None, exe=None,
                 psp=0x08a3):
        self.game_dir = game or os.environ.get('COLONIZE_DIR')
        if not self.game_dir:
            raise SystemExit('rules: the game directory (--game, or COLONIZE_DIR)')
        exe = exe or os.path.join(self.game_dir, 'VICEROY.EXE')
        if script:
            os.environ.setdefault('OPENCOL_IDLE_STOP', '100000')
        self.lib = lib = ctypes.CDLL(LIB)
        lib.port_load.argtypes = [ctypes.c_char_p, ctypes.c_uint16, ctypes.c_uint16]
        lib.port_configure.argtypes = [ctypes.c_int, ctypes.c_int32]
        lib.port_run.argtypes = [ctypes.c_char_p, ctypes.c_char_p, ctypes.c_int, ctypes.POINTER(ctypes.c_char_p)]
        lib.port_stall_reason.restype = ctypes.c_char_p
        if lib.port_load(exe.encode(), psp, 0xa000) != 0:
            raise SystemExit('%s: cannot load' % exe)
        lib.port_configure(1, seed & 0x7fff)
        lib.port_scenario(int(bool(declare)), int(bool(allai)))
        keys = oracle.parse_script(script)
        pairs = (ctypes.c_uint16 * (2 * len(keys) or 1))(*[v for pk in keys for v in pk])
        lib.port_keys(pairs, len(keys))
        lib.port_screens(0)
        self.mem = (ctypes.c_uint8 * 0x110000).in_dll(lib, 'g_mem')
        self._ds = ctypes.c_uint16.in_dll(lib, 'g_ds')
        self.args = ['VICEROY.EXE'] + args.split()
        self.write = tempfile.mkdtemp(prefix='opencol-rules-')
        self._want = None                       # the checkpoint to stop at: a function of (kind, turn, nation)
        self._paused = threading.Event()
        self._resume = threading.Event()
        self._thread = None
        self.result = None
        self.kind = None
        self._sigs = None

        def checkpoint(kind, ncall):
            self.kind, self.rand_calls = kind, ncall
            if self._want and self._want(kind, self.turn, self.nation):
                self._want = None
                self._paused.set()
                self._resume.wait()
                self._resume.clear()
        self._cb = CHECKPOINT(checkpoint)
        lib.port_set_checkpoint(self._cb)

    # ---- the game's state
    @property
    def dg(self):
        """the data segment, struct Dgroup: every global a field"""
        return View(self.mem, self._ds.value * 16, records()['Dgroup'].fields, 'Dgroup')

    @property
    def turn(self):
        return self.game_record().turn_counter

    @property
    def nation(self):
        return self.game_record().turn_nation

    def set_limits(self, units=300, units_per_nation=200, colonies=48, settlements=84, routes=12):
        """the tests' only: the game's limits raised for this run (src/port/game_limits.h); False
        when a limit is past what its table can hold"""
        return bool(self.lib.port_set_limits(units, units_per_nation, colonies, settlements, routes))

    def unit(self, i):
        """unit i, by its fields: the port's rows, the table's truth for every index (a native
        table, docs/memory-plan.md, after the terrain rows in g_terrain_and_units as in the data
        segment; the data segment holds a projection of the first 301, written at the checkpoints). A test that changes a unit's x or y here calls port_memory_changed
        (call() and run_to() do), so that the square index is built again."""
        size, terrain = records()['Unit'].size, 29 * records()['TerrainRec'].size
        rows = (ctypes.c_uint8 * (terrain + size * 4000)).in_dll(self.lib, 'g_terrain_and_units')
        return View(rows, terrain + i * size, records()['Unit'].fields, 'Unit')

    def colony(self, i):
        """colony i, by its fields: the port's rows, the table's truth for every index (a native
        table, docs/memory-plan.md; the data segment holds a projection of the first 48, written at
        the checkpoints)"""
        size = records()['Colony'].size
        return View(self._tribes_and_colonies(), 8 * records()['Tribe'].size + i * size,
                    records()['Colony'].fields, 'Colony')

    def tribe(self, i):
        """tribe i (0-7), by its fields: the port's rows, the truth (a native table, before the
        colonies' rows in one block as in the data segment; the data segment holds their
        projection, written at the checkpoints)"""
        size = records()['Tribe'].size
        return View(self._tribes_and_colonies(), i * size, records()['Tribe'].fields, 'Tribe')

    def _tribes_and_colonies(self):
        """g_tribes_and_colonies (src/port/tables.cpp): the 8 tribes' rows, then the 1,000 colonies'"""
        n = 8 * records()['Tribe'].size + 1000 * records()['Colony'].size
        return (ctypes.c_uint8 * n).in_dll(self.lib, 'g_tribes_and_colonies')

    def settlement(self, i):
        """settlement i, by its fields: the port's rows, the table's truth for every index (a native
        table, docs/memory-plan.md; the data segment holds a projection of the first 84, written at
        the checkpoints)"""
        return View(self._game_and_settlements(), self._settlements_at() + i * records()['Settlement'].size,
                    records()['Settlement'].fields, 'Settlement')

    def settlement_bytes(self, i):
        v = self.settlement(i)
        return bytes(v._mem[v._base:v._base + records()['Settlement'].size])

    def colony_bytes(self, i):
        v = self.colony(i)
        return bytes(v._mem[v._base:v._base + records()['Colony'].size])

    def _settlements_at(self):
        """the settlements' first row in g_game_and_settlements: after the game record, the four
        nations' texts and the 14 order letters, as in the data segment"""
        return records()['GameState'].size + 4 * records()['NationText'].size + 14

    def _game_and_settlements(self):
        """g_game_and_settlements (src/port/tables.cpp): the game record, the nations' texts, the order
        letters and the 1,000 settlements' rows, one block as in the data segment"""
        n = self._settlements_at() + 1000 * records()['Settlement'].size
        return (ctypes.c_uint8 * n).in_dll(self.lib, 'g_game_and_settlements')

    def game_record(self):
        """the game record, by its fields: the port's record (the first of g_game_and_settlements), the
        truth (docs/memory-plan.md, step 7; the data segment holds its projection at DS:5380, written
        at the checkpoints)"""
        return View(self._game_and_settlements(), 0, records()['GameState'].fields, 'GameState')

    def nation_record(self, n):
        """European nation n's record (0-3), by its fields: the port's rows (g_nation_rows), the truth
        (the data segment holds their projection at DS:8808, written at the checkpoints)"""
        rec = records()['Nation']
        return View((ctypes.c_uint8 * (rec.size * 4)).in_dll(self.lib, 'g_nation_rows'), n * rec.size,
                    rec.fields, 'Nation')

    def nation_text(self, n):
        """European nation n's text (0-3: its leader, its country, who plays it), by its fields: the
        port's rows (after the game record in g_game_and_settlements), the truth (projected at DS:540E
        at the checkpoints)"""
        rec = records()['NationText']
        return View(self._game_and_settlements(), records()['GameState'].size + n * rec.size, rec.fields,
                    'NationText')

    def set_map(self, w, h):
        """the tests' only: a new world of w x h, and maps that large loaded (src/port/game_limits.h);
        False past what a map can be"""
        return bool(self.lib.port_set_map(w, h))

    def keys(self, script):
        """the keys and mouse steps the game reads from now on (oracle.parse_script's form), in
        place of what was left of the script"""
        keys = oracle.parse_script(script)
        pairs = (ctypes.c_uint16 * (2 * len(keys) or 1))(*[v for pk in keys for v in pk])
        self.lib.port_keys(pairs, len(keys))

    def wide(self, name, i=0, value=None):
        """entry i of a count the original kept in bytes, native (Count, dgroup.h): its value in
        the port's memory (NAME_native); a two-dimensional array counts i over its rows. Set it
        with value: the value, and its projection in the data segment, the value's low 8 bits,
        which the game writes with every write of the value."""
        v = ctypes.cast(ctypes.addressof(ctypes.c_int16.in_dll(self.lib, name + '_native')),
                        ctypes.POINTER(ctypes.c_int16))
        if value is None:
            return v[i]
        v[i] = ctypes.c_int16(value).value
        self.mem[self._ds.value * 16 + records()['Dgroup'].fields[name].offset + i] = value & 0xff

    def nation_units(self, n, value=None):
        """European nation n's unit count (g_nation_unit_count, wide); set it with value"""
        return self.wide('g_nation_unit_count', n, value)

    def unit_home(self, u, value=None):
        """unit u's home colony or village, -1 for none (unit_home: its signed byte, widened by
        its native fields' home_hi); set it with value"""
        ext = records()['UnitExt']
        hi = ctypes.c_uint8.from_address(ctypes.addressof(ctypes.c_uint8.in_dll(self.lib, 'g_unit_ext'))
                                         + u * ext.size + ext.fields['home_hi'].offset)
        if value is None:
            return ctypes.c_int8(self.unit(u).home).value + 256 * hi.value
        self.unit(u).home = ctypes.c_int8(value & 0xff).value
        hi.value = (value - ctypes.c_int8(value & 0xff).value) >> 8 if value > 127 else 0

    def route(self, i):
        """trade route i, by its fields: the port's rows, the table's truth for every index (a native
        table, docs/memory-plan.md; the far data segment holds a projection of the first 12, written
        at the checkpoints)"""
        size = records()['RouteRec'].size
        rows = (ctypes.c_uint8 * (size * 512)).in_dll(self.lib, 'g_route_rows')
        return View(rows, i * size, records()['RouteRec'].fields, 'RouteRec')

    def route_bytes(self, i):
        v = self.route(i)
        return bytes(v._mem[v._base:v._base + records()['RouteRec'].size])

    def unit_bytes(self, i):
        """unit i's bytes: its row"""
        v = self.unit(i)
        return bytes(v._mem[v._base:v._base + records()['Unit'].size])

    def year(self):
        return self.game_record().year

    # ---- the player's choices (src/port/decisions.h, docs/decisions-plan.md)
    def answer(self, question, answer, number=0, text=None, times=-1):
        """answer `question` (C.Q_...) with `answer` the next `times` times it is asked (-1: every
        time, 0: no more), in place of its popup: the item's number as the popup returns it; for
        a name or a number typed, 0 (or -1 for Esc) and the text or the number"""
        self.lib.port_answer.argtypes = [ctypes.c_int, ctypes.c_int, ctypes.c_int, ctypes.c_char_p, ctypes.c_int]
        self.lib.port_answer(question, answer, number, text.encode() if text else None, times)

    def decisions(self, since=0):
        """the questions asked from the `since`th on, every one however it was answered: dicts of
        Decision's fields, `name` the question's, `by` 'popup' or 'answerer'"""
        self.lib.port_decision_count.restype = ctypes.c_long
        self.lib.port_decision_get.argtypes = [ctypes.c_long, ctypes.POINTER(Decision)]
        out = []
        d = Decision()
        for i in range(since, self.lib.port_decision_count()):
            if self.lib.port_decision_get(i, ctypes.byref(d)):
                r = {f: getattr(d, f) for f, _ in Decision._fields_}
                r['text'] = d.text.decode('latin-1')
                r['name'] = C.question(d.question)
                r['by'] = 'answerer' if d.by else 'popup'
                out.append(r)
        return out

    def decision_count(self):
        self.lib.port_decision_count.restype = ctypes.c_long
        return self.lib.port_decision_count()

    # ---- running
    def _run(self):
        argv = (ctypes.c_char_p * len(self.args))(*[a.encode() for a in self.args])
        self.result = self.lib.port_run(self.game_dir.encode(), self.write.encode(), len(self.args), argv)
        self._paused.set()                      # the game ended: whoever waits, wake

    def run_to(self, turn=None, kind=None, nation=None, until=None, timeout=600):
        """let the game run to the first checkpoint at or after `turn` (of `kind`, in `nation`'s
        turn), or where until(game) holds; False if the game ended first"""
        def want(k, t, n):
            if kind is not None and k != kind:
                return False
            if turn is not None and t < turn:
                return False
            if nation is not None and n != nation:
                return False
            return until(self) if until else True
        self._want = want
        self._paused.clear()
        if self._thread is None:
            self._thread = threading.Thread(target=self._run, daemon=True)
            self._thread.start()
        else:
            self.lib.port_memory_changed()      # the test may have written the 1 MB by its bytes
            self._resume.set()
        if not self._paused.wait(timeout):
            raise TimeoutError('the game did not reach the checkpoint in %ds' % timeout)
        return self._thread.is_alive()

    def finish(self):
        """stop the game (at its next checkpoint) and clean up"""
        if self._thread and self._thread.is_alive():
            self.lib.port_request_stop()
            self._want = None
            self._resume.set()
            self._thread.join(60)
        shutil.rmtree(self.write, ignore_errors=True)

    def __enter__(self):
        return self

    def __exit__(self, *exc):
        self.finish()

    # ---- calling the game
    def call(self, name, *args):
        """call one of the game's functions (integers and strings) while the game waits at a checkpoint"""
        self.lib.port_memory_changed()          # the test may have written the 1 MB by its bytes
        if self._sigs is None:
            self._sigs = signatures()
        if name not in self._sigs:
            raise NameError('no game function %s (src/game/*/*.h)' % name)
        ret, params = self._sigs[name]
        if len(params) != len(args):
            raise TypeError('%s takes %d arguments' % (name, len(params)))
        for p in params:
            if (p not in CTYPES or p == 'void') and p != 'char *':
                raise TypeError('%s takes a %s: only integers and strings can be passed' % (name, p))
        fn = getattr(self.lib, name)
        fn.argtypes = [ctypes.c_char_p if p == 'char *' else CTYPES[p] for p in params]
        args = [a.encode() if isinstance(a, str) else a for a in args]
        fn.restype = CTYPES.get(ret, None) if ret in CTYPES else None
        r = fn(*args)
        self.lib.port_memory_sync()             # the 1 MB shows what the call did to the moved tables
        return r
