#!/usr/bin/env python3
"""Microsoft C's 16-bit arithmetic, made explicit in the port's code.

    python3 tools/wrap16.py [--check | --prune] [FILE...]       every src/game file by default

Each function a file defines (tools/gamesrc.py) is read from its own AST dump.

In Microsoft C 6 an int is 16 bits: `a * b / c` with int operands wraps the product to 16 bits
before dividing; an int compared with an unsigned is compared as unsigned; an unsigned divided
is divided as unsigned; 0xFFFF is an unsigned int. In C++ the same operands (int16_t,
uint16_t, char) are promoted to a 32-bit int and nothing wraps. The port's code keeps the
1994 types, so the difference is exactly the arithmetic done in int on promoted 16-bit
operands. This finds each such expression in clang's AST and writes Microsoft C's meaning in:

  - an arithmetic result (+ - * / % << >> & | ^, unary - ~) whose operands are all 16 bits or
    less is cast to its Microsoft C type: uint16_t if an operand is unsigned (unsigned int,
    or a hex or octal constant from 0x8000 to 0xFFFF), else int16_t; for the left shift and
    right shift, the left operand's type alone;
  - an unsigned division, remainder or right shift, and a comparison where an operand is
    unsigned, get their operands cast to uint16_t too, since there the result depends on more
    than the low 16 bits.

Not where it changes nothing: when the value always fits the type (the operands' types and the
constants bound it: a uint8_t plus a uint8_t is at most 510), or when the result is converted to
16 bits or fewer right after (assigned, passed, cast). --prune removes the casts that so change
nothing, where the expression's type cannot matter either: --check then still holds.

An expression already wrapped is left alone, so the tool can run again. A decimal constant
over 32767 is a long in Microsoft C: an expression with one is not 16-bit. An expression that
begins or ends with an object-like macro (a global, a named constant) is written where the
macro is used, also inside another macro's argument. One inside a macro's body is reported,
not rewritten, and --check fails on it: such a macro gives its arithmetic Microsoft C's type
itself (MSC_INT in msc.h).
"""
import concurrent.futures
import json
import os
import re
import subprocess
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import gamesrc                          # noqa: E402

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SRC = os.path.join(ROOT, 'src')
ARITH = {'+', '-', '*', '/', '%', '<<', '>>', '&', '|', '^'}
COMPARE = {'<', '>', '<=', '>=', '==', '!='}
S16 = {'short', 'int16_t', 'char', 'signed char', 'int8_t', 'unsigned char', 'uint8_t', 'bool', '_Bool'}
U16 = {'unsigned short', 'uint16_t'}
NARROW = (S16 | U16) - {'bool', '_Bool'}       # a conversion to one of these keeps 16 bits or fewer
CASTS = ('CStyleCastExpr', 'CXXFunctionalCastExpr', 'CXXStaticCastExpr')
# the values a C++ type holds (clang's desugared names)
RANGES = {'bool': (0, 1), '_Bool': (0, 1), 'char': (-128, 127), 'signed char': (-128, 127),
          'unsigned char': (0, 255), 'short': (-32768, 32767), 'unsigned short': (0, 65535),
          'int': (-2 ** 31, 2 ** 31 - 1), 'unsigned int': (0, 2 ** 32 - 1),
          'long': (-2 ** 63, 2 ** 63 - 1), 'unsigned long': (0, 2 ** 64 - 1),
          'long long': (-2 ** 63, 2 ** 63 - 1), 'unsigned long long': (0, 2 ** 64 - 1)}
# The macros a node may begin or end with: a node that reaches past a macro's use holds all
# of it when its body is one token or one parenthesized expression, so that end is written
# where the macro is used. MACROS: name -> (function-like, the body's first and last
# character as (file, offset)). CONSTS: a number's spelling, for its Microsoft C type.
CONSTS, MACROS, STARTS, ENDS = {}, {}, {}, {}


def _whole(body):
    """is a macro's body one complete parenthesized expression?"""
    if not (body.startswith('(') and body.endswith(')')):
        return False
    depth = 0
    for i, c in enumerate(body):
        depth += c == '('
        depth -= c == ')'
        if depth == 0 and i < len(body) - 1:
            return False
    return depth == 0


for _dir in ('include', 'port'):
    for _d, _, _fs in os.walk(os.path.join(SRC, _dir)):
        for _f in _fs:
            if not _f.endswith('.h'):
                continue
            _rel = os.path.relpath(os.path.join(_d, _f), ROOT)
            _text = open(os.path.join(_d, _f), 'rb').read().decode('latin-1')
            for _m in re.finditer(r'^#define[ \t]+([A-Za-z_]\w*)(\([^)]*\))?[ \t]+(.*?)[ \t]*(?:/\*.*)?$', _text, re.M):
                _name, _body = _m.group(1), _m.group(3)
                if _body.endswith('\\') or not _body:
                    continue
                _n = re.fullmatch(r'\(?(0[xX][0-9a-fA-F]+|\d+)([uUlL]*)\)?', _body)
                if _n and not _m.group(2):
                    CONSTS[_name] = _n.group(1) + _n.group(2)
                if _n or re.fullmatch(r'[A-Za-z_]\w*', _body) or _whole(_body):
                    first, last = (_rel, _m.start(3)), (_rel, _m.start(3) + len(_body) - 1)
                    MACROS[_name] = (bool(_m.group(2)), first, last)
                    STARTS[first] = _name
                    ENDS[last] = _name
FITS = {'int16_t': (-32768, 32767), 'uint16_t': (0, 65535)}


def fits(r, ty):
    """does a range of values lie in a 16-bit type's: does the cast keep the value?"""
    lo, hi = FITS[ty]
    return r is not None and lo <= r[0] and r[1] <= hi


def tdiv(x, y):
    """C's division, toward zero"""
    q = abs(x) // abs(y)
    return q if (x < 0) == (y < 0) else -q


def rng(n):
    """the values an expression can have in the port (C++, int of 32 bits), from its operands'
    types and constants: (lo, hi), or None"""
    if '_rng' not in n:
        n['_rng'] = _rng(n)
    return n['_rng']


def _rng(n):
    k, inner = n.get('kind'), n.get('inner') or []
    tr = RANGES.get(base_type(n.get('type', {})))
    if k in ('IntegerLiteral', 'CharacterLiteral'):
        v = int(n.get('value', 0))
        return v, v
    if k in ('ParenExpr', 'ConstantExpr') and inner:
        return rng(inner[0])
    if (k == 'ImplicitCastExpr' or k in CASTS) and inner:
        if n.get('castKind') == 'IntegralToBoolean':
            return 0, 1
        if n.get('castKind') in ('IntegralCast', 'LValueToRValue', 'NoOp') and tr:
            c = rng(inner[0])
            return c if c is not None and tr[0] <= c[0] and c[1] <= tr[1] else tr
        return tr
    if k == 'BinaryOperator' and len(inner) == 2:
        op = n.get('opcode')
        if op in COMPARE or op in ('&&', '||'):
            return 0, 1
        if op == ',':
            return rng(inner[1])
        a, b = rng(inner[0]), rng(inner[1])
        if a is None or b is None or tr is None:
            return tr
        if op == '+':
            r = a[0] + b[0], a[1] + b[1]
        elif op == '-':
            r = a[0] - b[1], a[1] - b[0]
        elif op == '*':
            c = [x * y for x in a for y in b]
            r = min(c), max(c)
        elif op == '/' and not b[0] <= 0 <= b[1]:
            c = [tdiv(x, y) for x in a for y in b]
            r = min(c), max(c)
        elif op == '%' and not b[0] <= 0 <= b[1]:
            m = max(abs(b[0]), abs(b[1])) - 1
            r = (0 if a[0] >= 0 else -m), (m if a[1] > 0 else 0)
        elif op == '<<' and 0 <= b[0] and b[1] < 31 and a[0] >= 0:
            r = a[0] << b[0], a[1] << b[1]
        elif op == '>>' and 0 <= b[0] and b[1] < 32:
            r = min(a[0] >> b[0], a[0] >> b[1]), max(a[1] >> b[0], a[1] >> b[1])
        elif op == '&' and (a[0] >= 0 or b[0] >= 0):
            r = 0, min(x[1] for x in (a, b) if x[0] >= 0)
        elif op in ('|', '^') and a[0] >= 0 and b[0] >= 0:
            r = 0, (1 << max(a[1], b[1]).bit_length()) - 1
        else:
            return tr
        return r if tr[0] <= r[0] and r[1] <= tr[1] else tr
    if k == 'UnaryOperator' and inner:
        op, a = n.get('opcode'), rng(inner[0])
        if op == '!':
            return 0, 1
        if a is None or op not in ('-', '+', '~'):
            return tr
        r = (-a[1], -a[0]) if op == '-' else a if op == '+' else (-a[1] - 1, -a[0] - 1)
        return r if tr and tr[0] <= r[0] and r[1] <= tr[1] else tr
    if k == 'ConditionalOperator' and len(inner) == 3:
        x, y = rng(inner[1]), rng(inner[2])
        return (min(x[0], y[0]), max(x[1], y[1])) if x and y else tr
    return tr


class ResultCache:
    """A tool's result per file, kept until an input changes: the file itself (its path in the
    tree and its content), any header (src/include, src/port, src/game), the tools' own code, or
    clang's version. A file's result here comes from clang's AST of the file alone, so these are
    everything it depends on. The gate's checks then parse only the files a change touched (and
    every file after a header changes). The results are the user's, outside the repository, in
    one folder every checkout shares (tools/gatecache.py: static/TOOL.json), so a new worktree
    starts with them; a result not used for 30 days goes."""

    def __init__(self, tool):
        import hashlib
        import gatecache
        self.path = os.path.join(gatecache.cache_dir(), 'static', tool + '.json')
        h = hashlib.sha256()
        heads = []
        for top in ('src/include', 'src/port', 'src/game'):
            for d, _, names in os.walk(os.path.join(ROOT, top)):
                heads += [os.path.join(d, n) for n in names if n.endswith('.h')]
        here = os.path.dirname(os.path.abspath(__file__))
        for p in sorted(heads) + [os.path.join(here, n) for n in ('wrap16.py', 'gamesrc.py', 'constants.py')]:
            h.update(os.path.relpath(p, ROOT).encode() + b'\0')
            with open(p, 'rb') as f:
                h.update(f.read())
        cxx = os.environ.get('CLANGXX', 'clang++')
        h.update(subprocess.run([cxx, '--version'], capture_output=True, text=True).stdout.encode())
        self.inputs = h.hexdigest()
        try:
            with open(self.path) as f:
                self.old = json.load(f)         # {key: [result, the day it was last used]}
        except (OSError, ValueError):
            self.old = {}
        self.new = {}

    def key(self, path):
        import hashlib
        with open(path, 'rb') as f:
            return hashlib.sha256(self.inputs.encode() + os.path.relpath(path, ROOT).encode() + f.read()).hexdigest()

    def get(self, path):
        k = self.key(path)
        if k in self.old:
            self.new[k] = self.old[k][0]
            return self.old[k][0]
        return None

    def put(self, path, result):
        self.new[self.key(path)] = result

    def save(self):
        """this run's results added to those of every checkout (merged under a lock: gates run at
        once), and those not used for 30 days dropped"""
        import gatecache
        import time
        os.makedirs(os.path.dirname(self.path), exist_ok=True)
        today = int(time.time() // gatecache.DAY)
        with gatecache.locked(self.path + '.lock'):
            try:
                with open(self.path) as f:
                    cur = json.load(f)
            except (OSError, ValueError):
                cur = {}
            cur = {k: v for k, v in cur.items() if v[1] >= today - gatecache.KEEP_DAYS}
            cur.update({k: [v, today] for k, v in self.new.items()})
            gatecache.write_json(self.path, cur)


# clang runs at once (each a process of its own): under the gate, the slots it holds (tools/gatecache.py)
JOBS = int(os.environ.get('OPENCOL_GATE_JOBS') or 0) or max(4, os.cpu_count() or 4)


def ast(path, fn):
    r = subprocess.run([os.environ.get('CLANGXX', 'clang++'), '-std=c++17', '-fsigned-char', '-fsyntax-only', '-w', '-Isrc/include', '-Isrc/port',
                        '-Isrc/game', '-Xclang', '-ast-dump=json', '-Xclang', '-ast-dump-filter=' + fn, os.path.relpath(path, ROOT)],
                       capture_output=True, text=True, cwd=ROOT)
    # a file that does not compile has no tree for its calls: stop, rather than check half of it
    if r.returncode != 0:
        raise SystemExit('%s: clang++ failed:\n%s' % (os.path.relpath(path, ROOT), r.stderr[-2000:]))
    # several top-level JSON objects, one per matching declaration
    out, dec, i, s = [], json.JSONDecoder(), 0, r.stdout
    while i < len(s):
        while i < len(s) and s[i] in ' \n\r\t':
            i += 1
        if i >= len(s):
            break
        obj, i = dec.raw_decode(s, i)
        out.append(obj)
    return out


def base_type(t):
    q = t.get('qualType', '')
    d = t.get('desugaredQualType', q)
    return re.sub(r'\bconst\b|\bvolatile\b', '', d).strip()


class File:
    def __init__(self, path):
        self.path = path
        self.rel = os.path.relpath(path, ROOT)
        self.text = open(path).read()
        self.data = self.text.encode()
        self.inserts = []                   # (offset, order, text)
        self.deletes = []                   # [begin, end) to remove (--prune)
        self.wrapped = set()
        self.body = None                    # the function's [begin, end) in this file
        self.macro = 0
        self.pruned, self.kept = {}, set()  # --prune: the casts removable, kept, by span

    def endpoint(self, node, d, other, end):
        """where one end of a node is written in this file: a macro argument where it is
        written; a macro (MACROS) where it is used, when the node holds all of its use: the
        end is its body's first (last) character. None inside a macro's body."""
        if 'spellingLoc' not in d:
            return d
        s, x = d['spellingLoc'], d.get('expansionLoc') or {}
        if s.get('_file') == self.rel:
            return s
        if x.get('_file') != self.rel or 'offset' not in x:
            return None
        name = self.data[x['offset']:x['offset'] + x.get('tokLen', 0)].decode(errors='replace')
        if name not in MACROS:
            return None
        func, first, last = MACROS[name]
        at = (s.get('_file'), s.get('offset'))
        if func:
            if at != (last if end else first):
                return self.inside(node, at, end)   # a macro used inside its argument
            return x if not end else self.call_end(x['offset'] + x.get('tokLen', 0))
        ox, os_ = other.get('expansionLoc') or {}, other.get('spellingLoc') or {}
        if os_ and os_.get('_file') != self.rel and ox.get('offset') == x['offset'] and \
                ((os_.get('_file'), os_.get('offset')) != (first if end else last) or at != (last if end else first)):
            return None                     # both ends in one use, not all of it: inside the body
        if at not in (ENDS if end else STARTS):
            return None
        return x

    def call_end(self, i):
        """the closing parenthesis of a function-like macro's use whose name ends at i"""
        while i < len(self.data) and self.data[i:i + 1] in b' \t\n':
            i += 1
        if self.data[i:i + 1] != b'(':
            return None
        depth = 0
        while i < len(self.data):
            j = self.skip(i)
            if j != i:
                i = j
                continue
            depth += self.data[i:i + 1] == b'('
            depth -= self.data[i:i + 1] == b')'
            if depth == 0:
                return {'offset': i, 'tokLen': 1, '_file': self.rel}
            i += 1
        return None

    def inside(self, node, at, end):
        """an end of a node that is a macro used inside a function-like macro's argument
        (min(g_x - 1, y)): clang names only the outer use. The node's other tokens
        written in this file bound it: its first (last) one is the last occurrence of the
        macro's name before (the first after) them all."""
        name = (ENDS if end else STARTS).get(at)
        if name is None:
            return None
        offs = []

        def walk(n):
            for key in ('loc',):
                self._file_offset(n.get(key), offs)
            r = n.get('range') or {}
            self._file_offset(r.get('begin'), offs)
            self._file_offset(r.get('end'), offs)
            for c in n.get('inner', []) or []:
                walk(c)
        walk(node)
        if not offs:
            return None
        text = self.data.decode('latin-1')
        if not end:
            bound = min(offs)
            hits = [m.start() for m in re.finditer(r'\b%s\b' % re.escape(name), text[:bound])]
            return {'offset': hits[-1], 'tokLen': len(name), '_file': self.rel} if hits else None
        bound = max(offs)
        if MACROS[name][0]:                 # a function-like macro: its use's closing parenthesis
            best = None
            for m in re.finditer(r'\b%s\b' % re.escape(name), text):
                close = self.call_end(m.end())
                if close is None:
                    continue
                if m.start() <= bound < close['offset'] or (best is None and m.start() > bound):
                    best = close
                if m.start() > bound:
                    break
            return best
        m = re.compile(r'\b%s\b' % re.escape(name)).search(text, bound + 1)
        return {'offset': m.start(), 'tokLen': len(name), '_file': self.rel} if m else None

    def _file_offset(self, d, out):
        """the offset of a location written in this file, into out"""
        if not isinstance(d, dict):
            return
        if 'spellingLoc' in d:
            d = d['spellingLoc']
        if d.get('_file') == self.rel and 'offset' in d:
            out.append(d['offset'])

    def skip(self, i):
        """past a string or character constant at i"""
        q = self.data[i:i + 1]
        if q not in (b'"', b"'"):
            return i
        j = i + 1
        while j < len(self.data) and self.data[j:j + 1] != q:
            j += 2 if self.data[j:j + 1] == b'\\' else 1
        return j + 1

    def span(self, node):
        """[begin, end) byte offsets of a node in this file, or None (spelled in a header: inside
        a macro's body). A macro argument is spelled here, where it is written; a named
        constant, where it is used."""
        r = node.get('range', {})
        rb, rend = r.get('begin', {}), r.get('end', {})
        b, e = self.endpoint(node, rb, rend, False), self.endpoint(node, rend, rb, True)
        if b is None or e is None:
            return None
        if 'offset' not in b or 'offset' not in e or b.get('_file') != self.rel or e.get('_file') != self.rel:
            return None
        if e['offset'] < b['offset']:
            return None
        lo, hi = b['offset'], e['offset'] + e.get('tokLen', 0)
        if self.body and not (self.body[0] <= lo and hi <= self.body[1]):
            return None                     # in a #define of this file: a macro's body
        return lo, hi

    def resolve(self, node, last):
        """clang's JSON names a location's file only when it changes from the location printed
        before it: give every location its file, in the order they were printed"""
        def loc(d):
            if not isinstance(d, dict):
                return
            for key in ('spellingLoc', 'expansionLoc'):
                if key in d:
                    loc(d[key])
            if 'offset' in d or 'line' in d or 'col' in d:
                if 'file' in d:
                    last[0] = d['file']
                d['_file'] = last[0]
        loc(node.get('loc'))
        r = node.get('range')
        if r:
            loc(r.get('begin'))
            loc(r.get('end'))
        for c in node.get('inner', []) or []:
            self.resolve(c, last)

    def literal_type(self, node):
        """a constant's Microsoft C type: 16 (int), 'u' (unsigned int) or 32 (long)"""
        sp = self.span(node)
        text = self.data[sp[0]:sp[1]].decode(errors='replace') if sp else node.get('value', '0')
        text = CONSTS.get(text.strip(), text)       # a named constant: as its definition spells it
        v = int(node.get('value', '0'))
        t = text.strip().lower()
        if t.endswith('l') or t.endswith('ul') or t.endswith('lu'):
            return 32
        if t.endswith('u'):
            return 'u' if v <= 0xffff else 32
        if t.startswith('0x') or (t.startswith('0') and len(t) > 1):
            return 16 if v <= 0x7fff else 'u' if v <= 0xffff else 32
        return 16 if v <= 0x7fff else 32

    def msc(self, node):
        """the Microsoft C type an operand had: 16 (int), 'u' (unsigned int) or None (wider, or
        not an integer)"""
        k = node.get('kind')
        if k in ('ParenExpr',) and node.get('inner'):
            return self.msc(node['inner'][0])
        if k == 'ImplicitCastExpr' and node.get('castKind') in ('IntegralCast', 'LValueToRValue') and node.get('inner'):
            inner = node['inner'][0]
            t = base_type(inner.get('type', {}))
            if t in S16:
                return 16
            if t in U16:
                return 'u'
            return self.msc(inner) if node.get('castKind') == 'LValueToRValue' else None
        if k == 'IntegerLiteral':
            return self.literal_type(node)
        if k == 'CharacterLiteral':
            return 16
        if k in ('CStyleCastExpr', 'CXXFunctionalCastExpr', 'CXXStaticCastExpr'):
            t = base_type(node.get('type', {}))
            return 16 if t in S16 else 'u' if t in U16 else None
        if k in ('BinaryOperator', 'UnaryOperator') and node.get('_msc'):
            return node['_msc']
        t = base_type(node.get('type', {}))
        if t in S16:
            return 16
        if t in U16:
            return 'u'
        return None

    def wrap(self, sp, ty, depth):
        if (sp, ty) in self.wrapped:            # a macro argument expanded more than once
            return
        self.wrapped.add((sp, ty))
        self.inserts.append((sp[0], -depth, '(%s)(' % ty))
        self.inserts.append((sp[1], depth, ')'))

    def already(self, sp, ty):
        """is the expression a (ty)(...) or directly inside one already?"""
        before = self.data[:sp[0]].decode(errors='replace').rstrip()
        inside = self.data[sp[0]:sp[1]].decode(errors='replace').lstrip()
        return before.endswith('(%s)(' % ty) or before.endswith('(%s)' % ty) or inside.startswith('(%s)' % ty)

    def truncated(self, parents, node, strict=False):
        """is the value converted to 16 bits or fewer right away (stored, passed, returned or
        cast as one), or after operations that keep its low bits exactly (+ - * & | ^, the left
        of <<, unary - ~, a widening)? Then a 16-bit wrap of it changes nothing.

        Not strict, also a pointer's offset (an index, an addend), which Microsoft C added to the
        pointer's 16-bit offset modulo 64 KB: 0xA000 there is 40960 bytes on, which the port's
        int keeps and a 16-bit signed value would turn into 24576 back. (So no wrap is written
        there; but one that is there is not removed, strict, since it moves the address.)"""
        i, child = len(parents) - 1, node
        while i >= 0 and parents[i].get('kind') == 'ParenExpr':
            child, i = parents[i], i - 1
        if i < 0:
            return False
        parent = parents[i]
        k, op, t = parent.get('kind'), parent.get('opcode'), base_type(parent.get('type', {}))
        inner = parent.get('inner') or []
        if t in ('int', 'unsigned int') and (
                (k == 'BinaryOperator' and (op in ('+', '-', '*', '&', '|', '^') or (op == '<<' and inner[0] is child)))
                or (k == 'UnaryOperator' and op in ('-', '~'))
                or (k == 'ImplicitCastExpr' and parent.get('castKind') in ('IntegralCast', 'NoOp'))):
            return self.truncated(parents[:i], parent, strict)
        if (k == 'ImplicitCastExpr' or k in CASTS) and parent.get('castKind') == 'IntegralCast':
            if t in NARROW:                 # converted, or cast, to 16 bits or fewer
                return True
            if not strict and k == 'ImplicitCastExpr' and t in ('long', 'unsigned long', 'long long'):
                return True                 # widened for pointer arithmetic
        if k in ('BinaryOperator', 'CompoundAssignOperator') and op == '=' and len(inner) == 2 and inner[1] is child:
            return base_type(inner[0].get('type', {})) in NARROW
        if k == 'VarDecl':
            return t in NARROW
        if strict:
            return False
        return k == 'ArraySubscriptExpr' or (k == 'BinaryOperator' and '*' in t)

    def visit(self, node, depth=0, parents=()):
        k = node.get('kind')
        for c in node.get('inner', []) or []:
            self.visit(c, depth + 1, parents + (node,))
        if k == 'BinaryOperator' and node.get('inner') and len(node['inner']) == 2:
            op = node.get('opcode')
            if op not in ARITH and op not in COMPARE:
                return
            if base_type(node.get('type', {})) not in ('int', 'bool'):
                return
            a, b = (self.msc(x) for x in node['inner'])
            if a is None or b is None or a == 32 or b == 32:
                return
            sp = self.span(node)
            if op in COMPARE:
                if 'u' in (a, b) and not all(fits(rng(x), 'uint16_t') for x in node['inner']):
                    for x in node['inner']:
                        xs = self.span(x)
                        if xs and not self.already(xs, 'uint16_t'):
                            self.wrap(xs, 'uint16_t', depth + 1)
                        elif xs is None:
                            self.macro += 1
                return
            res = a if op in ('<<', '>>') else ('u' if 'u' in (a, b) else 16)
            node['_msc'] = res
            ty = 'uint16_t' if res == 'u' else 'int16_t'
            if res == 'u' and op in ('/', '%') and not all(fits(rng(x), 'uint16_t') for x in node['inner']):
                for x in node['inner']:
                    xs = self.span(x)
                    if xs and not self.already(xs, 'uint16_t'):
                        self.wrap(xs, 'uint16_t', depth + 1)
                    elif xs is None:
                        self.macro += 1
            # where the 16-bit result can differ from the int one: not when the value always fits
            needed = op in ('+', '-', '*', '<<') or (res == 'u' and op in ('|', '^', '/', '%'))
            if needed and not fits(rng(node), ty) and not self.truncated(parents, node):
                if sp is None:
                    self.macro += 1
                elif not self.already(sp, ty):
                    self.wrap(sp, ty, depth)
        elif k == 'UnaryOperator' and node.get('opcode') in ('-', '~') and node.get('inner'):
            if base_type(node.get('type', {})) != 'int':
                return
            a = self.msc(node['inner'][0])
            if a is None or a == 32:
                return
            node['_msc'] = a
            if node['inner'][0].get('kind') == 'IntegerLiteral' or (a == 16 and node.get('opcode') == '~') \
                    or self.truncated(parents, node) or fits(rng(node), 'uint16_t' if a == 'u' else 'int16_t'):
                return                      # a constant, or a value that fits
            sp = self.span(node)
            if sp is None:
                self.macro += 1
                return
            ty = 'uint16_t' if a == 'u' else 'int16_t'
            if not self.already(sp, ty):
                self.wrap(sp, ty, depth)

    # ---- --prune: the casts no longer needed

    def prune(self, node, parents=(), above=False):
        """find each (int16_t)(e) or (uint16_t)(e) that changes nothing: e's value always fits the
        type, or e is arithmetic whose low 16 bits are all that is kept (it is converted to 16
        bits or fewer right after); and only where the expression's type cannot matter (an
        integer operation, comparison, index or conversion: not an overloaded assignment, say a
        far_ptr's from a short, which takes the offset alone)"""
        removed = not above and self.prune_one(node, parents)
        for c in node.get('inner', []) or []:     # one layer a pass: not inside a cast removed now
            self.prune(c, parents + (node,), above or removed)

    def prune_one(self, node, parents):
        if node.get('kind') != 'CStyleCastExpr' or node.get('castKind') not in ('IntegralCast', 'NoOp'):
            return False
        ty = {'short': 'int16_t', 'unsigned short': 'uint16_t'}.get(base_type(node.get('type', {})))
        inner = node.get('inner') or []
        if inner and inner[0].get('kind') == 'ImplicitCastExpr' and inner[0].get('castKind') == 'IntegralCast':
            inner = inner[0].get('inner') or []         # (int16_t) is a NoOp around the conversion
        if not ty or not inner or inner[0].get('kind') != 'ParenExpr' or not inner[0].get('inner'):
            return False
        sp, psp = self.span(node), self.span(inner[0])
        if sp is None or psp is None:
            return False
        head = '(%s)' % ty
        if self.data[sp[0]:psp[0]].decode() != head or psp[1] != sp[1]:
            return False
        e = inner[0]['inner'][0]
        if base_type(e.get('type', {})) not in RANGES:
            return False
        up = [p for p in parents if p.get('kind') != 'ParenExpr']
        eff = up[-1] if up else None
        arith = (e.get('kind') == 'BinaryOperator' and e.get('opcode') in ('+', '-', '*', '<<', '&', '|', '^')) or \
                (e.get('kind') == 'UnaryOperator' and e.get('opcode') in ('-', '~'))
        if not self.neutral(eff, node, parents) or \
                not (fits(rng(e), ty) or (arith and self.truncated(parents, node, strict=True))):
            self.kept.add(sp)               # a macro's argument is a node at each of its uses
            return False
        bare = self.bare(parents, node, e)
        self.pruned[sp] = (psp, self.pruned.get(sp, (psp, True))[1] and bare)
        return True

    def pruned_deletes(self):
        """the casts every use agreed to remove, with their parentheses where redundant"""
        for sp, (psp, bare) in self.pruned.items():
            if sp in self.kept:
                continue
            self.deletes.append((sp[0], psp[0]))                 # "(int16_t)"
            if bare:                                               # and its parentheses
                self.deletes.append((psp[0], psp[0] + 1))
                self.deletes.append((psp[1] - 1, psp[1]))

    @staticmethod
    def neutral(eff, node, parents):
        """does the cast's type not matter where it is used (only its value)?"""
        if eff is None:
            return False
        k = eff.get('kind')
        if k == 'ImplicitCastExpr' or k in CASTS:
            return eff.get('castKind') in ('IntegralCast', 'IntegralToBoolean', 'NoOp', 'LValueToRValue') \
                and base_type(eff.get('type', {})) in RANGES
        if k in ('BinaryOperator', 'CompoundAssignOperator'):
            return base_type((eff.get('inner') or [{}])[0].get('type', {})) in RANGES
        if k == 'UnaryOperator':
            return eff.get('opcode') in ('-', '+', '~', '!')
        if k in ('ArraySubscriptExpr', 'SwitchStmt', 'CallExpr'):
            return k != 'CallExpr' or eff.get('inner', [{}])[0].get('kind') == 'ImplicitCastExpr'
        if k == 'VarDecl':
            return base_type(eff.get('type', {})) in RANGES
        return False

    @staticmethod
    def bare(parents, node, e):
        """would the operand's parentheses be redundant once the cast is gone? Around a single
        name, constant, call or element; inside another pair of them; or alone as an
        initializer, an argument, an index or an assignment's value"""
        while e.get('kind') == 'ImplicitCastExpr' and e.get('inner'):
            e = e['inner'][0]
        if e.get('kind') in ('IntegerLiteral', 'CharacterLiteral', 'DeclRefExpr', 'MemberExpr',
                             'ArraySubscriptExpr', 'CallExpr', 'ParenExpr'):
            return True
        if parents and parents[-1].get('kind') == 'ParenExpr':
            return True
        up = [p for p in parents if p.get('kind') not in ('ParenExpr', 'ImplicitCastExpr')]
        if not up:
            return False
        a = up[-1]
        k = a.get('kind')
        if k in ('VarDecl', 'CallExpr', 'ReturnStmt'):
            return True
        if k == 'ArraySubscriptExpr' and len(a.get('inner') or []) == 2:
            return a['inner'][1] in parents + (node,)
        if k in ('BinaryOperator', 'CompoundAssignOperator') and a.get('opcode', '').endswith('=') and \
                a.get('opcode') not in ('==', '!=', '<=', '>=') and len(a.get('inner') or []) == 2:
            return a['inner'][1] in parents + (node,)
        return False

    def result(self):
        data = self.data
        for off, order, text in sorted(self.inserts, key=lambda x: (-x[0], -x[1])):
            data = data[:off] + text.encode() + data[off:]
        for lo, hi in sorted(set(self.deletes), reverse=True):
            data = data[:lo] + data[hi:]
        return data.decode()


def one(path, prune=False):
    """every function the file defines (tools/gamesrc.py), each from its own AST dump"""
    f = File(path)
    for fn, _, _ in gamesrc.functions(path, f.text):
        decls = [d for d in ast(path, fn) if d.get('kind') == 'FunctionDecl' and d.get('name') == fn
                 and any(c.get('kind') == 'CompoundStmt' for c in d.get('inner', []) or [])]
        for d in decls:
            f.resolve(d, [None])
            r = d.get('range', {})
            b, e = r.get('begin', {}), r.get('end', {})
            if b.get('_file') == f.rel and e.get('_file') == f.rel and 'offset' in b and 'offset' in e:
                f.body = (b['offset'], e['offset'] + e.get('tokLen', 0))
            if prune:
                f.prune(d)
            else:
                f.visit(d)
    f.pruned_deletes()
    n = len(f.inserts) // 2 + len([d for d in f.deletes if f.data[d[0]:d[1]].startswith(b'(int') or
                                   f.data[d[0]:d[1]].startswith(b'(uint')])
    return path, f.result() if f.inserts or f.deletes else None, n, f.macro


def main(argv):
    check = '--check' in argv
    prune = '--prune' in argv
    files = [a for a in argv if not a.startswith('--')]
    if not files:
        files = gamesrc.files()
    if prune:                           # a layer a pass, each on the code as it now is
        total, touched = 0, set()
        while True:
            n_pass = 0
            with concurrent.futures.ThreadPoolExecutor(JOBS) as ex:
                for path, text, n, _ in ex.map(lambda p: one(p, True), files):
                    if text is not None and n:
                        open(path, 'w').write(text)
                        n_pass += n
                        touched.add(path)
            total += n_pass
            if not n_pass:
                break
        print('%d casts in %d files removed: they changed nothing' % (total, len(touched)))
        return 0
    total = macros = changed = 0
    cache = ResultCache('wrap16')
    known = {p: cache.get(p) for p in files}    # a file whose inputs are as last time: its counts

    def counted(p):
        if known[p] is not None and (check or known[p] == [0, 0]):  # (a file to rewrite is read again)
            return p, None, known[p][0], known[p][1]
        return one(p)
    with concurrent.futures.ThreadPoolExecutor(JOBS) as ex:
        for path, text, n, macro in ex.map(counted, files):
            total += n
            macros += macro
            if text is not None:
                changed += 1
                if not check:
                    open(path, 'w').write(text)
            if text is None or check:           # its result as it stands (once written, it changed)
                cache.put(path, [n, macro])
    cache.save()
    print('%d expressions in %d files %s; %d that would need one are in macros, left as they are' % (
        total, changed, 'to wrap' if check else 'wrapped', macros))
    return 1 if check and (total or macros) else 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
