"""Sailing to Europe once the War of Independence is won (the rule option europe-after-independence,
independence_bars_europe in src/game/politics/independence.cpp; OPCOL-103).

The original refuses every ship Europe (EUROPENOTLEAVE) from the Declaration to the end of the
game, its message saying "for the duration of the War of Independence" even once the King has
given up and the player keeps playing. At 1 a human's ships sail again once the war is won
(GAMEFLAG_REVOLUTION_WON); during the war, and for the computer players, nothing changes.

Each test runs the seeded demo to turn 20, makes one nation human and sets the game's flags.
"""
from game import C, Game

DEMO = dict(seed=0x0101, args='-D -D -C:N')
RULE = b'europe-after-independence'


def signed(v, bits):
    """v as the record's signed field of that many bits holds it"""
    v &= (1 << bits) - 1
    return v - (1 << bits) if v >> (bits - 1) else v


def game(rule):
    g = Game(**DEMO)
    assert g.lib.port_set_rule(RULE, rule) == 1, 'the rule is in the table'
    assert g.run_to(turn=20, kind=2)
    human, ai = 0, 1
    g.nation_text(human).control = C.CONTROL_HUMAN
    g.nation_text(ai).control = 1
    return g, human, ai


def flags(g, *bits):
    rec = g.game_record()
    v = rec.game_flags & ~(C.GAMEFLAG_INDEPENDENCE | C.GAMEFLAG_REVOLUTION_WON)
    for b in bits:
        v |= b
    rec.game_flags = signed(v, 16)


def bars(g, nation):
    return g.call('independence_bars_europe', nation)


def test_before_the_declaration_europe_is_open():
    for rule in (0, 1):
        with game(rule)[0] as g:
            flags(g)
            assert bars(g, 0) == 0 and bars(g, 1) == 0, rule


def test_during_the_war_europe_is_closed():
    for rule in (0, 1):
        with game(rule)[0] as g:
            flags(g, C.GAMEFLAG_INDEPENDENCE)
            assert bars(g, 0) == 1 and bars(g, 1) == 1, rule


def test_the_original_keeps_europe_closed_after_the_war_is_won():
    with game(0)[0] as g:
        flags(g, C.GAMEFLAG_INDEPENDENCE, C.GAMEFLAG_REVOLUTION_WON)
        assert bars(g, 0) == 1, 'the original: closed to the end of the game'


def test_the_option_opens_europe_to_the_human_once_the_war_is_won():
    with game(1)[0] as g:
        flags(g, C.GAMEFLAG_INDEPENDENCE, C.GAMEFLAG_REVOLUTION_WON)
        assert bars(g, 0) == 0, 'the war is won: the human sails again'
        assert bars(g, 1) == 1, 'a computer player stays as in the original'
