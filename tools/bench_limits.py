#!/usr/bin/env python3
"""The time a turn takes, as the limits rise (docs/limits-plan.md).

    build/venv/bin/python tools/bench_limits.py --game PATH/TO/COLONIZE [NAME...]

Each configuration starts the seeded computer-only demo, raises a limit through the rules tests'
Game (tests/rules/game.py: the port's own test calls), fills the game to it, and times the next
five turns. Measure before raising a limit: the original's code answers many questions by a scan
of a whole table, which costs nothing at 300 units and most of a turn at thousands.

    classic       the original's game
    units1000     about 1,000 units, a few to a square
    units3000     about 3,000
    colonies300   300 colonies of one nation
    map228        a new world of 228 x 228
"""
import argparse
import os
import sys
import time

os.environ['OPENCOL_INDEX_CHECK'] = '0'      # the time of the game, not of the index's check (tests/rules)
os.environ['OPENCOL_PROJECTION_TRAP'] = '0'  # nor of the projections' trap
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'tests', 'rules'))
from game import C, Game                      # noqa: E402
from test_limits import DEMO, found_colonies, free_land  # noqa: E402

TURNS = 5


def units(g, n):
    g.set_limits(units=n + 200, units_per_nation=n)
    squares = free_land(g, 700, apart=1)
    k = 0
    while g.game_record().unit_count < n:
        x, y = squares[k % len(squares)]
        k += 1
        nation = k % 4
        if g.call('create_unit', C.UNIT_COLONISTS, nation, x, y) < 0:
            break
        g.nation_units(nation, g.nation_units(nation) + 1)


CONFIGS = {
    'classic': (None, lambda g: None),
    'units1000': (None, lambda g: units(g, 1000)),
    'units3000': (None, lambda g: units(g, 3000)),
    'colonies300': (None, lambda g: (g.set_limits(colonies=400), found_colonies(g, 300, apart=1))),
    'map228': ((228, 228), lambda g: None),
}


def bench(name):
    size, fill = CONFIGS[name]
    with Game(**DEMO) as g:
        if size:
            g.set_map(*size)
        g.run_to(turn=10, kind=2)
        fill(g)
        start = time.time()
        g.run_to(turn=10 + TURNS, kind=2)
        took = time.time() - start
        return g.game_record().unit_count, g.game_record().colony_count, took / TURNS


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument('--game', default=os.environ.get('COLONIZE_DIR'))
    p.add_argument('names', nargs='*', default=list(CONFIGS))
    a = p.parse_args()
    if not a.game:
        sys.exit('bench_limits: --game DIR (your copy of the game)')
    os.environ['COLONIZE_DIR'] = a.game
    for name in a.names:
        u, c, per_turn = bench(name)
        print('%-12s %5d units %4d colonies  %.3f s a turn' % (name, u, c, per_turn), flush=True)


if __name__ == '__main__':
    main()
