"""The Custom House and the boycotts (issue #19).

The original's Custom House sells a ticked good although Parliament boycotts it (the rule option
custom-house-obeys-boycotts at 0: src/port/rules.h). At 1, a human's Custom House keeps a
boycotted good in store, keeps its tick, and sells it again once the boycott ends; after the
Declaration it sells everything, as before. A computer player's is never held.

Each test takes a colony of the seeded demo, gives it a Custom House, muskets in store and
ticked, makes its owner human, and runs the colony's turn (new_turn_colony).
"""
from game import C, Game

DEMO = dict(seed=0x0101, args='-D -D -C:N')
RULE = b'custom-house-obeys-boycotts'


def signed(v, bits):
    """v as the record's signed field of that many bits holds it"""
    v &= (1 << bits) - 1
    return v - (1 << bits) if v >> (bits - 1) else v


def bit(field, n, on, bits):
    """field (an array of int8 or int16) with bit n set or cleared, n counted over the array"""
    k, b = n // bits, 1 << (n % bits)
    field[k] = signed(field[k] | b if on else field[k] & ~b, bits)


def custom_house(g, human=True, boycott=True, stock=180):
    """a colony set up to sell muskets: its index and its owner"""
    i = next((i for i in range(g.game_record().colony_count) if g.colony(i).nation < 4), None)
    assert i is not None, 'the demo has a European colony'
    col = g.colony(i)
    who = col.nation
    bit(col.flags, C.BUILDING_CUSTOM_HOUSE, True, 8)
    m = C.GOODS_MUSKETS
    bit(col.flags2, m, True, 8)                                         # ticked in the CUSTOM dialog
    col.ai_flags = col.ai_flags & ~(C.COLONY_AI_BESIEGED | C.COLONY_AI_BLOCKADED) & 0xff
    col.stock[m] = stock
    g.nation_text(who).control = C.CONTROL_HUMAN if human else 1
    nat = g.nation_record(who)
    nat.boycott = signed(nat.boycott | (1 << m) if boycott else nat.boycott & ~(1 << m), 16)
    return i, who


def turn(g, i, who):
    """the colony's turn: its muskets after, and the gold its owner gained"""
    gold = g.nation_record(who).gold
    g.call('new_turn_colony', i)
    return g.colony(i).stock[C.GOODS_MUSKETS], g.nation_record(who).gold - gold


def game(rule):
    g = Game(**DEMO)
    assert g.lib.port_set_rule(RULE, rule) == 1, 'the rule is in the table'
    return g


def test_the_original_sells_boycotted_goods():
    with game(0) as g:
        g.run_to(turn=20, kind=2)
        i, who = custom_house(g)
        stock, gold = turn(g, i, who)
        assert stock == 50, 'sold down to 50, boycott or not (%d)' % stock
        assert gold > 0, 'and paid for'


def test_obeying_a_boycotted_good_stays_in_store():
    with game(1) as g:
        g.run_to(turn=20, kind=2)
        i, who = custom_house(g)
        stock, gold = turn(g, i, who)
        assert stock >= 100, 'muskets kept (%d)' % stock
        assert gold == 0, 'nothing sold (%d gold)' % gold
        m = C.GOODS_MUSKETS
        assert g.colony(i).flags2[m >> 3] & (1 << (m & 7)), 'the tick stays'


def test_obeying_selling_starts_again_when_the_boycott_ends():
    with game(1) as g:
        g.run_to(turn=20, kind=2)
        i, who = custom_house(g)
        turn(g, i, who)
        nat = g.nation_record(who)
        nat.boycott = signed(nat.boycott & ~(1 << C.GOODS_MUSKETS), 16)   # the arrears paid
        stock, gold = turn(g, i, who)
        assert stock == 50 and gold > 0, 'sold once the boycott is lifted (%d, %d gold)' % (stock, gold)


def test_obeying_a_good_not_boycotted_is_sold():
    with game(1) as g:
        g.run_to(turn=20, kind=2)
        i, who = custom_house(g, boycott=False)
        stock, gold = turn(g, i, who)
        assert stock == 50 and gold > 0, (stock, gold)


def test_obeying_after_the_declaration_everything_is_sold():
    with game(1) as g:
        g.run_to(turn=20, kind=2)
        i, who = custom_house(g)
        g.game_record().game_flags = signed(g.game_record().game_flags | C.GAMEFLAG_INDEPENDENCE, 16)
        stock, gold = turn(g, i, who)
        assert stock == 50 and gold > 0, 'Europe is closed, the boycott with it (%d, %d gold)' % (stock, gold)


def test_obeying_a_computer_players_custom_house_is_not_held():
    with game(1) as g:
        g.run_to(turn=20, kind=2)
        i, who = custom_house(g, human=False)
        g.call('set_colony', i)
        # a good the computer's own choice sells (ai_sell, not the dialog's ticks), boycotted
        good = next((n for n in range(16) if n != C.GOODS_FOOD and g.call('ai_sell', n)), None)
        assert good is not None, 'the computer sells something'
        nat = g.nation_record(who)
        nat.boycott = signed(nat.boycott | (1 << good), 16)
        g.colony(i).stock[good] = 180
        assert not g.call('custom_held', good), 'never held for a computer player, boycotted or not'
        g.call('new_turn_colony', i)
        assert g.colony(i).stock[good] == 50, 'sold as the original sells (%d)' % g.colony(i).stock[good]
