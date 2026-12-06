"""A computer player's ship loading goods in its colony (the rule option ai-loads-what-it-plans,
src/port/rules.h; load_goods in src/game/ai/foreign.cpp).

The original plans how much of the good to take -- the horses past 25 short of the warehouse,
the tools and muskets past 100, the food past 10 -- and then takes up to 100 whatever it planned,
a 1994 bug (the line that takes the colony's stock again). At 1 the ship takes what it planned.

Each test takes the seeded demo's first European colony (every nation is the computer's), leaves
one good in its store, puts a new merchantman on its square, and lets the computer move it
(plan_move): the ship unloads, then loads, one hold at a time. What is aboard after it is
counted, and what the colony keeps.
"""
from game import C, Game

DEMO = dict(seed=0x0101, args='-D -D -C:N')
RULE = b'ai-loads-what-it-plans'


def load(rule, good, stock=150):
    """what a computer player's merchantman takes of good from a colony with stock of it and
    nothing else: (the hold's amount, what the colony keeps)"""
    with Game(**DEMO) as g:
        assert g.lib.port_set_rule(RULE, rule) == 1, 'the rule is in the table'
        assert g.run_to(turn=40, kind=2)
        i = next(i for i in range(g.game_record().colony_count) if g.colony(i).nation < 4)
        col = g.colony(i)
        assert g.nation_text(col.nation).control != C.CONTROL_HUMAN, 'a computer player\'s colony'
        u = g.call('create_unit', C.UNIT_MERCHANTMAN, col.nation, col.x, col.y)
        for k in range(16):
            col.stock[k] = 0
        col.stock[good] = stock
        col.changed = -1                        # the colony lets its tools and muskets go
        g.call('plan_move', u)
        aboard = sum(g.call('get_cargo_amount', u, k) for k in range(g.unit(u).cargo_count)
                     if g.call('get_cargo', u, k) == good)
        return aboard, g.colony(i).stock[good]


def test_the_original_takes_100_horses_whatever_it_planned():
    assert load(0, C.GOODS_HORSES) == (100, 50)


def test_the_option_takes_the_horses_it_planned():
    """25 short of the warehouse's 100 stay: 150 - 75"""
    assert load(1, C.GOODS_HORSES) == (75, 75)


def test_the_original_takes_100_muskets_whatever_it_planned():
    assert load(0, C.GOODS_MUSKETS) == (100, 50)


def test_the_option_leaves_the_colony_100_muskets():
    assert load(1, C.GOODS_MUSKETS) == (50, 100)


def test_a_good_it_does_not_hold_back_loads_alike():
    """ore is not held back: the plan and the original's line agree, a hold of 100 and one of 80"""
    assert load(0, C.GOODS_ORE, 180) == load(1, C.GOODS_ORE, 180) == (180, 0)


def test_a_game_with_the_option_plays_on():
    with Game(**DEMO) as g:
        assert g.lib.port_set_rule(RULE, 1) == 1
        assert g.run_to(turn=80, kind=2), 'the computer players play 80 turns by it'
        for u in range(g.game_record().unit_count):
            unit = g.unit(u)
            assert all(unit.hold.amount[k] <= 100 for k in range(unit.cargo_count)), 'a hold holds 100 at most'
