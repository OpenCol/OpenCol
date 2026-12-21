"""The rule option traderoute-unload-cap (attempt_cargo_to_colony in
src/game/colony/colony_screen.cpp, the unload loop of perform_orders_route;
issue #21): the original's route unloads everything into the colony and
what is past the warehouse spoils at the end of the turn; at 1 it unloads only what
fits and the rest stays aboard; food is not capped.
"""
from game import C, Game

DEMO = dict(seed=0x0101, args='-D -D -C:N')
RULE = b'traderoute-unload-cap'
FURS, FOOD = C.GOODS_FURS, C.GOODS_FOOD


def game(rule):
    g = Game(**DEMO)
    assert g.lib.port_set_rule(RULE, rule) == 1, 'the rule is in the table'
    assert g.run_to(turn=20, kind=2)
    return g


def holds(g, u):
    return sorted((g.call('get_cargo', u, s), g.call('get_cargo_amount', u, s))
                  for s in range(g.unit(u).cargo_count))


def setup(g, load=(), unload=()):
    """a human's caravel at a two-stop sea route: stop 0 is its colony (the given
    unload and load goods, at most two each), stop 1 is Europe (colony 999)"""
    i = next((i for i in range(g.game_record().colony_count) if g.colony(i).nation < 4), None)
    assert i is not None, 'the demo has a European colony'
    col = g.colony(i)
    n = col.nation
    g.nation_text(n).control = C.CONTROL_HUMAN
    u = g.call('create_unit', C.UNIT_CARAVEL, n, col.x, col.y)
    assert u >= 0
    assert g.call('in_port', u, i) == 1
    r = g.route(0)
    r.name[0] = ord('R')
    r.name[1] = 0
    r.sea, r.count = 1, 2
    r.stops[0].colony = i
    r.stops[1].colony = 999
    for s in (r.stops[0], r.stops[1]):
        for k in range(8):
            s.rest[k] = 0
    r.stops[0].rest[0] = len(unload) | len(load) << 4
    for k, good in enumerate(unload):
        r.stops[0].rest[4 + k // 2] |= good << (4 * (k % 2))
    for k, good in enumerate(load):
        r.stops[0].rest[1 + k // 2] |= good << (4 * (k % 2))
    g.game_record().trade_route_count = 1
    g.unit(u).orders = C.ORDERS_TRADE_ROUTE
    g.call('set_unit_route', u, 0)
    g.call('set_unit_dest', u, 0)
    return u, i


def test_the_original_unloads_past_the_warehouse():
    g = game(0)
    with g:
        u, i = setup(g, unload=(FURS,))
        g.colony(i).warehouses = 0
        g.colony(i).stock[FURS] = 95
        g.call('stow_cargo', u, FURS, 100)
        g.call('perform_orders_route', u, 0)
        assert g.colony(i).stock[FURS] == 195, 'everything unloaded, past the warehouse'
        assert holds(g, u) == [], 'the hold is empty (%s)' % holds(g, u)
        assert g.call('get_unit_dest', u) == 1, 'on to the next stop'


def test_the_option_unloads_only_what_fits():
    g = game(1)
    with g:
        u, i = setup(g, unload=(FURS,))
        g.colony(i).warehouses = 0
        g.colony(i).stock[FURS] = 95
        g.call('stow_cargo', u, FURS, 100)
        g.call('perform_orders_route', u, 0)
        assert g.colony(i).stock[FURS] == 100, 'only what fits unloaded'
        assert holds(g, u) == [(FURS, 95)], 'the rest stays aboard (%s)' % holds(g, u)
        assert g.call('get_unit_dest', u) == 1, 'on to the next stop'


def test_the_option_keeps_everything_when_the_warehouse_is_full():
    g = game(1)
    with g:
        u, i = setup(g, unload=(FURS,))
        g.colony(i).warehouses = 0
        g.colony(i).stock[FURS] = 100
        g.call('stow_cargo', u, FURS, 40)
        g.call('perform_orders_route', u, 0)
        assert g.colony(i).stock[FURS] == 100, 'nothing unloaded'
        assert holds(g, u) == [(FURS, 40)], 'everything stays aboard (%s)' % holds(g, u)
        assert g.call('get_unit_dest', u) == 1, 'the loop ended'


def test_the_option_does_not_cap_food():
    g = game(1)
    with g:
        u, i = setup(g, unload=(FOOD,))
        g.colony(i).warehouses = 0
        g.colony(i).stock[FOOD] = 95
        g.call('stow_cargo', u, FOOD, 100)
        g.call('perform_orders_route', u, 0)
        assert g.colony(i).stock[FOOD] == 195, 'food is not capped'
        assert holds(g, u) == [], 'the hold is empty (%s)' % holds(g, u)
        assert g.call('get_unit_dest', u) == 1, 'on to the next stop'


def test_the_option_caps_by_the_warehouse_level():
    g = game(1)
    with g:
        u, i = setup(g, unload=(FURS,))
        g.colony(i).warehouses = 1
        g.colony(i).stock[FURS] = 150
        g.call('stow_cargo', u, FURS, 100)
        g.call('perform_orders_route', u, 0)
        assert g.colony(i).stock[FURS] == 200, 'capped at the 200 limit'
        assert holds(g, u) == [(FURS, 50)], 'the rest stays aboard (%s)' % holds(g, u)
        assert g.call('get_unit_dest', u) == 1, 'on to the next stop'
