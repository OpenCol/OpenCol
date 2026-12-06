"""Hammers and bells past what they paid for (the rule option hammers-and-bells-carry-over,
src/port/rules.h; new_turn_colony in src/game/colony/colony.cpp, add_liberty in
src/game/politics/congress.cpp).

The original sets a colony's hammers to 0 when its build is finished, and a nation's bells to 0
when a Founding Father joins: what the turn made past the cost is thrown away. At 1 that surplus
waits for the next build or father, at most what the turn made (hammers kept while the colony
waited for tools, or bells past the cost before the turn, are not banked). A warehouse's
overflow is lost alike at both.

The hammer tests take a colony of the seeded demo that makes hammers, give it tools, and set its
hammers so that the turn finishes the build with 4 to spare; the bell tests set a nation 19
bells short of its next father and add 60.
"""
import ctypes

from game import C, Game

DEMO = dict(seed=0x0101, args='-D -D -C:N')
RULE = b'hammers-and-bells-carry-over'


def game(rule):
    g = Game(**DEMO)
    assert g.lib.port_set_rule(RULE, rule) == 1, 'the rule is in the table'
    return g


def with_null(g, name, arg):
    """the game's name(arg, NULL), which Game.call cannot pass: an int16 from an int16"""
    g.lib.port_memory_changed()
    fn = getattr(g.lib, name)
    fn.argtypes, fn.restype = [ctypes.c_int16, ctypes.c_void_p], ctypes.c_int16
    r = fn(arg, None)
    g.lib.port_memory_sync()
    return r


def building_colony(g):
    """a European colony building something and making hammers: (its index, the item's cost, the
    hammers it makes a turn)"""
    assert g.run_to(turn=40, kind=2)
    for i in range(g.game_record().colony_count):
        col = g.colony(i)
        if col.nation >= 4 or col.item < 0:
            continue
        g.call('set_colony', i)
        g.call('compute_colony_parameters')
        made = with_null(g, 'net_cargo_change', C.PROD_HAMMERS)
        cost = with_null(g, 'get_production_cost', col.item)
        if made >= 5 and cost > 0:
            col.stock[C.GOODS_TOOLS] = 200
            return i, cost, made
    raise AssertionError('the demo has a colony that builds and makes 5 hammers a turn')


def finish(rule, spare):
    """the hammers a colony keeps after the turn that finishes its build with spare past the cost
    (spare past the turn's own: what it had before the turn was already the cost and more)"""
    with game(rule) as g:
        i, cost, made = building_colony(g)
        g.colony(i).hammers = cost - made + spare
        item = g.colony(i).item
        g.call('new_turn_colony', i)
        col = g.colony(i)
        assert col.hammers < cost or col.item != item, 'the build was finished'
        return col.hammers, made


def test_the_original_throws_the_spare_hammers_away():
    assert finish(0, 4)[0] == 0


def test_the_option_keeps_the_spare_hammers():
    assert finish(1, 4)[0] == 4


def test_the_option_keeps_no_more_than_the_turn_made():
    """hammers stored past the cost (waiting for tools, say) are not banked for the next build"""
    kept, made = finish(1, 500)
    assert kept == made


def liberty(rule, short=19, rung=60):
    """a nation short of its next father by short gets rung bells: (its bells after, its fathers
    before, after)"""
    with game(rule) as g:
        assert g.run_to(turn=40, kind=2)
        n = 0
        g.call('set_europe', n)
        if g.nation_record(n).next_father < 0:
            g.call('choose_freedom', n)
        assert g.nation_record(n).next_father >= 0, 'a father is chosen'
        level = g.call('freedom_level', n)
        g.nation_record(n).bells = level - short
        before = g.nation_record(n).fathers
        g.call('add_liberty', n, rung)
        rec = g.nation_record(n)
        return rec.bells, before, rec.fathers


def test_the_original_throws_the_spare_bells_away():
    bells, before, after = liberty(0)
    assert after == before + 1 and bells == 0


def test_the_option_keeps_the_spare_bells():
    bells, before, after = liberty(1)
    assert after == before + 1 and bells == 41


def test_short_of_the_father_the_bells_add_up_alike():
    assert liberty(0, short=80)[0] == liberty(1, short=80)[0]


def test_a_game_with_the_option_plays_on():
    with game(1) as g:
        assert g.run_to(turn=120, kind=2), 'the computer players play 120 turns by it'
        for i in range(g.game_record().colony_count):
            assert g.colony(i).hammers >= 0
