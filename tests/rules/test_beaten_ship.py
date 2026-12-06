"""A ship beaten at sea among others (combat_beat_ship in src/game/combat/combat.cpp,
ship_passengers in src/game/units/passengers.cpp; issue #31, a fix for everyone).

The original killed the whole square of a beaten ship (special_kill_stack): every other ship
there was sunk or damaged with it, and every unit aboard them died, though they never fought; the
winner then moved onto the square (combat_take_square). OpenCol loses only the beaten ship and its
passengers, and the winner moves in only when nobody is left. Its passengers are its own with
passengers-stay-aboard, else those it would take if it sailed (the original's stack_ship).

A merchantman (the square's defender) with a colonist, and a caravel with two soldiers, on one
square of sea; a frigate of another nation attacks it. The fight is a roll: each test sets the
square up again, somewhere else, until the merchantman loses. It runs at the start of a computer
player's turn that is not the one shown (so no message waits for an answer).
"""
import os

from game import C, Game

DEMO = dict(seed=0x0101, args='-D -D -C:N')


def game(passengers=0):
    g = Game(**DEMO)
    assert g.lib.port_set_rule(b'passengers-stay-aboard', passengers) == 1
    return g


def turn(g):
    """the start of a turn of a European nation not shown: the nation"""
    view = g.dg.g_game.view_nation
    for n in range(4):
        if n != view:
            assert g.run_to(turn=20, kind=2, nation=n)
            return n
    raise AssertionError('a nation not shown')


def free_sea(g):
    """two free squares of sea side by side, x and x + 1 at y, with nobody's units around them"""
    w, h = g.dg.g_map_size.w, g.dg.g_map_size.h

    def free(x, y):
        return g.call('on_map', x, y) and g.call('is_unit', x, y) < 0 and g.call('is_anything', x, y) < 0

    for y in range(3, h - 3):
        for x in range(3, w - 5):
            if not (g.call('terrain_is_ocean', x, y) and g.call('terrain_is_ocean', x + 1, y)):
                continue
            if all(free(x + dx, y + dy) for dx in range(-1, 3) for dy in (-1, 0, 1)):
                return x, y
    raise AssertionError('no free sea')


def make(g, kind, n, x, y):
    u = g.call('create_unit', kind, n, x, y)
    assert u >= 0
    if not C.UNIT_SHIP_FIRST <= kind <= C.UNIT_SHIP_LAST:
        g.unit(u).orders = C.ORDERS_SENTRY
    return u


def square(g, x, y):
    """the types of the units on x, y, sorted"""
    out = []
    for u in range(g.game_record().unit_count):
        if (g.unit(u).x, g.unit(u).y) == (x, y):
            out.append(g.unit(u).type)
    return sorted(out)


def merchantman_beaten(g, passengers):
    """the fight, set up again until the merchantman loses: (x, y), the frigate's square, the types
    left on the merchantman's square"""
    n = turn(g)
    enemy = next(e for e in range(4) if e != n and e != g.dg.g_game.view_nation)
    for _ in range(40):
        x, y = free_sea(g)
        merchantman = make(g, C.UNIT_MERCHANTMAN, enemy, x, y)
        colonist = make(g, C.UNIT_COLONISTS, enemy, x, y)
        caravel = make(g, C.UNIT_CARAVEL, enemy, x, y)
        soldiers = [make(g, C.UNIT_SOLDIERS, enemy, x, y) for _ in range(2)]
        if passengers:
            g.call('passenger_set', colonist, merchantman)
            for s in soldiers:
                g.call('passenger_set', s, caravel)
        frigate = make(g, C.UNIT_FRIGATE, n, x + 1, y)
        g.call('combat_fight', frigate, x, y, 0, 1)
        left = square(g, x, y)
        if C.UNIT_MERCHANTMAN not in left:
            return (x, y), square(g, x + 1, y), left
    raise AssertionError('the merchantman never lost')


def test_a_beaten_ship_loses_only_its_own_passengers():
    with game(passengers=1) as g:
        (x, y), frigate_square, left = merchantman_beaten(g, passengers=1)
        assert left == sorted([C.UNIT_CARAVEL, C.UNIT_SOLDIERS, C.UNIT_SOLDIERS]), \
            'the caravel and its soldiers stay; the colonist went down with his ship: %r' % left
        assert frigate_square == [C.UNIT_FRIGATE], 'the frigate stays on its own square'


def test_without_a_ship_of_their_own_it_loses_those_it_would_carry():
    """with passengers-stay-aboard off, the merchantman's passengers are those it would take if it
    sailed: all three fit in its holds. The caravel did not fight and stays"""
    with game(passengers=0) as g:
        (x, y), frigate_square, left = merchantman_beaten(g, passengers=0)
        assert left == [C.UNIT_CARAVEL], 'the empty caravel stays: %r' % left
        assert frigate_square == [C.UNIT_FRIGATE]


def test_a_ship_beaten_alone_lets_the_winner_in():
    """nobody left on its square: the winner moves in, as in the original"""
    with game(passengers=1) as g:
        n = turn(g)
        enemy = next(e for e in range(4) if e != n and e != g.dg.g_game.view_nation)
        for _ in range(40):
            x, y = free_sea(g)
            make(g, C.UNIT_MERCHANTMAN, enemy, x, y)
            frigate = make(g, C.UNIT_FRIGATE, n, x + 1, y)
            g.call('combat_fight', frigate, x, y, 0, 1)
            if C.UNIT_MERCHANTMAN not in square(g, x, y):
                assert square(g, x, y) == [C.UNIT_FRIGATE], 'the frigate moved in'
                return
        raise AssertionError('the merchantman never lost')


def test_computer_players_play_on_the_same_each_time():
    """four computer players, 150 turns, their navies fighting: no crash, no hang, and the same
    seed the same game"""
    import os

    def play():
        with game(passengers=1) as g:
            assert g.run_to(turn=150, kind=2), 'the game plays on'
            assert g.call('save_game', 'COLONY07.SAV') == 0
            return open(os.path.join(g.write, 'COLONY07.SVX'), 'rb').read()
    assert play() == play(), 'the same seed, the same saved game'
