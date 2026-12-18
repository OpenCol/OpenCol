"""Goods bartered in a foreign colony go into the holds like any other load (foreign_cargo,
src/game/ai/foreign_scout.cpp): a fix, always on, not a rule option.

With Jan de Witt a ship trades a hold in a foreign colony at peace: sold for gold, or bartered for
the colony's goods. The original wrote the bartered goods over the traded hold, so a ship that
already carried some of them came away with two part-full holds of one goods (two holds of trade
goods, 50 and 30), which no other way of loading makes: stow_cargo tops up the hold already
carrying the goods first. Now the barter is stowed the same way.

The test makes one European nation of the seeded demo human, at peace with another and with Jan de
Witt, and sends a galleon carrying 50 trade goods and 100 furs into the other's colony, which has
only 30 trade goods to offer, bartering the furs.
"""
from game import C, Game

DEMO = dict(seed=0x0101, args='-D -D -C:N')
TRADE, FURS = C.GOODS_TRADE_GOODS, C.GOODS_FURS


def two_nations(g):
    """a colony of one European nation and another European nation: (colony, its nation, the
    other)"""
    for c in range(g.game_record().colony_count):
        n = g.colony(c).nation
        if n < 4:
            return c, n, next(o for o in range(4) if o != n)
    raise AssertionError('no European colony')


def test_bartered_goods_top_up_the_hold_already_carrying_them():
    with Game(**DEMO) as g:
        assert g.run_to(turn=20, kind=2)
        c, them, me = two_nations(g)
        g.nation_text(me).control = C.CONTROL_HUMAN
        g.game_record().player_nation = g.game_record().view_nation = me
        g.dg.g_autoplay = 1
        g.call('set_father', me, C.FATHER_JAN_DE_WITT, 1)
        g.call('set_treaty', me, them, g.call('get_treaty', me, them) | C.TREATY_PEACE)
        col = g.colony(c)
        for k in range(16):
            col.stock[k] = 0
        col.stock[TRADE] = 30
        u = g.call('create_unit', C.UNIT_GALLEON, me, col.x, col.y)
        assert u >= 0
        g.call('stow_cargo', u, TRADE, 50)
        g.call('stow_cargo', u, FURS, 100)
        assert g.unit(u).cargo_count == 2
        g.answer(C.Q_FOREIGN_TRADE_HOLD, 2)     # the furs, hold 1
        g.answer(C.Q_FOREIGN_TRADE, 1)          # barter them
        g.call('foreign_city', u, c)
        got = [q for q in g.decisions() if q['question'] == C.Q_FOREIGN_TRADE]
        assert len(got) == 1 and got[0]['answer'] == 1, 'the barter was offered and taken'
        assert col.stock[FURS] == 100, 'the colony took the furs'
        assert g.unit(u).cargo_count == 1, 'one hold of trade goods, not two part-full'
        assert g.call('get_cargo', u, 0) == TRADE
        amount = g.call('get_cargo_amount', u, 0)
        assert 50 < amount <= 80, 'the 50 aboard and what was bartered, in one hold: %d' % amount
