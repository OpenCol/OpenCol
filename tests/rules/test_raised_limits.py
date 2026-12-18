"""The rule option raised-limits (src/port/game_limits.cpp, limits_follow_rules; OPCOL-85).

At 0 the game keeps the original's limits: 300 units (200 a nation), 48 colonies. At 1 a game
holds 2,000 units (1,000 a nation) and 100 colonies (50 a nation). The game's rules decide them:
a new game takes the chosen option, and a saved game brings its own back when loaded.
"""
import ctypes

from game import C, Game
from test_limits import fill, free_land

DEMO = dict(seed=0x0101, args='-D -D -C:N')
RULE = b'raised-limits'


def units_room(g):
    """the game's units' limit (g_limits.units, through map_api_units_room)"""
    g.lib.map_api_units_room.restype = ctypes.c_int16
    return g.lib.map_api_units_room()


def game(rule):
    g = Game(**DEMO)
    assert g.lib.port_set_rule(RULE, rule) == 1, 'the rule is in the table'
    assert g.run_to(turn=10, kind=2)
    return g


def found(g, nation, total):
    """colonies of nation founded until it is refused or total stand; how many it has"""
    for x, y in free_land(g, total + 10):
        if g.game_record().colony_count >= total:
            break
        g.call('owner_set', x, y, nation)
        if g.call('create_colony', nation, x, y, -1) < 0:
            break
    return g.game_record().colony_count


def test_the_original_limits_at_0():
    with game(0) as g:
        assert units_room(g) == 300
        fill(g, 250)
        assert g.game_record().unit_count <= 300


def test_units_past_300_at_1():
    with game(1) as g:
        assert units_room(g) == 2000
        fill(g, 240)
        n = g.game_record().unit_count
        assert n > 300, 'units past the original\'s 300: %d' % n
        assert n <= 2000


def test_a_nation_past_200_units_at_1():
    with game(1) as g:
        fill(g, 240)
        assert max(g.nation_units(k) for k in range(4)) > 200, 'a nation past the original\'s 200'


def test_colonies_past_48_at_1():
    with game(1) as g:
        assert found(g, C.NATION_ENGLAND, 60) > 48, 'colonies past the original\'s 48'


def test_the_original_colony_limit_at_0():
    with game(0) as g:
        assert found(g, C.NATION_ENGLAND, 60) == 48


def test_a_loaded_game_brings_its_limits_back():
    with game(1) as g:
        fill(g, 240)
        n = g.game_record().unit_count
        assert g.call('save_game', 'COLONY07.SAV') == 0
        assert g.lib.port_set_rule(RULE, 0) == 1
        assert units_room(g) == 300
        assert g.call('load_game_file', 'COLONY07.SAV') == 0
        assert g.lib.port_rule(RULE) == 1, 'the saved game plays by its rule'
        assert units_room(g) == 2000, 'the saved game\'s rule raises them again'
        assert g.game_record().unit_count == n
