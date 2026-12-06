#!/usr/bin/env python3
"""Where the port's rand() calls part from the original's.

    python3 tests/lockstep/randdiff.py ORIGINAL_LOG PORT_LOG --exe VICEROY.EXE

ORIGINAL_LOG is a recording's rand.log (tests/oracle/oracle.py run --randlog --t0 TICK), PORT_LOG
the port's (PORT_RANDLOG=file,TICK). Both start at the same tick; each call is matched by its
place in the sequence. The original names its caller by the return offset and the 8 code bytes
there, which this finds in the EXE and names from dos-decomp's link/functions.tsv; the port by
its native call chain. The first call whose callers differ is printed, with its neighbours.
"""
import os
import re
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(os.path.dirname(HERE))


def functions():
    out = []
    for line in open(os.path.join(ROOT, 'decomp', 'link', 'functions.tsv')).read().split('\n')[1:]:
        if line:
            c = line.split('\t')
            out.append((int(c[1], 16), int(c[2]), c[3], int(c[0].split(':')[1], 16)))
    return out


def namer(exe):
    raw = open(exe, 'rb').read()
    fns = functions()
    cache = {}

    def name(off, code):
        key = (off, code)
        if key in cache:
            return cache[key]
        found = '?%04x' % off
        for m in re.finditer(re.escape(code), raw):
            x = m.start()
            for fo, size, n, fstart in fns:
                if fo <= x < fo + size and fstart + (x - fo) == off:
                    found = n
                    break
            if not found.startswith('?'):
                break
        cache[key] = found
        return found
    return name


def main(argv):
    import argparse
    p = argparse.ArgumentParser()
    p.add_argument('original')
    p.add_argument('port')
    p.add_argument('--exe', required=True)
    p.add_argument('--context', type=int, default=6)
    a = p.parse_args(argv)
    name = namer(a.exe)
    orig = []
    for line in open(a.original, errors='replace'):
        m = re.search(r'R ([0-9a-f]{8}) ([0-9a-f]{4}) ([0-9a-f]{4}):([0-9a-f]{16})(?: ([0-9a-f]{4}):([0-9a-f]{16}))?', line)
        if m:
            n1 = name(int(m.group(3), 16), bytes.fromhex(m.group(4)))
            n2 = name(int(m.group(5), 16), bytes.fromhex(m.group(6))) if m.group(5) else ''
            orig.append((int(m.group(1), 16), int(m.group(2), 16), n1 if not n2 else n1 + '<' + n2))
    port = []
    for line in open(a.port):
        f = line.split()
        if f and f[0] == 'R':
            port.append((int(f[1], 16), int(f[2], 16), f[4:]))
    print('%d calls in the original\'s log, %d in the port\'s' % (len(orig), len(port)))
    # a function that ends in its call to rand() (rand_range) is not in the port's chain: its
    # callers are compared one level up, and the tick always
    seen = {n for q in port for n in q[2]}
    for i, (o, q) in enumerate(zip(orig, port)):
        names = o[2].split('<')
        if o[0] != q[0] or not any(n in q[2][:3] for n in names if n in seen) and any(n in seen for n in names):
            lo = max(0, i - a.context)
            for j in range(lo, min(len(orig), len(port), i + a.context)):
                print('%s %6d  tick %08x %08x  %-24s %s' % ('>' if j == i else ' ', j, orig[j][0], port[j][0], orig[j][2],
                                                       ' < '.join(port[j][2][:4])))
            return 1
    print('the logs agree for all %d calls they share' % min(len(orig), len(port)))
    return 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
