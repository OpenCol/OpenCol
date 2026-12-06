"""OpenCol's scrolling lists (src/port/scroll_list.h): the naval report, in opencol, is one list that
scrolls; its rows are the original's, so the list scrolled by a page shows what the original's
last_page page shows, but for the bar (with a whole last_page page: a list stops scrolling when its last
row is at the bottom)."""
import ctypes
import os

os.environ['OPENCOL_DRAW_CHECK'] = '1'          # before the port is loaded (Game)

from game import C, Game                         # noqa: E402

DEMO = dict(seed=0x0101, args='-D -D -C:N')
REPORT_NAVAL = 7                                 # screens.h
SHIP_ROWS, TOP, BOTTOM, BAR_X = 7, 41, 180, 306  # reports.cpp's scrolled naval report: its rows' area, its bar


def screen(g):
    return bytes(g.mem[0xa0000:0xa0000 + 64000])


def outside_the_bar(s):
    return bytes(b for i, b in enumerate(s) if not (BAR_X <= i % 320 < BAR_X + 9 and TOP <= i // 320 < BOTTOM))


def opencol(g):
    """opencol's menus on (settings_enable), as opencol runs, not opencol-headless: the reports scroll"""
    ini = os.path.join(g.write, 'OPENCOL.INI')
    open(ini, 'w').close()
    enable = getattr(g.lib, '_Z15settings_enablePKcbbb')
    enable.argtypes = [ctypes.c_char_p, ctypes.c_bool, ctypes.c_bool, ctypes.c_bool]
    enable(ini.encode(), False, False, False)


def naval_game(g, pages=2):
    """a game whose nation 0 has whole pages of naval rows (pages or more), opencol's menus on:
    the rows' count"""
    g.run_to(turn=30, kind=2)
    sea = next((x, y) for y in range(10, 60) for x in range(5, 50) if g.call('terrain_is_ocean', x, y))
    rows = sum(1 for u in range(g.game_record().unit_count)        # reports.cpp's ship_report_lists
               if (g.unit(u).flags & 0xf) == 0
               and (C.UNIT_SHIP_FIRST <= g.unit(u).type <= C.UNIT_SHIP_LAST
                    or g.call('terrain_is_ocean', g.unit(u).x, g.unit(u).y)))
    more = (-rows) % SHIP_ROWS
    more += SHIP_ROWS * max(0, pages - (rows + more) // SHIP_ROWS)
    for k in range(more):
        g.call('create_unit', 13 + k % 5, 0, *sea)
    opencol(g)
    return rows + more


def report_after_call(g, name, *args):
    """report name opened with args, the last of them the script typed before its Esc: the screen"""
    *args, script = args
    g.keys((script + ' esc').strip())
    g.call(name, *args)
    return screen(g)


def report_after(g, script):
    """the naval report opened, script typed, Esc: the screen it ended on"""
    g.keys(script + ' esc')
    g.call('reports_ship', 0)
    return screen(g)


def test_the_naval_report_scrolled_to_its_end_shows_the_originals_last_page():
    with Game(**DEMO) as g:
        rows = naval_game(g)
        last = rows // SHIP_ROWS - 1             # the original's last page, the list's end
        assert g.call('reports_draw', REPORT_NAVAL, 0, last) == 1
        last_page = screen(g)
        scrolled = report_after(g, 'end')
        assert scrolled != last_page, 'the bar is drawn'
        assert outside_the_bar(scrolled) == outside_the_bar(last_page)


def test_the_bar_moves_the_naval_report_as_the_keys_do():
    """the down arrow a row, the thumb dragged to the track's end the end (and neither closes it)"""
    with Game(**DEMO) as g:
        naval_game(g, pages=3)
        x = BAR_X + 4
        top = report_after(g, '')
        assert report_after(g, 'down') != top and report_after(g, 'end') != report_after(g, 'end pgup') != top
        assert report_after(g, 'click@%d,%d ' % (x, BOTTOM - 3) * 3) == report_after(g, 'down down down')
        assert report_after(g, 'drag@%d,%d,%d,%d' % (x, TOP + 12, x, BOTTOM - 1)) == report_after(g, 'end')
        assert report_after(g, 'end click@%d,%d' % (x, TOP + 12)) == report_after(g, 'end pgup')


def test_a_view_between_rows_draws_nothing_outside_the_rows_area():
    """the thumb dragged a few pixels: the view stops part way into a row, and the rows cut at the
    area's edges spill nothing onto the title, the heads, the bottom line or OK"""
    with Game(**DEMO) as g:
        naval_game(g, pages=3)
        x = BAR_X + 4
        top = report_after(g, '')
        between = report_after(g, 'drag@%d,%d,%d,%d' % (x, TOP + 12, x, TOP + 19))
        assert between != top
        outside = lambda s: s[:TOP * 320] + s[BOTTOM * 320:]            # noqa: E731
        assert outside(between) == outside(top)
        rows = [between[y * 320:y * 320 + BAR_X] for y in range(TOP, BOTTOM)]
        lines = [y for y, r in zip(range(TOP, BOTTOM), rows) if r.count(r[150]) > 250 and r[150] == top[40 * 320 + 150]]
        assert lines and all((y - 40) % 20 for y in lines), 'the rows\' lines are off the page\'s 20-pixel grid'


REPORT_ECONOMIC, REPORT_COLONY = 5, 6           # screens.h


def ppm(path):
    return open(path, 'rb').read()


def test_each_scrolled_report_opens_on_the_originals_first_page():
    """the colonies' garrisons and liberty, the colonies' cargo and the ships: a game's few rows, no
    bar, so the scrolled list's first view is the original's first page itself, and Enter moves on to
    the report's next part as a key did"""
    with Game(**DEMO) as g:
        g.run_to(turn=30, kind=2)
        colonies = sum(1 for c in range(g.game_record().colony_count) if g.colony(c).nation == 0)
        assert 0 < colonies <= 9, 'a page of colonies'
        write = getattr(g.lib, '_Z17display_write_ppmPKc')
        write.argtypes = [ctypes.c_char_p]
        shots = os.path.join(g.write, 'shot')

        def original(report, page):
            assert g.call('reports_draw', report, 0, page) == 1
            path = os.path.join(g.write, 'page-%d-%d.ppm' % (report, page))
            write(path.encode())
            return ppm(path)

        expected = [original(REPORT_COLONY, 0), original(REPORT_COLONY, 1), original(REPORT_ECONOMIC, 1),
                    original(REPORT_NAVAL, 0)]
        opencol(g)
        os.environ['OPENCOL_SHOTS'] = shots
        g.keys('enter esc enter esc esc')       # garrisons, liberty; European trade, colonies; ships
        g.call('colony_military_report', 0)
        g.call('reports_econ', 0)
        g.call('reports_ship', 0)
        seen = [ppm('%s-%04d.ppm' % (shots, k)) for k in (0, 1, 3, 4)]
        names = ['garrisons', 'liberty', 'colonies\' cargo', 'ships']
        for name, a, b in zip(names, seen, expected):
            assert a == b, name


def game_state(g):
    """what a report's updates may change: the units, the colonies, the current colony"""
    from game import records
    size, terrain = records()['Unit'].size, 29 * records()['TerrainRec'].size
    rows = (ctypes.c_uint8 * (terrain + size * 4000)).in_dll(g.lib, 'g_terrain_and_units')
    units = bytes(rows[terrain:terrain + size * g.game_record().unit_count])
    first, cs = 8 * records()['Tribe'].size, records()['Colony'].size
    colonies = bytes(g._tribes_and_colonies()[first:first + cs * g.game_record().colony_count])
    return units, colonies, g.dg.g_cur_colony_idx


def test_a_scrolled_report_leaves_the_game_as_the_originals_pages_do():
    """the garrisons sort each colony's stack, the liberty report computes each colony's yields, every
    report leaves the last colony current: the scrolled reports make these updates once, in the
    original's order, and draw purely"""
    for report, keys in (('colony_military_report', 'enter esc'), ('reports_econ', 'enter esc'), ('reports_ship', 'esc')):
        after = []
        for scrolled in (False, True):
            with Game(**DEMO) as g:
                g.run_to(turn=30, kind=2)
                if scrolled:
                    opencol(g)
                g.keys(keys)
                g.call(report, 0)
                after.append(game_state(g))
        assert after[0] == after[1], report


def test_the_map_chooser_scrolls_its_files_in_one_popup():
    """choose_file (Load a custom map) in opencol: every .MP file in one popup that scrolls, not pages of
    ten with "(More)" items; the keys take any of them, the first, the last, one below the window"""
    with Game(**DEMO) as g:
        g.run_to(turn=30, kind=2)
        for k in range(14):
            open(os.path.join(g.write, 'MAP%02d.MP' % k), 'wb').close()
        opencol(g)

        def choose(keys):
            out = ctypes.create_string_buffer(16)
            g.keys(keys)
            got = g.call('choose_file', b'GAME', b'MAPTOLOAD', b'*.MP', out)
            return got, out.value.decode()

        first, last, twelfth = choose('enter'), choose('end enter'), choose(' '.join(['down'] * 12 + ['enter']))
        assert first[0] == 0 and twelfth[0] == 12 and last[0] >= 13, (first, twelfth, last)
        assert len({first[1], twelfth[1], last[1]}) == 3 and all(n.endswith('.MP') for n in (first[1], last[1]))
        assert choose('esc') == (-1, '')


def test_go_to_lists_every_port_in_one_popup_that_scrolls():
    """ask_port (Go to) in opencol: past 11 places, one popup that scrolls, not pages of 10 with "More";
    each place is its colony's key, the first, the last and Esc as the original's"""
    with Game(**DEMO) as g:
        g.run_to(turn=10, kind=2)
        unit = next(u for u in range(g.game_record().unit_count) if (g.unit(u).flags & 0xf) == 0
                    and g.unit(u).x < 0xec and not g.call('terrain_is_ocean', g.unit(u).x, g.unit(u).y)
                    and not C.UNIT_SHIP_FIRST <= g.unit(u).type <= C.UNIT_SHIP_LAST)
        home = g.call('continent_at', g.unit(unit).x, g.unit(unit).y)
        made = 0
        for y in range(3, 68, 2):                # free land on the unit's continent, 2 apart
            for x in range(3, 54, 2):
                if made < 14 and not g.call('terrain_is_ocean', x, y) and g.call('continent_at', x, y) == home \
                        and g.call('is_colony', x, y) < 0 and g.call('find_village', x, y) < 0:
                    made += g.call('create_colony', 0, x, y, -1) >= 0
        ports = [c for c in range(g.game_record().colony_count) if g.call('valid_port', c, unit)]
        assert len(ports) > 11, 'more places than a page'
        opencol(g)

        def go(keys):
            g.keys(keys)
            return g.call('ask_port', unit, -1, 0, 0)

        assert go('enter') == ports[0]
        assert go('end enter') == ports[-1]
        assert go(' '.join(['down'] * 11 + ['enter'])) == ports[11]
        assert go('esc') == -1


def test_the_route_list_past_twelve_scrolls_open_on_the_current_route():
    """45 routes (raised limits) in opencol: one popup, 12 at a time, open on the current route, which
    Enter takes; End and Home reach the ends"""
    from test_limits import make_routes
    with Game(**DEMO) as g:
        g.run_to(turn=10, kind=2)
        assert g.set_limits(routes=100)
        make_routes(g, 45)
        opencol(g)
        for cur in (5, 25, 37, 44):
            g.keys('enter@50')
            assert g.call('route_get', 0, cur, b'TRADESELECT') == cur, 'route %d chosen first' % cur
        g.keys('end enter')
        assert g.call('route_get', 0, 3, b'TRADESELECT') == 44
        g.keys('home down enter')
        assert g.call('route_get', 0, 30, b'TRADESELECT') == 1


def next_key(g):
    """the next key the script has, once its polls have passed"""
    for _ in range(1000):
        if g.call('key_ready'):
            return g.call('key_get')
    return None


def test_esc_leaves_a_two_part_report_and_ok_goes_on():
    """the garrisons' Esc leaves the colony report and the European trade's the trade report: their
    second part never opens, so the key typed after Esc is still there to read; OK and Enter go on
    to the second part, which takes that key"""
    with Game(**DEMO) as g:
        g.run_to(turn=30, kind=2)
        opencol(g)
        for report in ('colony_military_report', 'reports_econ'):
            g.keys('esc x')
            g.call(report, 0)
            assert next_key(g) == ord('x'), report + ': Esc left it'
            g.keys('enter esc x')                # Enter, then the second part's Esc
            g.call(report, 0)
            assert next_key(g) == ord('x'), report + ': Enter went on'
        g.keys('click@300,190 esc x')            # OK on the garrisons, then Esc on the liberty
        g.call('colony_military_report', 0)
        assert next_key(g) == ord('x'), 'OK went on'


def test_the_labor_report_lists_every_colony_of_a_specialty_not_the_first_30():
    """a free colonist in each of 36 colonies: the original's page stops at 10 lines of 3; the
    scrolled one opens on that page and scrolls on to the last colonies"""
    from test_limits import found_colonies
    with Game(**DEMO) as g:
        g.run_to(turn=10, kind=2)
        for c, x, y in found_colonies(g, g.game_record().colony_count + 36):
            g.call('create_unit', C.UNIT_COLONISTS, 0, x, y)
        assert g.call('labor_detail_draw', 0, C.JOB_COLONIST) == 1
        page = screen(g)
        opencol(g)
        top, bottom, bar = 65, 155, 310       # reports.cpp's LABOR_*: 10 lines of 9; the bar
        inside = lambda s: [s[y * 320:y * 320 + bar] for y in range(top, bottom)]   # noqa: E731
        outside = lambda s: s[:top * 320] + s[bottom * 320:]                    # noqa: E731
        first = report_after_call(g, 'extended_labor_report', 0, C.JOB_COLONIST, 0, '')
        assert inside(first) == inside(page), 'the first 10 lines: the original\'s'  # (its total: the header's)
        end = report_after_call(g, 'extended_labor_report', 0, C.JOB_COLONIST, 0, 'end')
        assert inside(end) != inside(first) and outside(end) == outside(first)


def test_the_sidebars_units_scroll_with_the_wheel_not_cut_off():
    """14 units on the cursor's square: the original's sidebar stops at its bottom with "+ More +";
    opencol's draws the same first rows, the rest below them in a list the wheel scrolls (the test
    turns it with port_wheel), and nothing else in the panel moves"""
    with Game(**DEMO) as g:
        g.run_to(turn=10, kind=2)
        sea = next((x, y) for y in range(10, 60) for x in range(5, 50) if g.call('terrain_is_ocean', x, y))
        n = g.dg.g_game.view_nation              # (the sidebar lists the viewing nation's units)
        for k in range(14):
            g.call('create_unit', 13 + k % 5, n, *sea)
        g.dg.g_cursor_x, g.dg.g_cursor_y = sea
        g.dg.g_game.view_mode = 1                # view mode: every unit of the square listed
        g.call('status_redraw', 1, 0)
        original = screen(g)
        opencol(g)
        g.call('status_redraw', 1, 0)
        top = screen(g)
        g.dg.g_mouse_x, g.dg.g_mouse_y = 290, 150   # over the list
        wheel = getattr(g.lib, 'port_wheel')
        wheel.argtypes = [ctypes.c_float]
        point = getattr(g.lib, '_Z19sidebar_units_pointv')
        point.restype = ctypes.c_bool
        wheel(-3.0)                              # three notches towards the player: down
        assert point(), 'the wheel over the list is the list\'s'
        down = screen(g)
        panel = lambda s, y0, y1: [s[y * 320 + 242:y * 320 + 314] for y in range(y0, y1)]   # noqa: E731
        first = next(y for y in range(51, 200) if panel(original, y, y + 1) != panel(top, y, y + 1)) \
            if panel(original, 51, 200) != panel(top, 51, 200) else 200
        assert first > 150, 'the first rows are the original\'s (they part at %d)' % first
        assert panel(down, 51, 120) != panel(top, 51, 120) or panel(down, 120, 200) != panel(top, 120, 200)
        g.dg.g_mouse_x, g.dg.g_mouse_y = 100, 100   # over the map: the wheel is the map's
        wheel(-1.0)
        assert not point()
