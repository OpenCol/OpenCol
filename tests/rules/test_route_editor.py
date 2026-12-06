"""The trade route editor on a screen larger than the original's (src/game/units/trade_routes.cpp's
route_edit; the wide view, src/port/canvas.h).

The editor is a page of the original's 320 x 200, as the colony, Europe and the reports are: in
the wide view it runs in page mode (PageScope), shown in the middle of the window over the dimmed
map, its clicks read in its own pixels. It once ran in map mode: it was drawn into the corner of
the map's canvas, over the menu bar, its popups opened in the middle of the map, and a click
anywhere below its 170th row, on the map, closed it. A player could neither make nor edit a route.

Each test takes the seeded demo at turn 20, makes the owner of a European colony human, and gives
it a sea route from the colony to Europe.
"""
import ctypes

from game import C, Game

DEMO = dict(seed=0x0101, args='-D -D -C:N')
SCREEN = 0xa0000                                 # mode 13h's 320 x 200: page mode's screen
UNLOAD_CELL = (150, 71)                          # route_draw: the first stop's Unload Cargo
OK = (295, 180)                                  # route_draw: the OK button


def page(g):
    return bytes(g.mem[SCREEN:SCREEN + 64000])


def setup(g):
    """a human's sea route 0, from its colony to Europe, no cargo: the route's record"""
    assert g.run_to(turn=20, kind=2)
    i = next((i for i in range(g.game_record().colony_count) if g.colony(i).nation < 4), None)
    assert i is not None, 'the demo has a European colony'
    n = g.colony(i).nation
    g.nation_text(n).control = C.CONTROL_HUMAN
    rec = g.game_record()
    rec.turn_nation = rec.view_nation = rec.player_nation = n
    r = g.route(0)
    r.name[0] = ord('R')
    r.name[1] = 0
    r.sea, r.count = 1, 2
    r.stops[0].colony = i
    r.stops[1].colony = 999
    for s in (r.stops[0], r.stops[1]):
        for k in range(8):
            s.rest[k] = 0
    rec.trade_route_count = 1
    return r


def screen_is_map(g):
    f = getattr(g.lib, '_Z13screen_is_mapv')
    f.restype = ctypes.c_bool
    return f()


def test_the_editor_is_a_page_of_the_wide_view():
    """in the wide view, the editor is drawn on the page as the classic game draws it, its clicks
    work, and the map comes back after it"""
    with Game(**DEMO) as g:
        r = setup(g)
        r.stops[0].rest[0] = 1                   # the classic game's editor, Food to unload
        g.call('set_dest', 0)
        g.call('route_draw')
        classic = page(g)
        r.stops[0].rest[0] = 0
        g.lib.port_wide(800, 600)
        g.call('main_screen_redraw')
        assert screen_is_map(g)
        g.mem[SCREEN:SCREEN + 64000] = bytes(64000)   # the page cleared: the editor must draw it
        # the first stop's Unload Cargo clicked, Food chosen, OK clicked
        g.keys('click@%d,%d enter click@%d,%d' % (UNLOAD_CELL + OK))
        g.call('route_edit', 0)
        assert r.stops[0].rest[0] == 1 and r.stops[0].rest[4] & 0xf == C.GOODS_FOOD, \
            'the click on the cell added Food (%s)' % list(r.stops[0].rest)
        assert page(g) == classic, 'the editor drawn on the page, as the classic game draws it'
        assert screen_is_map(g), 'the map shown again after it'


def test_the_classic_editor_is_unchanged():
    """in the classic game, the same clicks do the same, and the map is drawn over the editor"""
    with Game(**DEMO) as g:
        r = setup(g)
        assert not screen_is_map(g)
        g.keys('click@%d,%d enter click@%d,%d' % (UNLOAD_CELL + OK))
        g.call('route_edit', 0)
        assert r.stops[0].rest[0] == 1 and r.stops[0].rest[4] & 0xf == C.GOODS_FOOD
        assert not screen_is_map(g)
