"""The player's choices, asked through one door (src/port/decisions.h, docs/decisions-plan.md).

A rule that waits for the player's choice asks a question by its id (src/port/questions.h). A
test answers it by that id, with no key script: the popup is never shown, and the rule goes on
with the answer. Unanswered, the original's popup asks, as in the Classic game; either way the
question is logged with what it was about and its answer.

The game is the debug demo (four computer players); a test makes one nation human. Messages that
decide nothing still show their popups: g_autoplay closes them by themselves.
"""
from game import C, Game

DEMO = dict(seed=0x0101, args='-D -D -C:N')     # the debug demo: four computer players


def human_with_a_colony(g):
    """a nation with a colony, made the human's: (nation, colony)"""
    d = g.dg
    for c in range(g.game_record().colony_count):
        n = g.colony(c).nation
        if n < 4:
            g.nation_text(n).control = C.CONTROL_HUMAN
            g.game_record().player_nation = g.game_record().view_nation = n
            d.g_autoplay = 1                    # the messages close by themselves
            return n, c
    raise AssertionError('no European colony')


def tax_raise(g, answer):
    """the King raises the tax by 5 with furs the colony's goods at stake, answered by id:
    (nation, colony, the tax before)"""
    n, c = human_with_a_colony(g)
    for i in range(g.game_record().colony_count):      # one colony of the nation's counts: c
        col = g.colony(i)
        if col.nation == n:
            col.status = col.status & ~0x40
    col = g.colony(c)
    col.status = col.status | 0x40
    for k in range(16):
        col.stock[k] = 0
        g.nation_record(n).trade_tons[k] = 0
    col.stock[C.GOODS_FURS] = 150
    g.nation_record(n).trade_tons[C.GOODS_FURS] = 50000
    g.nation_record(n).boycott = 0
    g.nation_record(n).tax = 10
    g.call('set_europe', n)
    if answer is not None:
        g.answer(C.Q_TAX_RAISE, answer)
    g.call('raise_taxes', 'KINGRAISE', 5)
    return n, c


def asked(g, question):
    return [q for q in g.decisions() if q['question'] == question]


def test_a_tax_raise_accepted_by_id():
    with Game(**DEMO) as g:
        g.run_to(turn=40, kind=2)
        n, c = tax_raise(g, 1)
        assert g.nation_record(n).tax == 15, 'accepted: the tax is raised by 5'
        assert g.nation_record(n).boycott == 0, 'accepted: no boycott'
        assert g.colony(c).stock[C.GOODS_FURS] == 150, 'accepted: the furs stay'
        q = asked(g, C.Q_TAX_RAISE)
        assert len(q) == 1 and q[0]['by'] == 'answerer', 'asked once, answered by the test'
        assert (q[0]['nation'], q[0]['colony'], q[0]['goods'], q[0]['amount'], q[0]['answer']) == \
            (n, c, C.GOODS_FURS, 5, 1), 'the question says what it is about: %r' % q[0]


def test_a_tax_raise_refused_by_id():
    with Game(**DEMO) as g:
        g.run_to(turn=40, kind=2)
        n, c = tax_raise(g, 2)
        assert g.nation_record(n).tax == 10, 'refused: the tax stays'
        assert g.nation_record(n).boycott == 1 << C.GOODS_FURS, 'refused: the furs are boycotted'
        assert g.colony(c).stock[C.GOODS_FURS] == 50, 'refused: 100 furs thrown in the harbour'
        assert asked(g, C.Q_TAX_RAISE)[0]['answer'] == 2


def test_a_question_nobody_answers_is_the_popups():
    with Game(**DEMO) as g:
        g.run_to(turn=40, kind=2)
        n, c = tax_raise(g, None)               # no answer: the original's popup, closed by autoplay on its first item
        q = asked(g, C.Q_TAX_RAISE)
        assert len(q) == 1 and q[0]['by'] == 'popup', 'the popup asked it'
        assert q[0]['answer'] == 1 and g.nation_record(n).tax == 15, 'its first item, accepted: the raise stands'


def declare(g, answer):
    n, c = human_with_a_colony(g)
    g.game_record().rebel_sentiment = 60
    g.game_record().tutorial_flags = g.game_record().tutorial_flags & 0x7fff
    g.answer(C.Q_DECLARE_INDEPENDENCE, answer)
    g.call('liberty_declared')
    return n


def test_independence_declared_by_id():
    with Game(**DEMO) as g:
        g.run_to(turn=40, kind=2)
        declare(g, 2)
        assert g.game_record().game_flags & C.GAMEFLAG_INDEPENDENCE, 'yes: independence is declared'
        q = asked(g, C.Q_DECLARE_INDEPENDENCE)
        assert len(q) == 1 and q[0]['by'] == 'answerer' and q[0]['answer'] == 2


def test_independence_not_declared_by_id():
    with Game(**DEMO) as g:
        g.run_to(turn=40, kind=2)
        declare(g, 1)
        assert not g.game_record().game_flags & C.GAMEFLAG_INDEPENDENCE, 'no: nothing is declared'
        assert asked(g, C.Q_DECLARE_INDEPENDENCE)[0]['answer'] == 1


def found_a_colony(g, answer, name):
    """the first nation's turn 40, made the human's: a free colonist founds a colony, its name
    answered by id. (the colonist, the colony count before)"""
    g.run_to(turn=40, kind=2, nation=0)
    d = g.dg
    n = g.game_record().turn_nation
    g.nation_text(n).control = C.CONTROL_HUMAN
    g.game_record().view_nation = g.game_record().player_nation = n
    d.g_autoplay = 1
    for u in range(g.game_record().unit_count):
        unit = g.unit(u)
        if unit.flags & 0xf == n and unit.type == C.UNIT_COLONISTS and unit.x < 0xec \
                and g.call('is_colony', unit.x, unit.y) < 0:
            break
    else:
        raise AssertionError('no free colonist')
    count = g.game_record().colony_count
    g.answer(C.Q_COLONY_NAME, answer, text=name)
    g.call('perform_orders_build', u)
    return u, count


def test_a_colony_named_by_id():
    with Game(**DEMO) as g:
        u, count = found_a_colony(g, 0, 'Freedonia')
        assert g.game_record().colony_count == count + 1, 'named: the colony is founded'
        name = bytes(g.colony(count).name).split(b'\0')[0]
        assert name == b'Freedonia', 'the name answered: %r' % name
        q = asked(g, C.Q_COLONY_NAME)
        assert len(q) == 1 and q[0]['unit'] == u and q[0]['text'] == 'Freedonia' and q[0]['by'] == 'answerer'


def test_a_colony_not_named_is_not_founded():
    with Game(**DEMO) as g:
        u, count = found_a_colony(g, -1, '')
        assert g.game_record().colony_count == count, 'Esc: no colony'
        assert asked(g, C.Q_COLONY_NAME)[0]['answer'] == -1
