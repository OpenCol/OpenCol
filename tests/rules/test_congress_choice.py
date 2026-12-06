"""The Founding Father choice's cards (src/port/congress_choice.h).

Each candidate's card shows his face, a line on what he does and, for eight fathers, what he would
change now. The cards answer the same question as the original's popup, with the same keys: the
same keys must choose the same fathers, ask the same questions and leave the same game, and the
"now" lines only read.
"""
import ctypes

from game import C, Game

DEMO = dict(seed=0x0101, args='-D -D -C:N')     # the debug demo: four computer players


def text(g, fn, *args):
    buf = ctypes.create_string_buffer(256)
    f = getattr(g.lib, fn)
    f.argtypes = [ctypes.c_int16] * len(args) + [ctypes.c_char_p, ctypes.c_int]
    f(*args, buf, 256)
    return buf.value.decode('latin-1')


def state(g):
    """the game: the data segment and the native tables (units, colonies, tribes, nations, the game)"""
    L = g.lib
    rows = []
    for name, size in (('g_terrain_and_units', 4000 * 0x1c), ('g_tribes_and_colonies', 8 * 0x4e + 48 * 0xca),
                       ('g_nation_rows', 4 * 0x13c), ('g_game_and_settlements', 0x8e + 4 * 0x34 + 14 + 84 * 0x12)):
        rows.append(bytes((ctypes.c_uint8 * size).in_dll(L, name)))
    return bytes(g.mem[g._ds.value * 16:g._ds.value * 16 + 0xa8b0]), rows


def test_every_father_has_a_summary_and_a_face():
    with Game(**DEMO) as g:
        assert g.run_to(kind=2)
        g.lib.congress_face.argtypes = [ctypes.c_int16, ctypes.c_char_p, ctypes.c_char_p]
        for f in range(C.FATHER_COUNT):
            s = text(g, 'congress_summary_text', f)
            assert s and len(s) <= 62 and s.isascii(), (f, s)
            px, pal = ctypes.create_string_buffer(400), ctypes.create_string_buffer(768)
            assert g.lib.congress_face(f, px, pal) == 1, 'CC-%02d.SS read' % f
            drawn = sum(1 for b in px.raw if b != 0xfd)
            assert drawn > 200, 'father %d: a face, not an empty corner (%d pixels)' % (f, drawn)
            assert max(pal.raw) < 64, 'a 6-bit VGA palette'


def test_the_now_lines_count_what_the_player_can_see():
    with Game(**DEMO) as g:
        assert g.run_to(turn=60, kind=2)
        n = 0
        nation = g.nation_record(n)
        now = lambda f: text(g, 'congress_now_text', n, f)  # noqa: E731
        before = state(g)
        for f in range(C.FATHER_COUNT):
            now(f)
        assert state(g) == before, 'the lines only read'
        # Fugger: the boycotts, by name
        nation.boycott = 0
        assert now(C.FATHER_JAKOB_FUGGER) == ''
        nation.boycott = 1 << C.GOODS_CLOTH | 1 << C.GOODS_RUM
        line = now(C.FATHER_JAKOB_FUGGER)
        assert line.startswith('Lifts 2 boycotts: ') and line.count(',') == 1 and 'Cloth' in line, line
        nation.boycott = 0
        # Paine: the tax
        nation.tax = 40
        assert now(C.FATHER_THOMAS_PAINE) == "Bells +40% at today's tax"
        nation.tax = 0
        assert now(C.FATHER_THOMAS_PAINE) == ''
        # Brewster: criminals and servants on the docks
        nation.recruit[0], nation.recruit[1], nation.recruit[2] = C.JOB_CRIMINAL, C.JOB_INDENTURED_SERVANT, C.JOB_COLONIST_ALT
        assert now(C.FATHER_WILLIAM_BREWSTER) == '2 of the 3 recruits on the docks are replaced'
        # La Salle and Revere: a colony of the nation's
        own = [c for c in range(g.game_record().colony_count) if g.colony(c).nation == n]
        assert own, 'by turn 60 nation 0 has a colony'
        for c in range(g.game_record().colony_count):    # every other colony out of the count
            col = g.colony(c)
            if col.nation == n:
                col.pop = 1
                col.stock[C.GOODS_MUSKETS] = 0
        col = g.colony(own[0])
        name = bytes(col.name).split(b'\0')[0].decode('latin-1')
        assert now(C.FATHER_LA_SALLE) == ''
        col.pop = 3
        col.flags[0] = col.flags[0] & ~1                   # no stockade (BUILDING_STOCKADE, bit 0)
        assert now(C.FATHER_LA_SALLE) == '%s gets a stockade now; it cannot be abandoned after' % name
        col.flags[0] = col.flags[0] | 1
        assert now(C.FATHER_LA_SALLE) == '', 'a colony with a stockade gets none'
        col.stock[C.GOODS_MUSKETS] = 50
        assert now(C.FATHER_PAUL_REVERE) == '%s holds 50+ muskets' % name
        # no line for the fathers whose effect is the same in every game
        for f in (C.FATHER_JOHN_PAUL_JONES, C.FATHER_FRANCISCO_DE_CORONADO, C.FATHER_ADAM_SMITH):
            assert now(f) == ''


# keys as the player presses them in the choice: the first row, a row down, around the top, Esc
# (the popup starts again), F1 (the Colonopedia, a key, then the choice again)
KEY_RUNS = ['enter', 'down enter', 'up enter', 'down down space', 'down esc down down enter',
            'down f1 enter enter']


def choices(on):
    """the fathers chosen for KEY_RUNS by the original's popup (on 0) or the cards (on 1), the
    questions asked, and the game left"""
    with Game(**DEMO) as g:
        assert g.run_to(turn=20, kind=2)
        g.lib.congress_details_show(on)
        g.nation_text(0).control = C.CONTROL_HUMAN
        g.dg.g_autoplay = 0                     # the demo's popups close themselves after 120 ticks
        start = len(g.decisions())
        out = []
        for keys in KEY_RUNS:
            g.nation_record(0).next_father = -1
            g.keys(keys)
            g.call('choose_freedom', 0)
            out.append(g.nation_record(0).next_father)
        asked = [(d['name'], d['nation'], d['answer']) for d in g.decisions(start)]
        return out, asked, state(g)[1]


def test_the_cards_choose_as_the_popup_does():
    popup, cards = choices(0), choices(1)
    assert popup[0] == cards[0], 'the same keys choose the same fathers: %s, %s' % (popup[0], cards[0])
    assert len(set(popup[0])) > 1, 'the runs choose more than one father'
    assert popup[1] == cards[1], 'the same questions, the same answers'
    assert popup[2] == cards[2], 'the same game: no random number drawn, nothing written'


def test_the_cards_put_back_the_screen():
    import os
    import tempfile
    with Game(**DEMO) as g:
        assert g.run_to(turn=20, kind=2)
        g.dg.g_autoplay = 0
        g.nation_text(0).control = C.CONTROL_HUMAN
        shot = getattr(g.lib, '_Z17display_write_ppmPKc')
        shot.argtypes = [ctypes.c_char_p]
        tmp = tempfile.mkdtemp(prefix='opencol-congress-')
        before, after = os.path.join(tmp, 'before.ppm'), os.path.join(tmp, 'after.ppm')
        shot(before.encode())
        g.keys('down enter')
        g.lib.congress_choose.argtypes = [ctypes.c_int16, ctypes.POINTER(ctypes.c_int16)]
        g.lib.congress_choose.restype = ctypes.c_int16
        assert g.lib.congress_choose(0, (ctypes.c_int16 * 5)(0, 5, 10, 15, 20)) == 2, 'the second card'
        shot(after.encode())
        assert open(before, 'rb').read() == open(after, 'rb').read(), 'what the cards covered is put back'
