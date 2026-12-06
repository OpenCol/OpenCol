"""The die in the founding name box (src/port/colony_names.h).

With the die on, a computer player's colony takes a random free name of its power's list
(COLONY.TXT), and the list's count is not moved; the game's random numbers are the original's (the
names draw from a stream of OpenCol's). A human's box suggests the next free name in list order,
counted only when the colony is founded with it; a typed name, or Esc, gives it back. The die rolls
another free name, never the one shown. With it off, the names are the original's, in order.

The game is the debug demo (four computer players); a test makes one nation human.
"""
import ctypes
import os

from game import C, Game

DEMO = dict(seed=0x0101, args='-D -D -C:N')     # the debug demo: four computer players
SECTIONS = ['@ENGLISH', '@FRENCH', '@SPANISH', '@DUTCH']


def name_lists(g):
    """each power's list in COLONY.TXT, as get_colony_name reads it"""
    lists, cur = {}, None
    with open(os.path.join(g.game_dir, 'COLONY.TXT'), encoding='latin-1') as f:
        for line in f:
            line = line.strip()
            if line.startswith('@'):
                cur = SECTIONS.index(line) if line in SECTIONS else None
                if cur is not None:
                    lists[cur] = []
            elif cur is not None and line:
                lists[cur].append(line.split(',')[0][:23])
    return lists


def die(g, on):
    g.lib.colony_name_die_show(1 if on else 0)


def name_of(g, c):
    return bytes(g.colony(c).name).split(b'\0')[0].decode('latin-1')


def european_names(g):
    """[(nation, name)] of every European colony"""
    return [(g.colony(c).nation, name_of(g, c)) for c in range(g.game_record().colony_count)
            if g.colony(c).nation < 4]


def run_ai(on):
    """turn 40 of the demo with the die on or off: its colonies' names, the lists' counts and the
    rand() calls so far"""
    with Game(**DEMO) as g:
        die(g, on)
        g.run_to(turn=40, kind=2)
        return european_names(g), [g.nation_text(n).colony_names_used for n in range(4)], g.rand_calls, \
            name_lists(g)


def test_computer_players_take_random_free_names():
    on, used_on, rand_on, lists = run_ai(True)
    off, used_off, rand_off, _ = run_ai(False)
    assert len(on) >= 4 and len(on) == len(off), 'the same colonies: %r %r' % (on, off)
    assert rand_on == rand_off, "the game's own random numbers are the original's"
    for n in range(4):
        theirs = [name for nation, name in off if nation == n]
        assert theirs == lists[n][:len(theirs)], 'off: the list in order: %r' % theirs
    assert used_off == [len([1 for nation, _ in off if nation == n]) for n in range(4)]
    names = [name for _, name in on]
    assert len(set(names)) == len(names), 'every name free: %r' % names
    for nation, name in on:
        assert name in lists[nation], '%s: from its power\'s list' % name
    assert used_on == [0, 0, 0, 0], "a computer player's names leave the list's count"
    assert on != off, 'random names, not the list in order'


def human_founds(g, answer, name):
    """nation 0, made human at its turn 40, founds a colony with a free colonist, the name box
    answered by id: (the colony count before, the list's count before)"""
    g.run_to(turn=40, kind=2, nation=0)
    n = g.game_record().turn_nation
    g.nation_text(n).control = C.CONTROL_HUMAN
    g.game_record().view_nation = g.game_record().player_nation = n
    g.dg.g_autoplay = 1
    for u in range(g.game_record().unit_count):
        unit = g.unit(u)
        if unit.flags & 0xf == n and unit.type == C.UNIT_COLONISTS and unit.x < 0xec \
                and g.call('is_colony', unit.x, unit.y) < 0:
            break
    else:
        raise AssertionError('no free colonist')
    count, used = g.game_record().colony_count, g.nation_text(n).colony_names_used
    g.answer(C.Q_COLONY_NAME, answer, text=name)
    g.call('perform_orders_build', u)
    return n, count, used


def suggestion(g, n):
    """the name the box shows nation n: the next free one in list order"""
    taken = {name.lower() for _, name in european_names(g)}
    lists = name_lists(g)
    return next(x for x in lists[n][g.nation_text(n).colony_names_used:] if x.lower() not in taken)


def test_the_suggestion_taken_is_counted():
    with Game(**DEMO) as g:
        die(g, True)
        g.run_to(turn=40, kind=2, nation=0)
        want = suggestion(g, 0)
        index = name_lists(g)[0].index(want)
        n, count, used = human_founds(g, 0, want)
        assert g.game_record().colony_count == count + 1
        assert name_of(g, count) == want
        assert g.nation_text(n).colony_names_used == index + 1, 'the suggestion counted'


def test_a_typed_name_gives_the_suggestion_back():
    with Game(**DEMO) as g:
        die(g, True)
        n, count, used = human_founds(g, 0, 'Freedonia')
        assert name_of(g, count) == 'Freedonia'
        assert g.nation_text(n).colony_names_used == used, 'the suggestion given back'


def test_esc_gives_the_suggestion_back():
    with Game(**DEMO) as g:
        die(g, True)
        n, count, used = human_founds(g, -1, '')
        assert g.game_record().colony_count == count, 'Esc: no colony'
        assert g.nation_text(n).colony_names_used == used, 'the suggestion given back'


def test_without_the_die_the_suggestion_is_spent():
    with Game(**DEMO) as g:
        die(g, False)
        n, count, used = human_founds(g, 0, 'Freedonia')
        assert g.nation_text(n).colony_names_used == used + 1, "the original's: spent when shown"


def test_the_die_rolls_another_free_name():
    with Game(**DEMO) as g:
        die(g, True)
        g.run_to(turn=40, kind=2, nation=0)
        lists, taken = name_lists(g), {name for _, name in european_names(g)}
        free = [x for x in lists[0] if x not in taken]
        L = g.lib
        L.colony_name_die_roll.argtypes = [ctypes.c_char_p, ctypes.c_int16]
        buf = ctypes.create_string_buffer(suggestion(g, 0).encode(), 24)
        assert L.colony_name_die_roll(buf, 23) == 0, 'no die outside the founding box'
        L.colony_name_die_begin(0)
        seen = set()
        try:
            for _ in range(400):
                shown = buf.value
                assert L.colony_name_die_roll(buf, 23) == 1
                assert buf.value != shown, 'never the name shown'
                assert buf.value.decode('latin-1') in free, '%r: a free name of the list' % buf.value
                seen.add(buf.value)
        finally:
            L.colony_name_die_end()
        assert len(seen) == len(free), 'every free name in time: %d of %d' % (len(seen), len(free))
        assert L.colony_name_die_roll(buf, 23) == 0, 'no die after the box'
