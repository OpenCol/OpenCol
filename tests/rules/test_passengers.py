"""Passengers who stay on their own ship (the rule option passengers-stay-aboard,
src/game/units/passengers.cpp; stack_ship in src/game/units/units.cpp; issue #8).

The original has no record of which ship a unit is on: a ship leaving takes whoever its square
holds while its holds have room (stack_ship). Two ships on one square of sea share their
passengers, the first to leave taking the other's; ships arriving from Europe in the same turn do
the same, so colonists land on another ship's coast. At 1 each land unit at sea has a ship of its
own (the side table CARRIER): a ship takes its own passengers first, then those of no ship, never
another ship's. A unit boarding at sea takes the first of its nation's ships there with room; one
boarding in port, the first ship to leave.

Each test sets up its ships and passengers in the seeded demo, at the start of a computer player's
turn that is not the one shown (so no message waits for an answer).
"""
import os

from game import C, Game

DEMO = dict(seed=0x0101, args='-D -D -C:N')
RULE = b'passengers-stay-aboard'


def game(rule):
    g = Game(**DEMO)
    assert g.lib.port_set_rule(RULE, rule) == 1, 'the rule is in the table'
    return g


def turn(g):
    """the start of a turn of a European nation not shown: the nation"""
    view = g.dg.g_game.view_nation
    for n in range(4):
        if n != view:
            assert g.run_to(turn=20, kind=2, nation=n)
            return n
    raise AssertionError('a nation not shown')


def at(g, u):
    return g.unit(u).x, g.unit(u).y


def ship_of(g, u):
    return g.call('passenger_ship', u)


def free_sea(g, squares=2, coast=False):
    """a row of free squares of sea, x to x + squares - 1 at y, with nobody's units around them;
    coast: with a square of free land, not a colony nor a village, above the first: (x, y, land)"""
    w, h = g.dg.g_map_size.w, g.dg.g_map_size.h

    def free(x, y):
        return g.call('on_map', x, y) and g.call('is_unit', x, y) < 0 and g.call('is_anything', x, y) < 0

    for y in range(3, h - 3):
        for x in range(3, w - 3 - squares):
            row = [(x + k, y) for k in range(squares)]
            if not all(g.call('terrain_is_ocean', *s) for s in row):
                continue
            if not all(free(x + dx, y + dy) for dx in range(-1, squares + 1) for dy in (-1, 0, 1)):
                continue
            if coast:
                land = (x, y - 1)
                if g.call('terrain_is_ocean', *land) or g.call('is_colony', *land) >= 0 \
                        or g.call('lost_city_at', *land):
                    continue
                return x, y, land
            return x, y
    raise AssertionError('no free sea')


def make(g, kind, n, x, y, sentry=True):
    u = g.call('create_unit', kind, n, x, y)
    assert u >= 0
    if not C.UNIT_SHIP_FIRST <= kind <= C.UNIT_SHIP_LAST:
        g.unit(u).orders = C.ORDERS_SENTRY if sentry else C.ORDERS_NONE
    return u


# ---- two ships on one square of sea

def two_ships(g, n):
    """a caravel with a colonist of its own, and an empty caravel, on one square of sea"""
    x, y = free_sea(g)
    loaded = make(g, C.UNIT_CARAVEL, n, x, y)
    colonist = make(g, C.UNIT_COLONISTS, n, x, y)
    empty = make(g, C.UNIT_CARAVEL, n, x, y)
    g.call('passenger_set', colonist, loaded)
    return (x, y), loaded, colonist, empty


def test_the_original_hands_one_ships_passenger_to_the_other():
    with game(0) as g:
        n = turn(g)
        (x, y), loaded, colonist, empty = two_ships(g, n)
        g.call('move_unit', empty, x + 1, y)
        assert at(g, empty) == (x + 1, y)
        assert at(g, colonist) == (x + 1, y), 'the empty ship sailed off with the other\'s colonist'


def test_a_ship_leaves_another_ships_passengers_aboard_it():
    with game(1) as g:
        n = turn(g)
        (x, y), loaded, colonist, empty = two_ships(g, n)
        g.call('move_unit', empty, x + 1, y)
        assert at(g, empty) == (x + 1, y)
        assert at(g, colonist) == (x, y) and ship_of(g, colonist) == loaded, 'the colonist stays on his ship'
        g.call('move_unit', loaded, x + 1, y)
        assert at(g, colonist) == (x + 1, y) and ship_of(g, colonist) == loaded, 'and sails with it'


def test_the_empty_ship_beside_a_loaded_one_can_be_disbanded():
    """orders_disband refuses a ship with units aboard (DISBANDSHIP): it asks stack_ship who the ship
    would take, and puts them back"""
    for rule, aboard in ((0, 2), (1, 1)):
        with game(rule) as g:
            n = turn(g)
            (x, y), loaded, colonist, empty = two_ships(g, n)
            g.call('stack_ship', empty)
            count = g.call('stack_check', empty, 2)
            g.call('relocate_stacked_units', empty, x, y)
            assert count == aboard, 'rule %d: the empty ship and %d aboard' % (rule, aboard - 1)
            assert at(g, colonist) == (x, y)
            if rule:
                assert ship_of(g, colonist) == loaded, 'the question changed nobody\'s ship'


def test_a_beaten_ship_takes_only_its_own_passengers_down():
    """a privateer attacks with what it carries (combat_roll's stack_units): with the rule, the
    caravel's colonist on the same square neither fights nor dies with it"""
    for rule in (0, 1):
        with game(rule) as g:
            n = turn(g)
            x, y = free_sea(g, squares=2)
            privateer = make(g, C.UNIT_PRIVATEER, n, x, y)
            soldier = make(g, C.UNIT_SOLDIERS, n, x, y)
            caravel = make(g, C.UNIT_CARAVEL, n, x, y)
            colonist = make(g, C.UNIT_COLONISTS, n, x, y)
            g.call('passenger_set', soldier, privateer)
            g.call('passenger_set', colonist, caravel)
            enemy = next(e for e in range(4) if e != n)
            make(g, C.UNIT_MAN_O_WAR, enemy, x + 1, y)
            g.call('combat_fight', privateer, x + 1, y, 0, 1)
            if rule:
                assert at(g, colonist) == (x, y) and ship_of(g, colonist) == caravel, \
                    'the caravel\'s colonist stays, whatever the fight'
            else:
                assert at(g, colonist) != (x, y), 'the original: the privateer took him into the fight'


# ---- boarding at sea

def test_a_unit_boarding_at_sea_takes_the_first_ship_with_room():
    with game(1) as g:
        n = turn(g)
        x, y, land = free_sea(g, coast=True)
        full = make(g, C.UNIT_CARAVEL, n, x, y)
        room = make(g, C.UNIT_CARAVEL, n, x, y)
        g.unit(full).cargo_count = g.dg.g_unit_types[C.UNIT_CARAVEL].holds
        colonist = make(g, C.UNIT_COLONISTS, n, *land, sentry=False)
        g.call('move_unit', colonist, x, y)
        assert at(g, colonist) == (x, y)
        assert ship_of(g, colonist) == room, 'the full ship passed over'
        g.unit(full).cargo_count = 0
        g.call('move_unit', full, x + 1, y)
        assert at(g, colonist) == (x, y), 'the ship he did not board leaves him'


def test_boarding_at_sea_follows_the_stack():
    with game(1) as g:
        n = turn(g)
        x, y, land = free_sea(g, coast=True)
        make(g, C.UNIT_CARAVEL, n, x, y)
        make(g, C.UNIT_CARAVEL, n, x, y)
        first = next(u for u in chain(g, x, y) if C.UNIT_SHIP_FIRST <= g.unit(u).type <= C.UNIT_SHIP_LAST)
        boarded = []
        for _ in range(3):
            c = make(g, C.UNIT_COLONISTS, n, *land, sentry=False)
            g.call('move_unit', c, x, y)
            boarded.append(ship_of(g, c))
        assert boarded[:2] == [first, first], 'the first ship in the stack, while it has room'
        assert boarded[2] not in (first, -1), 'then the next'


def chain(g, x, y):
    u, out = g.call('top_unit_in_square', x, y), []
    while u >= 0:
        out.append(u)
        u = g.unit(u).link2
    return out


def test_a_unit_landing_leaves_its_ship():
    with game(1) as g:
        n = turn(g)
        x, y, land = free_sea(g, coast=True)
        ship = make(g, C.UNIT_CARAVEL, n, x, y)
        colonist = make(g, C.UNIT_COLONISTS, n, *land, sentry=False)
        g.call('move_unit', colonist, x, y)
        assert ship_of(g, colonist) == ship
        g.unit(colonist).moves_used = 0
        g.call('move_unit', colonist, *land)
        assert at(g, colonist) == land and ship_of(g, colonist) == -1


# ---- Europe

def clear_europe(g, n):
    """the nation's docks and crossing to the New World emptied (their units parked off the map),
    so that a test's ships take only its own units"""
    for k in (20, 24, 28, 32):
        u = g.call('top_unit_in_square', n - k, n - k)
        while u >= 0:
            nxt = g.unit(u).link2
            g.call('relocate_unit', u, -7, -7)
            u = nxt


def sea_lanes(g, count):
    """free squares of sea lane, far apart"""
    w, h = g.dg.g_map_size.w, g.dg.g_map_size.h
    out = []
    for y in range(2, h - 2):
        for x in range(w - 3, 2, -1):
            if g.call('terrain_at', x, y) == C.TERRAIN_SEA_LANE and g.call('is_unit', x, y) < 0 \
                    and all(abs(x - a) + abs(y - b) > 12 for a, b in out):
                out.append((x, y))
                if len(out) == count:
                    return out
    raise AssertionError('not enough sea lanes')


def sail(g, n, passengers, dest):
    """a caravel bought in Europe, its passengers boarding on the docks, sails for dest"""
    ship = make(g, C.UNIT_CARAVEL, n, n - 20, n - 20)
    units = [make(g, C.UNIT_COLONISTS, n, n - 20, n - 20) for _ in range(passengers)]
    g.unit(ship).dest_x, g.unit(ship).dest_y = dest
    g.call('set_course_for_new_world', ship)
    assert at(g, ship) == ((n - 24) & 0xff,) * 2
    return ship, units


def test_ships_from_europe_land_their_own_passengers():
    """two caravels sail the same turn for two coasts; the first to arrive has a hold to spare"""
    for rule in (0, 1):
        with game(rule) as g:
            n = turn(g)
            clear_europe(g, n)
            d1, d2 = sea_lanes(g, 2)
            a, (a1,) = sail(g, n, 1, d1)
            b, (b1, b2) = sail(g, n, 2, d2)
            if rule:
                assert [ship_of(g, u) for u in (a1, b1, b2)] == [a, b, b], 'each its ship, sailing'
            for u in (b, b1, b2, a, a1):        # arrived: the caravel with a hold to spare on top
                g.call('relocate_unit', u, n - 32, n - 32)
            g.call('arrivals_to_mapboard')
            assert g.unit(a).x < 0xe0 and g.unit(b).x < 0xe0, 'both on the map'
            assert at(g, a) != at(g, b)
            assert at(g, a1) == at(g, a)
            if rule:
                assert at(g, b1) == at(g, b2) == at(g, b), 'b\'s colonists landed where b went'
            else:
                assert sorted(at(g, u) == at(g, a) for u in (b1, b2)) == [False, True], \
                    'the original: one of b\'s colonists landed with a'


def test_a_ship_in_europe_leaves_another_ships_passengers_on_the_docks():
    for rule in (0, 1):
        with game(rule) as g:
            n = turn(g)
            clear_europe(g, n)
            d1, d2 = sea_lanes(g, 2)
            b = make(g, C.UNIT_CARAVEL, n, n - 20, n - 20)
            came = make(g, C.UNIT_COLONISTS, n, n - 20, n - 20)  # came to Europe aboard b
            g.call('passenger_set', came, b)
            a, (boarding,) = sail(g, n, 1, d1)
            assert ship_of(g, boarding) in ((a,) if rule else (-1,)), 'a recruit boards the first to sail'
            if rule:
                assert at(g, came) == ((n - 20) & 0xff,) * 2 and ship_of(g, came) == b, 'b\'s waits for b'
            else:
                assert at(g, came) == at(g, a), 'the original: the first ship to sail takes him'


def test_a_ship_turned_around_at_sea_keeps_its_own_passengers():
    """Europe's ship panels: a ship sailing for the New World dragged back to Europe
    (europe_mouse_transit). The original takes the units after it in the crossing, up to the next
    ship"""
    with game(1) as g:
        n = turn(g)
        clear_europe(g, n)
        d1, d2 = sea_lanes(g, 2)
        a, (a1,) = sail(g, n, 1, d1)
        b, (b1,) = sail(g, n, 1, d2)
        # the crossing's order put b's colonist after a: the original's walk would take it with a
        for u in (b, b1, a1, a):
            g.call('relocate_unit', u, n - 24, n - 24)
        g.call('move_to_bottom', a1)
        assert chain(g, n - 24, n - 24) == [a, b1, b, a1]
        g.dg.g_cur_nation = n
        g.dg.g_drag_mode = C.EDRAG_TRANSIT_SHIP
        g.dg.g_drag_unit = a
        g.dg.g_drag_from = C.EAREA_BOUND_FOR
        g.dg.g_mouse_clicked = 1
        g.call('europe_mouse_transit', C.EAREA_EXPECTED_SOON)
        bound = ((n - 12) & 0xff,) * 2
        assert at(g, a) == bound and at(g, a1) == bound, 'a turned back with its colonist'
        assert at(g, b1) == ((n - 24) & 0xff,) * 2, 'b\'s colonist sails on with b'


# ---- saved games

def test_an_old_save_works_out_each_units_ship_by_the_original_rule():
    with game(1) as g:
        n = turn(g)
        x, y = free_sea(g)
        a = make(g, C.UNIT_CARAVEL, n, x, y)
        b = make(g, C.UNIT_CARAVEL, n, x, y)
        units = [make(g, C.UNIT_COLONISTS, n, x, y) for _ in range(3)]
        treasure = make(g, C.UNIT_TREASURE_TRAIN, n, x, y)
        first, second = [u for u in chain(g, x, y) if u in (a, b)]
        g.call('passengers_work_out')
        assert ship_of(g, treasure) == -1, 'a treasure fits no caravel'
        mine = [ship_of(g, u) for u in units]
        assert mine.count(first) == 2 and mine.count(second) == 1, \
            'the first ship in the stack fills its holds, the next takes the rest'


def test_the_ships_are_saved_and_loaded():
    import ocf
    with game(1) as g:
        n = turn(g)
        (x, y), loaded, colonist, empty = two_ships(g, n)
        assert g.call('save_game', 'COLONY07.SAV') == 0
        g.call('passenger_set', colonist, empty)
        assert g.call('load_game_file', 'COLONY07.SAV') == 0
        assert ship_of(g, colonist) == loaded, 'the save\'s'
        svx = open(os.path.join(g.write, 'COLONY07.SVX'), 'rb').read()
        _, _, chunks = ocf.read(svx, b'OCSV')
        table = [c for c in chunks if c.id == b'STAT' and c.data.startswith(b'CARRIER\0')]
        assert len(table) == 1 and table[0].flags == ocf.REQUIRED, 'a REQUIRED STAT chunk'
        # a save without the table (made before it) gets each unit's ship worked out on loading
        older = ocf.write(b'OCSV', [(c.id, c.version, c.flags, c.data) for c in chunks if c is not table[0]])
        open(os.path.join(g.write, 'COLONY06.SVX'), 'wb').write(older)
        g.call('passenger_set', colonist, -1)
        assert g.call('load_game_file', 'COLONY06.SAV') == 0
        first = next(u for u in chain(g, x, y) if u in (loaded, empty))
        assert ship_of(g, colonist) == first


def test_a_classic_game_saves_no_table():
    import ocf
    with game(0) as g:
        turn(g)
        assert g.call('save_game', 'COLONY07.SAV') == 0
        svx = open(os.path.join(g.write, 'COLONY07.SVX'), 'rb').read()
        names = [c.data[:8] for c in ocf.read(svx, b'OCSV')[2] if c.id == b'STAT']
        assert b'CARRIER\0' not in names


# ---- the computer players

def test_computer_players_play_on_with_the_rule_the_same_each_time():
    """four computer players, 150 turns, ships sailing and landing on every coast: no crash, no
    hang, every land unit at sea on a ship of its nation there, and the same seed the same game"""
    def play():
        with game(1) as g:
            assert g.run_to(turn=150, kind=2), 'the game plays on'
            at_sea = 0
            for u in range(g.game_record().unit_count):
                s = ship_of(g, u)
                if s >= 0:
                    at_sea += 1
                    assert at(g, s) == at(g, u) or g.unit(u).x >= 0xe0, 'on its ship\'s square'
                    assert g.unit(s).flags & 0xf == g.unit(u).flags & 0xf, 'a ship of its nation'
            assert g.call('save_game', 'COLONY07.SAV') == 0
            return at_sea, open(os.path.join(g.write, 'COLONY07.SVX'), 'rb').read()
    first, again = play(), play()
    assert first[0] > 0, 'units sailed on ships of their own'
    assert first[1] == again[1], 'the same seed, the same saved game'
