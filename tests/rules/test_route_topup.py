"""The rule option traderoute-topup (perform_orders_route, src/game/units/orders.cpp;
issue #20): the original's pick-up stop loads only while a hold is empty
(holds - cargo_count), so a caravel with 100 furs and 24 sugar in its two holds never
tops the sugar up; at 1 it loads while anything listed is in stock and fits.
"""
from game import C, Game

DEMO = dict(seed=0x0101, args='-D -D -C:N')
RULE = b'traderoute-topup'
SUGAR, FURS = C.GOODS_SUGAR, C.GOODS_FURS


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


def test_the_original_never_tops_up_a_part_full_hold():
    g = game(0)
    with g:
        u, i = setup(g, load=(SUGAR,))
        g.call('stow_cargo', u, FURS, 100)
        g.call('stow_cargo', u, SUGAR, 24)
        g.colony(i).stock[SUGAR] = 100
        g.call('perform_orders_route', u, 0)
        assert holds(g, u) == sorted([(FURS, 100), (SUGAR, 24)]), 'the sugar is not topped up (%s)' % holds(g, u)
        assert g.colony(i).stock[SUGAR] == 100, 'nothing was loaded'
        assert g.call('get_unit_dest', u) == 1, 'on to the next stop'


def test_the_option_tops_up_the_part_full_hold():
    g = game(1)
    with g:
        u, i = setup(g, load=(SUGAR,))
        g.call('stow_cargo', u, FURS, 100)
        g.call('stow_cargo', u, SUGAR, 24)
        g.colony(i).stock[SUGAR] = 100
        g.call('perform_orders_route', u, 0)
        assert holds(g, u) == sorted([(FURS, 100), (SUGAR, 100)]), 'the sugar is topped up (%s)' % holds(g, u)
        assert g.colony(i).stock[SUGAR] == 24, '76 sugar loaded'
        assert g.call('get_unit_dest', u) == 1, 'on to the next stop'


def test_the_option_takes_what_is_there():
    g = game(1)
    with g:
        u, i = setup(g, load=(SUGAR,))
        g.call('stow_cargo', u, FURS, 100)
        g.call('stow_cargo', u, SUGAR, 24)
        g.colony(i).stock[SUGAR] = 30
        g.call('perform_orders_route', u, 0)
        assert holds(g, u) == sorted([(FURS, 100), (SUGAR, 54)]), 'all 30 sugar loaded (%s)' % holds(g, u)
        assert g.colony(i).stock[SUGAR] == 0, 'the colony is empty'
        assert g.call('get_unit_dest', u) == 1, 'on to the next stop'


def test_the_option_loads_nothing_when_every_hold_is_full():
    g = game(1)
    with g:
        u, i = setup(g, load=(SUGAR,))
        g.call('stow_cargo', u, FURS, 100)
        g.call('stow_cargo', u, SUGAR, 100)
        g.colony(i).stock[SUGAR] = 100
        g.call('perform_orders_route', u, 0)
        assert holds(g, u) == sorted([(FURS, 100), (SUGAR, 100)]), 'nothing loaded (%s)' % holds(g, u)
        assert g.colony(i).stock[SUGAR] == 100, 'nothing was loaded'
        assert g.call('get_unit_dest', u) == 1, 'the loop ended'
