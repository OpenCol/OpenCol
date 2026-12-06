#!/usr/bin/env python3
"""What a change to the port reaches: each function of a build by the content of its own code,
and by the content of everything it can reach (tools/gate.py's keys).

    python3 tools/impact.py BUILD_DIR [NAME...]     each name's own hash and reach (and its size)
    python3 tools/impact.py BUILD_DIR --stats       the reaches' sizes over the game's functions

A build's library is linked from object files (CMakeFiles/port.dir/link.txt names them). In an
object file each function, table and literal is an atom of its own: its bytes, and relocations
that name what it refers to (a call, a table's address, a function's address stored in a table;
a call to a static function of the same file too: the assembler keeps them for the linker). So:

  own(atom)    its section, bytes and relocations, the names they refer to: the same code
               compiled in two checkouts, or after a change to another function, hashes the same
  reach(atom)  own() of every atom it can reach by relocations, functions and data, as one hash
               (a Merkle hash over the graph's strongly connected components): a change to
               anything it can call or read, directly or not, changes it
  data(atom)   own() of the atom and of the data it reaches without passing through a function
               (but the compiler's fragments of functions, fragment()): with a run's executed
               functions (tools/gate.py --impact-map), what that run ran and read

Only Mach-O object files (macOS, clang or GCC) are read; anything else (an ELF build, LTO's
bitcode) gives None, and the gate keys those checks on the whole library as before.
"""
import hashlib
import os
import re
import struct
import sys

LC_SEGMENT_64, LC_SYMTAB = 0x19, 0x2
N_STAB, N_TYPE, N_EXT, N_SECT = 0xe0, 0x0e, 0x01, 0x0e
S_ZEROFILL, S_THREAD_LOCAL_ZEROFILL = 0x1, 0x12
CODE = 0x80000000 | 0x400               # S_ATTR_PURE_INSTRUCTIONS, S_ATTR_SOME_INSTRUCTIONS
ADDEND = {10}                           # ARM64_RELOC_ADDEND: its symbol field is the addend
SKIP_SEGMENTS = (b'__DWARF', b'__LD')   # debug information, compact unwind
SKIP_SECTIONS = (b'__eh_frame', b'__unwind_info', b'__gcc_except_tab')
INIT_SECTIONS = (b'__mod_init_func', b'__init_offsets')


def anonymous(name):
    """an assembler's label (ltmp0, l_.str.5, Ltmp3), numbered by its place in the file: not an
    identity that survives a change elsewhere in the file"""
    return name.startswith(('ltmp', 'l_', 'L', 'lCPI', 'l.'))


def fragment(atom):
    """code the compiler made out of functions, with no name of its own in a profile: the machine
    outliner's shared sequences (OUTLINED_FUNCTION_3, numbered by the file), a function's cold part
    (name.cold.1; also a clone, which atoms_of() finds by its name), a label's"""
    n = atom.name()
    return n is None or 'OUTLINED_FUNCTION' in n or '.cold' in n or '.part.' in n


class Atom:
    __slots__ = ('obj', 'seg', 'sect', 'start', 'end', 'names', 'code', 'data', 'relocs', 'edges', 'own',
                 'raw', 'init')

    def __init__(self, obj, seg, sect, start, end, code, init):
        self.obj, self.seg, self.sect, self.start, self.end = obj, seg, sect, start, end
        self.names, self.code, self.init = [], code, init
        self.data, self.relocs, self.edges = b'', [], []
        self.own = self.raw = None

    def name(self):
        return next((n for n in self.names if not anonymous(n)), None)


def read_object(path, rel):
    """the atoms of one Mach-O object file, and its symbols: ([atoms], {defined global: atom},
    [(index, name, atom or None)] for the relocations' symbol numbers), or None"""
    b = open(path, 'rb').read()
    if b[:4] != b'\xcf\xfa\xed\xfe':
        return None
    ncmds = struct.unpack_from('<I', b, 16)[0]
    o = 32
    sections = []                       # (segname, sectname, addr, size, offset, reloff, nreloc, flags)
    symtab = None
    for _ in range(ncmds):
        cmd, size = struct.unpack_from('<II', b, o)
        if cmd == LC_SEGMENT_64:
            nsects = struct.unpack_from('<I', b, o + 64)[0]
            for k in range(nsects):
                s = o + 72 + 80 * k
                sect, seg = b[s:s + 16].rstrip(b'\0'), b[s + 16:s + 32].rstrip(b'\0')
                addr, sz = struct.unpack_from('<QQ', b, s + 32)
                off, _, reloff, nreloc, flags = struct.unpack_from('<IIIII', b, s + 48)
                sections.append((seg, sect, addr, sz, off, reloff, nreloc, flags))
        elif cmd == LC_SYMTAB:
            symtab = struct.unpack_from('<IIII', b, o + 8)
        o += size
    syms = []                           # (name, type, sect, value)
    if symtab:
        symoff, nsyms, stroff, _ = symtab
        for i in range(nsyms):
            strx, typ, sect, _, value = struct.unpack_from('<IBBHQ', b, symoff + 16 * i)
            end = b.index(b'\0', stroff + strx)
            syms.append((b[stroff + strx:end].decode('latin-1'), typ, sect, value))
    atoms, by_sect = [], {}
    for i, (seg, sect, addr, size, off, _, _, flags) in enumerate(sections, 1):
        if seg in SKIP_SEGMENTS or sect in SKIP_SECTIONS:
            continue
        starts = sorted({v for n, t, s, v in syms if not t & N_STAB and t & N_TYPE == N_SECT and s == i} | {addr})
        starts = [x for x in starts if addr <= x < addr + size] or ([addr] if size else [])
        zero = flags & 0xff in (S_ZEROFILL, S_THREAD_LOCAL_ZEROFILL)
        mine = []
        for k, x in enumerate(starts):
            end = starts[k + 1] if k + 1 < len(starts) else addr + size
            a = Atom(rel, seg.decode(), sect.decode(), x, end, bool(flags & CODE), sect in INIT_SECTIONS)
            a.data = b'' if zero else b[off + x - addr:off + end - addr]
            mine.append(a)
        by_sect[i] = mine
        atoms += mine
    def atom_at(sect, value):
        mine = by_sect.get(sect) or []
        lo, hi = 0, len(mine)
        while lo < hi:
            mid = (lo + hi) // 2
            if mine[mid].start <= value:
                lo = mid + 1
            else:
                hi = mid
        return mine[lo - 1] if lo and mine[lo - 1].start <= value < max(mine[lo - 1].end, mine[lo - 1].start + 1) else None
    table, defined = [], {}
    for idx, (n, t, s, v) in enumerate(syms):
        a = atom_at(s, v) if not t & N_STAB and t & N_TYPE == N_SECT else None
        if a is not None and a.start == v:
            a.names.append(n)
        if a is not None and t & N_EXT:
            defined.setdefault(n, a)
        table.append((n, a, bool(t & N_EXT)))
    for i, (seg, sect, addr, size, off, reloff, nreloc, flags) in enumerate(sections, 1):
        if i not in by_sect:
            continue
        for k in range(nreloc):
            address, word = struct.unpack_from('<iI', b, reloff + 8 * k)
            symnum, pcrel, length, ext, typ = word & 0xffffff, (word >> 24) & 1, (word >> 25) & 3, \
                (word >> 27) & 1, word >> 28
            a = atom_at(i, addr + address)
            if a is None:
                continue
            if typ in ADDEND and not ext:
                a.relocs.append((address + addr - a.start, typ, length, pcrel, 'addend', symnum, None))
            elif ext:
                n, target, is_ext = table[symnum]
                # a global by its name, wherever it is defined; a local one by its atom
                a.relocs.append((address + addr - a.start, typ, length, pcrel, 'sym', n,
                                 None if is_ext or target is None else target))
            else:                           # by section: every atom of it (no name to say which)
                a.relocs.append((address + addr - a.start, typ, length, pcrel, 'sect', symnum,
                                 tuple(by_sect.get(symnum) or ())))
    return atoms, defined


class Build:
    """a build's atoms (its library's object files) and their hashes, or .ok False"""

    def __init__(self, bdir, target='port'):
        self.ok = False
        link = os.path.join(bdir, 'CMakeFiles', '%s.dir' % target, 'link.txt')
        if not os.path.exists(link):
            return
        objs = [w for w in open(link).read().split() if w.endswith('.o')]
        self.atoms, self.defs = [], {}
        self.local = {}                     # (object, name) -> atom: a static function by its file
        self.named = {}                     # name -> atoms, local or global, GCC's clones (.isra.0) too
        for rel in objs:
            r = read_object(os.path.join(bdir, rel), rel)
            if r is None:
                return
            atoms, defined = r
            self.atoms += atoms
            for n, a in defined.items():
                self.defs.setdefault(n, []).append(a)     # an inline function: in every object it is
            for a in atoms:
                for n in a.names:
                    self.local.setdefault((rel, n), a)
                    self.named.setdefault(n.split('.', 1)[0], []).append(a)
        self.objects = objs
        self._edges()
        self._own()
        self.ok = True
        self._reach = {}
        self._data = None

    def _edges(self):
        for a in self.atoms:
            out = []
            for r in a.relocs:
                if r[4] == 'sym':
                    out += [r[6]] if r[6] is not None else self.defs.get(r[5], [])
                elif r[4] == 'sect':
                    out += list(r[6])
            seen = set()
            a.edges = [t for t in out if not (id(t) in seen or seen.add(id(t)))]

    def _own(self):
        import gatecache
        for a in self.atoms:
            data = a.data
            if gatecache.VERSION_MARK in data:      # the version (git describe): zeroed, as binary_id does
                at = data.index(gatecache.VERSION_MARK) + len(gatecache.VERSION_MARK)
                n = gatecache.VERSION_SLOT - len(gatecache.VERSION_MARK)
                data = data[:at] + bytes(n) + data[at + n:]
            a.raw = hashlib.sha256(b'%s,%s,%d\0' % (a.seg.encode(), a.sect.encode(), a.end - a.start) + data).digest()
        for a in self.atoms:
            h = hashlib.sha256(a.raw)
            for off, typ, length, pcrel, kind, what, target in a.relocs:
                if kind == 'sym':
                    ident = what if target is None or not anonymous(what) else 'local:' + target.raw.hex()
                elif kind == 'sect':
                    ident = 'section'
                else:
                    ident = 'addend:%d' % what
                h.update(('%d %d %d %d %s\n' % (off, typ, length, pcrel, ident)).encode())
            a.own = h.hexdigest()

    def merkle(self, roots, follow):
        """{id(atom): hash} for the atoms reachable from roots by the edges follow(target) allows:
        each the hash of its strongly connected component's own() and of the components below it"""
        memo = {}
        index, low, on, stack, counter = {}, {}, set(), [], [0]
        for root in roots:
            if id(root) in index:
                continue
            work = [(root, 0)]
            while work:                     # Tarjan's, without recursion
                v, i = work.pop()
                if i == 0:
                    index[id(v)] = low[id(v)] = counter[0]
                    counter[0] += 1
                    stack.append(v)
                    on.add(id(v))
                edges = [t for t in v.edges if follow(t)]
                if i < len(edges):
                    work.append((v, i + 1))
                    w = edges[i]
                    if id(w) not in index:
                        work.append((w, 0))
                    elif id(w) in on:
                        low[id(v)] = min(low[id(v)], index[id(w)])
                    continue
                for w in edges:
                    if id(w) in on:
                        low[id(v)] = min(low[id(v)], low[id(w)])
                if low[id(v)] == index[id(v)]:
                    comp = []
                    while True:
                        w = stack.pop()
                        on.discard(id(w))
                        comp.append(w)
                        if w is v:
                            break
                    ids = {id(w) for w in comp}
                    below = sorted({memo[id(t)] for w in comp for t in w.edges
                                    if follow(t) and id(t) not in ids})
                    h = hashlib.sha256(('\n'.join(sorted(w.own for w in comp)) + '\n/\n' + '\n'.join(below)).encode())
                    for w in comp:
                        memo[id(w)] = h.hexdigest()
        return memo

    def atoms_of(self, name, objs=None):
        """the atoms a function or global is, by its name in the source (C's, or C++'s mangled one),
        with GCC's clones of it (name.isra.0, .constprop.0, .part.0, .cold); a static one in the
        objects named (its file's), or in every file that has one by that name when they are not one"""
        sym = '_' + name
        if objs is not None and len(objs) == 1:
            mine = [a for a in self.named.get(sym, []) if a.obj == objs[0]]
            if mine:
                return mine
        return self.named.get(sym, [])

    def reach(self, name):
        """one hash of everything the function can reach, or None when the build has no such name"""
        atoms = self.atoms_of(name)
        if not atoms:
            return None
        memo = self.merkle(atoms, lambda t: True)
        return hashlib.sha256(' '.join(sorted(memo[id(a)] for a in atoms)).encode()).hexdigest()

    def data(self):
        """{id(atom): hash} of each atom's own() and of the data it reaches without a function
        between, and of the compiler's fragments of functions it calls, which no profile names
        (fragment()); once for the build"""
        if not self._data:
            self._data = self.merkle(self.atoms, lambda t: not t.code or fragment(t))
        return self._data

    def initializers(self):
        """one hash of what runs when the library is loaded: the static constructors' tables, with
        all they reach (once for the build)"""
        if 'init' not in self._reach:
            inits = [a for a in self.atoms if a.init]
            every = self.merkle(inits, lambda t: True)
            self._reach['init'] = hashlib.sha256(' '.join(sorted(every[id(a)] for a in inits)).encode()).hexdigest()
        return self._reach['init']

    def executed_key(self, functions):
        """one hash of what a run executed (functions: names as tools/gate.py --impact-map writes
        them, the profile's: 'name', or 'file.cpp:name' for a static one) in this build: each one's own code and the
        data it reaches, and the static constructors with all they reach. The names the build does
        not have are left out: inlined into the callers that are in the list (or gone, with them
        changed). None when none of them is in the build: the list is not this build's"""
        roots = []
        for f in functions:
            src, _, name = f.rpartition(':')
            objs = None
            if src:
                suffix = '/' + src_suffix(src) + '.o'
                objs = [o for o in self.objects if o.endswith(suffix)]
            roots += self.atoms_of(name, objs)
        if not roots:
            return None
        data = self.data()
        h = hashlib.sha256()
        for x in sorted({data[id(a)] for a in roots}):
            h.update(x.encode() + b'\n')
        h.update(b'init ' + self.initializers().encode())
        return h.hexdigest()


def src_suffix(path):
    """a source file's path from its src/, third_party/ (the part that is the same in every checkout)"""
    m = re.search(r'(?:^|/)((?:src|third_party)/.*)$', path)
    return m.group(1) if m else os.path.basename(path)


def main(argv):
    bdir = argv[0]
    b = Build(bdir)
    if not b.ok:
        print('not a build this reads (Mach-O objects named in CMakeFiles/port.dir/link.txt): %s' % bdir)
        return 1
    if '--stats' in argv:
        sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
        import gamesrc
        names = sorted({m.group(1) for line in gamesrc.declarations()
                        for m in [re.match(r'.*?\b(\w+)\(.*\);\s*$', line)] if m})
        sizes = []
        for n in names:
            atoms = b.atoms_of(n)
            if not atoms:
                continue
            seen, todo = set(), list(atoms)
            while todo:
                a = todo.pop()
                if id(a) in seen:
                    continue
                seen.add(id(a))
                todo += a.edges
            sizes.append((sum(1 for a in b.atoms if id(a) in seen and a.code), n))
        sizes.sort()
        code = sum(1 for a in b.atoms if a.code)
        print('%d atoms, %d of them code; %d game functions found' % (len(b.atoms), code, len(sizes)))
        for q in (0.1, 0.25, 0.5, 0.75, 0.9, 0.99):
            s, n = sizes[min(len(sizes) - 1, int(q * len(sizes)))]
            print('  %3d%%: reaches %5d functions (%s)' % (q * 100, s, n))
        return 0
    for n in argv[1:]:
        print('%-32s own %s  reach %s' % (n, ' '.join(a.own[:12] for a in b.atoms_of(n)) or '-',
                                         (b.reach(n) or '-')[:12]))
    return 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
