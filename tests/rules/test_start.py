"""A new game, as the original starts one: the year, the turn, the Europeans' first ships."""
from game import C, Game


def test_the_debug_demo_starts_in_1492():
    with Game(seed=0x0101, args='-D -D -C:N') as g:
        assert g.run_to(kind=2), 'the game reaches its first turn'
        assert g.game_record().year == 1492
        assert g.turn == 0
        assert g.game_record().difficulty == 2, 'the debug demo plays at the third level'


def test_the_europeans_first_ships():
    """a caravel each, but the Dutch a merchantman (the trading nation's bonus)"""
    with Game(seed=0x0101, args='-D -D -C:N') as g:
        g.run_to(kind=2)
        first = {}
        for i in range(g.game_record().unit_count):
            u = g.unit(i)
            if C.UNIT_SHIP_FIRST <= u.type <= C.UNIT_SHIP_LAST:
                first.setdefault(u.flags & 0x0f, u.type)
        assert first == {C.NATION_ENGLAND: C.UNIT_CARAVEL, C.NATION_FRANCE: C.UNIT_CARAVEL,
                         C.NATION_SPAIN: C.UNIT_CARAVEL, C.NATION_NETHERLANDS: C.UNIT_MERCHANTMAN}, first


def test_the_game_plays_on_to_1500():
    with Game(seed=0x0101, args='-D -D -C:N') as g:
        assert g.run_to(kind=2, until=lambda g: g.year() >= 1500), 'the demo reaches 1500'
        assert g.game_record().colony_count > 0, 'by then someone founded a colony'
