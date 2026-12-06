"""Combat strength (get_combat, combat/defense.cpp), as the original computes it.

Each test takes a unit of a seeded game, makes it the unit the rule is about, and checks the
strength the game computes. They hold the 1994 rules; a rule option that changes one adds its
own test beside the original's.
"""
from game import C, Game

DEMO = dict(seed=0x0101, args='-D -D -C:N')     # the debug demo: four computer players


def land_unit(g):
    """a land unit of the first European nation, to make into what a test needs"""
    for i in range(g.game_record().unit_count):
        u = g.unit(i)
        if not C.UNIT_SHIP_FIRST <= u.type <= C.UNIT_SHIP_LAST and u.x < 0xec:
            return i
    raise AssertionError('no land unit on the map')


def ship(g):
    for i in range(g.game_record().unit_count):
        if C.UNIT_SHIP_FIRST <= g.unit(i).type <= C.UNIT_SHIP_LAST:
            return i
    raise AssertionError('no ship')


def test_soldier_attacks_at_eight_times_his_attack():
    with Game(**DEMO) as g:
        g.run_to(turn=10, kind=2)
        i = land_unit(g)
        u = g.unit(i)
        u.type, u.spec = C.UNIT_SOLDIERS, C.JOB_COLONIST
        attack = g.dg.g_unit_types[C.UNIT_SOLDIERS].attack
        assert g.call('get_combat', i, 1) == attack * 8, 'a soldier: his attack, times 8'


def test_veteran_soldier_attacks_half_again():
    with Game(**DEMO) as g:
        g.run_to(turn=10, kind=2)
        i = land_unit(g)
        u = g.unit(i)
        for t in (C.UNIT_SOLDIERS, C.UNIT_DRAGOONS):
            u.type, u.spec = t, C.JOB_SOLDIER
            r = g.dg.g_unit_types[t].attack * 8
            assert g.call('get_combat', i, 1) == r + (r >> 1), 'a veteran (JOB_SOLDIER): +50%%, type %d' % t
            assert g.dg.g_combat_flags[0] & 2, 'the veteran bonus is flagged for the combat analysis'


def test_damaged_artillery_loses_two():
    with Game(**DEMO) as g:
        g.run_to(turn=10, kind=2)
        i = land_unit(g)
        u = g.unit(i)
        u.type = C.UNIT_ARTILLERY
        attack = g.dg.g_unit_types[C.UNIT_ARTILLERY].attack
        u.flags2 = u.flags2 & 0x7f
        assert g.call('get_combat', i, 1) == attack * 8
        u.flags2 = u.flags2 | 0x80                  # damaged
        assert g.call('get_combat', i, 1) == (attack - 2) * 8, 'damaged artillery: attack - 2'


def test_a_ship_loses_one_per_cargo_slot_used():
    with Game(**DEMO) as g:
        g.run_to(turn=10, kind=2)
        i = ship(g)
        s = g.unit(i)
        defence = g.dg.g_unit_types[s.type].defence
        for n in (0, 1, 3):
            s.cargo_count = n
            assert g.call('get_combat', i, 0) == defence * 8 - n, '%d cargo slots used' % n
