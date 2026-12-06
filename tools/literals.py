#!/usr/bin/env python3
"""The original's own copy of each string literal, where the data segment holds several.

    python3 tools/literals.py --exe VICEROY.EXE [--check] [FILE...]     every src/game file by default

LIT("...") finds a literal in the original's data segment by its content, the first copy
(src/port/mem.cpp). That is the right string, but not always the original's address: each
module has its own literals, and a function's "" or "OK" is the one beside its other strings.
The address shows when the game stores the pointer (g_dialog_default = "" in find_city).

Microsoft C puts a module's literals together, in the order its code uses them. So for each
function (tools/gamesrc.py finds them in a file), a literal with one copy in the data segment
anchors it; a literal with several gets
the copy nearest an anchor of the same function. Where that differs from LIT's first copy,
the call becomes LIT_AT("...", 0xNNNN). With --check, it says how many it would change.
"""
import os
import re
import struct
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import gamesrc                          # noqa: E402

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
LIT = re.compile(r'\bLIT(?:_AT)?\("((?:[^"\\]|\\.)*)"(?:,\s*0x[0-9a-fA-F]+)?\)')
DGROUP_REL = 0x1b5a                      # DGROUP's paragraph, relative to the load segment


def dgroup(exe):
    b = open(exe, 'rb').read()
    hdr = struct.unpack_from('<H', b, 8)[0] * 16
    return b[hdr + DGROUP_REL * 16:]


def unescape(s):
    out, i = bytearray(), 0
    while i < len(s):
        c = s[i]
        if c != '\\':
            out += c.encode('latin-1')
            i += 1
            continue
        n = s[i + 1]
        if n == 'x':
            m = re.match(r'[0-9a-fA-F]{1,2}', s[i + 2:])
            out.append(int(m.group(0), 16))
            i += 2 + len(m.group(0))
        elif n in '01234567':
            m = re.match(r'[0-7]{1,3}', s[i + 1:])
            out.append(int(m.group(0), 8))
            i += 1 + len(m.group(0))
        else:
            out.append({'n': 10, 't': 9, 'r': 13, '0': 0, '\\': 92, '"': 34, "'": 39, 'a': 7, 'b': 8, 'f': 12,
                        'v': 11}[n])
            i += 2
    return bytes(out)


def copies(dg, lit):
    """the offsets of the whole-string copies of lit (NUL-terminated, after a NUL)"""
    want, out, o = lit + b'\0', [], 1
    while True:
        o = dg.find(want, o)
        if o < 0:
            return out
        if dg[o - 1] == 0:
            out.append(o)
        o += 1


def first(dg, lit):
    """what mem_literal picks: the first whole copy, else the first tail"""
    c = copies(dg, lit)
    if c:
        return c[0]
    o = dg.find(lit + b'\0', 1)
    return o if o >= 0 else None


def one(path, dg, check):
    text = open(path).read()
    lits = [(m, unescape(m.group(1))) for m in LIT.finditer(text)]
    found = [(m, s, copies(dg, s)) for m, s in lits]
    # each function anchors its own literals (a file holds a module's functions)
    spans = gamesrc.functions(path, text)
    owner = lambda pos: next((n for n, a, b in spans if a <= pos < b), None)
    anchors = {}
    for m, _, c in found:
        if len(c) == 1:
            anchors.setdefault(owner(m.start()), []).append(c[0])
    edits = []
    for m, s, c in found:
        mine = anchors.get(owner(m.start()), [])
        want = 'LIT("%s")' % m.group(1)
        if len(c) >= 2 and mine:
            best = min(c, key=lambda o: min(abs(o - a) for a in mine))
            if best != first(dg, s):
                want = 'LIT_AT("%s", 0x%04x)' % (m.group(1), best)
        if m.group(0) != want:
            edits.append((m.start(), m.end(), want))
    if edits and not check:
        for a, b, t in sorted(edits, reverse=True):
            text = text[:a] + t + text[b:]
        open(path, 'w').write(text)
    return len(edits)


def main(argv):
    import argparse
    p = argparse.ArgumentParser(description=__doc__.split('\n')[0])
    p.add_argument('--exe', default=os.environ.get('VICEROY_EXE'))
    p.add_argument('--check', action='store_true')
    p.add_argument('files', nargs='*')
    a = p.parse_args(argv)
    if not a.exe:
        sys.exit('--exe VICEROY.EXE (or VICEROY_EXE)')
    dg = dgroup(a.exe)
    files = a.files or gamesrc.files()
    n = sum(one(f, dg, a.check) for f in files)
    print('%d literals %s' % (n, 'to place' if a.check else 'placed'))
    return 1 if a.check and n else 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
