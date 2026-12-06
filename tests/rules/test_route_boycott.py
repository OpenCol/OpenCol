"""Boycotted goods on a trade route (issue #4; perform_orders_route, src/game/units/orders.cpp): a
fix, always on, not a rule option.

After a Tea Party, the original's route skipped the boycotted good in its unload list at every
stop, so the carrier kept it aboard for good, though unloading it by hand (U) at a colony worked.
Now at a colony stop it unloads; in Europe (stop 999) it is still skipped and stays aboard, the
other goods sold. Not the community patch 0x4121A 75 DA -> 90 90, which drops the test in Europe
too and sells the boycotted good there.

Each test takes a European colony of the seeded demo, makes its owner human, boycotts the furs,
and runs one route stop for a caravel carrying furs and sugar. A wagon train on a land route between
two of the owner's colonies runs the same code, the carrier's kind never asked: a player's report
that wagon routes failed with the boycotted good was this bug, not another. The route editor
(choose_cargo, src/game/units/trade_routes.cpp) lists all sixteen goods, boycotted or not.
"""
from game import C, Game

DEMO = dict(seed=0x0101, args='-D -D -C:N')
FURS, SUGAR = C.GOODS_FURS, C.GOODS_SUGAR


def signed(v, bits):
    v &= (1 << bits) - 1
    return v - (1 << bits) if v >> (bits - 1) else v


def setup(g, europe, furs=100):
    """a human's caravel carrying 100 furs and 100 sugar, at a route stop that unloads both, the
    furs boycotted: (caravel, colony, nation)"""
    assert g.run_to(turn=20, kind=2)
    i = next((i for i in range(g.game_record().colony_count) if g.colony(i).nation < 4), None)
    assert i is not None, 'the demo has a European colony'
    col = g.colony(i)
    n = col.nation
    g.nation_text(n).control = C.CONTROL_HUMAN
    nat = g.nation_record(n)
    nat.boycott = signed(1 << FURS, 16)
    g.call('set_europe', n)                     # the nation boycott() reads, as in its own turn
    x, y = (n - 20, n - 20) if europe else (col.x, col.y)
    u = g.call('create_unit', C.UNIT_CARAVEL, n, x, y)
    assert u >= 0
    assert g.call('in_port', u, 999 if europe else i) == 1
    if furs:
        g.call('stow_cargo', u, FURS, furs)
    g.call('stow_cargo', u, SUGAR, 100)
    r = g.route(0)
    r.name[0] = ord('R')
    r.name[1] = 0
    r.sea, r.count = 1, 2
    r.stops[0].colony = 999 if europe else i
    r.stops[1].colony = i if europe else 999
    for s in (r.stops[0], r.stops[1]):
        for k in range(8):
            s.rest[k] = 0
    r.stops[0].rest[0] = 2                      # two to unload, none to load
    r.stops[0].rest[4] = FURS | SUGAR << 4      # unload slots 0 and 1
    g.game_record().trade_route_count = 1
    g.unit(u).orders = C.ORDERS_TRADE_ROUTE
    g.call('set_unit_route', u, 0)
    g.call('set_unit_dest', u, 0)
    return u, i, n


def cargo(g, u):
    """{good: amount} aboard"""
    return {g.call('get_cargo', u, s): g.call('get_cargo_amount', u, s) for s in range(g.unit(u).cargo_count)}


def test_a_colony_stop_unloads_the_boycotted_good():
    with Game(**DEMO) as g:
        u, i, n = setup(g, europe=False)
        furs, sugar = g.colony(i).stock[FURS], g.colony(i).stock[SUGAR]
        assert g.call('boycott', FURS) and not g.call('boycott', SUGAR)
        g.call('perform_orders_route', u, 0)
        assert cargo(g, u) == {}, 'the hold is empty (%s)' % cargo(g, u)
        assert g.colony(i).stock[FURS] == furs + 100, 'the furs arrived, boycott or not'
        assert g.colony(i).stock[SUGAR] == sugar + 100
        assert g.call('get_unit_dest', u) == 1, 'on to the next stop'


def test_a_europe_stop_keeps_the_boycotted_good_aboard():
    with Game(**DEMO) as g:
        u, i, n = setup(g, europe=True)
        gold = g.nation_record(n).gold
        g.call('perform_orders_route', u, 0)
        assert cargo(g, u) == {FURS: 100}, 'the furs stay aboard, the sugar sold (%s)' % cargo(g, u)
        assert g.nation_record(n).gold > gold, 'paid for the sugar'
        assert g.call('get_unit_dest', u) == 1, 'on to the next stop'


def test_the_boycotted_furs_are_not_sold_in_europe():
    """the gold gained is the sugar's alone: the same as a ship that carries no furs"""
    gains = []
    for furs in (100, 0):
        with Game(**DEMO) as g:
            u, i, n = setup(g, europe=True, furs=furs)
            gold = g.nation_record(n).gold
            royal = g.nation_record(n).royal_gold
            g.call('perform_orders_route', u, 0)
            gains.append((g.nation_record(n).gold - gold, g.nation_record(n).royal_gold - royal))
    assert gains[0][0] > 0 and gains[0] == gains[1], 'the sugar\'s gold and tax, no more (%s)' % gains


def test_a_wagon_train_unloads_the_boycotted_good_at_a_colony_stop():
    """a land route between two of the owner's colonies, as the player reported it"""
    with Game(**DEMO) as g:
        assert g.run_to(turn=20, kind=2)
        cols = {}
        for i in range(g.game_record().colony_count):
            if g.colony(i).nation < 4:
                cols.setdefault(g.colony(i).nation, []).append(i)
        n, (i, j) = next((n, c[:2]) for n, c in cols.items() if len(c) >= 2)
        col = g.colony(i)
        g.nation_text(n).control = C.CONTROL_HUMAN
        g.nation_record(n).boycott = signed(1 << FURS, 16)
        g.call('set_europe', n)                 # boycott() reads the nation moving, as in its turn
        u = g.call('create_unit', C.UNIT_WAGON_TRAIN, n, col.x, col.y)
        assert u >= 0
        assert g.call('in_port', u, i) == 1
        g.call('stow_cargo', u, FURS, 100)
        r = g.route(0)
        r.name[0] = ord('W')
        r.name[1] = 0
        r.sea, r.count = 0, 2
        r.stops[0].colony, r.stops[1].colony = i, j
        for s in (r.stops[0], r.stops[1]):
            for k in range(8):
                s.rest[k] = 0
        r.stops[0].rest[0] = 1                  # one to unload, none to load
        r.stops[0].rest[4] = FURS               # unload slot 0
        g.game_record().trade_route_count = 1
        g.unit(u).orders = C.ORDERS_TRADE_ROUTE
        g.call('set_unit_route', u, 0)
        g.call('set_unit_dest', u, 0)
        furs = g.colony(i).stock[FURS]
        g.call('perform_orders_route', u, 0)
        assert cargo(g, u) == {}, 'the wagon is empty (%s)' % cargo(g, u)
        assert g.colony(i).stock[FURS] == furs + 100, 'the furs arrived, boycott or not'
        assert g.call('get_unit_dest', u) == 1, 'on to the other colony'
