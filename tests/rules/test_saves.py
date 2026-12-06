"""opencol's own saves (src/port/saves.cpp, docs/settings-plan.md SAVES): Quick Save and Quick Load
(Ctrl+S, Ctrl+L on the map) in slot 11, and the original's autosave kept turn by turn as
AUTOnnnn.SVX. The tests' program has none of it: only after settings_enable."""
import ctypes
import os

from game import Game
from test_sound import enable

MAP_KEY = '_Z13saves_map_keys'  # bool saves_map_key(int16_t): C++, by its Itanium name
CTRL_S, CTRL_L = 0x13, 0x0c


def map_key(g, key):
    fn = getattr(g.lib, MAP_KEY)
    fn.argtypes = [ctypes.c_int16]
    fn.restype = ctypes.c_bool
    return fn(key)


def autosaves(g):
    return sorted(n for n in os.listdir(g.write) if n.upper().startswith('AUTO') and n.upper().endswith('.SVX'))


def autosave_turn(g, turn, year=1601, season=1):
    """the original's autosave at the start of a turn (demo_turn_check), on that turn"""
    gs = g.game_record()
    gs.turn_counter, gs.year, gs.season = turn, year, season
    g.call('demo_turn_check')


def test_the_tests_program_has_no_quick_keys():
    with Game(seed=0x0101, args='-D -D -C:N') as g:
        assert g.run_to(kind=2), 'the game reaches its first turn'
        assert not map_key(g, CTRL_S), 'Ctrl+S is left to the game'
        autosave_turn(g, 5)
        assert autosaves(g) == [], 'no autosave kept'
        assert not os.path.exists(os.path.join(g.write, 'COLONY11.SVX'))


def test_quick_save_and_quick_load():
    with Game(seed=0x0101, args='-D -D -C:N') as g:
        enable(g, [])
        assert g.run_to(kind=2), 'the game reaches its first turn'
        year = g.game_record().year
        assert map_key(g, CTRL_S), 'Ctrl+S is Quick Save'
        assert os.path.exists(os.path.join(g.write, 'COLONY11.SVX')), 'slot 11, as an .SVX'
        g.game_record().year = year + 50
        assert map_key(g, CTRL_L), 'Ctrl+L is Quick Load'
        assert g.game_record().year == year, 'the quick save loaded'
        assert not map_key(g, ord('S')), 'S is the game\'s'


def test_autosaves_are_kept_turn_by_turn():
    with Game(seed=0x0101, args='-D -D -C:N') as g:
        enable(g, ['autosave-turns=3'])
        assert g.run_to(kind=2), 'the game reaches its first turn'
        for t in range(5, 10):
            autosave_turn(g, t)
        assert autosaves(g) == ['AUTO0007.SVX', 'AUTO0008.SVX', 'AUTO0009.SVX'], 'the last 3 turns'
        with open(os.path.join(g.write, 'AUTO0009.SVX'), 'rb') as a, \
                open(os.path.join(g.write, 'COLONY09.SVX'), 'rb') as b:
            assert a.read() == b.read(), 'the turn\'s autosave, byte for byte'
        autosave_turn(g, 8)
        assert autosaves(g) == ['AUTO0007.SVX', 'AUTO0008.SVX'], 'turn 8 again: turn 9 is another game\'s'
        autosave_turn(g, 10, year=1610, season=0)  # the spring of a year ending in 0: slot 8
        with open(os.path.join(g.write, 'AUTO0010.SVX'), 'rb') as a, \
                open(os.path.join(g.write, 'COLONY08.SVX'), 'rb') as b:
            assert a.read() == b.read(), 'that turn\'s autosave is slot 8\'s'


def test_no_autosaves_kept_when_switched_off():
    with Game(seed=0x0101, args='-D -D -C:N') as g:
        enable(g, ['autosave-turns=0'])
        assert g.run_to(kind=2), 'the game reaches its first turn'
        autosave_turn(g, 5)
        assert autosaves(g) == []
