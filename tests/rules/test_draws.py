"""Drawing that changes nothing (docs/render-plan.md): each pure draw, called in a game, under
OPENCOL_DRAW_CHECK=1, which stops the run at a draw that changes the game's state; and what a pure
draw draws is what the original's drawing draws."""
import os

os.environ['OPENCOL_DRAW_CHECK'] = '1'          # before the port is loaded (Game)

from game import Game                            # noqa: E402

DEMO = dict(seed=0x0101, args='-D -D -C:N')
REPORTS = {1: 'indian', 2: 'religious', 3: 'continental', 4: 'labor', 5: 'economic', 6: 'colony',
           7: 'naval', 8: 'foreign'}                # screens.h: REPORT_INDIAN .. REPORT_FOREIGN


def screen(g):
    """the 320 x 200 screen the pages are drawn on (A000)"""
    return bytes(g.mem[0xa0000:0xa0000 + 64000])


def test_the_map_screen_and_the_sidebar_drawn_change_nothing():
    with Game(**DEMO) as g:
        g.run_to(turn=30, kind=2)
        g.call('main_screen_draw')
        g.call('status_draw', 0, 0)


def test_europe_and_a_colony_drawn_change_nothing():
    with Game(**DEMO) as g:
        g.run_to(turn=30, kind=2)
        g.call('set_europe', 0)
        g.call('europe_screen_draw')
        c = next(i for i in range(g.game_record().colony_count) if g.colony(i).nation == 0)
        g.call('set_colony', c)
        g.call('colony_screen_draw')
        assert g.dg.g_cur_colony_idx == c, 'the current colony given back'


def test_the_game_plays_on_after_pure_draws():
    with Game(**DEMO) as g:
        g.run_to(turn=20, kind=2)
        g.call('main_screen_draw')
        assert g.run_to(turn=25, kind=2)


def test_a_pure_draw_draws_what_the_original_draws():
    """A colony's screen drawn purely after another colony's yields were computed: the yields
    and the colonists' order are computed for it, drawn, and given back -- the original's picture"""
    with Game(**DEMO) as g:
        g.run_to(turn=60, kind=2)
        mine = [i for i in range(g.game_record().colony_count) if g.colony(i).nation == 0]
        assert len(mine) >= 2, 'two colonies to draw'
        first, last = mine[0], mine[-1]
        g.call('set_colony', last)
        g.call('colony_panels_reset', 1)        # the original's drawing (its updates are the game's)
        original = screen(g)
        g.call('set_colony', first)
        g.call('colony_panels_reset', 1)        # another colony's yields computed
        g.call('set_colony', last)
        g.call('colony_screen_draw')
        assert screen(g) == original
        assert g.dg.g_cur_colony_idx == last


def test_every_report_page_drawn_changes_nothing():
    with Game(**DEMO) as g:
        g.run_to(turn=60, kind=2)
        pages = {}
        for r, name in REPORTS.items():
            n = 0
            while g.call('reports_draw', r, 0, n) == 1:
                drawn = screen(g)
                assert g.call('reports_draw', r, 0, n) == 1 and screen(g) == drawn, name + ': the same twice'
                n += 1
                assert n < 50, name + ': no end of pages'
            pages[name] = n
        assert all(pages.values()), pages      # every report has a first page
        assert pages['economic'] >= 2 and pages['colony'] >= 2, pages   # trade + cargo; garrisons + liberty
        assert g.call('labor_detail_draw', 0, 0) == 1
        assert g.call('reports_draw', 0, 0, 0) == 0 and g.call('reports_draw', 9, 0, 0) == 0
        assert g.call('reports_draw', 1, 4, 0) == 0
        assert g.run_to(turn=62, kind=2), 'the game goes on'
