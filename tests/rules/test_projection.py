"""The tables moved out of the original's memory (docs/memory-plan.md): the settlements (step 1),
the trade routes (step 3), the colonies and tribes (step 4), the units (step 5), the counts kept
in bytes (step 6), the game record, the nations' texts and the nations (step 7), and the map's
planes (step 8: four native planes, the DOS blocks the game allocated for them their projection).

Every settlement lives in the port's rows (g_game_and_settlements, a NativeTable), the truth; the data
segment keeps the projection of the original's 84 at DS:54EC, written at the sync points
(src/port/projection.h). Every trade route lives in g_route_rows; the program's far data segment
keeps the projection of the original's 12, and the two far pointers the game keeps into them (the
current route and stop) are FarRecRefs: the 1994 seg:off for the original's 12, FFEFh:n past them.
The tribes and the colonies are one block of rows (g_tribes_and_colonies), as in the data segment.
Every unit lives in g_terrain_and_units, after the terrain rows as in the data segment; the data
segment keeps the projection of the original's 301 at DS:3144 (and of the terrain rows before
them), and a unit's native fields (UnitExt) are a side table beside them. The 19 counts the original
kept in bytes are native values (step 6, Count in dgroup.h), their low bytes the data segment's,
written with every write. The game record, the nations' texts and the nations are native records
(g_game_row, g_nation_text_rows, g_nation_rows), projected at DS:5380, DS:540E and DS:8808. These tests prove the rows and the projection agree where the tests compare, that a stored pointer
reaches the rows (the address map), that the bytes a test writes into the 1 MB come back into the
rows, and that entries made, edited, followed, deleted, saved and loaded across the original's
length keep both in step. OPENCOL_PROJECTION_TRAP is on (game.py): between two sync points the
projection holds poison, and the game playing on proves nothing reads it by address.
"""
import ctypes
import os
import struct
import sys

from game import C, Game, ROOT, records
from test_limits import DEMO, fill, found_colonies, found_villages, free_land, make_routes, route_name

sys.path.insert(0, os.path.join(ROOT, 'tools'))
import ocf  # noqa: E402

PROJECTION = 0x54ec           # g_settlements in the data segment: the projection's place


def projected_bytes(g, i):
    """settlement i's 18 bytes in the data segment: its projection"""
    size = records()['Settlement'].size
    at = g._ds.value * 16 + PROJECTION + i * size
    return bytes(g.mem[at:at + size])


def assert_projected(g, n=84):
    for i in range(n):
        assert projected_bytes(g, i) == g.settlement_bytes(i), 'village %d: its projection is its row' % i


def test_the_projection_is_the_rows_at_a_checkpoint():
    with Game(**DEMO) as g:
        assert g.run_to(turn=10, kind=2)
        assert g.game_record().settlement_count > 30
        assert_projected(g)
        assert g.run_to(turn=12, kind=1), 'the natives play two turns, their rows moving'
        assert_projected(g)


def test_a_stored_pointer_reaches_the_row():
    with Game(**DEMO) as g:
        assert g.run_to(turn=10, kind=2)
        g.call('set_village', 0)
        assert g.dg.g_cur_settlement_rec == PROJECTION, "village 0: its 1994 offset"
        g.call('set_village', 5)
        assert g.dg.g_cur_settlement_rec == PROJECTION + 5 * records()['Settlement'].size
        tribe = 7 if g.settlement(5).owner != 4 + 7 else 6
        g.settlement(5).owner = 4 + tribe        # the row only: the projection keeps the old owner
        g.call('set_village', 5)                  # its tribe, read through g_cur_settlement_rec
        assert g.dg.g_cur_tribe == tribe, 'the pointer read the row, not the projection'


def test_bytes_written_into_the_projection_reach_the_rows():
    with Game(**DEMO) as g:
        assert g.run_to(turn=10, kind=2)
        owner = g.settlement(3).owner
        tribe = 7 if owner != 4 + 7 else 6
        g.dg.g_settlements[3].owner = 4 + tribe   # by bytes, as a test or the original's code writes
        g.call('set_village', 3)
        assert g.dg.g_cur_tribe == tribe, 'the game read the bytes written into the 1 MB'
        assert g.settlement(3).owner == 4 + tribe
        g.dg.g_settlements[3].owner = owner
        assert g.run_to(turn=11, kind=2)          # taken back at the checkpoint, before play goes on
        assert g.settlement(3).owner == owner


def test_villages_across_the_84th_keep_the_projection():
    with Game(**DEMO) as g:
        assert g.run_to(turn=10, kind=2)
        assert g.set_limits(settlements=400)
        found_villages(g, 200)
        assert g.game_record().settlement_count == 200
        assert_projected(g)
        g.call('set_village', 84)
        assert g.dg.g_cur_settlement_rec == 0xf000, 'village 84: the near pointer tagged'
        g.call('set_village', 83)
        assert g.dg.g_cur_settlement_rec == PROJECTION + 83 * records()['Settlement'].size
        past = g.settlement_bytes(84)
        g.call('delete_village', 30)
        assert g.game_record().settlement_count == 199
        assert g.settlement_bytes(83) == past and projected_bytes(g, 83) == past, \
            'village 84 moved down into the original\'s 84, and into the projection'
        assert_projected(g)
        before = [g.settlement_bytes(i) for i in range(199)]
        assert g.call('save_game', 'COLONY07.SAV') == 0
        for i in range(199):
            g.settlement(i).size = 9
        assert g.call('load_game_file', 'COLONY07.SAV') == 0
        assert g.game_record().settlement_count == 199
        assert [g.settlement_bytes(i) for i in range(199)] == before, 'every row saved and loaded'
        assert_projected(g)
        assert g.run_to(turn=13, kind=2), 'three more turns, the projection poisoned between checkpoints'
        assert_projected(g)


# ---- the trade routes (step 3)

FAR_TAG = 0xffef                # FarRecRef's segment for a route or a stop past the 12th
STOPS = 34                      # a RouteRec's stops, after its name, sea and count
STOP = 10                       # a Stop's size


def far_data(g):
    """the program's far data segment (load + 1B22h), where the original kept its 12 routes"""
    return g._ds.value - 0x1b5a + 0x1b22


def route_projected(g, i):
    size = records()['RouteRec'].size
    at = far_data(g) * 16 + i * size
    return bytes(g.mem[at:at + size])


def assert_routes_projected(g):
    for i in range(12):
        assert route_projected(g, i) == g.route_bytes(i), 'route %d: its projection is its row' % i


def test_the_routes_projection_is_the_rows_at_a_checkpoint():
    with Game(**DEMO) as g:
        assert g.run_to(turn=10, kind=2)
        make_routes(g, 5)                     # the rows only: the 1 MB shows them at the next checkpoint
        assert g.run_to(turn=11, kind=2)
        assert [route_name(g, i) for i in range(5)] == ['ROUTE %d' % i for i in range(5)]
        assert_routes_projected(g)


def test_a_stored_far_pointer_reaches_the_route_row():
    with Game(**DEMO) as g:
        assert g.run_to(turn=10, kind=2)
        make_routes(g, 6)
        size = records()['RouteRec'].size
        g.call('set_dest', 3)
        assert tuple(g.dg.g_cur_route_rec) == (far_data(g), 3 * size), 'route 3: its 1994 seg:off'
        g.call('set_route', 1)
        assert tuple(g.dg.g_cur_route_stop) == (far_data(g), 3 * size + STOPS + STOP), 'its stop 1, inside it'
        g.route(3).stops[1].rest[0] = 0x29        # the row only: the projection keeps the old byte
        assert g.call('get_num_orders', 1) == 2 and g.call('get_num_orders', 0) == 9, \
            'the stop pointer read the row, not the projection'
        at = far_data(g) * 16 + 2 * size + STOPS  # route 2's first stop, by bytes in the 1 MB
        g.mem[at + 2] = 0x07
        g.call('set_dest', 2)
        g.call('set_route', 0)
        assert g.call('get_num_orders', 0) == 7, 'the game read the bytes written into the 1 MB'
        assert g.route(2).stops[0].rest[0] == 7


def wagon_on_route(g, route, colony):
    """a wagon train of England's at colony, following route from its first stop"""
    x, y = g.colony(colony).x, g.colony(colony).y
    u = g.call('create_unit', C.UNIT_WAGON_TRAIN, C.NATION_ENGLAND, x, y)
    assert u >= 0
    g.call('set_unit_route', u, route)
    g.call('set_unit_dest', u, 0)
    g.unit(u).orders = C.ORDERS_TRADE_ROUTE
    return u


def test_routes_past_the_12th_made_edited_followed_deleted_saved():
    """with the routes' limit raised: the game makes route 12 (route_create, the far pointer
    tagged), edits its stops and orders through the stop pointer, a wagon train follows it (loads
    at its first stop, heads for the second), routes deleted across the 12th move their rows down
    into the projection, a colony's deletion renumbers the stops of a route past the 12th, and the
    rows are saved and loaded; the projection poisoned between checkpoints throughout"""
    with Game(**DEMO) as g:
        assert g.run_to(turn=10, kind=2)
        assert g.set_limits(routes=40)
        (a, ax, ay), (b, bx, by) = found_colonies(g, g.game_record().colony_count + 2)
        make_routes(g, 12)
        before = [g.route_bytes(i) for i in range(12)]

        # made by the game: its popups answered by keys (the demo's would close themselves)
        g.game_record().turn_nation = C.NATION_ENGLAND
        auto, g.dg.g_autoplay = g.dg.g_autoplay, 0
        g.keys(' '.join(['enter@50'] * 7))
        g.call('route_create')
        g.dg.g_autoplay = auto
        assert g.game_record().trade_route_count == 13
        made = route_name(g, 12)
        assert made and g.route(12).count == 2, 'route 12 named %r, with two stops' % made
        assert tuple(g.dg.g_cur_route_rec) == (FAR_TAG, 0), 'route 12: the far pointer tagged'
        assert [g.route_bytes(i) for i in range(12)] == before, "the original's 12 untouched"

        # edited through the tagged pointers
        g.call('set_dest', 12)
        g.call('set_route', 0)
        g.call('new_dest', a)
        g.call('set_num_orders', 1, 1)            # stop 0 loads one kind of goods: furs
        g.call('set_order', 6, C.GOODS_FURS)
        g.call('set_route', 1)
        assert tuple(g.dg.g_cur_route_stop) == (FAR_TAG, STOPS + STOP), 'stop 1 of route 12: tagged'
        g.call('new_dest', b)
        r = g.route(12)
        assert (r.stops[0].colony, r.stops[1].colony) == (a, b)
        g.call('set_route', 0)
        assert g.call('get_num_orders', 1) == 1 and g.call('get_order', 6) == C.GOODS_FURS

        # followed: loads furs at the first stop, then heads for the second
        g.colony(a).stock[C.GOODS_FURS] = 100
        u = wagon_on_route(g, 12, a)
        g.call('perform_orders_route', u, 1)
        assert g.call('get_unit_dest', u) == 1, 'on to stop 1'
        assert g.unit(u).cargo_count > 0 and g.unit(u).cargo[0] & 0x0f == C.GOODS_FURS, 'loaded the furs'
        g.call('perform_orders_route', u, 0)
        assert (g.unit(u).dest_x, g.unit(u).dest_y) == (bx, by), 'heading for colony %d' % b
        assert g.call('get_unit_route', u) == 12

        # saved and loaded
        rows = [g.route_bytes(i) for i in range(13)]
        assert g.call('save_game', 'COLONY07.SAV') == 0
        for i in range(13):
            g.route(i).name[0] = 0
        assert g.call('load_game_file', 'COLONY07.SAV') == 0
        assert g.game_record().trade_route_count == 13
        assert [g.route_bytes(i) for i in range(13)] == rows, 'every route saved and loaded'

        # a colony deleted: route 12's stops renumbered through the stop pointer
        assert a < b
        g.call('delete_colony', a)
        r = g.route(12)
        assert r.count == 1 and r.stops[0].colony == b - 1, 'stop a gone, b renumbered'

        # deleted across the 12th: route 12 moves down into the original's 12, and the projection
        g.call('route_remove', 0)
        assert g.game_record().trade_route_count == 12
        assert route_name(g, 11) == made
        assert g.run_to(turn=11, kind=2), 'a turn played, the projection poisoned between checkpoints'
        assert route_name(g, 11) == made
        assert_routes_projected(g)


# ---- the colonies (step 4)

COLONIES = 0x5d46               # g_colonies in the data segment: the projection's place


def colony_projected(g, i):
    """colony i's 202 bytes in the data segment: its projection"""
    size = records()['Colony'].size
    at = g._ds.value * 16 + COLONIES + i * size
    return bytes(g.mem[at:at + size])


def assert_colonies_projected(g):
    for i in range(48):
        assert colony_projected(g, i) == g.colony_bytes(i), 'colony %d: its projection is its row' % i


def test_the_colonies_projection_is_the_rows_at_a_checkpoint():
    with Game(**DEMO) as g:
        assert g.run_to(turn=40, kind=2)
        assert g.game_record().colony_count > 1
        assert_colonies_projected(g)
        assert g.run_to(turn=42, kind=1), 'two more turns, the colonies growing'
        assert_colonies_projected(g)


def test_the_current_colony_pointer_reaches_the_row():
    with Game(**DEMO) as g:
        assert g.run_to(turn=40, kind=2)
        size = records()['Colony'].size
        g.call('set_colony', 1)
        assert g.dg.g_cur_colony_rec == COLONIES + size, 'colony 1: its 1994 offset'
        g.colony(1).flags[C.BUILDING_DOCKS >> 3] &= ~(1 << (C.BUILDING_DOCKS & 7))
        g.colony(1).item = C.BUILDING_DOCKS      # the row only: the projection keeps the old item
        g.call('produce_something')              # reads the item, sets the building, through the pointer
        assert g.call('colony_has_building', 1, C.BUILDING_DOCKS), 'built: the pointer read and wrote the row'
        assert colony_projected(g, 1) == g.colony_bytes(1), 'and the 1 MB shows it after the call'


def test_bytes_written_into_the_colonies_projection_reach_the_rows():
    with Game(**DEMO) as g:
        assert g.run_to(turn=40, kind=2)
        size = records()['Colony'].size
        flags = records()['Colony'].fields['flags'].offset
        at = g._ds.value * 16 + COLONIES + 1 * size + flags + (C.BUILDING_DOCKS >> 3)
        g.mem[at] ^= 1 << (C.BUILDING_DOCKS & 7)  # by bytes, as a test or the original's code writes
        had = g.colony(1).flags[C.BUILDING_DOCKS >> 3] & (1 << (C.BUILDING_DOCKS & 7))
        assert bool(g.call('colony_has_building', 1, C.BUILDING_DOCKS)) != bool(had), \
            'the game read the bytes written into the 1 MB'
        assert g.colony_bytes(1) == colony_projected(g, 1)


def test_a_tribe_past_the_eighth_reads_the_colonies_rows():
    """pissed(tribe, nation) is called with tribes 8 to 11 (a nation's index read as a tribe's,
    about 540,000 times over the recordings), and with tribe 7 and a nation past the fourth: the
    original read the bytes after the tribes, the first two colonies; the tribes' and colonies'
    rows are one block, so that is the colonies' rows, not their projection"""
    with Game(**DEMO) as g:
        assert g.run_to(turn=40, kind=2)
        tribe, anger = records()['Tribe'].size, records()['Tribe'].fields['anger'].offset
        first = g.colony(0)                       # the rows lie one after another, as in 1994
        asked = [(t, n) for t in range(8, 12) for n in range(4)] + [(7, n) for n in range(4, 12)]
        for t, n in asked:
            at = first._base + (t - 8) * tribe + anger + 2 * n
            first._mem[at], first._mem[at + 1] = 0x10 * t + n, 0  # the rows only
        assert colony_projected(g, 0) != g.colony_bytes(0), 'the projection keeps the old bytes'
        for t, n in asked:
            assert g.call('pissed', t, n) == 0x10 * t + n, 'tribe %d, nation %d: read in the rows' % (t, n)
        at = first._base - tribe + anger + 2 * 5  # tribe 7's anger with nation 5: colony 0's name[0..1]
        first._mem[at] = 40
        g.call('piss_off', 7, 5, 3, 0)
        assert first._mem[at] == 43 and g.colony_bytes(0)[2] == 43, 'written in colony 0\'s row'
        assert g.tribe(7).anger[3] == g.dg.g_tribes[7].anger[3], 'the tribes\' own rows and projection agree'


def capture(g, colony, attacker):
    """the colony attacked by attacker's dragoons from a neighbouring square until it changes
    hands (combat_fight, unshown); the attacks it took"""
    x, y = g.colony(colony).x, g.colony(colony).y
    for n in range(1, 40):
        for dx, dy in ((-1, 0), (1, 0), (0, -1), (0, 1), (-1, -1), (1, 1), (-1, 1), (1, -1)):
            if g.call('terrain_is_ocean', x + dx, y + dy) == 0 and g.call('is_colony', x + dx, y + dy) < 0:
                break
        u = g.call('create_unit', C.UNIT_DRAGOONS, attacker, x + dx, y + dy)
        assert u >= 0
        g.call('combat_fight', u, x, y, 0, 1)
        if g.colony(colony).nation == attacker:
            return n
    raise AssertionError('colony %d never taken' % colony)


def test_colonies_past_the_48th_founded_named_built_taken_deleted_saved():
    """with the colonies' limit raised: colonies founded past the 48th (the current colony's
    pointer tagged), renamed, a building finished in one, one taken by another nation, colonies
    deleted across the 48th moving their rows down into the projection, every row saved and
    loaded, and turns played; the projection poisoned between checkpoints throughout"""
    with Game(**DEMO) as g:
        assert g.run_to(turn=10, kind=2)
        assert g.set_limits(colonies=200)
        found_colonies(g, 120)
        assert g.game_record().colony_count == 120
        assert_colonies_projected(g)
        size = records()['Colony'].size

        # the current colony: the 1994 offset within the 48, tagged past them
        g.call('set_colony', 100)
        assert g.dg.g_cur_colony_rec == 0xf000 + 52, 'colony 100: tagged'
        g.call('set_colony', 47)
        assert g.dg.g_cur_colony_rec == COLONIES + 47 * size

        # renamed through the colony screen's popup
        name = b'Jorvik'
        g.call('set_colony', 70)
        g.dg.g_colony_drag_mode = C.CAREA_TITLE
        g.dg.g_mouse_clicked = 1
        g.keys(' '.join('%s@50' % ch for ch in name.decode()) + ' enter@50')
        auto, g.dg.g_autoplay = g.dg.g_autoplay, 0
        g.call('colony_rename')
        g.dg.g_autoplay = auto
        assert bytes(g.colony(70).name).split(b'\0')[0] == name, 'colony 70 renamed'

        # a building finished, through the tagged pointer
        g.call('set_colony', 90)
        g.colony(90).item = C.BUILDING_DOCKS
        g.call('produce_something')
        assert g.call('colony_has_building', 90, C.BUILDING_DOCKS), 'colony 90 built its docks'

        # taken by France
        assert g.colony(80).nation == C.NATION_ENGLAND
        capture(g, 80, C.NATION_FRANCE)
        assert g.colony(80).nation == C.NATION_FRANCE, 'colony 80 is France\'s'

        # deleted across the 48th: the rows move down, into the projection
        moved = g.colony_bytes(48)
        g.call('delete_colony', 30)
        assert g.game_record().colony_count == 119
        assert g.colony_bytes(47) == moved and colony_projected(g, 47) == moved, \
            'colony 48 moved down into the original\'s 48, and into the projection'
        assert bytes(g.colony(69).name).split(b'\0')[0] == name, 'the renamed colony moved down to 69'
        assert g.call('colony_has_building', 89, C.BUILDING_DOCKS) and g.colony(79).nation == C.NATION_FRANCE
        assert_colonies_projected(g)

        # saved and loaded
        rows = [g.colony_bytes(i) for i in range(119)]
        assert g.call('save_game', 'COLONY07.SAV') == 0
        for i in range(119):
            g.colony(i).pop = 99
        assert g.call('load_game_file', 'COLONY07.SAV') == 0
        assert g.game_record().colony_count == 119
        assert [g.colony_bytes(i) for i in range(119)] == rows, 'every colony saved and loaded'
        assert_colonies_projected(g)

        assert g.run_to(turn=13, kind=2), 'three more turns, the projection poisoned between checkpoints'
        assert g.game_record().colony_count >= 110
        assert_colonies_projected(g)


# ---- the units (step 5)

UNITS = 0x3144                  # g_units in the data segment: the projection's place


def unit_projected(g, i):
    """unit i's 28 bytes in the data segment: its projection"""
    size = records()['Unit'].size
    at = g._ds.value * 16 + UNITS + i * size
    return bytes(g.mem[at:at + size])


def assert_units_projected(g):
    for i in range(301):
        assert unit_projected(g, i) == g.unit_bytes(i), 'unit %d: its projection is its row' % i


def assert_terrain_projected(g):
    """the 29 terrain rows before the units: one native block with them (unit -1 is their last 28
    bytes), projected at DS:2F74"""
    n = 29 * records()['TerrainRec'].size
    at = g._ds.value * 16 + UNITS - n
    first = g.unit(0)
    assert bytes(g.mem[at:at + n]) == bytes(first._mem[first._base - n:first._base]), 'the terrain rows'


def test_the_units_projection_is_the_rows_at_a_checkpoint():
    with Game(**DEMO) as g:
        assert g.run_to(turn=10, kind=2)
        assert g.game_record().unit_count > 50
        assert_units_projected(g)
        assert_terrain_projected(g)
        assert g.run_to(turn=12, kind=1), 'two more turns, the units moving'
        assert_units_projected(g)


def first_at(g, x, y):
    """the square index's answer (unit_first_at, src/port/tables.h), checked against the
    original's scan (OPENCOL_INDEX_CHECK)"""
    f = g.lib.unit_first_at
    f.restype = ctypes.c_int16
    return f(x, y)


def test_bytes_written_into_the_units_projection_reach_the_rows_and_the_index():
    """a unit moved by its bytes in the 1 MB: its row takes them, and the square index (which
    OPENCOL_INDEX_CHECK compares with the original's scan at every question) is built again"""
    with Game(**DEMO) as g:
        assert g.run_to(turn=10, kind=2)
        (x0, y0), (x, y) = [s for s in free_land(g, 60, apart=3) if first_at(g, *s) < 0][:2]
        u = made(g, C.UNIT_COLONISTS, 0, x0, y0)
        assert first_at(g, x0, y0) == u and first_at(g, x, y) < 0
        g.dg.g_units[u].x, g.dg.g_units[u].y = x, y   # by bytes, as a test or the original's code writes
        assert g.call('on_map', x, y)                 # (a call takes the bytes written: game.py)
        assert (g.unit(u).x, g.unit(u).y) == (x, y), 'the row took them'
        assert first_at(g, x, y) == u and first_at(g, x0, y0) < 0, 'the index was built again'
        assert unit_projected(g, u) == g.unit_bytes(u)


def coast(g):
    """an empty land square and two empty ocean squares in a line from it"""
    for y in range(5, 65):
        for x in range(5, 50):
            if g.call('terrain_is_ocean', x, y) or g.call('is_colony', x, y) >= 0 \
                    or g.call('find_village', x, y) >= 0 or g.call('top_unit_in_square', x, y) >= 0:
                continue
            for dx, dy in ((1, 0), (-1, 0), (0, 1), (0, -1)):
                sea = [(x + dx, y + dy), (x + 2 * dx, y + 2 * dy)]
                if all(g.call('terrain_is_ocean', *s) and g.call('top_unit_in_square', *s) < 0 for s in sea):
                    return (x, y), sea[0], sea[1]
    raise AssertionError('no coast')


def neighbours(g):
    """an empty land square with an empty land square east of it"""
    for x, y in free_land(g, 400, apart=1):
        if all(g.call('top_unit_in_square', x + d, y) < 0 and not g.call('terrain_is_ocean', x + d, y)
               and g.call('is_colony', x + d, y) < 0 and g.call('find_village', x + d, y) < 0 for d in (0, 1)):
            return x, y
    raise AssertionError('no two free squares')


def made(g, kind, nation, x, y):
    u = g.call('create_unit', kind, nation, x, y)
    assert u >= 0, 'unit made'
    if nation < 4:
        g.nation_units(nation, g.nation_units(nation) + 1)     # as collect_stats would count it
    return u


def test_units_past_the_301st_made_moved_carried_killed_saved():
    """with the units' limit raised: units made past the 301st, moved, stacked, carried by a ship
    and put ashore, one killed in combat (the units after it, and their native fields, moving
    down), a unit's route and home past the 4 bits and the signed byte (UnitExt, a side table),
    units deleted across the 301st moving their rows down into the projection, every row saved
    and loaded, and turns played; the projection poisoned between checkpoints throughout"""
    with Game(**DEMO) as g:
        assert g.run_to(turn=10, kind=2)
        assert g.set_limits(units=1000, units_per_nation=300, colonies=400, routes=40)
        fill(g, 100)
        assert g.game_record().unit_count > 400
        assert_units_projected(g)

        # moved, and stacked: a ship past the 301st carries a colonist past it, and puts him ashore
        land, sea, sea2 = coast(g)
        ship, colonist = made(g, C.UNIT_CARAVEL, 0, *sea), made(g, C.UNIT_COLONISTS, 0, *land)
        assert ship > 301 and colonist == ship + 1
        assert first_at(g, *land) == colonist
        g.unit(colonist).moves_used = 0
        g.call('move_unit', colonist, *sea)
        assert (g.unit(colonist).x, g.unit(colonist).y) == sea, 'aboard'
        assert g.unit(colonist).orders == C.ORDERS_SENTRY
        assert g.call('top_unit_in_square', *sea) == colonist and g.call('next_unit', colonist) == ship, \
            'one stack: the colonist, then his ship'
        assert first_at(g, *land) < 0
        g.unit(ship).moves_used = 0
        g.call('move_unit', ship, *sea2)
        assert (g.unit(colonist).x, g.unit(colonist).y) == sea2, 'carried with the ship'
        g.unit(ship).moves_used = 0
        g.call('move_unit', ship, *sea)
        g.unit(colonist).moves_used = 0
        g.call('move_unit', colonist, *land)
        assert (g.unit(colonist).x, g.unit(colonist).y) == land, 'put ashore'
        assert (g.unit(ship).x, g.unit(ship).y) == sea and g.call('next_unit', ship) < 0, 'the ship alone'

        # a route and a home past what the record holds, on a unit past the 301st
        assert g.set_limits(units=1000, units_per_nation=300, colonies=400, routes=40)
        make_routes(g, 40)
        tail = made(g, C.UNIT_COLONISTS, 1, *land)
        g.call('set_unit_route', tail, 37)
        g.unit_home(tail, 200)
        assert g.call('get_unit_route', tail) == 37 and g.unit_home(tail) == 200

        # killed: braves attacked until one dies; the units after it move down, with their fields
        x, y = neighbours(g)
        soldier = made(g, C.UNIT_DRAGOONS, 0, x, y)
        for _ in range(20):
            brave = made(g, C.UNIT_BRAVES, 4, x + 1, y)
            after = made(g, C.UNIT_COLONISTS, 1, x, y + 1) if g.call('terrain_is_ocean', x, y + 1) == 0 else -1
            if after >= 0:
                g.call('set_unit_route', after, 21)
            n = g.game_record().unit_count
            g.unit(soldier).moves_used = 0
            g.call('combat_fight', soldier, x + 1, y, 0, 1)
            if g.game_record().unit_count == n - 1:
                break
        else:
            raise AssertionError('no brave died')
        assert first_at(g, x + 1, y) < 0, 'the brave is gone from his square'
        if after >= 0:
            assert g.unit(after - 1).y == y + 1 and g.call('get_unit_route', after - 1) == 21, \
                'the unit after him moved down, its route with it'
        assert g.call('get_unit_route', tail) == 37 and g.unit_home(tail) == 200, 'below him: unmoved'

        # deleted across the 301st: unit 301 moves down into the projection, its fields with it
        g.call('set_unit_route', 301, 33)
        g.unit_home(301, 150)
        first_past = g.unit_bytes(301)[:24]          # (delete_unit renumbers the links after it)
        g.call('delete_unit', 5)
        assert g.unit_bytes(300)[:24] == first_past and unit_projected(g, 300)[:24] == first_past, \
            'unit 301 moved down into the original\'s 301, and into the projection'
        assert g.call('get_unit_route', 300) == 33 and g.unit_home(300) == 150
        tail -= 1
        assert g.call('get_unit_route', tail) == 37 and g.unit_home(tail) == 200
        assert_units_projected(g)

        # saved and loaded: the rows, and the native fields as the save's UEXT chunk
        n = g.game_record().unit_count
        rows = [g.unit_bytes(i) for i in range(n)]
        assert g.call('save_game', 'COLONY07.SAV') == 0
        chunks = ocf.read(open(os.path.join(g.write, 'COLONY07.SVX'), 'rb').read(), b'OCSV')[2]
        assert any(c.id == b'UEXT' for c in chunks), 'the units\' native fields: their own chunk'
        assert not any(c.id == b'STAT' and c.data[:8].rstrip(b'\0') == b'UNITEXT' for c in chunks)
        for i in range(n):
            g.unit(i).type = 0
        g.call('set_unit_route', tail, 2)
        g.unit_home(300, 7)
        assert g.call('load_game_file', 'COLONY07.SAV') == 0
        assert g.game_record().unit_count == n
        assert [g.unit_bytes(i) for i in range(n)] == rows, 'every unit saved and loaded'
        assert g.call('get_unit_route', tail) == 37 and g.unit_home(tail) == 200
        assert g.call('get_unit_route', 300) == 33 and g.unit_home(300) == 150
        assert_units_projected(g)

        assert g.run_to(turn=13, kind=2), 'three more turns, the projection poisoned between checkpoints'
        assert g.game_record().unit_count > 400
        assert_units_projected(g)


# ---- the counts kept in bytes (step 6)

# the 19 counts (Count, dgroup.h): name, entries, read signed
COUNTS = [('g_nation_unit_count', 4, False), ('g_nation_ships_in_transit', 4, False),
          ('g_nation_armed_ships', 4, False), ('g_europe_land_units', 4, False),
          ('g_nation_free_colonists', 4, False), ('g_specialty_tally', 30, False),
          ('g_region_unit_count', 64, False), ('g_unit_tally', 76, False), ('g_nation_colony_count', 4, False),
          ('g_region_colony_count', 64, False), ('g_colonies_besieged', 1, False),
          ('g_colonies_blockaded', 1, False), ('g_colonies_with_room', 4, True),
          ('g_region_settlements', 16, False), ('g_tribe_settlement_count', 8, False),
          ('g_nation_ship_count', 4, False), ('g_last_route', 1, True), ('g_x_hi', 1, True), ('g_y_hi', 1, True)]
# those whose bytes the original's saved game holds, and the number of each in the high bytes'
# record (the OpenCol part's record 2, the .SVX's WIDE chunk: n, then id, size and bytes each)
SAVED = {'g_nation_unit_count': 1, 'g_nation_armed_ships': 2, 'g_region_unit_count': 3,
         'g_nation_free_colonists': 4, 'g_unit_tally': 5, 'g_nation_colony_count': 6,
         'g_region_colony_count': 7, 'g_region_settlements': 8, 'g_tribe_settlement_count': 9,
         'g_nation_ship_count': 10}


def count_place(g, name, i=0):
    """entry i's byte in the data segment (its projection), as a linear address"""
    return g._ds.value * 16 + records()['Dgroup'].fields[name].offset + i


def assert_counts_projected(g):
    for name, n, _ in COUNTS:
        for i in range(n):
            assert g.mem[count_place(g, name, i)] == g.wide(name, i) & 0xff, \
                "%s[%d]: its projection is its value's low byte" % (name, i)


def hi_of(value, signed):
    """the high byte the port kept beside a count's byte before step 6: the value less the byte
    read as the original read it, over 256"""
    lo = value & 0xff
    return ((value - (lo - 256 if signed and lo >= 128 else lo)) >> 8) & 0xff


def test_the_counts_projection_is_their_values_written_with_every_write():
    """every count's byte in the data segment is its value's low 8 bits at a checkpoint, and right
    after the game writes the value, between two sync points: the 1994 code reads those bytes by
    address past its own arrays' ends (docs/memory-plan.md, step 6)"""
    with Game(**DEMO) as g:
        assert g.run_to(turn=10, kind=2)
        assert g.wide('g_nation_unit_count', 0) > 0 and g.wide('g_tribe_settlement_count', 0) > 0
        assert_counts_projected(g)
        assert g.run_to(turn=12, kind=1), 'two more turns, the counts counted again'
        assert_counts_projected(g)
        own = g.wide('g_nation_unit_count', 0)
        g.wide('g_nation_unit_count', 0, 200)
        g.wide('g_unit_tally', 0, 200)
        collect = g.lib.collect_stats                 # called directly: no sync point around it
        collect.argtypes = [ctypes.c_int16]
        collect(0)
        assert g.wide('g_nation_unit_count', 0) == own, 'counted again'
        assert g.mem[count_place(g, 'g_nation_unit_count', 0)] == own, 'its byte written with the value'
        assert g.mem[count_place(g, 'g_unit_tally', 0)] == g.wide('g_unit_tally', 0) != 200
        assert_counts_projected(g)


def test_bytes_written_into_a_counts_projection_reach_its_value():
    """a count's byte written by address (a test, the original's code in tests/unit): taken into
    the value at the next sync point, its high byte kept, read signed where the original read it
    signed; and a byte the original's index reached past an array (count_set_byte) the same way"""
    with Game(**DEMO) as g:
        assert g.run_to(turn=10, kind=2)
        g.wide('g_nation_colony_count', 1, 300)       # a high byte of 1, only a raised limit's
        g.mem[count_place(g, 'g_nation_colony_count', 1)] = 7
        g.lib.port_memory_changed()
        assert g.wide('g_nation_colony_count', 1) == 263, 'the byte taken, its high byte kept'
        g.wide('g_colonies_with_room', 2, -1)
        g.mem[count_place(g, 'g_colonies_with_room', 2)] = 5
        g.lib.port_memory_changed()
        assert g.wide('g_colonies_with_room', 2) == 5
        g.mem[count_place(g, 'g_colonies_with_room', 2)] = 0xfe
        g.lib.port_memory_changed()
        assert g.wide('g_colonies_with_room', 2) == -2, 'a signed byte, read signed'
        # nation -1's colonies, as colony_plan reads them, are the last unit tally's byte
        g.wide('g_unit_tally', 75, 300)
        assert count_place(g, 'g_nation_colony_count', -1) == count_place(g, 'g_unit_tally', 75)
        put = g.lib.count_set_byte
        put.argtypes = [ctypes.c_void_p, ctypes.c_uint8]
        put(ctypes.addressof(g.mem) + count_place(g, 'g_nation_colony_count', -1), 9)
        assert g.wide('g_unit_tally', 75) == 265 and g.mem[count_place(g, 'g_unit_tally', 75)] == 9
        g.wide('g_nation_colony_count', 1, 1)
        g.wide('g_colonies_with_room', 2, 0)
        g.wide('g_unit_tally', 75, 0)
        assert g.run_to(turn=11, kind=2), 'a turn played on'
        assert_counts_projected(g)


def test_counts_past_255_saved_and_loaded():
    """every count given a value past its byte: the projection holds the low bytes, the saved game
    the low bytes in the original's records and the high bytes of the ten it saves in the WIDE
    chunk, by their numbers; loaded back whole; and the game plays on, the trap on"""
    with Game(**DEMO) as g:
        assert g.run_to(turn=10, kind=2)
        assert g.set_limits(units=2000, units_per_nation=500, colonies=400, settlements=600)
        want = {}
        for k, (name, n, signed) in enumerate(COUNTS):
            want[name] = [256 * (1 + (k + i) % 3) + (k * 7 + i * 13) % 256 for i in range(n)]
            for i, v in enumerate(want[name]):
                g.wide(name, i, v)
        g.lib.port_memory_sync()
        assert_counts_projected(g)
        assert g.call('save_game', 'COLONY07.SAV') == 0
        chunks = ocf.read(open(os.path.join(g.write, 'COLONY07.SVX'), 'rb').read(), b'OCSV')[2]
        wide = [c for c in chunks if c.id == b'WIDE']
        assert len(wide) == 1 and wide[0].flags & ocf.REQUIRED, 'the high bytes: a REQUIRED chunk'
        data, saved = wide[0].data, {}
        n, at = int.from_bytes(data[:2], 'little'), 2
        for _ in range(n):
            cid, size = int.from_bytes(data[at:at + 2], 'little'), int.from_bytes(data[at + 2:at + 4], 'little')
            saved[cid] = data[at + 4:at + 4 + size]
            at += 4 + size
        signed = {name: s for name, _, s in COUNTS}
        for name, cid in SAVED.items():
            assert saved[cid] == bytes(hi_of(v, signed[name]) for v in want[name]), name
        for name, n, _ in COUNTS:
            for i in range(n):
                g.wide(name, i, 1)
        assert g.call('load_game_file', 'COLONY07.SAV') == 0
        for name, n, _ in COUNTS:
            got = [g.wide(name, i) for i in range(n)]
            if name in SAVED:
                assert got == want[name], '%s: saved and loaded' % name
            else:                                     # not in the original's records: the game's
                assert got == [1] * n, name           # own, counted again when it needs them
        assert_counts_projected(g)
        for name, n, _ in COUNTS:                     # the game's own counts again, to play on
            for i in range(n):
                g.wide(name, i, want[name][i] & 0xff if name in ('g_x_hi', 'g_y_hi', 'g_last_route') else 0)
        g.wide('g_x_hi', 0, g.dg.g_map_size.w - 6)
        g.wide('g_y_hi', 0, g.dg.g_map_size.h - 6)
        g.wide('g_last_route', 0, -1)
        assert g.run_to(turn=12, kind=2), 'two turns played, the counts counted again'
        assert_counts_projected(g)


def test_an_old_svx_with_the_high_bytes_record_loads():
    """a saved game whose WIDE chunk was written by the format alone, as OpenCol wrote it before
    the counts were native (a high byte per entry beside the original's bytes, by count number,
    and a number this build does not know, skipped): loaded into the values"""
    with Game(**DEMO) as g:
        assert g.run_to(turn=10, kind=2)
        assert g.call('save_game', 'COLONY07.SAV') == 0
        low_units = [g.wide('g_nation_unit_count', i) & 0xff for i in range(4)]
        low_tribes = [g.wide('g_tribe_settlement_count', i) & 0xff for i in range(8)]
        low_tally = [g.wide('g_unit_tally', i) & 0xff for i in range(76)]
        path = os.path.join(g.write, 'COLONY07.SVX')
        chunks = ocf.read(open(path, 'rb').read(), b'OCSV')[2]
        assert not any(c.id == b'WIDE' for c in chunks), "the original's game: no high bytes"
        record = (3).to_bytes(2, 'little')
        record += (1).to_bytes(2, 'little') + (4).to_bytes(2, 'little') + bytes([1, 0, 2, 0])
        record += (99).to_bytes(2, 'little') + (3).to_bytes(2, 'little') + bytes([7, 7, 7])
        record += (9).to_bytes(2, 'little') + (8).to_bytes(2, 'little') + bytes([0, 0, 0, 1, 0, 0, 0, 0])
        first_part = next(k for k, c in enumerate(chunks) if c.id in (b'UEXT', b'RSRC', b'RUMR', b'STAT', b'RULE',
                                                                         b'VNOT'))
        chunks.insert(first_part, ocf.Chunk(b'WIDE', 1, ocf.REQUIRED, record))
        open(os.path.join(g.write, 'COLONY08.SVX'), 'wb').write(ocf.write(b'OCSV', chunks))
        for i in range(4):
            g.wide('g_nation_unit_count', i, 0)
        g.wide('g_unit_tally', 5, 300)                # not in the record: its high byte cleared
        assert g.call('load_game_file', 'COLONY08.SAV') == 0
        assert [g.wide('g_nation_unit_count', i) for i in range(4)] == \
            [low_units[0] + 256, low_units[1], low_units[2] + 512, low_units[3]]
        assert [g.wide('g_tribe_settlement_count', i) for i in range(8)] == \
            [b + (256 if i == 3 else 0) for i, b in enumerate(low_tribes)]
        assert [g.wide('g_unit_tally', i) for i in range(76)] == low_tally
        assert_counts_projected(g)


# ---- the game record, the nations' texts and the nations (step 7)

GAME, TEXTS, NATIONS = 0x5380, 0x540e, 0x8808   # their projections' places in the data segment


def record_projected(g, at, rec, i=0):
    """entry i of a record at DS:at, its bytes in the data segment: its projection"""
    size = records()[rec].size
    a = g._ds.value * 16 + at + i * size
    return bytes(g.mem[a:a + size])


def record_bytes(view, rec):
    return bytes(view._mem[view._base:view._base + records()[rec].size])


def text_field(view, field, value=None):
    """a nation's text's field (leader, country: 24 chars): its bytes; set with value"""
    f = records()['NationText'].fields[field]
    a = view._base + f.offset
    if value is not None:
        view._mem[a:a + 24] = value.ljust(24, b'\0')
    return bytes(view._mem[a:a + 24])


def assert_fixed_projected(g):
    assert record_projected(g, GAME, 'GameState') == record_bytes(g.game_record(), 'GameState'), \
        'the game record: its projection is its record'
    for n in range(4):
        assert record_projected(g, TEXTS, 'NationText', n) == record_bytes(g.nation_text(n), 'NationText'), \
            'nation %d\'s text: its projection is its row' % n
        assert record_projected(g, NATIONS, 'Nation', n) == record_bytes(g.nation_record(n), 'Nation'), \
            'nation %d: its projection is its row' % n


def test_the_fixed_records_projection_is_their_rows_at_a_checkpoint():
    with Game(**DEMO) as g:
        assert g.run_to(turn=10, kind=2)
        assert g.game_record().year > 1492
        assert_fixed_projected(g)
        assert g.run_to(turn=12, kind=1), 'two more turns, every record written'
        assert_fixed_projected(g)


def test_the_current_nation_pointer_reaches_the_row():
    with Game(**DEMO) as g:
        assert g.run_to(turn=10, kind=2)
        size = records()['Nation'].size
        g.call('set_europe', 2)
        assert g.dg.g_cur_nation_rec == NATIONS + 2 * size, 'nation 2: its 1994 offset'
        good = C.GOODS_FURS
        g.nation_record(2).price[good] = 9           # the row only: the projection keeps the old price
        assert g.call('europe_bid_price', good) == 8, 'the price read through the pointer, in the row'


def test_bytes_written_into_the_fixed_records_projection_reach_them():
    with Game(**DEMO) as g:
        assert g.run_to(turn=10, kind=2)
        nation, game = records()['Nation'], records()['GameState']
        at = g._ds.value * 16 + NATIONS + 1 * nation.size + nation.fields['gold'].offset
        g.mem[at:at + 4] = (123456).to_bytes(4, 'little')   # by bytes, as a test or the original's code writes
        assert g.call('check_gold', 1) == 123456, 'the game read the bytes written into the 1 MB'
        assert g.nation_record(1).gold == 123456
        at = g._ds.value * 16 + GAME + game.fields['year'].offset
        g.mem[at:at + 2] = (1555).to_bytes(2, 'little')
        g.lib.port_memory_changed()
        assert g.game_record().year == 1555, 'the year written into the 1 MB reached the record'
        text = records()['NationText']
        at = g._ds.value * 16 + TEXTS + 3 * text.size + text.fields['country'].offset
        g.mem[at:at + 8] = b'Holland\0'
        g.lib.port_memory_changed()
        assert text_field(g.nation_text(3), 'country')[:8] == b'Holland\0'


def america_name(g, n):
    fn = g.lib.get_america_name
    fn.argtypes, fn.restype = [ctypes.c_int16], ctypes.c_char_p
    return fn(n)


def test_the_fixed_records_changed_natively_are_what_the_game_reads():
    """a nation's gold, tax, prices and relations, a nation's country, and the game record's flags,
    nations, year, turn and counts, changed in the rows alone: the game reads and writes them
    there, and the 1 MB shows them after the call (the projection, written at the sync point)"""
    with Game(**DEMO) as g:
        assert g.run_to(turn=10, kind=2)
        # a nation's gold
        g.nation_record(1).gold = 777
        assert g.call('check_gold', 1) == 777
        g.call('add_gold', 1, 23)
        assert g.nation_record(1).gold == 800
        assert record_projected(g, NATIONS, 'Nation', 1) == record_bytes(g.nation_record(1), 'Nation')
        # its tax and its prices, through the current nation's pointer
        good = C.GOODS_FURS
        nat = g.nation_record(1)
        nat.price[good] = 5
        g.call('set_europe', 1)
        earned = []
        for tax in (0, 50):
            nat.tax = tax
            before = nat.trade_gold[good]
            g.call('traffic_to_europe', good, 100)
            earned.append(nat.trade_gold[good] - before)
        assert earned == [400, 200], 'the bid price (5 - 1) times 100, less the tax read in the row'
        # its relations
        nat.rel[2] = 0x22
        assert g.call('get_treaty', 1, 2) == 0x22
        # a nation's country, read by the game as a pointer into its row
        text_field(g.nation_text(2), 'country', b'Castile')
        assert america_name(g, 2) == b'Castile'
        # the game record: the declaration's names follow its flags and nations
        rec = g.game_record()
        rebels, plain = g.dg.g_misc_words[C.MISC_REBELS], g.dg.g_nation_adjective[0]
        assert g.call('get_name', 0) == plain
        flags = rec.game_flags
        rec.player_nation, rec.game_flags = 0, flags | C.GAMEFLAG_INDEPENDENCE
        assert g.call('get_name', 0) == rebels, 'the flag and the player read in the record'
        rec.game_flags = flags
        # its counts: a unit made at the record's count, the count raised in the record
        n = rec.unit_count
        u = g.call('create_unit', C.UNIT_COLONISTS, 0, g.unit(0).x, g.unit(0).y)
        assert u == n and g.game_record().unit_count == n + 1
        assert record_projected(g, GAME, 'GameState') == record_bytes(g.game_record(), 'GameState')
        g.call('delete_unit', u)
        # its year and turn: the game counts on from what the record holds
        rec.year, turn = 1550, rec.turn_counter
        rec.turn_counter = turn + 20
        assert g.run_to(turn=turn + 21, kind=2), 'a turn played'
        assert g.game_record().year == 1551 and g.game_record().turn_counter == turn + 21
        assert_fixed_projected(g)


def test_the_fixed_records_saved_and_loaded():
    with Game(**DEMO) as g:
        assert g.run_to(turn=10, kind=2)
        g.nation_record(3).gold = 98765
        g.nation_record(0).rel[5] = 0x41
        text_field(g.nation_text(1), 'leader', b'Louis')
        g.game_record().year = 1530
        want = (record_bytes(g.game_record(), 'GameState'),
                [record_bytes(g.nation_text(n), 'NationText') for n in range(4)],
                [record_bytes(g.nation_record(n), 'Nation') for n in range(4)])
        assert g.call('save_game', 'COLONY07.SAV') == 0
        g.game_record().year = 1700
        for n in range(4):
            g.nation_record(n).gold = 1
            g.nation_text(n).control = 9
        assert g.call('load_game_file', 'COLONY07.SAV') == 0
        got = (record_bytes(g.game_record(), 'GameState'),
               [record_bytes(g.nation_text(n), 'NationText') for n in range(4)],
               [record_bytes(g.nation_record(n), 'Nation') for n in range(4)])
        assert got == want, 'every record saved and loaded'
        assert_fixed_projected(g)
        assert g.run_to(turn=12, kind=2), 'two turns played on, the projection poisoned between checkpoints'
        assert_fixed_projected(g)


def test_the_declaration_and_turns_after_it_keep_the_fixed_records():
    """the declaration's scenario (the golden decl_d's start: _DECLARE.SAV loaded, independence
    declared at the first chance, the computer playing the rebels): the war's turns keep the game
    record, the nations and their texts, written by the war's code, the same in the rows and the
    projection at every turn, the trap on"""
    import json
    import shutil
    rec = json.load(open(os.path.join(ROOT, 'tests', 'golden', 'decl_d.json')))['start']
    g = Game(seed=rec['seed'], args=rec['args'], script=rec['script'], declare=True, psp=rec['psp'])
    shutil.copy(os.path.join(ROOT, 'tests', 'scenarios', '_DECLARE.SAV'), os.path.join(g.write, 'COLONY00.SAV'))
    with g:
        assert g.run_to(kind=2)
        assert g.game_record().game_flags & C.GAMEFLAG_INDEPENDENCE, 'declared at the first chance'
        declared = g.turn
        assert_fixed_projected(g)
        for t in range(declared + 1, declared + 5):
            assert g.run_to(turn=t, kind=2), 'turn %d of the war' % (t - declared)
            assert_fixed_projected(g)


def burned(g, n):
    hi = (ctypes.c_uint8 * 4).in_dll(g.lib, 'g_villages_burned_hi')
    return g.nation_record(n).villages_burned + 256 * hi[n]


def test_villages_burned_past_255_counted_saved_and_loaded():
    """a nation's villages burned, its record's byte and the high byte beside the rows
    (villages_burned, src/port/tables.h): counted past 255 when a village burns, saved, loaded"""
    with Game(**DEMO) as g:
        assert g.run_to(turn=10, kind=2)
        hi = (ctypes.c_uint8 * 4).in_dll(g.lib, 'g_villages_burned_hi')
        g.nation_record(0).villages_burned, hi[0] = 255, 0
        squares = {(g.settlement(v).x, g.settlement(v).y) for v in range(g.game_record().settlement_count)}
        for v in range(g.game_record().settlement_count):
            x, y = g.settlement(v).x, g.settlement(v).y
            land = [(x + dx, y + dy) for dx, dy in ((-1, 0), (1, 0), (0, -1), (0, 1))
                    if g.call('terrain_is_ocean', x + dx, y + dy) == 0 and (x + dx, y + dy) not in squares
                    and g.call('is_colony', x + dx, y + dy) < 0]
            if land:
                break
        count = g.game_record().settlement_count
        for _ in range(60):
            u = made(g, C.UNIT_DRAGOONS, 0, *land[0])
            g.unit(u).moves_used = 0
            g.call('combat_fight', u, x, y, 0, 1)
            if g.game_record().settlement_count < count:
                break
        else:
            raise AssertionError('the village never burned')
        assert burned(g, 0) == 256, 'counted past the byte'
        assert g.nation_record(0).villages_burned == 0 and hi[0] == 1
        assert g.call('save_game', 'COLONY07.SAV') == 0
        g.nation_record(0).villages_burned, hi[0] = 3, 0
        assert g.call('load_game_file', 'COLONY07.SAV') == 0
        assert burned(g, 0) == 256, 'saved and loaded'
        assert_fixed_projected(g)


# ---- the map's planes (step 8)

PLANES = 0x15c                  # g_plane0..3 in the data segment: four far pointers, offset then segment


def plane_far(g, p):
    """plane p's far pointer: (segment, offset)"""
    at = g._ds.value * 16 + PLANES + 4 * p
    off, seg = struct.unpack('<HH', bytes(g.mem[at:at + 4]))
    return seg, off


def plane_size(g):
    return g.dg.g_map_size.w * g.dg.g_map_size.h


def projected_plane(g, p):
    """plane p's bytes in its DOS block: its projection"""
    seg, off = plane_far(g, p)
    at = seg * 16 + off
    return bytes(g.mem[at:at + plane_size(g)])


LOCS = ('map_loc', 'feature_loc', 'continent_loc', 'site_loc')


def native_plane(g, p):
    """plane p's native bytes, where the game's own map_loc .. site_loc reach them"""
    loc = getattr(g.lib, LOCS[p])
    loc.restype = ctypes.c_void_p
    loc.argtypes = [ctypes.c_int16, ctypes.c_int16]
    return (ctypes.c_uint8 * plane_size(g)).from_address(loc(0, 0))


def screen(g):
    """the 320 x 200 screen the map is drawn on (A000)"""
    return bytes(g.mem[0xa0000:0xa0000 + 64000])


def in_1mb(g, address):
    base = ctypes.addressof(g.mem)
    return base <= address < base + len(g.mem)


def assert_planes_projected(g):
    for p in range(4):
        assert projected_plane(g, p) == bytes(native_plane(g, p)), 'plane %d: its projection is the native plane' % p


def visible_land(g, n=1):
    """n land squares inside the map view, with no colony, village, unit or road"""
    d = g.dg
    found = []
    for y in range(d.g_view_y0 + 1, d.g_view_y1):
        for x in range(d.g_view_x0 + 1, d.g_view_x1):
            if g.call('terrain_is_ocean', x, y) == 0 and g.call('feature_get', x, y) & 0x0f == 0:
                found.append((x, y))
                if len(found) == n:
                    return found
    raise AssertionError('only %d free squares in view' % len(found))


def test_the_planes_are_native_and_projected_at_checkpoints():
    with Game(**DEMO) as g:
        assert g.run_to(turn=10, kind=2)
        assert ctypes.c_uint32.in_dll(g.lib, 'g_planes_span').value > 0, 'the four DOS blocks projected'
        for p in range(4):
            seg, off = plane_far(g, p)
            assert off == 0 and seg < 0xa000, 'plane %d: the DOS block the game allocated, %04x:%04x' % (p, seg, off)
            assert not in_1mb(g, ctypes.addressof(native_plane(g, p))), 'plane %d: native' % p
        assert_planes_projected(g)
        assert g.run_to(turn=12, kind=2), 'two turns, the projection poisoned between checkpoints'
        assert_planes_projected(g)


def test_bytes_written_into_a_plane_reach_the_native_plane():
    with Game(**DEMO) as g:
        assert g.run_to(turn=10, kind=2)
        (x, y), = visible_land(g)
        seg, off = plane_far(g, 1)
        at = seg * 16 + off + y * g.dg.g_map_size.w + x
        g.mem[at] |= C.MAP1_ROAD                       # by bytes, as a test or the original's code writes
        assert g.call('feature_get', x, y) & C.MAP1_ROAD, 'the game read the byte written into the 1 MB'
        assert native_plane(g, 1)[y * g.dg.g_map_size.w + x] & C.MAP1_ROAD
        assert g.run_to(turn=11, kind=2)
        assert native_plane(g, 1)[y * g.dg.g_map_size.w + x] & C.MAP1_ROAD, 'kept past the checkpoint'
        assert_planes_projected(g)


def test_the_map_changed_natively_is_read_and_drawn():
    """a road built, a forest cleared and a colony founded: written in the native planes by the
    game's own code (through the pointers feature_loc and map_loc give), read back by the game, in
    the projection after the next sync point, and drawn by the map view (which walks the planes by
    the far pointers it stores, g_cur_p0/p1/p3)"""
    with Game(**DEMO) as g:
        assert g.run_to(turn=10, kind=2)
        w = g.dg.g_map_size.w
        g.game_record().reveal_all = 1                 # the map view shows every square
        road, colony = visible_land(g, 2)
        u = g.call('create_unit', C.UNIT_COLONISTS, 0, *road)
        assert u >= 0
        g.call('main_screen_draw')
        before = screen(g)
        g.unit(u).spec = C.JOB_PIONEER
        g.unit(u).orders = C.ORDERS_BUILD_ROAD
        g.unit(u).counter = 20                         # the last turn of its work
        g.call('perform_orders_road', u)
        assert g.call('feature_get', *road) & C.MAP1_ROAD, 'the road read back'
        assert native_plane(g, 1)[road[1] * w + road[0]] & C.MAP1_ROAD
        assert projected_plane(g, 1)[road[1] * w + road[0]] & C.MAP1_ROAD, 'and projected after the call'
        g.call('main_screen_draw')
        with_road = screen(g)
        assert with_road != before, 'the road drawn'
        g.call('feature_set', road[0], road[1], C.MAP1_ROAD, 0)
        g.call('main_screen_draw')
        assert screen(g) != with_road, 'and gone again'   # (not before: the work changed the pioneer's orders)
        seg, off = plane_far(g, 1)
        g.mem[seg * 16 + off + road[1] * w + road[0]] |= C.MAP1_ROAD   # the same road, by bytes
        g.call('main_screen_draw')
        assert screen(g) == with_road, 'drawn the same from the bytes written into the 1 MB'

        forest = next((x, y) for y in range(3, 68) for x in range(3, 54)
                      if 8 <= g.call('terrain_at', x, y) < 24 and g.call('feature_get', x, y) & 0x0f == 0
                      and not g.call('map_get', x, y) & 0xa0)
        terrain = g.call('terrain_at', *forest)
        u2 = g.call('create_unit', C.UNIT_COLONISTS, 0, *forest)
        g.unit(u2).spec = C.JOB_PIONEER
        g.unit(u2).orders = C.ORDERS_PLOW
        g.unit(u2).counter = 20
        g.call('perform_orders_clear', u2)
        assert g.call('terrain_at', *forest) == terrain - 8, 'the forest cleared, read back'
        assert projected_plane(g, 0)[forest[1] * w + forest[0]] & 0x1f == terrain - 8

        g.call('owner_set', colony[0], colony[1], 0)
        c = g.call('create_colony', 0, colony[0], colony[1], -1)
        assert c >= 0
        assert g.call('is_colony', *colony) == 0, 'the colony read back from plane 1 and plane 2'
        assert native_plane(g, 1)[colony[1] * w + colony[0]] & C.MAP1_SETTLEMENT
        assert_planes_projected(g)
        assert g.run_to(turn=12, kind=2), 'two more turns on the changed map, the trap on'
        assert_planes_projected(g)
        assert g.call('is_colony', *colony) == 0


def test_the_planes_saved_and_loaded():
    with Game(**DEMO) as g:
        assert g.run_to(turn=10, kind=2)
        before = [bytes(native_plane(g, p)) for p in range(4)]
        assert g.call('save_game', 'COLONY07.SAV') == 0
        for p in range(4):
            ctypes.memset(ctypes.addressof(native_plane(g, p)), 0x5a, plane_size(g))
        assert g.call('load_game_file', 'COLONY07.SAV') == 0
        assert [bytes(native_plane(g, p)) for p in range(4)] == before, 'every plane saved and loaded'
        assert_planes_projected(g)
        assert g.run_to(turn=12, kind=2)
        assert_planes_projected(g)


def test_a_bigger_maps_planes_have_no_projection():
    with Game(**DEMO) as g:
        assert g.set_map(120, 150)
        assert g.run_to(turn=3, kind=2)
        assert ctypes.c_uint32.in_dll(g.lib, 'g_planes_span').value == 0, 'nothing projected'
        for p in range(4):
            seg, off = plane_far(g, p)
            assert seg >= 0xfff0, 'plane %d: a native region' % p
        assert g.call('map_get', 119, 149) == native_plane(g, 0)[149 * 120 + 119]
