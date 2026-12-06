"""A pioneer plants forest (the rule option pioneers-plant-forest, src/game/units/planting.cpp;
perform_orders_clear in src/game/units/orders.cpp; issue #58).

The original's pioneer clears a forest into its open land and nothing turns it back. At 1 a
pioneer told to plant forest (Orders > Plant Forest: ORDERS_PLOW, marked in the side table
PLANTING) on open land that is not plowed works as long as clearing that forest takes, halved for
a Hardy Pioneer, and the square becomes the forest of its land; a road stays, plowed land is
refused, and the forest can be cleared again into the same land.

Each test puts a pioneer on open land beside a colony of a computer player whose turn is not the
one shown (so no message waits for an answer), and carries out its orders turn by turn.
"""
from game import C, Game

DEMO = dict(seed=0x0101, args='-D -D -C:N')
RULE = b'pioneers-plant-forest'
MAP1_SETTLEMENT, MAP1_ROAD, MAP1_PLOWED = 0x02, 0x08, 0x40
TUNDRA, SWAMP = 0, 7


def game(rule):
    g = Game(**DEMO)
    assert g.lib.port_set_rule(RULE, rule) == 1, 'the rule is in the table'
    view = g.dg.g_game.view_nation
    n = next(n for n in range(4) if n != view)
    assert g.run_to(turn=20, kind=2, nation=n)
    return g, n


def open_square(g, n):
    """a square of open land, not plowed, without a settlement or a unit, beside one of n's
    colonies"""
    for i in range(g.game_record().colony_count):
        col = g.colony(i)
        if col.nation != n:
            continue
        for dy in range(-2, 3):
            for dx in range(-2, 3):
                x, y = col.x + dx, col.y + dy
                if TUNDRA <= g.call('terrain_at', x, y) <= SWAMP \
                        and not g.call('feature_get', x, y) & (MAP1_SETTLEMENT | MAP1_PLOWED | 1):
                    return x, y
    raise AssertionError('open land beside a colony')


def pioneer(g, n, x, y, expert=False, planting=True):
    u = g.call('create_unit', C.UNIT_PIONEERS, n, x, y)
    assert u >= 0
    if expert:
        g.unit(u).spec = C.JOB_PIONEER
    g.unit(u).orders = C.ORDERS_PLOW
    g.unit(u).counter = 0
    g.call('unit_planting_set', u, 1 if planting else 0)
    return u


def work(g, u, most=20):
    """the unit's orders carried out a turn at a time until they end: the turns taken"""
    for k in range(1, most + 1):
        g.call('perform_orders_clear', u)
        if g.unit(u).orders == C.ORDERS_NONE:
            return k
    raise AssertionError('the orders end')


def clearing_turns(g, forest, expert=False):
    t = g.dg.g_terrain_rows[forest].work_turns + 2
    return t >> 1 if expert else t


def test_the_original_plows_open_land_whatever_the_mark():
    g, n = game(0)
    with g:
        x, y = open_square(g, n)
        land = g.call('terrain_at', x, y)
        u = pioneer(g, n, x, y)
        assert g.call('unit_planting', u) == 0, 'no planting with the option at 0'
        work(g, u)
        assert g.call('terrain_at', x, y) == land
        assert g.call('feature_get', x, y) & MAP1_PLOWED, 'plowed, as in the original'


def test_the_option_plants_the_forest_of_its_land():
    g, n = game(1)
    with g:
        x, y = open_square(g, n)
        land = g.call('terrain_at', x, y)
        g.call('feature_set', x, y, MAP1_ROAD, 1)
        u = pioneer(g, n, x, y)
        assert work(g, u) == clearing_turns(g, land + 8), 'as long as clearing that forest'
        assert g.call('terrain_at', x, y) == land + 8, 'the forest of its land'
        assert g.call('feature_get', x, y) & MAP1_ROAD, 'the road stays'
        assert not g.call('feature_get', x, y) & MAP1_PLOWED
        assert g.call('unit_planting', u) == 0, 'the mark ends with the orders'


def test_a_hardy_pioneer_plants_in_half_the_time():
    g, n = game(1)
    with g:
        x, y = open_square(g, n)
        land = g.call('terrain_at', x, y)
        u = pioneer(g, n, x, y, expert=True)
        assert work(g, u) == clearing_turns(g, land + 8, expert=True)
        assert g.call('terrain_at', x, y) == land + 8


def test_plowed_land_is_refused():
    g, n = game(1)
    with g:
        x, y = open_square(g, n)
        land = g.call('terrain_at', x, y)
        g.call('feature_set', x, y, MAP1_PLOWED, 1)
        u = pioneer(g, n, x, y)
        g.call('perform_orders_clear', u)
        assert g.unit(u).orders == C.ORDERS_NONE and g.unit(u).counter == 0, 'refused at once'
        assert g.call('terrain_at', x, y) == land


def test_a_planted_forest_clears_into_its_land_again():
    g, n = game(1)
    with g:
        x, y = open_square(g, n)
        land = g.call('terrain_at', x, y)
        work(g, pioneer(g, n, x, y))
        work(g, pioneer(g, n, x, y, planting=False))
        assert g.call('terrain_at', x, y) == land, 'cleared, the original\'s order'


def test_without_the_mark_the_option_plows_as_the_original():
    g, n = game(1)
    with g:
        x, y = open_square(g, n)
        land = g.call('terrain_at', x, y)
        work(g, pioneer(g, n, x, y, planting=False))
        assert g.call('terrain_at', x, y) == land
        assert g.call('feature_get', x, y) & MAP1_PLOWED
