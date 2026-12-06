#!/usr/bin/env python3
"""Golden hashes of games past the original's limits: the port's state, turn by turn.

    build/venv/bin/python tests/golden/raised.py check --game DIR [NAME...]
    build/venv/bin/python tests/golden/raised.py write --game DIR [NAME...]

The lockstep and tests/golden prove the original's game. A game past its limits (more units,
colonies, villages, routes, a bigger map: docs/limits-plan.md) has no original to compare with:
its rules tests (tests/rules/test_limits.py) assert what must hold in it, and these hashes keep
the rest from changing unnoticed. Each scenario is the seeded demo, raised through the rules
tests' Game (the limits, a map's size, then units, colonies or routes filled in), hashed at
chosen turns -- the data segment as tests/golden hashes it, the far data segment, the map's
planes in the original's memory, and the game's state in the port's own memory
(port_native_state) -- and its saved game at the end. `check` names the first turn that
differs; `write` makes tests/golden/raised/hashes.json, after a change that alters these games on
purpose (say why in the commit). The gate checks them on the clang build and, with --gcc, on
the GCC build: the same game, whichever compiler.
"""
import ctypes
import hashlib
import json
import os
import struct
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(os.path.dirname(HERE))
os.environ['OPENCOL_CLASSIC_CHECK'] = '0'    # these games take the raised paths on purpose
sys.path.insert(0, HERE)
sys.path.insert(0, os.path.join(ROOT, 'tests', 'rules'))
import golden                                # noqa: E402
import ocf                                   # noqa: E402  (golden put tools/ on the path)
import oracle                                # noqa: E402  (and tests/oracle)
from game import C, Game                     # noqa: E402
from test_limits import DEMO, found_colonies, free_land, make_routes  # noqa: E402

FILE = os.path.join(HERE, 'raised', 'hashes.json')  # not beside the recordings' (golden.py lists *.json)


def spread_units(g, n):
    """n units, colonists of the four nations a few to a free land square"""
    g.set_limits(units=n + 200, units_per_nation=n)
    squares = free_land(g, 700, apart=1)
    k = 0
    while g.game_record().unit_count < n:
        x, y = squares[k % len(squares)]
        k += 1
        if g.call('create_unit', C.UNIT_COLONISTS, k % 4, x, y) < 0:
            break
        g.nation_units(k % 4, g.nation_units(k % 4) + 1)


def colonies_and_routes(g):
    g.set_limits(colonies=200, routes=40)
    found_colonies(g, 150, apart=1)
    make_routes(g, 20)


# name: (the map's size, or None for the original's; the turn the setup runs at, or None; the
# setup; the turns hashed)
SCENARIOS = {
    'units1500': (None, 10, lambda g: spread_units(g, 1500), [11, 12, 13, 14, 15]),
    'colonies150': (None, 10, colonies_and_routes, [11, 12, 13, 14, 15]),
    'world120x150': ((120, 150), None, lambda g: g.set_limits(settlements=300), [1, 5, 10, 15, 20]),
    'world228': ((228, 228), None, None, [1, 10, 20, 30]),
}


def state_hash(g):
    """the port's state at a checkpoint, as tests/golden hashes the original's, and the native"""
    mem_at = ctypes.addressof(g.mem)

    def read(lin, n):
        return ctypes.string_at(mem_at + lin, n)
    ds = g._ds.value
    dg = golden.masked_dgroup(read, ds)
    h = hashlib.sha256(dg)
    mb = struct.unpack_from('<H', dg, oracle.MAP_BYTES)[0]
    for p in range(4):                       # the planes in the original's memory (a bigger
        off, seg = struct.unpack_from('<HH', dg, 0x15c + 4 * p)    # map's are native: below)
        if seg < 0xfff0:
            h.update(read(seg * 16 + off, mb))
    h.update(read((ds - 0x1b5a + 0x1b22) * 16, oracle.FAR_SIZE))
    g.lib.port_native_state.restype = ctypes.c_uint64
    h.update(struct.pack('<Q', g.lib.port_native_state()))
    return h.hexdigest()[:16]


def run(name, to=None):
    """the scenario's hashes: {turn: hash}, and its saved game's; with `to`, the game played on to
    that turn after (tools/soak.py)"""
    size, at, setup, turns = SCENARIOS[name]
    seen = {}
    with Game(**DEMO) as g:
        if size:
            assert g.set_map(*size)
        if setup and at is None:
            setup(g)
        if at is not None:
            assert g.run_to(turn=at, kind=2), 'the game ended before turn %d' % at
            setup(g)
        for t in turns:
            assert g.run_to(turn=t, kind=2), 'the game ended before turn %d' % t
            seen[str(t)] = state_hash(g)
        if to:
            assert g.run_to(turn=to, kind=2), 'the game ended before turn %d' % to
        assert g.call('save_game', 'COLONY07.SAV') == 0     # written as the .SVX; hashed as the .SAV
        svx = open(os.path.join(g.write, 'COLONY07.SVX'), 'rb').read()  # it holds (tools/ocf.py)
        save = hashlib.sha256(ocf.to_sav(svx)).hexdigest()[:16]
    return dict(turns=seen, save=save)


def run_child(name):
    """in a process of its own: the port is one per process, and a raised limit stays raised"""
    r = subprocess.run([sys.executable, os.path.abspath(__file__), '--one', name], capture_output=True,
                       text=True, timeout=1800)
    if r.returncode != 0:
        return None, (r.stderr.strip().splitlines() or ['exit %d' % r.returncode])[-1]
    return json.loads(r.stdout.strip().splitlines()[-1]), None


def main(argv):
    if '--one' in argv:
        to = int(argv[argv.index('--to') + 1]) if '--to' in argv else None
        print(json.dumps(run(argv[argv.index('--one') + 1], to)))
        return 0
    import argparse
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument('mode', choices=('check', 'write'))
    p.add_argument('--game', default=os.environ.get('COLONIZE_DIR'))
    p.add_argument('names', nargs='*')
    a = p.parse_args(argv)
    if not a.game:
        sys.exit('raised: --game DIR (your copy of the game)')
    os.environ['COLONIZE_DIR'] = a.game
    names = a.names or list(SCENARIOS)
    want = json.load(open(FILE)) if os.path.exists(FILE) else {}
    bad = []
    for name in names:
        got, err = run_child(name)
        if err:
            print('%-14s FAILED  %s' % (name, err), flush=True)
            bad.append(name)
            continue
        if a.mode == 'write':
            want[name] = got
            print('%-14s written: %d turns and its save' % (name, len(got['turns'])), flush=True)
            continue
        w = want.get(name)
        if w is None:
            print('%-14s FAILED  no hashes in tests/golden/raised/hashes.json (write them)' % name, flush=True)
            bad.append(name)
            continue
        diff = [t for t in w['turns'] if got['turns'].get(t) != w['turns'][t]]
        if diff:
            print('%-14s FAILED  DIFFERS at turn %s' % (name, diff[0]), flush=True)
            bad.append(name)
        elif got['save'] != w['save']:
            print('%-14s FAILED  its saved game DIFFERS' % name, flush=True)
            bad.append(name)
        else:
            print('%-14s identical at %d turns and its saved game' % (name, len(w['turns'])), flush=True)
    if a.mode == 'write':
        with open(FILE, 'w') as f:
            json.dump(want, f, indent=1, sort_keys=True)
            f.write('\n')
    print('raised: ok' if not bad else 'raised: FAILED (%s)' % ', '.join(bad))
    return 1 if bad else 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
