"""The ships in a colony that is going (ships_put_to_sea in delete_colony,
src/game/colony/colony.cpp): a fix, always on, not a rule option.

A colony abandoned (its last colonist leaving), starved or disbanded is deleted by delete_colony,
which in the original takes away the colony and leaves every unit on its square. A ship in port
was left on the land: a land unit's attack on the square found no defender (best_defender passes
over ships on land), and combat_vanish showed the DEBUG popup "Bad defense" and cleared the square.
Now each ship sails out to a square of sea beside it, the first without another nation's units,
with the passengers sentried aboard it, as when it leaves port.

Each test takes a European colony with sea beside it in the seeded demo and puts a caravel in it.
"""
from game import C, Game

DEMO = dict(seed=0x0101, args='-D -D -C:N')


def at(g, u):
    return g.unit(u).x, g.unit(u).y


def sea_beside(g, x, y):
    return [(x + dx, y + dy) for dy in (-1, 0, 1) for dx in (-1, 0, 1)
            if (dx or dy) and g.call('on_map', x + dx, y + dy) and g.call('terrain_is_ocean', x + dx, y + dy)]


def port(g):
    """a European colony with sea beside it: its index, square and the squares of sea"""
    assert g.run_to(turn=20, kind=2)
    for i in range(g.game_record().colony_count):
        col = g.colony(i)
        if col.nation < 4 and sea_beside(g, col.x, col.y):
            return i, (col.x, col.y), sea_beside(g, col.x, col.y)
    raise AssertionError('the demo has a European colony by the sea')


def ship_in(g, i, passengers=1):
    """a caravel in colony i with passengers sentried aboard, and a soldier on the dock: their
    numbers"""
    col = g.colony(i)
    ship = g.call('create_unit', C.UNIT_CARAVEL, col.nation, col.x, col.y)
    aboard = []
    for _ in range(passengers):
        u = g.call('create_unit', C.UNIT_COLONISTS, col.nation, col.x, col.y)
        g.unit(u).orders = C.ORDERS_SENTRY
        aboard.append(u)
    soldier = g.call('create_unit', C.UNIT_SOLDIERS, col.nation, col.x, col.y)
    g.unit(soldier).orders = C.ORDERS_NONE
    return ship, aboard, soldier


def test_the_ship_puts_to_sea_with_its_passengers():
    with Game(**DEMO) as g:
        i, square, sea = port(g)
        ship, aboard, soldier = ship_in(g, i)
        g.call('delete_colony', i)
        assert g.call('find_colony', *square) < 0, 'the colony is gone'
        assert at(g, ship) in sea, 'the ship sailed out to the sea beside it'
        assert all(at(g, u) == at(g, ship) for u in aboard), 'its passengers aboard'
        assert all(g.unit(u).orders == C.ORDERS_SENTRY for u in aboard)
        assert at(g, soldier) == square, 'a unit on the dock stays on the land'
        assert g.call('best_defender', g.call('top_unit_in_square', *square), 0) == soldier, \
            'a land attack on the square meets the soldier, not "Bad defense"'


def test_a_ship_alone_leaves_nothing_on_the_land():
    """the bug's case: the ship the only unit left, a land attack finding no defender"""
    with Game(**DEMO) as g:
        i, square, sea = port(g)
        ship, aboard, soldier = ship_in(g, i, passengers=0)
        g.call('delete_unit', soldier)
        g.call('delete_colony', i)
        assert at(g, ship) in sea
        assert g.call('top_unit_in_square', *square) < 0, 'no unit is left on the square'


def test_the_ship_passes_over_sea_another_nation_holds():
    with Game(**DEMO) as g:
        i, square, sea = port(g)
        assert len(sea) >= 2, 'the colony has two squares of sea beside it'
        ship, _, _ = ship_in(g, i, passengers=0)
        other = next(n for n in range(4) if n != g.colony(i).nation)
        for x, y in sea[:-1]:
            g.call('create_unit', C.UNIT_PRIVATEER, other, x, y)
        g.call('delete_colony', i)
        assert at(g, ship) == sea[-1], 'the one square of sea without another nation\'s ship'


def test_every_ship_puts_to_sea():
    with Game(**DEMO) as g:
        i, square, sea = port(g)
        ships = [ship_in(g, i)[0] for _ in range(3)]
        g.call('delete_colony', i)
        assert all(at(g, s) in sea for s in ships)
        assert not [u for u in range(g.game_record().unit_count) if at(g, u) == square
                    and C.UNIT_SHIP_FIRST <= g.unit(u).type <= C.UNIT_SHIP_LAST], 'no ship is left on the land'
