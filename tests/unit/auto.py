#!/usr/bin/env python3
"""The per-function differential, for every function it can call: the original against the port.

    build/venv/bin/python tests/unit/auto.py [--all] [NAME...]      the functions in tests/unit/auto.txt
    build/venv/bin/python tests/unit/auto.py --shard K/N            the Kth of N slices of them (the gate
                                                                    runs N at once)
    build/venv/bin/python tests/unit/auto.py --find                 try every candidate, write auto.txt
    build/venv/bin/python tests/unit/auto.py --json NAME...         and each verdict, as JSON (the gate's)
    build/venv/bin/python tests/unit/auto.py --impact DIR [NAME...] each alone, a profile each (the gate's
                                                                    --impact-map)

tests/unit/diff.py compares a function's original machine code (in the emulator, over the flat
link) with the port's, on recorded states, for argument ranges written by hand. This does the
same for every function whose parameters are all integers (at most four), with the arguments
chosen by the parameters' names: a unit, a colony, a nation, a goods number, a map x and y, a
tribe, a building or a job each take their own range over the state; anything else takes a few
small values and -1. A function is a candidate when both sides can run it here:
  - the original returns without a DOS or BIOS interrupt and within its instruction limit;
  - the port returns within the time limit, without failing.
--find runs every candidate alone, in a subprocess of its own, and writes the ones that run to
tests/unit/auto.txt with their verdict; then the plain run (the gate's) checks those, in one
process. A function that differs is a finding: fix the port, or say why in auto.txt.

Compared, as diff.py does: the return value, the data segment (DS:0000-a8af) and the map planes.

Map coordinates go to the playable edges (row and column 1 and the last but one; the border
outside them is never land): there a function reads the tiles beyond, off the map, where the
original's far pointer offset wraps inside the plane's segment, and so does the port's
(far_ptr's + - []).
"""
import itertools
import json
import os
import re
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(os.path.dirname(HERE))
sys.path.insert(0, HERE)
sys.path.insert(0, os.path.join(ROOT, 'tests', 'oracle'))
LIST = os.path.join(HERE, 'auto.txt')
STATES = [('selftest_a', (200, 500)), ('decl_d', (0, 60)), ('human_d', (40,))]   # each with colonies
HOLDRAND, FLAT_HOLDRAND = 0x28ee, 0xaa2c    # rand()'s state: the game's, and the flat link's run-time's
CUR_COLONY_REC, CUR_COLONY_IDX, COLONIES = 0x8542, 0x8dc6, 0x5d46
INTS = {'int16_t', 'uint16_t', 'int8_t', 'uint8_t', 'char', 'unsigned char', 'short', 'int', 'unsigned',
        'signed char', 'unsigned short'}
RETS = {'int16_t': 'int', 'uint16_t': 'int', 'int8_t': 'int', 'uint8_t': 'int', 'char': 'int', 'void': 'void',
        'int32_t': 'long', 'uint32_t': 'long'}
MAX_CALLS = 48                          # argument sets per state
LIMIT = int(os.environ.get('AUTO_LIMIT', 2_000_000))     # the original's instructions per call
# what this harness cannot give a function, so that it compares nothing: the flat link is laid out
# otherwise than the game (its run-time's data, its code, its far data segment), and a recorded
# state has the data segment and the map, not the DOS blocks (the icon sheets, the text pool)
KNOWN = {
    'cycle_install': 'it stores a code address, which is the flat link\'s',
    'ff_setup': 'it stores code addresses (the decompressor\'s callbacks), which are the flat link\'s',
    'set_dest': 'it stores a pointer into the far data segment, which the flat link has elsewhere',
    'set_route': 'it stores a pointer into the far data segment, which the flat link has elsewhere',
    'init_terrain_colours': 'it draws from the icon sheets, DOS blocks a state does not hold',
    'popup_country': 'its names are in the text pool, a DOS block a state does not hold',
    # a fix on purpose, not the harness: tests/rules/test_abandoned_ships.py checks it instead
    'delete_colony': 'it differs on purpose: a colony\'s ships put to sea (ships_put_to_sea), the original '
                     'leaving them on the land',
}


def counts(rec):
    import struct
    g = lambda off: struct.unpack_from('<h', rec['dgroup'], off)[0]
    return {'units': max(min(g(0x5380 + 0x1c), 60), 1), 'colonies': max(min(g(0x5380 + 0x1a), 40), 1)}


def values(name, rec):
    """the arguments a parameter takes, by its name"""
    c = counts(rec)
    n = name.lower()
    if n in ('u', 'unit', 'un', 'unit_id', 'uid') or n.startswith('unit'):
        return list(range(0, c['units'], max(c['units'] // 8, 1))) + [-1]
    if n in ('colony', 'col', 'c', 'colony_id') or n.startswith('colony'):
        return list(range(0, c['colonies'], max(c['colonies'] // 6, 1))) + [-1]
    if n in ('nation', 'nat', 'player', 'owner'):
        return [0, 1, 2, 3]
    if n in ('goods', 'g', 'cargo', 'good'):
        return [0, 3, 7, 11, 15]
    if n in ('x', 'x0', 'x1', 'tx', 'mx'):           # the map to its playable edges
        return [1, 2, 20, 41, 55, 56]
    if n in ('y', 'y0', 'y1', 'ty', 'my'):
        return [1, 2, 30, 52, 69, 70]
    if n in ('w', 'h', 'width', 'height', 'size', 'count', 'len'):
        return [1, 2, 5]
    if n in ('tribe', 't'):
        return [0, 3, 7]
    if n in ('building', 'b', 'bld'):
        return [0, 5, 16, 31]
    if n in ('job', 'j', 'spec', 'specialty', 'profession'):
        return [0, 6, 13, 23]
    if n in ('dir', 'd', 'direction'):
        return [0, 3, 7, 8]
    return [0, 1, 2, 5, -1]


def candidates():
    """[(name, return kind, [param names])] from the subsystems' headers (src/game/SUB/SUB.h)"""
    sys.path.insert(0, os.path.join(ROOT, 'tools'))
    import gamesrc
    out = []
    for line in gamesrc.declarations():
        m = re.match(r'\s*([A-Za-z_][\w ]*?)\s*\b([a-z_A-Z]\w*)\((.*)\);', line)
        if not m:
            continue
        ret, name, params = m.group(1).strip(), m.group(2), m.group(3).strip()
        if ret not in RETS:
            continue
        ps = [] if params in ('void', '') else [p.strip() for p in params.split(',')]
        if len(ps) > 4 or any('*' in p or '[' in p or '...' in p for p in ps):
            continue
        names = []
        for p in ps:
            t = p.rsplit(None, 1)
            if len(t) != 2 or t[0].replace('const ', '') not in INTS:
                break
            names.append(t[1])
        else:
            out.append((name, RETS[ret] if ret not in ('uint8_t', 'int8_t', 'char') else ret, names))
    return out


def states():
    """the recorded states; one with no current colony gets colony 0 as the current one, so that
    the colony screen's functions run on a colony, not on DS:0000"""
    import oracle
    import struct
    out = []
    for name, picks in STATES:
        recs = oracle.checkpoints(os.path.join(oracle.BUILD, name))
        for k in picks:
            if k < len(recs):
                rec = dict(recs[k])
                dg = bytearray(rec['dgroup'])
                if struct.unpack_from('<H', dg, CUR_COLONY_REC)[0] == 0:
                    struct.pack_into('<H', dg, CUR_COLONY_REC, COLONIES)
                    struct.pack_into('<h', dg, CUR_COLONY_IDX, 0)
                rec['dgroup'] = bytes(dg)
                out.append((name, k, rec))
    return out


def setup():
    """what every function's check runs on: the port, the emulator, the states, the candidates"""
    import diff
    import emu
    port = diff.Port()
    port.lib.port_configure(0, -1)          # the clock as the emulator has it: no timer, no virtual ticks
    m = emu.Machine()
    m.reset()                               # LIT finds the literals in the data segment as loaded
    port.load(m)
    port.lib.mem_snapshot_initial()
    return port, m, states(), {n: (r, p) for n, r, p in candidates()}


def check(names, verbose=False):
    """{name: verdict} for these functions, in this process"""
    ctx = setup()
    out = {}
    for name in names:
        out[name] = check_one(ctx, name)
        if verbose:
            print('%-28s %s' % (name, out[name]), flush=True)
    return out


def check_one(ctx, name):
    """the function's verdict"""
    import diff
    port, m, sts, cands = ctx
    if name in KNOWN:
        return 'not testable: ' + KNOWN[name]
    ret, params = cands[name]
    conv = 'fastcall' if '@' + name in m.img.publics else 'cdecl' if '_' + name in m.img.publics else None
    if conv is None:
        return 'not in the flat link'
    n = fails = 0
    first = None
    try:
        for sname, k, rec in sts:
            psize = len(rec['planes'][0]) if rec.get('planes') else 0
            sets = list(itertools.product(*[values(p, rec) for p in params]))
            step = max(len(sets) // MAX_CALLS, 1)
            for args in sets[::step]:
                m.reset()
                m.load_state(rec)
                m.uc.mem_write(m.ds * 16 + FLAT_HOLDRAND, rec['dgroup'][HOLDRAND:HOLDRAND + 4])
                port.load(m)
                ax, dx = m.call(name, args, conv, limit=LIMIT)
                if ret in ('uint8_t', 'int8_t', 'char'):    # a byte: AL (AH is what it was)
                    want = ax & 0xff if ret == 'uint8_t' else (ax & 0xff) - (0x100 if ax & 0x80 else 0)
                else:
                    want = diff.original_result(m, ret, ax, dx)
                want_dg, want_pl = bytearray(m.dgroup()), m.planes(psize)
                want_dg[HOLDRAND:HOLDRAND + 4] = bytes(m.uc.mem_read(m.ds * 16 + FLAT_HOLDRAND, 4))
                got = port.call(name, args, ret)
                got_dg, got_pl = port.dgroup(), port.planes(psize)
                d = [i for i in range(len(want_dg)) if want_dg[i] != got_dg[i]]
                pd = [j for j in range(4) if want_pl[j] != got_pl[j]]
                n += 1
                if want != got or d or pd:
                    fails += 1
                    if first is None:
                        first = '%s#%d %s%r: original %r, port %r%s%s' % (
                            sname, k, name, tuple(args), want, got,
                            ('; DS:%04x %02x, the original %02x' % (d[0], got_dg[d[0]], want_dg[d[0]])) if d else '',
                            ('; plane %d' % pd[0]) if pd else '')
    except (RuntimeError, KeyError) as e:
        return 'not testable: %s' % e
    except Exception as e:                  # unicorn's: the original went where the flat link has nothing
        return 'not testable: the emulator stopped (%s)' % e
    return 'agrees (%d calls)' % n if not fails else 'DIFFERS in %d of %d: %s' % (fails, n, first)


def find():
    """every candidate alone, in a subprocess: auto.txt"""
    res = {}
    cands = candidates()
    for i, (name, _, _) in enumerate(cands):
        try:
            r = subprocess.run([sys.executable, __file__, '--one', name], capture_output=True, text=True, timeout=60)
            line = (r.stdout.strip().split('\n') or [''])[-1]
            res[name] = json.loads(line)[name] if r.returncode == 0 and line.startswith('{') else \
                'not testable: the port %s' % ('crashed (a null pointer this state has, the game never)'
                                               if r.returncode in (-11, 139) else 'failed' if r.returncode
                                               else 'printed nothing')
        except subprocess.TimeoutExpired:
            res[name] = 'not testable: the port did not return in 60 s'
        print('%4d/%d %-28s %s' % (i + 1, len(cands), name, res[name]), flush=True)
    with open(LIST, 'w') as f:
        f.write('# tests/unit/auto.py --find: each candidate function and its verdict. The plain run\n'
                '# checks the ones that ran (agrees / DIFFERS); "not testable" ones are skipped.\n')
        for name in sorted(res):
            f.write('%s\t%s\n' % (name, res[name]))
    return res


def main(argv):
    if '--one' in argv:
        name = argv[argv.index('--one') + 1]
        print(json.dumps(check([name])))
        return 0
    if '--find' in argv:
        res = find()
        print('%d candidates: %d agree, %d differ, %d not testable' % (
            len(res), sum(v.startswith('agrees') for v in res.values()),
            sum(v.startswith('DIFFERS') for v in res.values()), sum(v.startswith('not') for v in res.values())))
        return 0
    only = [a for i, a in enumerate(argv) if not a.startswith('-') and (i == 0 or argv[i - 1] not in ('--shard', '--impact'))]
    names = only or listed()
    if '--shard' in argv:                       # every Nth, from the Kth: slices the gate runs at once
        k, n = (int(x) for x in argv[argv.index('--shard') + 1].split('/'))
        names = names[k - 1::n]
    if '--impact' in argv:
        return impact(names, argv[argv.index('--impact') + 1])
    res = check(names, verbose='-v' in argv)
    bad = [n for n, v in res.items() if not v.startswith('agrees')]
    for n in bad:
        print('%-28s %s' % (n, res[n]))
    if '--json' in argv:                        # each function's verdict, for tools/gate.py
        print('json| ' + json.dumps(res))
    print('%d function(s) checked, %d differ' % (len(res), len(bad)))
    return 1 if bad else 0


def listed():
    """the functions auto.txt says run here (agrees or DIFFERS): the plain run's"""
    return [l.split('\t')[0] for l in open(LIST) if l.strip() and not l.startswith('#')
            and not l.split('\t')[1].startswith('not')]


def impact(names, out):
    """each function's check alone, on a library built with clang's profiling (LOCKSTEP_LIB,
    LLVM_PROFILE_FILE=OUT/%p.profraw; tools/gate.py --impact-map): a child forked after the setup
    per function, whose profile, written as it ends, is renamed OUT/NAME.profraw. The runtime names
    the file by the parent's process id, so the children run one after another"""
    ctx = setup()
    mine = os.path.join(out, '%d.profraw' % os.getpid())
    for name in names:
        sys.stdout.flush()
        pid = os.fork()
        if pid == 0:
            check_one(ctx, name)
            sys.exit(0)                         # the profile is written at exit
        _, status = os.waitpid(pid, 0)
        if status == 0 and os.path.exists(mine):
            os.replace(mine, os.path.join(out, name + '.profraw'))
        elif os.path.exists(mine):
            os.remove(mine)
    os._exit(0)                                 # not the parent's own profile


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
