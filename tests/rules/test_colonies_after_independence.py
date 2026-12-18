"""New colonies once the War of Independence is won (the rule option colonies-after-independence,
independence_bars_colonies in src/game/politics/independence.cpp; orders_build in
src/game/ui/human_input.cpp; OPCOL-102).

The original refuses Build Colony (B) from the Declaration to the end of the game: founding a
colony and joining one alike, with NOCOLONIESEITHER, "during the War of Independence", even once
the war is won and the player keeps playing. At 1 the ban ends when the war is won
(GAMEFLAG_REVOLUTION_WON); during the war it stays.
"""
from game import C, Game

DEMO = dict(seed=0x0101, args='-D -D -C:N')
RULE = b'colonies-after-independence'


def game(rule):
    g = Game(**DEMO)
    assert g.lib.port_set_rule(RULE, rule) == 1, 'the rule is in the table'
    assert g.run_to(turn=4, kind=2)
    return g


def barred(g, flags):
    rec = g.game_record()
    old = rec.game_flags
    rec.game_flags = (old & ~(C.GAMEFLAG_INDEPENDENCE | C.GAMEFLAG_REVOLUTION_WON)) | flags
    try:
        return g.call('independence_bars_colonies')
    finally:
        rec.game_flags = old


def test_the_original_bars_colonies_from_the_declaration_to_the_end():
    g = game(0)
    with g:
        assert barred(g, 0) == 0, 'before the Declaration'
        assert barred(g, C.GAMEFLAG_INDEPENDENCE) == 1, 'in the war'
        assert barred(g, C.GAMEFLAG_INDEPENDENCE | C.GAMEFLAG_REVOLUTION_WON) == 1, \
            'and after it is won, as in the original'


def test_the_option_ends_the_ban_when_the_war_is_won():
    g = game(1)
    with g:
        assert barred(g, 0) == 0, 'before the Declaration'
        assert barred(g, C.GAMEFLAG_INDEPENDENCE) == 1, 'still none in the war'
        assert barred(g, C.GAMEFLAG_INDEPENDENCE | C.GAMEFLAG_REVOLUTION_WON) == 0, 'free once it is won'
