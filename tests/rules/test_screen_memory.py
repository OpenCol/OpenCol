"""Drawing leaves DOS memory alone: screens drawn from the map, and a map region drawn after the
map's centre moved.

On the wide map, g_europe_port and g_screen_port are canvases outside DOS memory (canvas.h): a
screen of the original's must be a page (PageScope) before it draws into them, or its picture is
loaded through the canvas's fake address and wraps over the first DOS memory block
(europe_reload_screen, called from the map when a recruit is chosen after the Colonopedia). And
at 320 x 200, DrawMapRegion clipped its region to the view as last computed, then had
GenerateTerrainMapRegion compute it again from the map's centre: a centre moved in between left a
row above the view, blitted at a negative row past the screen's 64000 bytes over the next block.

Each test runs the seeded demo to turn 40 and checks the DOS memory chain after the draw.
"""
from game import Game

DEMO = dict(seed=0x0101, args='-D -D -C:N')
PSP = 0x08a3


def chain_whole(g):
    seg = PSP - 1
    for _ in range(64):
        a = seg << 4
        kind = chr(g.mem[a])
        if kind == 'Z':
            return True
        if kind != 'M':
            return False
        seg += 1 + (g.mem[a + 3] | g.mem[a + 4] << 8)
    return False


def demo(wide=None):
    g = Game(**DEMO)
    if wide:
        g.lib.port_wide(*wide)
    assert g.run_to(turn=40, kind=2)
    assert chain_whole(g), 'the chain is whole before'
    return g


def test_europe_and_colony_redrawn_from_the_wide_map():
    for name in ('europe_reload_screen', 'colony_reload_screen'):
        with demo((960, 600)) as g:
            g.call(name)
            assert chain_whole(g), '%s from the map left the chain whole' % name


def test_a_map_region_after_the_centre_moved():
    with demo() as g:
        dg = g.dg
        g.call('ComputeViewParameters')
        x0, y0 = dg.g_view_x0, dg.g_view_y0
        dg.g_map_center_y = dg.g_map_center_y + 1      # moved, the view not computed again
        g.call('DrawMapRegion', x0 + 2, y0, 7, 7, 0)  # a region from the old view's top row
        assert dg.g_view_y0 == y0 + 1, 'the view followed the centre'
        assert chain_whole(g), 'the region drawn left the chain whole'
