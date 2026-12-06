"""Colonists leaving a colony behind walls (the rule option colonists-may-leave-stockades,
src/port/rules.h; job_change_legal in src/game/colony/colony_screen.cpp; issue #18).

The original refuses a colonist an outside job (free colonist, soldier, pioneer and so on) in a
colony with a stockade, fort or fortress and 3 colonists or fewer, with KEEPSTOCKADE: such a colony
never shrinks below 3 by the player's choice, and is never abandoned. At 1 the walls change
nothing: colonists leave as from any colony, and the last one is asked ABANDON, as in FreeCol's
own rules. The siege still holds them (SIEGE), as in the original.

Each test takes a colony of 3 colonists in the seeded demo and gives it a stockade.
"""
from game import C, Game

DEMO = dict(seed=0x0101, args='-D -D -C:N')
RULE = b'colonists-may-leave-stockades'


def signed(v, bits):
    """v as the record's signed field of that many bits holds it"""
    v &= (1 << bits) - 1
    return v - (1 << bits) if v >> (bits - 1) else v


def game(rule):
    g = Game(**DEMO)
    assert g.lib.port_set_rule(RULE, rule) == 1, 'the rule is in the table'
    return g


def walled(g):
    """a European colony of 3 with a stockade, the colony screen's current: its index"""
    assert g.run_to(turn=20, kind=2)
    i = next((i for i in range(g.game_record().colony_count)
              if g.colony(i).nation < 4 and g.colony(i).pop == 3), None)
    assert i is not None, 'the demo has a European colony of 3'
    col = g.colony(i)
    k, b = C.BUILDING_STOCKADE // 8, 1 << (C.BUILDING_STOCKADE % 8)
    col.flags[k] = signed(col.flags[k] | b, 8)
    g.call('set_colony', i)
    assert g.call('has_building', C.BUILDING_STOCKADE)
    return i


def test_the_original_keeps_3_behind_a_stockade():
    with game(0) as g:
        walled(g)
        assert g.call('job_change_legal', 0, C.JOB_COLONIST) == C.JCHG_KEEP_STOCKADE
        assert g.call('job_change_legal', 0, C.JOB_PIONEER) == C.JCHG_KEEP_STOCKADE


def test_the_original_moves_colonists_inside_the_walls():
    """only leaving is refused: a job inside the colony is not"""
    with game(0) as g:
        walled(g)
        job = g.call('get_job', 0)
        other = C.JOB_FARMER if job != C.JOB_FARMER else C.JOB_FISHERMAN
        assert g.call('job_change_legal', 0, other) != C.JCHG_KEEP_STOCKADE


def test_the_option_lets_colonists_leave_and_the_last_abandons():
    with game(1) as g:
        i = walled(g)
        asked = g.decision_count()
        g.answer(C.Q_ABANDON_COLONY, 1)                # "abandon": yes
        left = 0
        while g.colony(i).pop > 1:
            pop = g.colony(i).pop
            assert g.call('job_change_legal', 0, C.JOB_COLONIST) == C.JCHG_OK
            assert g.call('try_to_set_job', 0, C.JOB_COLONIST) == 0
            assert g.colony(i).pop == pop - 1, 'one colonist left'
            left += 1
        assert left == 2, 'two left the colony of 3'
        assert g.call('job_change_legal', 0, C.JOB_COLONIST) == C.JCHG_ABANDON, 'the last is asked'
        assert g.call('try_to_set_job', 0, C.JOB_COLONIST) == 0
        assert g.colony(i).pop == 0, 'the colony is left empty, deleted when its screen closes'
        assert [d['name'] for d in g.decisions(asked)] == ['Q_ABANDON_COLONY']


def test_the_option_keeps_the_colony_when_abandoning_is_refused():
    with game(1) as g:
        i = walled(g)
        g.answer(C.Q_ABANDON_COLONY, 2)                # "abandon": no
        while g.colony(i).pop > 1:
            g.call('try_to_set_job', 0, C.JOB_COLONIST)
        assert g.call('try_to_set_job', 0, C.JOB_COLONIST) != 0
        assert g.colony(i).pop == 1, 'the last colonist stays'


def test_the_option_still_obeys_a_siege():
    """an enemy stronger beside the colony keeps everyone but soldiers and dragoons, walls or none"""
    with game(1) as g:
        i = walled(g)
        col = g.colony(i)
        enemy = next(n for n in range(4) if n != col.nation)
        g.call('treaty_off', col.nation, enemy, C.TREATY_PEACE)
        g.call('treaty_off', enemy, col.nation, C.TREATY_PEACE)
        for _ in range(4):
            g.call('create_unit', C.UNIT_ARTILLERY, enemy, col.x + 1, col.y)
        g.call('set_colony', i)
        assert g.call('job_change_legal', 0, C.JOB_COLONIST) == C.JCHG_SIEGE
        assert g.call('job_change_legal', 0, C.JOB_SOLDIER) != C.JCHG_SIEGE, 'soldiers may go out'
