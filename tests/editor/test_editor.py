#!/usr/bin/env python3
"""The map editor's code, driven as the rules tests drive the game's (docs/editor-plan.md).

    build/venv/bin/python tests/editor/test_editor.py [--game PATH/TO/COLONIZE]

build/cmake/libmapedit_test (CMakeLists.txt): the editor's objects and the game's in one
library, a test window in place of the player's (src/mapedit/test_window.cpp). The editor's
globals and functions carry its prefix (mapedit_NAME, src/mapedit/prefix.h). Each test runs in
a process of its own; it ends with `editor: ok` or `editor: FAILED (names)`. The tests that call
the game's map code from the editor (map_api.h) run the game too, from the same library (the rules
tests' Game), so they need the game's folder (--game, or COLONIZE_DIR); without it, skipped.
"""
import ctypes
import os
import struct
import subprocess
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
LIB = os.path.join(ROOT, 'build', 'cmake', 'libmapedit_test.dylib' if sys.platform == 'darwin'
                   else 'libmapedit_test.so')
MAP_SIDE_ROOM = 228
os.environ['LOCKSTEP_LIB'] = LIB                 # the rules tests' Game, on this library
os.environ.setdefault('OPENCOL_DRAW_CHECK', '1')  # the game's draws, for the editor, change nothing
sys.path.insert(0, os.path.join(ROOT, 'tests', 'rules'))
sys.path.insert(0, os.path.join(ROOT, 'tools'))
import ocf  # noqa: E402
from game import C  # noqa: E402


class Editor:
    """the editor's map: its planes allocated as its session does (allocate_map_memory(1))"""

    def __init__(self, lib=None):
        self.lib = lib or ctypes.CDLL(LIB)
        assert self.lib.mapedit_allocate_map_memory(1) == 0, 'the planes'

    def plane(self, name):
        """one of the editor's planes (map, feature, continent, site), its bytes"""
        at = ctypes.c_void_p.in_dll(self.lib, 'mapedit_' + name).value
        return (ctypes.c_uint8 * 65535).from_address(at)

    def land(self, x0, y0, w, h, terrain=3):
        mw = self.size()[0]
        p = self.plane('map')
        for y in range(y0, y0 + h):
            for x in range(x0, x0 + w):
                p[y * mw + x] = terrain

    def new_map(self, w, h):
        return self.lib.mapedit_create_blank_map(w, h) == 0

    def size(self):
        f = (ctypes.c_int16 * 2).in_dll(self.lib, 'mapedit_map_file')
        return f[0], f[1]

    def get(self, x, y):
        self.lib.mapedit_map_get.restype = ctypes.c_uint8
        return self.lib.mapedit_map_get(x, y)


def test_a_new_map_at_the_largest_side():
    e = Editor()
    assert e.new_map(MAP_SIDE_ROOM, MAP_SIDE_ROOM)
    assert e.size() == (MAP_SIDE_ROOM, MAP_SIDE_ROOM)
    for x, y in ((0, 0), (MAP_SIDE_ROOM - 1, MAP_SIDE_ROOM - 1), (100, 200)):
        assert e.get(x, y) == 0x19, 'ocean at (%d, %d)' % (x, y)


def test_a_side_past_the_games_is_refused():
    e = Editor()
    assert not e.new_map(MAP_SIDE_ROOM + 1, 50), 'a side the game cannot play'
    assert not e.new_map(2, 50), 'a side below 3'
    assert e.new_map(3, 3)


def game_running():
    """the game, run to its first turn from this library: the editor called beside it, as in
    the player's program; its own planes kept to compare"""
    from game import Game
    g = Game(seed=0x0101, args='-D -D -C:N')
    g.__enter__()
    assert g.run_to(turn=1, kind=2)
    return g


def game_planes(g):
    w, h = g.dg.g_map_size.w, g.dg.g_map_size.h
    return b''.join(bytes(g.call('map_get', x, y) for x in range(w)) for y in range(h))


def test_the_continents_are_the_games_numbering():
    """two islands on a 100 x 80 sea: numbered by the game's code on the editor's planes, the
    game's own map untouched"""
    g = game_running()
    e = Editor(g.lib)
    before = game_planes(g)
    assert e.new_map(100, 80)
    e.land(10, 10, 20, 15)
    e.land(60, 50, 10, 10)
    sizes = (ctypes.c_int16 * 16).in_dll(g.lib, 'mapedit_region_size')
    assert e.lib.mapedit_map_find_continents() == 0
    cont = e.plane('continent')
    a, b = cont[15 * 100 + 15] & 0x0f, cont[55 * 100 + 65] & 0x0f
    assert a and b and a != b, 'two islands, two regions (%d, %d)' % (a, b)
    assert sorted(sizes[i] for i in range(16) if sizes[i] in (300, 100)) == [100, 300], list(sizes)
    assert game_planes(g) == before, "the game's own map given back"
    assert g.run_to(turn=3, kind=2), 'and the game plays on'
    g.finish()


def test_the_continents_of_a_map_the_original_could_hold():
    """40 x 40: the game numbers it in its own work buffer, as the original did"""
    g = game_running()
    e = Editor(g.lib)
    before = game_planes(g)
    assert e.new_map(40, 40)
    e.land(5, 5, 8, 8)
    e.land(25, 25, 6, 6)
    assert e.lib.mapedit_map_find_continents() == 0
    cont = e.plane('continent')
    a, b = cont[8 * 40 + 8] & 0x0f, cont[27 * 40 + 27] & 0x0f
    assert a and b and a != b, 'two islands, two regions (%d, %d)' % (a, b)
    assert game_planes(g) == before
    assert g.run_to(turn=3, kind=2)
    g.finish()


def test_a_village_off_the_map_is_none_as_in_the_game():
    g = game_running()
    e = Editor(g.lib)
    assert e.new_map(40, 40)
    feat, cont = e.plane('feature'), e.plane('continent')
    for x, y in ((0, 10), (10, 10)):                  # the border ring, and a square inside
        feat[y * 40 + x] |= 0x02                       # MAP1_SETTLEMENT
        cont[y * 40 + x] = (cont[y * 40 + x] & 0x0f) | (5 << 4)    # owned by tribe 5
    e.lib.mapedit_is_village.restype = ctypes.c_int16
    assert e.lib.mapedit_is_village(10, 10) == 5
    assert e.lib.mapedit_is_village(0, 10) == -1, "off the map: the game's rule"
    g.finish()


MXL_VILLAGES, MXL_STARTS = 3, 4


def place(e, layer, x, y, who=0):
    """the Place menu at (x, y): 1 placed, -1 refused (with the editor's reason), 0 nothing"""
    ctypes.c_int16.in_dll(e.lib, 'mapedit_mxl_layer').value = layer
    ctypes.c_int16.in_dll(e.lib, 'mapedit_mxl_tribe' if layer == MXL_VILLAGES else 'mapedit_mxl_nation').value = who
    e.lib.mapedit_mxl_place.restype = ctypes.c_int16
    r = e.lib.mapedit_mxl_place(x, y, 0)
    why = ctypes.c_char_p(ctypes.addressof(ctypes.c_char.in_dll(e.lib, 'mapedit_mxl_refusal'))).value.decode()
    return r, why


def test_villages_and_starts_where_the_game_places_them():
    g = game_running()
    e = Editor(g.lib)
    assert e.new_map(40, 40)
    e.land(0, 5, 30, 30)                               # land reaching the map's left edge
    assert place(e, MXL_VILLAGES, 0, 10) == (-1, "No village on the map's edge")
    assert place(e, MXL_VILLAGES, 10, 10)[0] == 1
    assert place(e, MXL_STARTS, 0, 38) == (-1, "No start on the map's edge")
    assert place(e, MXL_STARTS, 35, 38)[0] == 1, 'at sea, on the map'
    g.finish()


def test_no_more_villages_than_the_game_makes():
    g = game_running()
    e = Editor(g.lib)
    assert e.new_map(40, 40)
    e.land(2, 2, 30, 30)
    squares = [(x, y) for y in range(3, 31) for x in range(3, 31)][:84]
    for x, y in squares[1:]:
        assert place(e, MXL_VILLAGES, x, y)[0] == 1
    assert place(e, MXL_VILLAGES, *squares[0])[0] == 1, 'the 84th'
    assert place(e, MXL_VILLAGES, 31, 31) == (-1, 'The game makes 84 villages')
    g.finish()


class Port(ctypes.Structure):
    """the editor's DosPort (src/mapedit/port/port_records.h)"""
    _fields_ = [('h', ctypes.c_int16), ('w', ctypes.c_int16), ('bits', ctypes.c_void_p)]


def editor_art(e):
    """what the editor's session loads before its map (viceroy_game): its screens, the terrain
    tiles, the map icons (PHYS0), ICONS, the wood backdrop"""
    lib = e.lib
    lib.mapedit_msc_set_root(os.environ['COLONIZE_DIR'].encode())   # as the player's program does (run.cpp)
    lib.mapedit_pack_enable_pfab()                                     # as its main does
    for name in ('scr_orig', 'scr_work'):
        assert lib.mapedit_buffer_init(ctypes.byref(Port.in_dll(lib, 'mapedit_' + name)), 320, 200) == 0 \
            or Port.in_dll(lib, 'mapedit_' + name).bits
    assert lib.mapedit_load_terrain_tiles() == 0, 'TERRAIN'
    lib.mapedit_sprite_series_load.restype = ctypes.c_void_p
    lib.mapedit_sprite_series_load.argtypes = [ctypes.c_char_p, ctypes.c_int16]
    for file, var in ((b'phys0', 'tiles'), (b'icons', 'icons')):
        sheet = lib.mapedit_sprite_series_load(file, 0x4000)
        assert sheet, file
        ctypes.c_void_p.in_dll(lib, 'mapedit_' + var).value = sheet
    back = Port.in_dll(lib, 'mapedit_scr_back')
    lib.mapedit_buffer_init(ctypes.byref(back), 0x20, 0x18)
    wood = lib.mapedit_sprite_series_load(b'woodtile', 0x4000)
    lib.mapedit_sprite_draw.argtypes = [ctypes.c_int16, ctypes.c_void_p, ctypes.c_void_p, ctypes.c_int16, ctypes.c_int16]
    lib.mapedit_sprite_draw(1, wood, ctypes.byref(back), 0, 0)
    ctypes.c_void_p.in_dll(lib, 'mapedit_main_tile').value = ctypes.addressof(back)


def scenery(e, w, h, seed):
    """a map of every kind of square: each terrain, forests, hills and mountains, rivers minor and
    major, roads and plowing, coasts of every shape (random land on a sea, arctic rows)"""
    import random
    r = random.Random(seed)
    assert e.new_map(w, h)
    p0, p1 = e.plane('map'), e.plane('feature')
    for y in range(h):
        for x in range(w):
            if r.random() < 0.35 or y in (1, h - 2):
                t = 0x18 if y in (1, h - 2) else (0x19 if r.random() < 0.8 else 0x1a)
                p0[y * w + x], p1[y * w + x] = t, 0
                continue
            t = r.randrange(24)
            t |= r.choice((0, 0, 0, 0x20, 0xa0, 0x40, 0xc0))
            p0[y * w + x] = t
            p1[y * w + x] = r.choice((0, 0, 0, 0x08, 0x40, 0x48))
    e.lib.mapedit_map_find_continents()


def pixels(port, n):
    return bytes((ctypes.c_uint8 * n).from_address(port.bits))


def editor_view(e, cx, cy, zoom):
    lib = e.lib
    ctypes.c_int16.in_dll(lib, 'mapedit_map_center_x').value = cx
    ctypes.c_int16.in_dll(lib, 'mapedit_map_center_y').value = cy
    ctypes.c_int16.in_dll(lib, 'mapedit_map_scale').value = zoom


def placed_everything(e):
    """villages, start squares, resources and rumours placed across the map (where the game takes
    them), every layer shown"""
    for i, (x, y) in enumerate([(x, y) for y in range(3, 57, 3) for x in range(3, 67, 4)]):
        place(e, MXL_VILLAGES if i % 3 else MXL_STARTS, x, y, i % 4)
    for i, (x, y) in enumerate([(x, y) for y in range(2, 58, 2) for x in range(2, 68, 3)]):
        place(e, 1 + i % 2, x, y)
    ctypes.c_int16.in_dll(e.lib, 'mapedit_mxl_show_all').value = 1


# The editor's own renderer's pixels (src/mapedit/ui/mapview.c and minimap.c, copies of the game's,
# compared pixel for pixel with the game's through map_api.h before they went, 2026-10-20): the
# view, every zoom at three centres, with the layers and the marks; the minimap at two zooms and
# three centres of a 90 x 70 map and of a 40 x 30 map (smaller than the minimap: the squares off
# it black in the game's, where the copy read the bytes beside its planes).
VIEW_PIXELS = '6e4f2139ce5de7482b5030a2ec75442d480b4ced'
MINIMAP_PIXELS = 'cb5759c4e1bb438fc69779e902f0eb56fe8b410d'


def test_the_view_draws_as_the_editors_copy_did():
    """the game's renderer on the editor's map: the pixels the editor's copy of it drew, the
    game's own map given back"""
    import hashlib
    g = game_running()
    e = Editor(g.lib)
    editor_art(e)
    before = game_planes(g)
    lib = e.lib
    scenery(e, 70, 60, 1)
    placed_everything(e)
    orig = Port.in_dll(lib, 'mapedit_scr_orig')
    n = orig.w * orig.h
    h = hashlib.sha1()
    for zoom in range(4):
        for cx, cy in ((10, 10), (35, 30), (60, 50)):
            editor_view(e, cx, cy, zoom)
            ctypes.memset(orig.bits, 0, n)
            lib.mapedit_generate_terrain_map_region(0, 0, 70, 60, -1)
            h.update(pixels(orig, n))
    assert h.hexdigest() == VIEW_PIXELS, h.hexdigest()
    assert game_planes(g) == before, "the game's own map given back"
    assert g.run_to(turn=3, kind=2), 'and the game plays on'
    g.finish()


def test_the_minimap_draws_as_the_editors_copy_did():
    import hashlib
    g = game_running()
    e = Editor(g.lib)
    editor_art(e)
    before = game_planes(g)
    lib = e.lib
    work = Port.in_dll(lib, 'mapedit_scr_work')
    n = work.w * work.h
    h = hashlib.sha1()
    for (w, hh, seed) in ((90, 70, 3), (40, 30, 4)):
        scenery(e, w, hh, seed)
        for zoom in (0, 2):
            for cx, cy in ((1, 1), (w // 2, hh // 2), (w - 2, hh - 2)):
                editor_view(e, cx, cy, zoom)
                lib.mapedit_compute_view_parameters()
                ctypes.memset(work.bits, 0, n)
                lib.mapedit_show_mini(0, -1)
                h.update(pixels(work, n))
    assert h.hexdigest() == MINIMAP_PIXELS, h.hexdigest()
    assert game_planes(g) == before, "the game's own map given back"
    assert g.run_to(turn=3, kind=2), 'and the game plays on'
    g.finish()


class ApiView(ctypes.Structure):
    """the game's MapApiView (src/port/map_api.h), as it lays it out (its natural layout)"""
    _fields_ = [('center_x', ctypes.c_int16), ('center_y', ctypes.c_int16), ('zoom', ctypes.c_int16),
                ('pixel_w', ctypes.c_int16), ('pixel_h', ctypes.c_int16), ('resources', ctypes.c_void_p),
                ('rumours', ctypes.c_void_p)] + [(n, ctypes.c_int16) for n in (
                    'cols', 'rows', 'x0', 'y0', 'x1', 'y1', 'inset_x', 'inset_y', 'tile', 'area_x', 'area_y',
                    'area_w', 'area_h', 'scale', 'scroll', 'mini_x', 'mini_y')]


class ApiScreen(ctypes.Structure):
    _fields_ = [('px', ctypes.c_void_p), ('w', ctypes.c_int16), ('h', ctypes.c_int16)]


def test_the_minimaps_corner_is_the_games():
    """the minimap's top left square, as the game's mini_redraw places it, read by the editor (its
    modules are packed: map_api.h's records keep the game's layout, else the game wrote the corner
    past the editor's record, over its stack)"""
    g = game_running()
    e = Editor(g.lib)
    editor_art(e)
    lib = e.lib
    work = Port.in_dll(lib, 'mapedit_scr_work')
    scenery(e, 200, 150, 6)
    for cx, cy in ((150, 120), (30, 20), (100, 75)):
        editor_view(e, cx, cy, 0)
        lib.mapedit_compute_view_parameters()
        lib.mapedit_show_mini(0, -1)
        got = (ctypes.c_int16.in_dll(lib, 'mapedit_mini_x').value, ctypes.c_int16.in_dll(lib, 'mapedit_mini_y').value)
        v = ApiView(center_x=cx, center_y=cy, zoom=0, pixel_w=ctypes.c_int16.in_dll(lib, 'mapedit_map_pixel_size_x').value,
                    pixel_h=ctypes.c_int16.in_dll(lib, 'mapedit_map_pixel_size_y').value)
        scr = ApiScreen(px=work.bits, w=work.w, h=work.h)
        g.lib.map_api_minimap(ctypes.byref(v), ctypes.byref(scr))
        assert got == (v.mini_x, v.mini_y) and got != (0, 0), (cx, cy, got, (v.mini_x, v.mini_y))
    g.finish()


def layer_planes(e):
    """the resources' and rumours' layers, square by square (every layer shown)"""
    lib = e.lib
    lib.mapedit_mxl_shown.restype = ctypes.c_int16
    ctypes.c_int16.in_dll(lib, 'mapedit_mxl_show_all').value = 1
    w, h = e.size()
    return [bytes(lib.mapedit_mxl_shown(k, x, y) == 1 for y in range(h) for x in range(w)) for k in (1, 2)]


# From a Seed's layers on two maps at four seeds: the editor's copy of the game's resource_at and
# lost_city_at gave these resources (2026-10-20); its rumours too, less those on the map's border
# ring, which the game's lost_city_at never has (terrain_at: off the map is ocean)
SEEDED = '1600ba5d6cf32725dcdbee0d45130c200f2c6c5e'


def test_from_a_seed_is_the_games_placement():
    import hashlib
    import random
    g = game_running()
    e = Editor(g.lib)
    lib = e.lib
    lib.mapedit_mxl_snapshot_size.restype = ctypes.c_uint32
    h = hashlib.sha1()
    for (w, hh, seed0) in ((70, 60, 1), (40, 30, 2)):
        scenery(e, w, hh, seed0)
        r = random.Random(seed0)
        f, p0 = e.plane('feature'), e.plane('map')
        for i in range(w * hh):
            if r.random() < 0.2:
                f[i] |= 0x04                            # MAP1_DEPLETED
        for seed in (1, 77, 1234, 32767):
            lib.mapedit_mxl_reset()
            lib.mapedit_mxl_seed(seed)
            n = lib.mapedit_mxl_snapshot_size()
            buf = (ctypes.c_uint8 * n)()
            lib.mapedit_mxl_snapshot(buf)
            lib.mapedit_sc_snapshot_size.restype = ctypes.c_uint32   # (the layers' own part, as recorded:
            h.update(bytes(buf)[:n - lib.mapedit_sc_snapshot_size()])  # not the scenario's, after it)
            res, rum = layer_planes(e)
            assert any(res) and any(rum)
            for y in range(hh):
                for x in range(w):
                    if rum[y * w + x]:
                        assert 0 < x < w - 1 and 0 < y < hh - 1, 'a rumour on the edge'
                        assert (p0[y * w + x] & 0x1f) < 0x18, 'a rumour at sea or on arctic'
    assert h.hexdigest() == SEEDED, h.hexdigest()
    g.finish()


def test_no_rumour_on_the_maps_edge():
    g = game_running()
    e = Editor(g.lib)
    assert e.new_map(40, 40)
    e.land(0, 5, 30, 30)
    assert place(e, 2, 0, 10) == (-1, "No rumour on the map's edge")
    assert place(e, 2, 10, 10)[0] == 1
    g.finish()


def editor_files(e, g):
    """the editor's folders as the player's program gives them (run.cpp): the game's, read; the
    game's write folder, where the editor saves and the game looks first"""
    e.lib.mapedit_msc_set_root(g.game_dir.encode())
    e.lib.mapedit_msc_set_write_root(g.write.encode())


def map_name(e, name):
    at = ctypes.addressof(ctypes.c_char.in_dll(e.lib, 'mapedit_map_name'))
    ctypes.memmove(at, name + b'\0', len(name) + 1)


def test_a_map_made_played_and_edited_again():
    """the editor makes a map with every layer and saves it; a new game starts on it (as Play
    This Map does) with those villages, start square, resources and rumours, and plays; the editor
    opens it again (Return to Map Editor) as it saved it"""
    g = game_running()
    e = Editor(g.lib)
    editor_files(e, g)
    lib = e.lib
    w, h = 70, 60
    scenery(e, w, h, 5)
    p0 = e.plane('map')
    inner = [(x, y) for y in range(4, h - 4, 3) for x in range(4, w - 4, 3)]
    villages = []
    for x, y in inner:
        if len(villages) < 6 and place(e, MXL_VILLAGES, x, y, len(villages))[0] == 1:
            villages.append((x, y, len(villages)))
    sea = [(x, y) for x, y in inner if p0[y * w + x] == 0x19]
    assert place(e, MXL_STARTS, *sea[0], 0)[0] == 1
    land_ = [(x, y) for x, y in inner if (p0[y * w + x] & 0x1f) < 0x18 and (x, y) not in [v[:2] for v in villages]]
    resources, rumours = land_[1:40:8], land_[2:40:8]
    for sq in resources:
        assert place(e, 1, *sq)[0] == 1, sq
    for sq in rumours:
        assert place(e, 2, *sq)[0] == 1, sq
    planes = [bytes(e.plane(n)[:w * h]) for n in ('map', 'feature', 'continent')]
    layers = layer_planes(e)
    map_name(e, b'TEST.MP')
    assert lib.mapedit_write_map_file() == 0, 'saved'

    ds = ctypes.c_uint16.in_dll(g.lib, 'g_ds').value * 16
    ctypes.memmove(ctypes.addressof(g.mem) + ds + 0x2166, b'TEST.MP\0', 8)      # g_map_file
    g.dg.g_custom_map = 1
    g.game_record().settlement_count = 0
    g.lib.port_open_maps()                      # the player's program's bigger maps (main.cpp)
    g.dg.g_no_map_file = 0                      # (the demo's world was generated: a new program's is 0)
    control = [g.nation_text(n).control for n in range(4)]
    assert g.call('start_new_game', 1) == 0, 'a new game on the editor\'s map'
    for n in range(4):                          # the demo's computer players (its options make one human,
        g.nation_text(n).control = control[n]  # who would wait for keys)
    assert (g.dg.g_map_size.w, g.dg.g_map_size.h) == (w, h)
    by_row = lambda sqs: sorted(sqs, key=lambda q: (q[1], q[0]))
    assert [(x, y) for y in range(h) for x in range(w) if g.call('resource_at', x, y) >= 0] == by_row(resources)
    assert [(x, y) for y in range(h) for x in range(w) if g.call('lost_city_at', x, y)] == by_row(rumours)
    assert (g.nation_record(0).start_x, g.nation_record(0).start_y) == sea[0]
    at = {(g.settlement(i).x, g.settlement(i).y): g.settlement(i).owner
          for i in range(g.game_record().settlement_count)}
    assert all(at.get((x, y)) == t + 4 for x, y, t in villages), (villages, at)
    assert g.run_to(turn=3, kind=2), 'and the game plays it'

    assert e.new_map(10, 10)
    lib.mapedit_mxl_reset()
    map_name(e, b'TEST.MP')
    assert lib.mapedit_load_map_file() == 0, 'opened again'
    assert e.size() == (w, h)
    assert [bytes(e.plane(n)[:w * h]) for n in ('map', 'feature', 'continent')] == planes
    assert layer_planes(e) == layers
    g.finish()


def found(lib, pattern, attrib):
    """the editor's file search (msc_runtime.c): every name it finds, as its file list takes them --
    the whole name with _A_LONGNAME (0x100), else find_t's"""
    ft = ctypes.create_string_buffer(64)          # struct find_t: its name at 32, 13 bytes
    lib.mapedit_msc_dos_found_name.restype = ctypes.c_char_p
    names = []
    r = lib.mapedit_msc__dos_findfirst(pattern, attrib, ft)
    while r == 0:
        names.append(lib.mapedit_msc_dos_found_name(ft) if attrib & 0x100 else ft.raw[32:45].split(b'\0')[0])
        r = lib.mapedit_msc__dos_findnext(ft)
    return names


def test_a_long_named_map_listed_and_played():
    """a map saved under a name past DOS's 8.3 is in the editor's list with long names (the player's
    program's) and not without (the 1994 editor's), and a new game starts on it by that name,
    villages and all, the original's g_map_file holding what of it fits"""
    g = game_running()
    e = Editor(g.lib)
    editor_files(e, g)
    lib = e.lib
    w, h = 50, 40
    scenery(e, w, h, 7)
    p0 = e.plane('map')
    inner = [(x, y) for y in range(4, h - 4, 3) for x in range(4, w - 4, 3)]
    villages = []
    for x, y in inner:
        if len(villages) < 3 and place(e, MXL_VILLAGES, x, y, len(villages))[0] == 1:
            villages.append((x, y, len(villages)))
    assert villages
    long_name = b'CARIBBEAN ISLANDS.MP'
    map_name(e, long_name)
    assert lib.mapedit_write_map_file() == 0, 'saved'
    assert long_name + b'X' in found(lib, b'*.MPX', 0x100), 'listed with long names'
    assert long_name + b'X' not in found(lib, b'*.MPX', 0) and not any(
        n.startswith(b'CARIBBEAN') for n in found(lib, b'*.MPX', 0)), 'and not in the 1994 list'

    g.lib.port_map_file_set(long_name)
    g.lib.port_map_file.restype = ctypes.c_char_p
    assert g.lib.port_map_file() == long_name
    ds = ctypes.c_uint16.in_dll(g.lib, 'g_ds').value * 16
    assert ctypes.string_at(ctypes.addressof(g.mem) + ds + 0x2166, 14) == long_name[:13] + b'\0', 'g_map_file'
    g.dg.g_custom_map = 1
    g.game_record().settlement_count = 0
    g.lib.port_open_maps()
    g.dg.g_no_map_file = 0
    control = [g.nation_text(n).control for n in range(4)]
    assert g.call('start_new_game', 1) == 0, 'a new game on the long-named map'
    for n in range(4):
        g.nation_text(n).control = control[n]
    assert (g.dg.g_map_size.w, g.dg.g_map_size.h) == (w, h)
    at = {(g.settlement(i).x, g.settlement(i).y): g.settlement(i).owner
          for i in range(g.game_record().settlement_count)}
    assert all(at.get((x, y)) == t + 4 for x, y, t in villages), (villages, at)

    ctypes.memmove(ctypes.addressof(g.mem) + ds + 0x2166, b'TEST.MP\0', 8)  # the original's own write
    assert g.lib.port_map_file() == b'TEST.MP', 'g_map_file, once the original names another map'
    g.finish()


def undo_levels(e, n):
    """the undo history's depth (EditorOptions.undo_levels, its first field: src/mapedit/include/options.h)"""
    ctypes.c_int16.in_dll(e.lib, 'mapedit_editor_options').value = n


def planes_of(e):
    w, h = e.size()
    return [bytes(e.plane(n)[:w * h]) for n in ('map', 'feature', 'continent')]


def test_a_resize_moves_the_map_and_its_layers_and_undo_takes_it_back():
    """60 x 50 to 80 x 40, the old map 15 squares in from the west and 6 cut off the top: every
    square, the resources, villages and starts moved with it, what fell off gone; Undo gives the
    60 x 50 map back exactly, Redo the resized one"""
    g = game_running()
    e = Editor(g.lib)
    lib = e.lib
    undo_levels(e, 8)
    assert e.new_map(60, 50)
    e.land(5, 5, 40, 30)
    e.land(20, 10, 5, 5, terrain=2)
    p0, f = e.plane('map'), e.plane('feature')
    p0[12 * 60 + 22] |= 0x40                                   # a river
    f[13 * 60 + 23] = 0x04
    assert place(e, 1, 10, 20)[0] == 1                          # a resource
    assert place(e, MXL_VILLAGES, 30, 20)[0] == 1
    assert place(e, MXL_VILLAGES, 30, 6, who=2)[0] == 1         # falls off the top
    assert place(e, MXL_STARTS, 55, 30)[0] == 1
    before, layers_before = planes_of(e), layer_planes(e)
    lib.mapedit_mxl_snapshot_size.restype = ctypes.c_uint32
    snap = lambda: (lambda b: (lib.mapedit_mxl_snapshot(b), bytes(b))[1])((ctypes.c_uint8 * lib.mapedit_mxl_snapshot_size())())
    layers_snap = snap()
    lib.mapedit_make_undo()
    assert lib.mapedit_shape_resize(80, 40, 15, -6) == 0
    assert e.size() == (80, 40)
    after = planes_of(e)
    for y in range(40):
        for x in range(80):
            ox, oy = x - 15, y + 6
            inside = 0 <= ox < 60 and 0 <= oy < 50
            for k, fill in enumerate((0x19, 0, 0)):
                assert after[k][y * 80 + x] == (before[k][oy * 60 + ox] if inside else fill), (k, x, y)
    res = layer_planes(e)[0]
    assert [i for i, v in enumerate(res) if v] == [(20 - 6) * 80 + 10 + 15], 'the resource moved'
    assert place(e, MXL_VILLAGES, 45, 14) == (0, ''), 'the village moved: a capital already'
    lib.mapedit_mxl_checks.restype = ctypes.c_int16
    lines = (ctypes.c_char * 64 * 8)()
    assert lib.mapedit_mxl_checks(lines, 8) == 0, [bytes(l).split(b'\0')[0] for l in lines]
    assert lib.mapedit_undo_step(0) == 1 and lib.mapedit_undo_resized() == 1
    assert e.size() == (60, 50) and planes_of(e) == before and snap() == layers_snap, 'undone exactly'
    assert layer_planes(e) == layers_before
    assert lib.mapedit_undo_step(1) == 1 and lib.mapedit_undo_resized() == 1
    assert e.size() == (80, 40) and planes_of(e) == after, "and redone"
    assert lib.mapedit_shape_resize(229, 40, 0, 0) == 1 and e.size() == (80, 40), 'past the game: refused'
    g.finish()


def generated_world(preset):
    """Generate random map at one of the editor's sizes (shape.h), as generate_command makes it:
    the game's generator, the planes into the editor's; saved, a new game started on it and
    played. In a process of its own: the generator's world stays with the port"""
    g = game_running()
    e = Editor(g.lib)
    lib = e.lib
    w, h = (ctypes.c_int16 * 2 * 5).in_dll(lib, 'mapedit_shape_preset')[preset]
    g.lib.port_open_maps()                      # the player's program's maps (main.cpp)
    choice = (ctypes.c_int16 * 4)(1, 1, 1, 1)
    terrain, cont = (ctypes.c_uint8 * (w * h))(), (ctypes.c_uint8 * (w * h))()
    assert g.lib.map_generate_for_editor(choice, terrain, cont, w, h) == 0, (w, h)
    land = sum(1 for b in terrain if (b & 0x1f) < 0x18)
    assert land > w * h // 10, 'land made (%d squares)' % land
    assert all((terrain[y * w + w - 2] & 0x1f) in (0x19, 0x1a) for y in range(1, h - 1)), 'the east sea'
    assert e.new_map(w, h)
    ctypes.memmove(e.plane('map'), terrain, w * h)
    ctypes.memmove(e.plane('continent'), cont, w * h)
    editor_files(e, g)
    map_name(e, b'GEN.MP')
    assert lib.mapedit_write_map_file() == 0, 'saved'
    ds = ctypes.c_uint16.in_dll(g.lib, 'g_ds').value * 16
    ctypes.memmove(ctypes.addressof(g.mem) + ds + 0x2166, b'GEN.MP\0', 7)        # g_map_file
    g.dg.g_custom_map = 1
    g.game_record().settlement_count = 0
    g.dg.g_no_map_file = 0
    control = [g.nation_text(n).control for n in range(4)]
    assert g.call('start_new_game', 1) == 0, 'a new game on it'
    for n in range(4):
        g.nation_text(n).control = control[n]
    assert (g.dg.g_map_size.w, g.dg.g_map_size.h) == (w, h)
    assert g.run_to(turn=3, kind=2) and g.turn >= 3, 'and the game plays it'
    assert (g.dg.g_map_size.w, g.dg.g_map_size.h) == (w, h)
    units = [g.unit(u) for u in range(g.game_record().unit_count)]
    assert any(u.x >= w - 12 for u in units if u.x < 0xe4), 'the ships in from the east'
    g.finish()


for _k in range(5):
    globals()['test_generate_random_map_at_size_%d' % _k] = (lambda k: lambda: generated_world(k))(_k)


class Options(ctypes.Structure):
    """the editor's EditorOptions (src/mapedit/include/options.h: natural layout)"""
    _fields_ = [('undo_levels', ctypes.c_int16), ('save_checks', ctypes.c_int16), ('export_png', ctypes.c_int16),
                ('export_dir', ctypes.c_char_p), ('export_fallback', ctypes.c_char_p), ('play', ctypes.c_int16),
                ('play_map', ctypes.c_char * 32), ('new_map_menu', ctypes.c_int16), ('generate_map', ctypes.c_void_p),
                ('exit_choice', ctypes.c_int16), ('exit_game', ctypes.c_int16), ('map_size', ctypes.c_int16),
                ('wheel_zoom', ctypes.c_int16), ('middle_drag', ctypes.c_int16), ('edge_scroll', ctypes.c_int16),
                ('click_paint', ctypes.c_int16), ('long_names', ctypes.c_int16)]


def pointer_editor():
    """a 90 x 70 map in the editor's view, its art and screens loaded, the mouse's options on"""
    g = game_running()
    e = Editor(g.lib)
    lib = e.lib
    editor_art(e)
    lib.mapedit_font_load.restype = ctypes.c_void_p
    ctypes.c_void_p.in_dll(lib, 'mapedit_menu_font').value = lib.mapedit_font_load(b'fonttiny')
    scenery(e, 90, 70, 5)
    o = Options.in_dll(lib, 'mapedit_editor_options')
    o.wheel_zoom = o.middle_drag = o.edge_scroll = 1
    editor_view(e, 45, 35, 1)
    lib.mapedit_compute_view_parameters()
    return g, e, lib


def view(lib):
    v = lambda n: ctypes.c_int16.in_dll(lib, 'mapedit_' + n).value
    return {n: v(n) for n in ('map_scale', 'map_corner_x', 'map_corner_y', 'map_center_x', 'map_center_y',
                              'cursor_x', 'cursor_y', 'map_view_size_x', 'map_view_size_y')}


def mouse_to(lib, x, y):
    ctypes.c_int16.in_dll(lib, 'mapedit_mouse_x').value = x
    ctypes.c_int16.in_dll(lib, 'mapedit_mouse_y').value = y


def square_under(lib, x, y):
    v = view(lib)
    tile = 16 >> v['map_scale']
    return (x // tile + v['map_corner_x'] - ctypes.c_int16.in_dll(lib, 'mapedit_map_tile_inset_x').value,
            (y - 8) // tile + v['map_corner_y'] - ctypes.c_int16.in_dll(lib, 'mapedit_map_tile_inset_y').value)


def test_the_wheel_zooms_at_the_pointer():
    """a notch away zooms in, the square under the pointer kept under it and the cursor on it; a
    notch back zooms out again; past the zoom levels nothing changes"""
    g, e, lib = pointer_editor()
    win = ctypes.c_int.in_dll(lib, 'test_window_wheel')
    mouse_to(lib, 50, 60)
    sq = square_under(lib, 50, 60)
    win.value = 1
    assert lib.mapedit_pointer_point() == 1
    v = view(lib)
    assert v['map_scale'] == 0 and square_under(lib, 50, 60) == sq, (v, sq, square_under(lib, 50, 60))
    assert (v['cursor_x'], v['cursor_y']) == sq
    win.value = 1
    assert lib.mapedit_pointer_point() == 0, 'the wheel rests a moment after a zoom'
    import time
    time.sleep(0.25)
    win.value = 1
    lib.mapedit_pointer_point()
    assert view(lib)['map_scale'] == 0, 'no level past the nearest'
    time.sleep(0.25)
    win.value = -1
    assert lib.mapedit_pointer_point() == 1 and view(lib)['map_scale'] == 1
    assert square_under(lib, 50, 60) == sq
    Options.in_dll(lib, 'mapedit_editor_options').wheel_zoom = 0
    time.sleep(0.25)
    win.value = -1
    assert lib.mapedit_pointer_point() == 0 and view(lib)['map_scale'] == 1, 'Settings > Input: off'
    g.finish()


def test_the_middle_button_drags_the_map_and_a_click_centres_it():
    g, e, lib = pointer_editor()
    middle = ctypes.c_int.in_dll(lib, 'test_window_middle')
    before = view(lib)
    tile = 16 >> before['map_scale']
    mouse_to(lib, 120, 100)
    middle.value = 1
    assert lib.mapedit_pointer_point() == 0, 'taken: nothing moved yet'
    mouse_to(lib, 120 - 3 * tile - 2, 100 + tile)          # 3 squares left, 1 up: the map follows
    assert lib.mapedit_pointer_point() == 1
    after = view(lib)
    assert (after['map_corner_x'] - before['map_corner_x'], after['map_corner_y'] - before['map_corner_y']) == (3, -1)
    middle.value = 0
    assert lib.mapedit_pointer_point() == 0, 'let go after a drag: the view stays'
    assert view(lib) == after
    mouse_to(lib, 30, 40)
    sq = square_under(lib, 30, 40)
    middle.value = 1
    lib.mapedit_pointer_point()
    middle.value = 0
    assert lib.mapedit_pointer_point() == 1, 'a middle click'
    v = view(lib)
    assert (v['map_center_x'], v['map_center_y']) == sq and (v['cursor_x'], v['cursor_y']) == sq
    g.finish()


def test_the_pointer_at_the_edge_scrolls_after_a_moment():
    import time
    g, e, lib = pointer_editor()
    dx = ctypes.c_int.in_dll(lib, 'test_window_edge_dx')
    before = view(lib)
    dx.value = 1
    assert lib.mapedit_pointer_point() == 0, 'at the edge: a moment first'
    assert lib.mapedit_pointer_point() == 0
    time.sleep(0.32)
    assert lib.mapedit_pointer_point() == 1
    assert view(lib)['map_corner_x'] == before['map_corner_x'] + 1
    assert lib.mapedit_pointer_point() == 0, 'then a square each 90 ms'
    time.sleep(0.1)
    assert lib.mapedit_pointer_point() == 1 and view(lib)['map_corner_x'] == before['map_corner_x'] + 2
    for _ in range(80):                                     # to the map's east edge, and no further
        time.sleep(0.095)
        lib.mapedit_pointer_point()
    v = view(lib)
    assert v['map_corner_x'] == 90 - v['map_view_size_x'] - 1, v
    dx.value = 0
    assert lib.mapedit_pointer_point() == 0
    g.finish()


def stroke(lib, x, y, button=0, start=True, stop=True):
    """one round of a mouse stroke on the map view at screen (x, y), as mouse.c's cycle leaves it"""
    for n, v in (('mouse_x', x), ('mouse_y', y), ('mouse_button', button), ('mouse_any_stroke', 1),
                 ('mouse_start_stroke', int(start)), ('mouse_stop_stroke', int(stop)),
                 ('mouse_stroke_type', 1), ('mouse_current_area', 1)):
        ctypes.c_int16.in_dll(lib, 'mapedit_' + n).value = v
    lib.mapedit_parse_area_map()


def test_paint_without_shift():
    """off, a click centres the view (the 1994 editor); on, it paints the selected terrain and a
    right click picks the square's up, as Shift with a click does"""
    g, e, lib = pointer_editor()
    sx, sy = square_under(lib, 40, 50)
    ctypes.c_char.in_dll(lib, 'mapedit_selected_terrain').value = bytes([3])
    ctypes.c_uint8.in_dll(lib, 'mapedit_selected_physical_and_mask').value = 0xff
    p0 = e.plane('map')
    old = p0[sy * 90 + sx]
    stroke(lib, 40, 50)
    assert p0[sy * 90 + sx] == old, 'a click without Shift: no paint'
    v = view(lib)
    assert (v['map_center_x'], v['map_center_y']) == (sx, sy), 'it centred the view there'
    lib.mapedit_pointer_toggle_paint()
    assert Options.in_dll(lib, 'mapedit_editor_options').click_paint == 1
    sx, sy = square_under(lib, 40, 50)
    if (p0[sy * 90 + sx] & 0x1f) in (0x19, 0x1a):
        p0[sy * 90 + sx] = 5                                # (painting leaves no ocean alone, but be sure)
    stroke(lib, 40, 50)
    assert p0[sy * 90 + sx] & 0x1f == 3, 'painted'
    p0[sy * 90 + sx] = 7
    stroke(lib, 40, 50, button=1)
    assert ctypes.c_char.in_dll(lib, 'mapedit_selected_terrain').value == bytes([7]), 'picked up'
    lib.mapedit_pointer_words.restype = ctypes.c_char_p
    assert lib.mapedit_pointer_words(b'Shift-Left:  Paint') == b'Left:  Paint'
    lib.mapedit_pointer_toggle_paint()
    assert lib.mapedit_pointer_words(b'Shift-Left:  Paint') == b'Shift-Left:  Paint'
    g.finish()


MXL_ROADS, MXL_UNITS = 5, 6


def sc_place(e, layer, x, y, who=0, unit=None, spec=0xff, remove=False, road=0):
    """the scenario's layers (src/mapedit/include/scenario.h) at (x, y), as place() does"""
    lib = e.lib
    ctypes.c_int16.in_dll(lib, 'mapedit_mxl_layer').value = layer
    ctypes.c_int16.in_dll(lib, 'mapedit_mxl_nation').value = who
    ctypes.c_int16.in_dll(lib, 'mapedit_sc_road').value = road
    if unit is not None:
        ctypes.c_int16.in_dll(lib, 'mapedit_sc_unit_type').value = unit
        ctypes.c_int16.in_dll(lib, 'mapedit_sc_unit_spec').value = spec
    lib.mapedit_mxl_place.restype = ctypes.c_int16
    r = lib.mapedit_mxl_place(x, y, int(remove))
    why = ctypes.c_char_p(ctypes.addressof(ctypes.c_char.in_dll(lib, 'mapedit_mxl_refusal'))).value.decode()
    return r, why


def scenario_map(e):
    """40 x 40: open land, a forest, hills and an arctic row on a sea"""
    assert e.new_map(40, 40)
    e.land(5, 5, 20, 20, terrain=3)                # plains
    e.land(10, 10, 3, 3, terrain=11)               # a forest
    e.land(15, 15, 2, 2, terrain=0x23)             # hills (MAP0_HILLY)
    e.land(5, 4, 20, 1, terrain=0x18)              # arctic


def test_roads_and_plowing_where_the_game_makes_them():
    g = game_running()
    e = Editor(g.lib)
    scenario_map(e)
    f = e.plane('feature')
    assert sc_place(e, MXL_ROADS, 6, 6) == (1, '') and f[6 * 40 + 6] & 0x08
    assert sc_place(e, MXL_ROADS, 6, 6) == (0, ''), 'a road there already'
    assert sc_place(e, MXL_ROADS, 11, 11) == (1, ''), 'a road through a forest'
    assert sc_place(e, MXL_ROADS, 30, 30) == (-1, 'No road at sea')
    assert sc_place(e, MXL_ROADS, 6, 6, road=1) == (1, '') and f[6 * 40 + 6] & 0x48 == 0x48
    assert sc_place(e, MXL_ROADS, 11, 11, road=1) == (-1, 'A forest is cleared, not plowed')
    assert sc_place(e, MXL_ROADS, 15, 15, road=1) == (-1, 'No plowing on hills')
    assert sc_place(e, MXL_ROADS, 7, 4, road=1) == (-1, 'No plowing on arctic')
    assert sc_place(e, MXL_ROADS, 6, 6, remove=True) == (1, '') and f[6 * 40 + 6] & 0x48 == 0x40
    editor_files(e, g)
    map_name(e, b'ROADS.MP')
    assert e.lib.mapedit_write_map_file() == 0
    _, _, chunks = ocf.read(open(os.path.join(g.write, 'ROADS.MPX'), 'rb').read(), b'OCMP')
    impr = next(c.data for c in chunks if c.id == b'IMPR')
    assert [(i % 40, i // 40, b) for i, b in enumerate(impr) if b] == [(6, 6, 0x40), (11, 11, 0x08)]
    g.finish()


def test_units_where_they_can_stand():
    g = game_running()
    e = Editor(g.lib)
    scenario_map(e)
    lib = e.lib
    assert sc_place(e, MXL_UNITS, 6, 6, 0, C.UNIT_SOLDIERS, C.JOB_SOLDIER) == (1, '')
    assert sc_place(e, MXL_UNITS, 6, 6, 1, C.UNIT_SOLDIERS) == (-1, "Another nation's units")
    assert sc_place(e, MXL_UNITS, 30, 30, 0, C.UNIT_COLONISTS) == (-1, 'No ship with room here')
    assert sc_place(e, MXL_UNITS, 8, 8, 0, C.UNIT_CARAVEL) == (-1, 'A ship is at sea')
    assert sc_place(e, MXL_UNITS, 0, 20, 0, C.UNIT_CARAVEL) == (-1, "No unit on the map's edge")
    assert sc_place(e, MXL_UNITS, 30, 30, 0, C.UNIT_CARAVEL) == (1, '')
    for k in range(2):                              # a caravel's two holds
        assert sc_place(e, MXL_UNITS, 30, 30, 0, C.UNIT_COLONISTS, C.JOB_FARMER) == (1, ''), k
    assert sc_place(e, MXL_UNITS, 30, 30, 0, C.UNIT_COLONISTS) == (-1, 'No ship with room here'), 'full'
    assert place(e, MXL_VILLAGES, 20, 20)[0] == 1
    assert sc_place(e, MXL_UNITS, 20, 20, 2, C.UNIT_SCOUTS) == (-1, 'No unit on a village')
    assert sc_place(e, MXL_UNITS, 9, 9, 3, C.UNIT_DRAGOONS) == (1, '')
    lib.mapedit_sc_units.restype = lib.mapedit_sc_units_at.restype = ctypes.c_int16
    assert lib.mapedit_sc_units() == 5 and lib.mapedit_sc_units_at(30, 30) == 3
    assert sc_place(e, MXL_UNITS, 30, 30, remove=True) == (1, '') and lib.mapedit_sc_units_at(30, 30) == 2
    # saved and opened again: the same units, England's start replaced
    lib.mapedit_sc_click_panel.restype = ctypes.c_int16
    editor_files(e, g)
    map_name(e, b'UNITS.MP')
    ctypes.c_int16.in_dll(lib, 'mapedit_mxl_nation').value = 0
    data = lambda: open(os.path.join(g.write, 'UNITS.MPX'), 'rb').read()
    assert lib.mapedit_write_map_file() == 0
    unit = next(c.data for c in ocf.read(data(), b'OCMP')[2] if c.id == b'UNIT')
    count = struct.unpack_from('<H', unit, 4)[0]
    rows = [struct.unpack_from('<BBBBHH', unit, 6 + 8 * i) for i in range(count)]
    assert unit[:4] == bytes(4) and rows == [(0, C.UNIT_SOLDIERS, C.JOB_SOLDIER, 0, 6, 6), (0, C.UNIT_CARAVEL, 0xff, 0, 30, 30),
                                             (0, C.UNIT_COLONISTS, C.JOB_FARMER, 0, 30, 30),
                                             (3, C.UNIT_DRAGOONS, 0xff, 0, 9, 9)], rows
    assert e.new_map(10, 10) and lib.mapedit_sc_units() == 0
    map_name(e, b'UNITS.MP')
    assert lib.mapedit_load_map_file() == 0 and lib.mapedit_sc_units() == 4
    # undo and resize carry them
    undo_levels(e, 4)
    lib.mapedit_make_undo()
    assert lib.mapedit_shape_resize(50, 40, 5, 0) == 0 and lib.mapedit_sc_units_at(35, 30) == 2
    assert lib.mapedit_undo_step(0) == 1 and lib.mapedit_sc_units_at(30, 30) == 2 and lib.mapedit_sc_units_at(35, 30) == 0
    # a ship the terrain was painted over: a check before saving
    e.plane('map')[30 * 40 + 30] = 3
    lib.mapedit_mxl_checks.restype = ctypes.c_int16
    lines = (ctypes.c_char * 64 * 8)()
    n = lib.mapedit_mxl_checks(lines, 8)
    found = [bytes(lines[i]).split(b'\0')[0].decode() for i in range(n)]
    assert any('a ship on land' in s for s in found), found
    g.finish()


def test_a_scenarios_year_and_nations_survive_the_editor():
    """an .MPX with a start year and nations' gold, tax and fathers (tools/ocf.py's), opened in the
    editor and saved again: the same SCEN chunk; Undo keeps them too"""
    g = game_running()
    e = Editor(g.lib)
    lib = e.lib
    editor_files(e, g)
    mp = open(os.path.join(g.game_dir, 'AMER2.MP'), 'rb').read()
    nations = [(7, 15, 2500, 5), (0, 0, 0, 0), (1, 0, 123, 0), (4, 0, 0, 1 << 24)]
    open(os.path.join(g.write, 'SCEN.MPX'), 'wb').write(ocf.from_mp(mp, year=1650, nations=nations))
    map_name(e, b'SCEN.MP')
    assert lib.mapedit_load_map_file() == 0
    lib.mapedit_sc_year.restype = ctypes.c_int16
    assert lib.mapedit_sc_year() == 1650
    tax, gold, fathers = ctypes.c_int16(), ctypes.c_int32(), ctypes.c_uint32()
    lib.mapedit_sc_nation.restype = ctypes.c_int16
    assert lib.mapedit_sc_nation(0, ctypes.byref(tax), ctypes.byref(gold), ctypes.byref(fathers)) == 7
    assert (tax.value, gold.value, fathers.value) == (15, 2500, 5)
    map_name(e, b'SCEN2.MP')
    assert lib.mapedit_write_map_file() == 0
    scen = lambda f: next(c.data for c in ocf.read(open(os.path.join(g.write, f), 'rb').read(), b'OCMP')[2]
                          if c.id == b'SCEN')
    assert scen('SCEN2.MPX') == scen('SCEN.MPX')
    g.finish()


TESTS = [n for n in dir() if n.startswith('test_')]
NEEDS_GAME = {'test_generate_random_map_at_size_%d' % _k for _k in range(5)} | {'test_a_long_named_map_listed_and_played', 'test_a_scenarios_year_and_nations_survive_the_editor', 'test_roads_and_plowing_where_the_game_makes_them', 'test_units_where_they_can_stand', 'test_the_minimaps_corner_is_the_games', 'test_the_wheel_zooms_at_the_pointer', 'test_the_middle_button_drags_the_map_and_a_click_centres_it', 'test_the_pointer_at_the_edge_scrolls_after_a_moment', 'test_paint_without_shift', 'test_a_resize_moves_the_map_and_its_layers_and_undo_takes_it_back', 'test_a_map_made_played_and_edited_again', 'test_from_a_seed_is_the_games_placement', 'test_no_rumour_on_the_maps_edge', 'test_the_view_draws_as_the_editors_copy_did', 'test_the_minimap_draws_as_the_editors_copy_did', 'test_villages_and_starts_where_the_game_places_them', 'test_no_more_villages_than_the_game_makes', 'test_the_continents_are_the_games_numbering', 'test_the_continents_of_a_map_the_original_could_hold', 'test_a_village_off_the_map_is_none_as_in_the_game'}


def main(argv):
    if '--one' in argv:
        globals()[argv[argv.index('--one') + 1]]()
        return 0
    if not os.path.exists(LIB):
        print('editor: skipped (no %s: SDL3 is needed for the editor)' % os.path.relpath(LIB, ROOT))
        return 0
    if '--game' in argv:
        os.environ['COLONIZE_DIR'] = argv[argv.index('--game') + 1]
    bad = []
    for name in TESTS:
        if name in NEEDS_GAME and not os.environ.get('COLONIZE_DIR'):
            print('%-48s skipped (no game folder: --game)' % name)
            continue
        r = subprocess.run([sys.executable, os.path.abspath(__file__), '--one', name], capture_output=True, text=True)
        last = ((r.stdout + r.stderr).strip().splitlines() or [''])[-1]
        print('%-48s %s' % (name, 'ok' if r.returncode == 0 else 'FAILED: ' + last), flush=True)
        if r.returncode:
            bad.append(name)
    print('editor: ok' if not bad else 'editor: FAILED (%s)' % ', '.join(bad))
    return 1 if bad else 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
