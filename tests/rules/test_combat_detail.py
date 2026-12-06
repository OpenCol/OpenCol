"""The full combat analysis (src/port/combat_detail.h): the steps noted for each side end at the
strength the game fights with, and noting them changes nothing of the game.

The steps are noted as get_combat, get_defense and combat_fight's modifiers apply them;
combat_note_total is the last one's strength. A computer player's estimate (combat_fight with
real 0) returns attack * 8 / (defence + 1) from the very strengths, so it checks both sides.
"""
import ctypes
import os
import re

from game import C, Game, ROOT
from test_combat import DEMO, land_unit
from test_projection import made, neighbours


# the steps' kinds (enum CombatNote, combat_detail.h), by name
NOTE = {m.group(1): k for k, m in enumerate(re.finditer(
    r'^\s+(NOTE_\w+)[,\s]', open(os.path.join(ROOT, 'src', 'port', 'combat_detail.h')).read(), re.M))}


def total(g, side):
    f = g.lib.combat_note_total
    f.restype, f.argtypes = ctypes.c_int, [ctypes.c_int]
    return f(side)


def steps(g, side):
    """(note, before, after) of each of side's steps"""
    f = g.lib.combat_note_steps
    f.restype, f.argtypes = ctypes.c_int, [ctypes.c_int, ctypes.POINTER(ctypes.c_int), ctypes.c_int]
    buf = (ctypes.c_int * 96)()
    n = f(side, buf, 32)
    return [tuple(buf[3 * k:3 * k + 3]) for k in range(n)]


def test_a_veteran_soldiers_steps_end_at_his_strength():
    with Game(**DEMO) as g:
        g.run_to(turn=10, kind=2)
        i = land_unit(g)
        u = g.unit(i)
        u.type, u.spec = C.UNIT_SOLDIERS, C.JOB_SOLDIER
        r = g.call('get_combat', i, 1)
        assert total(g, 0) == r, 'the steps end at get_combat\'s strength'
        assert [s[0] for s in steps(g, 0)] == [NOTE['NOTE_VETERAN']]
        u.type, u.spec = C.UNIT_ARTILLERY, C.JOB_COLONIST
        u.flags2 = u.flags2 | 0x80                  # damaged
        r = g.call('get_combat', i, 1)
        assert total(g, 0) == r and [s[0] for s in steps(g, 0)] == [NOTE['NOTE_DAMAGED']], \
            'a new strength empties the side\'s steps: damaged artillery\'s one'


def test_a_fortified_defenders_steps_end_at_his_defence():
    with Game(**DEMO) as g:
        g.run_to(turn=10, kind=2)
        x, y = neighbours(g)
        attacker = made(g, C.UNIT_BRAVES, 4, x + 1, y)
        for orders in (C.ORDERS_NONE, C.ORDERS_FORTIFIED):
            d = made(g, C.UNIT_SOLDIERS, 0, x, y)
            g.unit(d).spec = C.JOB_SOLDIER
            g.unit(d).orders = orders
            g.dg.g_combat_flags[1] = 0
            r = g.call('get_defense', d, attacker)
            assert total(g, 1) == r, 'orders %d: the steps end at get_defense\'s strength' % orders
            if orders == C.ORDERS_FORTIFIED:
                assert steps(g, 1)[-1][0] == NOTE['NOTE_FORTIFIED']


def test_an_estimates_steps_end_at_the_strengths_it_weighs():
    """soldiers, veteran or not, attack braves and colonists of another nation, fortified or not:
    the estimate is the noted totals' ratio, and the estimates are the same with the full
    analysis shown and not"""
    with Game(**DEMO) as g:
        g.run_to(turn=10, kind=2)
        x, y = neighbours(g)
        a = made(g, C.UNIT_SOLDIERS, 0, x, y)
        seen = []
        for kind, nation in ((C.UNIT_BRAVES, 4), (C.UNIT_COLONISTS, 1), (C.UNIT_SOLDIERS, 2)):
            d = made(g, kind, nation, x + 1, y)
            for spec in (C.JOB_COLONIST, C.JOB_SOLDIER):
                for orders in (C.ORDERS_NONE, C.ORDERS_FORTIFIED):
                    g.unit(a).spec = spec
                    g.unit(d).orders = orders
                    for shown in (0, 1):
                        g.lib.combat_detail_show(shown)
                        g.unit(a).moves_used = 0
                        est = g.call('combat_fight', a, x + 1, y, 0, 0)
                        attack, defence = total(g, 0), total(g, 1)
                        assert est == ctypes.c_int16(attack * 8).value // (defence + 1), \
                            'type %d, spec %d, orders %d: the estimate weighs the noted strengths' % (
                                kind, spec, orders)
                        seen.append((kind, spec, orders, shown, est))
            g.call('delete_unit', d)
        for k in range(0, len(seen), 2):
            assert seen[k][4] == seen[k + 1][4], 'the switch changes no estimate'
