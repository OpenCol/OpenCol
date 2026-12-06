"""The war's end on the wide map (KingRoom in src/game/start/game.cpp, end_of_game_events in
src/game/turn/turn.cpp).

When the King gives up, his throne room is drawn into g_europe_port. On the wide map that port is
a canvas outside DOS memory (canvas.h), so the throne room must be a page (PageScope): without
one, its picture was loaded through the canvas's fake address over the first memory control
block, and the next allocation stopped on "dos: the memory chain is broken at segment 08a2".

Each test runs the seeded demo to turn 40 on a wide screen, declares its player's independence
(revolution) and leaves the King too few troops to go on.
"""
from game import C, Game

DEMO = dict(seed=0x0101, args='-D -D -C:N')
PSP = 0x08a3


def chain(g):
    """the DOS memory chain from its first block: [(segment, kind)], kind 'M' or 'Z' when whole"""
    out, seg = [], PSP - 1
    for _ in range(64):
        a = seg << 4
        kind = chr(g.mem[a])
        out.append((seg, kind))
        if kind != 'M':
            break
        seg += 1 + (g.mem[a + 3] | g.mem[a + 4] << 8)
    return out


def won_war(w, h):
    g = Game(**DEMO)
    g.lib.port_wide(w, h)
    assert g.run_to(turn=40, kind=2)
    g.call('revolution')
    rec = g.game_record()
    assert rec.game_flags & C.GAMEFLAG_INDEPENDENCE, 'the war is on'
    rec.royal_forces[0] = rec.royal_forces[1] = rec.royal_forces[3] = 0  # regulars, cavalry, artillery
    return g


def test_king_gives_up_on_the_wide_map():
    for w, h in ((640, 400), (960, 600)):
        g = won_war(w, h)
        try:
            before = chain(g)
            assert before[-1][1] == 'Z', 'the chain is whole before'
            g.call('end_of_game_check')
            assert g.dg.g_independence_won == 1, 'the King gave up'
            after = chain(g)
            assert after[-1][1] == 'Z', 'the chain is whole after the throne room (%dx%d): %r' % (w, h, after[:3])
            assert after[0] == before[0]
        finally:
            g.finish()
