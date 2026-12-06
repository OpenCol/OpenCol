"""Past the original's limits (docs/limits-plan.md): the code ready for more units than 300.

The limits are the original's in the game; these tests raise them for their run only
(Game.set_limits, src/port/game_limits.h) and prove that what lies past the 1994 table works:
units created past it, deleted across it, saved and loaded, and a game that plays on with them.
"""
import ctypes
import os
import struct
import subprocess
import sys
import tempfile

from game import C, Game, records

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', 'tools'))
import ocf  # noqa: E402

DEMO = dict(seed=0x0101, args='-D -D -C:N')


def fill(g, per_nation):
    """colonists for every European nation, where its first unit stands, to per_nation units each"""
    made = []
    for nation in range(4):
        x, y = next((g.unit(i).x, g.unit(i).y) for i in range(g.game_record().unit_count)
                    if g.unit(i).flags & 0x0f == nation)
        while g.nation_units(nation) < per_nation:
            u = g.call('create_unit', C.UNIT_COLONISTS, nation, x, y)
            if u < 0:
                break
            g.nation_units(nation, g.nation_units(nation) + 1)     # as collect_stats would count it
            made.append(u)
    return made


def test_the_original_limit_holds():
    with Game(**DEMO) as g:
        g.run_to(turn=10, kind=2)
        fill(g, 250)
        assert g.game_record().unit_count <= 300, 'the original stops at 300 (%d)' % g.game_record().unit_count


def test_a_limit_past_a_table_is_refused():
    with Game(**DEMO) as g:
        assert not g.set_limits(units=5000), 'more units than the table holds'
        assert not g.set_limits(colonies=996), "a colony's number + 1 stays below the menus' 997-1001"
        assert g.set_limits(colonies=995)
        assert not g.set_limits(settlements=1001), 'the settlements\' table holds 1000'


def test_units_past_300():
    with Game(**DEMO) as g:
        g.run_to(turn=10, kind=2)
        assert g.set_limits(units=1000, units_per_nation=200)
        made = fill(g, 200)
        n = g.game_record().unit_count
        assert n > 600, 'units created past the 1994 table: %d' % n
        past = [u for u in made if u >= 301]
        assert past and all(g.unit(u).type == C.UNIT_COLONISTS for u in past)
        assert all(g.unit(u).flags & 0x0f in range(4) for u in past)


def test_deleting_shifts_the_units_down_across_the_table_end():
    with Game(**DEMO) as g:
        g.run_to(turn=10, kind=2)
        g.set_limits(units=1000, units_per_nation=200)
        fill(g, 200)
        n = g.game_record().unit_count
        before = [g.unit_bytes(i) for i in range(n)]
        g.call('delete_unit', 100)
        assert g.game_record().unit_count == n - 1
        after = [g.unit_bytes(i) for i in range(n - 1)]
        # the unit that was 301 (the port's first) is now 300 (the 1994 table's last), and so on;
        # delete_unit also renumbers the stack links above 100, so compare the units' places
        for i in (299, 300, 301, n - 2):
            assert after[i][:13] == before[i + 1][:13], 'unit %d is the one that was %d' % (i, i + 1)


def test_saving_and_loading_units_past_300():
    with Game(**DEMO) as g:
        g.run_to(turn=10, kind=2)
        g.set_limits(units=1000, units_per_nation=200)
        fill(g, 200)
        n = g.game_record().unit_count
        before = [g.unit_bytes(i) for i in range(n)]
        assert g.call('save_game', 'COLONY07.SAV') == 0, 'saved'
        for i in range(n):                              # spoil them, so the load must bring them back
            g.unit(i).type = 0
        assert g.call('load_game_file', 'COLONY07.SAV') == 0, 'loaded'
        assert g.game_record().unit_count == n
        assert [g.unit_bytes(i) for i in range(n)] == before, 'every unit back, the port\'s too'


def test_the_game_plays_on_with_units_past_300():
    with Game(**DEMO) as g:
        g.run_to(turn=10, kind=2)
        g.set_limits(units=1000, units_per_nation=200)
        fill(g, 200)
        assert g.run_to(turn=15, kind=2), 'five more turns, the computer moving 600 units and more'
        assert g.game_record().unit_count > 301


def make_routes(g, n):
    """n trade routes, each named for its number, its first stop's orders count = its number % 16"""
    for i in range(n):
        r = g.route(i)
        name = ('ROUTE %d' % i).encode()
        for k in range(32):
            r.name[k] = name[k] if k < len(name) else 0
        r.sea, r.count = 0, 1
        r.stops[0].colony = 0
        r.stops[0].rest[0] = i % 16
    g.game_record().trade_route_count = n


def route_name(g, i):
    return bytes(g.route(i).name).split(b'\0')[0].decode()


def test_the_routes_limit_holds_at_the_tables_room():
    with Game(**DEMO) as g:
        assert not g.set_limits(routes=513), 'the routes\' table holds 512'
        assert g.set_limits(routes=512)


def a_ship(g, after=0):
    return next(i for i in range(after, g.game_record().unit_count)
                if C.UNIT_SHIP_FIRST <= g.unit(i).type <= C.UNIT_SHIP_LAST)


def test_a_unit_follows_a_route_past_the_sixteenth():
    with Game(**DEMO) as g:
        g.run_to(turn=10, kind=2)
        g.set_limits(routes=40)
        make_routes(g, 40)
        u = a_ship(g)
        spec = g.unit(u).spec
        g.call('set_unit_route', u, 30)
        assert g.call('get_unit_route', u) == 30, 'route 30: 4 bits in spec, the rest native'
        assert g.unit(u).spec & 0xf == 30 & 0xf and g.unit(u).spec & 0xf0 == spec & 0xf0
        g.call('set_unit_route', u, 5)
        assert g.call('get_unit_route', u) == 5


def test_a_units_route_moves_with_it_and_is_saved():
    with Game(**DEMO) as g:
        g.run_to(turn=10, kind=2)
        g.set_limits(routes=40)
        make_routes(g, 40)
        u = a_ship(g, after=1)
        g.call('set_unit_route', u, 37)
        g.call('delete_unit', 0)                        # every unit after 0 shifts down one
        assert g.call('get_unit_route', u - 1) == 37, 'the native field moved with its unit'
        assert g.call('save_game', 'COLONY07.SAV') == 0
        g.call('set_unit_route', u - 1, 2)
        assert g.call('load_game_file', 'COLONY07.SAV') == 0
        assert g.call('get_unit_route', u - 1) == 37, 'saved in the OpenCol part, and back'


def test_the_originals_game_saves_an_svx_of_the_originals_file():
    with Game(**DEMO) as g:
        g.run_to(turn=10, kind=2)
        assert g.call('save_game', 'COLONY07.SAV') == 0
        files = sorted(f.upper() for f in os.listdir(g.write))
        assert 'COLONY07.SVX' in files and 'COLONY07.SAV' not in files, files
        assert not any(f.startswith('OPENCOL$') or f.endswith('.NEW') for f in files), 'no scratch file left'
        data = open(g.write + '/COLONY07.SVX', 'rb').read()
        _, _, chunks = ocf.read(data, b'OCSV')
        stats = [c for c in chunks if c.id == b'STAT']   # OpenCol's side tables (side_tables.h)
        assert [c.id for c in chunks] == [b'HEAD'] + [r[0] for r in ocf.RECORDS] + [b'STAT'] * len(stats) + [
            ocf.PICTURE, b'INFO'], 'the original\'s records, then the side tables and the map\'s picture'
        assert stats and not any(c.flags & ocf.REQUIRED for c in stats), 'none a reader needs'
        assert chunks[-1].data.endswith(b'features=\n'), 'and nothing it needs past them'
        sav = ocf.to_sav(data)
        assert sav.startswith(b'COLONIZE\0\x1a\x49\x00'), 'its stream is a 1994 save'
        writer = chunks[-1].data.split(b'\n')[0][len(b'writer='):].decode()
        assert not [c for c in chunks if c.id == ocf.PICTURE][0].flags, 'no reader needs the picture'
        classic = ocf.without(data, b'STAT', ocf.PICTURE)
        assert ocf.from_sav(sav, writer) == classic, 'and that save is cut into the same .SVX, less the side tables'


def test_a_route_past_the_twelfth_is_reached_by_the_games_pointers():
    with Game(**DEMO) as g:
        g.run_to(turn=10, kind=2)
        g.set_limits(routes=16)
        make_routes(g, 16)
        for i in (0, 11, 12, 15):
            g.call('set_dest', i)
            seg, off = g.dg.g_cur_route_rec
            assert (seg == 0xffef) == (i >= 12), 'route %d: segment %#x (FarRecRef\'s tag past the 12th)' % (i, seg)
            g.call('set_route', 0)                      # g_cur_route_stop, inside the route
            assert g.call('get_num_orders', 0) == i % 16, 'route %d read through the stop pointer' % i


def test_removing_a_route_shifts_the_rest_across_the_twelfth():
    with Game(**DEMO) as g:
        g.run_to(turn=10, kind=2)
        g.set_limits(routes=16)
        make_routes(g, 16)
        g.call('route_remove', 5)
        assert g.game_record().trade_route_count == 15
        assert [route_name(g, i) for i in (4, 5, 11, 12, 14)] == \
            ['ROUTE 4', 'ROUTE 6', 'ROUTE 12', 'ROUTE 13', 'ROUTE 15']


def test_saving_and_loading_routes_past_the_twelfth():
    with Game(**DEMO) as g:
        g.run_to(turn=10, kind=2)
        g.set_limits(routes=16)
        make_routes(g, 16)
        assert g.call('save_game', 'COLONY07.SAV') == 0
        make_routes(g, 0)
        for i in range(16):
            g.route(i).name[0] = 0
        assert g.call('load_game_file', 'COLONY07.SAV') == 0
        assert g.game_record().trade_route_count == 16
        assert [route_name(g, i) for i in range(16)] == ['ROUTE %d' % i for i in range(16)]


def test_a_nation_past_255_units():
    with Game(**DEMO) as g:
        g.run_to(turn=10, kind=2)
        assert g.set_limits(units=2000, units_per_nation=500)
        fill(g, 400)
        own = sum(1 for i in range(g.game_record().unit_count) if g.unit(i).flags & 0x0f == 0)
        assert own >= 400
        g.nation_units(0, 0)
        g.call('collect_stats', 0)                     # the game's own count, past a byte
        assert g.nation_units(0) == own, 'counted %d of %d' % (g.nation_units(0), own)
        assert g.dg.g_nation_unit_count[0] == own & 0xff, "the original's byte holds the low bits"
        colonists = sum(1 for i in range(g.game_record().unit_count)
                        if g.unit(i).flags & 0x0f == 0 and g.unit(i).type == C.UNIT_COLONISTS)
        assert colonists > 255
        assert g.wide('g_unit_tally', C.UNIT_COLONISTS) == colonists, 'a tally per type (plus_wide), past a byte'
        assert g.wide('g_nation_free_colonists', 0) == colonists, 'the free colonists, past a byte'
        assert g.call('save_game', 'COLONY07.SAV') == 0
        g.nation_units(0, 1)
        assert g.call('load_game_file', 'COLONY07.SAV') == 0
        assert g.nation_units(0) == own, 'saved in the OpenCol part, and back'
        assert g.set_limits(units=2000, units_per_nation=own)
        assert g.call('create_unit', C.UNIT_COLONISTS, 0, g.unit(0).x, g.unit(0).y) >= 0
        g.nation_units(0, own + 1)
        assert g.call('create_unit', C.UNIT_COLONISTS, 0, g.unit(0).x, g.unit(0).y) < 0, \
            'the per-nation limit holds past 255'


def free_land(g, n, apart=2):
    """n land squares with no colony, village or unit on them, apart squares apart"""
    found = []
    for y in range(3, 68, apart):
        for x in range(3, 54, apart):
            if g.call('terrain_is_ocean', x, y) == 0 and g.call('is_colony', x, y) < 0 \
                    and g.call('find_village', x, y) < 0:
                found.append((x, y))
                if len(found) == n:
                    return found
    raise AssertionError('only %d free squares' % len(found))


def found_colonies(g, total, apart=2):
    made = []
    squares = free_land(g, total, apart)
    while g.game_record().colony_count < total:
        x, y = squares.pop()
        g.call('owner_set', x, y, C.NATION_ENGLAND)     # the colonist that founds it stands there
        c = g.call('create_colony', C.NATION_ENGLAND, x, y, -1)
        assert c >= 0, 'colony %d founded' % g.game_record().colony_count
        made.append((c, x, y))
    return made


def test_colonies_past_48():
    with Game(**DEMO) as g:
        g.run_to(turn=10, kind=2)
        assert g.set_limits(colonies=200)
        made = found_colonies(g, 120)
        assert g.game_record().colony_count == 120
        for c, x, y in made:                            # written through g_cur_colony_rec
            assert (g.colony(c).x, g.colony(c).y) == (x, y), 'colony %d where it was founded' % c
        g.call('set_colony', 100)
        assert g.dg.g_cur_colony_rec == 0xf000 + 52, 'colony 100: the near pointer tagged, %#x' % \
            g.dg.g_cur_colony_rec
        g.call('set_colony', 47)
        assert g.dg.g_cur_colony_rec < 0xf000, "the original's 48: their 1994 offsets"


def test_the_originals_colony_limit_holds():
    with Game(**DEMO) as g:
        g.run_to(turn=10, kind=2)
        squares = free_land(g, 60)
        while squares and g.call('create_colony', C.NATION_ENGLAND, *squares.pop(), -1) >= 0:
            pass
        assert g.game_record().colony_count == 48


def test_deleting_a_colony_shifts_the_rest_across_the_48th():
    with Game(**DEMO) as g:
        g.run_to(turn=10, kind=2)
        g.set_limits(colonies=200)
        found_colonies(g, 80)
        before = [g.colony_bytes(i) for i in range(80)]
        g.call('delete_colony', 30)
        assert g.game_record().colony_count == 79
        for i in (30, 46, 47, 48, 78):
            assert g.colony_bytes(i)[:26] == before[i + 1][:26], 'colony %d is the one that was %d' % (i, i + 1)


def test_saving_and_loading_colonies_past_48():
    with Game(**DEMO) as g:
        g.run_to(turn=10, kind=2)
        g.set_limits(colonies=200)
        found_colonies(g, 100)
        before = [g.colony_bytes(i) for i in range(100)]
        assert g.call('save_game', 'COLONY07.SAV') == 0
        for i in range(100):
            g.colony(i).pop = 99
        assert g.call('load_game_file', 'COLONY07.SAV') == 0
        assert g.game_record().colony_count == 100
        assert [g.colony_bytes(i) for i in range(100)] == before


def test_the_game_plays_on_with_colonies_past_48():
    with Game(**DEMO) as g:
        g.run_to(turn=10, kind=2)
        g.set_limits(colonies=200)
        found_colonies(g, 120)
        assert g.run_to(turn=13, kind=2), "three more turns: every colony's turn, the native ones too"
        assert g.game_record().colony_count >= 120


def test_a_units_home_past_the_127th_colony():
    with Game(**DEMO) as g:
        g.run_to(turn=10, kind=2)
        assert g.set_limits(colonies=400)
        made = found_colonies(g, 220, apart=1)
        c, x, y = next(m for m in made if m[0] == 200)
        u = g.call('create_unit', C.UNIT_COLONISTS, C.NATION_ENGLAND, x, y)
        assert u >= 0
        assert g.unit_home(u) == 200, 'its home: colony 200, past the signed byte (%d)' % g.unit_home(u)
        assert (g.unit(u).home & 0xff) == (200 & 0xff), "the original's byte holds the low bits"
        assert g.call('save_game', 'COLONY07.SAV') == 0
        g.unit(u).home = 0
        assert g.call('load_game_file', 'COLONY07.SAV') == 0
        assert g.unit_home(u) == 200, 'saved in the OpenCol part, and back'
        g.call('delete_colony', 150)
        assert g.unit_home(u) == 199, 'a colony before it deleted: its home shifts down'
        g.call('delete_colony', 199)
        assert g.unit_home(u) == -1, 'its home deleted: none'
        assert g.unit(u).home in (-1, 0xff)


def test_a_nation_past_255_colonies():
    with Game(**DEMO) as g:
        g.run_to(turn=10, kind=2)
        assert g.set_limits(colonies=400)
        found_colonies(g, 300, apart=1)
        own = sum(1 for i in range(g.game_record().colony_count) if g.colony(i).nation == C.NATION_ENGLAND)
        assert own > 256
        g.call('collect_stats', C.NATION_ENGLAND)
        assert g.wide('g_nation_colony_count', C.NATION_ENGLAND) == own, \
            'counted %d of %d' % (g.wide('g_nation_colony_count', C.NATION_ENGLAND), own)
        assert sum(g.wide('g_region_colony_count', C.NATION_ENGLAND * 16 + r) for r in range(16)) <= own
        assert g.call('save_game', 'COLONY07.SAV') == 0
        g.wide('g_nation_colony_count', C.NATION_ENGLAND, 1)
        assert g.call('load_game_file', 'COLONY07.SAV') == 0
        assert g.wide('g_nation_colony_count', C.NATION_ENGLAND) == own, 'saved in the OpenCol part, and back'
        assert g.run_to(turn=12, kind=2), 'two more turns with 300 colonies'


def name_at(g, colony):
    """where colony's name is: the memory that holds it (the port's rows, the table's truth: a
    native table, docs/memory-plan.md) and its offset there"""
    v = g.colony(colony)
    return v._mem, v._base + records()['Colony'].fields['name'].offset


def rename_colony(g, colony, keys):
    """the colony screen's rename (colony_rename): a click on the title, the popup's edit line
    typed by keys (the demo's popups would close themselves: g_autoplay off for it); returns the
    text g_dialog_default points at, what the popup returned, and the name the colony ends with"""
    g.call('set_colony', colony)
    g.dg.g_colony_drag_mode = C.CAREA_TITLE
    g.dg.g_mouse_clicked = 1
    g.keys(keys)
    auto, g.dg.g_autoplay = g.dg.g_autoplay, 0
    g.call('colony_rename')
    g.dg.g_autoplay = auto
    at = g._ds.value * 16 + g.dg.g_dialog_default
    text = bytes(g.mem[at:at + 24]).split(b'\0')[0]
    return text, bytes(g.dg.g_popup_input).split(b'\0')[0], bytes(g.colony(colony).name).split(b'\0')[0]


def typed(name):
    return ' '.join('%s@50' % ch for ch in name) + ' enter@50'


def test_renaming_a_colony_twice_offers_its_current_name():
    """popup_ask stores its default's address in g_dialog_default: within the 48 the name's 1994
    offset, which reaches the colony's row through the address map; past the 48th the string pool
    copies the name into the data segment (mem.cpp, intern): Enter at the second rename must keep
    the name the first gave, as within the 48"""
    with Game(**DEMO) as g:
        g.run_to(turn=10, kind=2)
        assert g.set_limits(colonies=100)
        found_colonies(g, 60)
        for c in (5, 55):
            mem, at = name_at(g, c)
            for i, b in enumerate(b'First\0'):
                mem[at + i] = b
            assert rename_colony(g, c, 'enter@50') == (b'First',) * 3, 'colony %d: its name offered' % c
            copies = {}
            for name in (b'Jorvik', b'York', b'Jorvik'):
                assert rename_colony(g, c, typed(name.decode()))[2] == name, 'colony %d: renamed' % c
                r = rename_colony(g, c, 'enter@50')
                assert r == (name,) * 3, 'colony %d renamed %s: the next rename offers %s and leaves %s' \
                    % (c, name.decode(), r[0].decode(), r[2].decode())
                copies.setdefault(name, g.dg.g_dialog_default)
                assert g.dg.g_dialog_default == copies[name], 'a name offered again is the same copy'
            if c < 48:
                field = 0x5d46 + c * records()['Colony'].size + records()['Colony'].fields['name'].offset
                assert g.dg.g_dialog_default == field, \
                    "within the original's 48: the record's own field, its 1994 offset, as the original stored it"


def found_villages(g, total, tribe=0):
    """villages of one tribe on free land, until the game has total"""
    made = []
    squares = free_land(g, total, apart=1)
    while g.game_record().settlement_count < total:
        x, y = squares.pop()
        s = g.call('create_village', 4 + tribe, x, y)
        assert s >= 0, 'village %d founded' % g.game_record().settlement_count
        made.append((s, x, y))
    g.wide('g_tribe_settlement_count', tribe, sum(1 for i in range(g.game_record().settlement_count)
                                                 if g.settlement(i).owner == 4 + tribe))
    return made


def test_settlements_past_84():
    with Game(**DEMO) as g:
        g.run_to(turn=10, kind=2)
        assert g.set_limits(settlements=400)
        made = found_villages(g, 200)
        assert g.game_record().settlement_count == 200
        for s, x, y in made:                            # written through g_cur_settlement_rec
            assert (g.settlement(s).x, g.settlement(s).y) == (x, y), 'village %d where it was founded' % s
            assert g.call('find_village', x, y) == s
        g.call('set_village', 150)
        assert g.dg.g_cur_settlement_rec == 0xf000 + 66, 'village 150: the near pointer tagged, %#x' % \
            g.dg.g_cur_settlement_rec
        g.call('set_village', 83)
        assert g.dg.g_cur_settlement_rec < 0xf000, "the original's 84: their 1994 offsets"


def test_the_originals_settlement_limit_holds():
    with Game(**DEMO) as g:
        g.run_to(turn=10, kind=2)
        squares = free_land(g, 200, apart=1)
        while squares and g.call('create_village', 4, *squares.pop()) >= 0:
            pass
        assert g.game_record().settlement_count == 84


def test_deleting_a_village_shifts_the_rest_and_the_homes_across_the_84th():
    with Game(**DEMO) as g:
        g.run_to(turn=10, kind=2)
        g.set_limits(settlements=400)
        made = found_villages(g, 200)
        s, x, y = next(m for m in made if m[0] == 150)
        brave = g.call('create_unit', C.UNIT_BRAVES, 4, x, y)
        assert brave >= 0
        g.unit_home(brave, 150)
        assert g.unit_home(brave) == 150
        before = [g.settlement_bytes(i) for i in range(200)]
        g.call('delete_village', 30)
        assert g.game_record().settlement_count == 199
        for i in (30, 82, 83, 84, 198):
            assert g.settlement_bytes(i) == before[i + 1], 'village %d is the one that was %d' % (i, i + 1)
        def braves_here():                              # deleting a village's braves renumbers the units
            return [u for u in range(g.game_record().unit_count)
                    if (g.unit(u).x, g.unit(u).y) == (x, y) and g.unit(u).type == C.UNIT_BRAVES]
        brave, = braves_here()
        assert g.unit_home(brave) == 149, 'its home shifts down with its village'
        g.call('delete_village', 149)
        assert braves_here() == [], 'its village gone: the brave with it'


def test_saving_and_loading_settlements_past_84():
    with Game(**DEMO) as g:
        g.run_to(turn=10, kind=2)
        g.set_limits(settlements=400)
        found_villages(g, 200)
        nation = g.nation_record(0)
        nation.villages_burned = 300 & 0xff
        hi = (ctypes.c_uint8 * 4).in_dll(g.lib, 'g_villages_burned_hi')
        hi[0] = 300 >> 8
        before = [g.settlement_bytes(i) for i in range(200)]
        assert g.call('save_game', 'COLONY07.SAV') == 0
        for i in range(200):
            g.settlement(i).size = 9
        hi[0] = 0
        assert g.call('load_game_file', 'COLONY07.SAV') == 0
        assert g.game_record().settlement_count == 200
        assert [g.settlement_bytes(i) for i in range(200)] == before
        assert g.nation_record(0).villages_burned + 256 * hi[0] == 300, 'villages burned past 255, saved'


def test_the_game_plays_on_with_settlements_past_84():
    with Game(**DEMO) as g:
        g.run_to(turn=10, kind=2)
        g.set_limits(settlements=400)
        found_villages(g, 200)
        assert g.run_to(turn=13, kind=2), "three more turns: every village's turn"
        assert g.game_record().settlement_count >= 190


def test_a_tribe_past_255_villages():
    with Game(**DEMO) as g:
        g.run_to(turn=10, kind=2)
        assert g.set_limits(settlements=600)
        found_villages(g, 400)
        own = sum(1 for i in range(g.game_record().settlement_count) if g.settlement(i).owner == 4)
        assert own > 256
        g.wide('g_tribe_settlement_count', 0, 1)
        g.call('collect_indian_stats', 0)                 # the game's own count, past a byte
        assert g.wide('g_tribe_settlement_count', 0) == own, \
            'counted %d of %d' % (g.wide('g_tribe_settlement_count', 0), own)
        assert g.call('save_game', 'COLONY07.SAV') == 0
        g.wide('g_tribe_settlement_count', 0, 1)
        assert g.call('load_game_file', 'COLONY07.SAV') == 0
        assert g.wide('g_tribe_settlement_count', 0) == own, 'saved in the OpenCol part, and back'


def test_the_route_list_pages_past_the_originals_twelve():
    """45 routes: the original's list would be taller than the screen (its fatal error); pages of
    10 open on the current route's page, and Enter takes it"""
    with Game(**DEMO) as g:
        g.run_to(turn=10, kind=2)
        assert g.set_limits(routes=100)
        make_routes(g, 45)
        for cur in (5, 25, 37, 44):
            g.keys('enter@50')
            assert g.call('route_get', 0, cur, 'TRADESELECT') == cur, 'route %d, on its page' % cur


def test_the_originals_route_list_is_one_page():
    with Game(**DEMO) as g:
        g.run_to(turn=10, kind=2)
        make_routes(g, 12)
        for cur in (0, 11):
            g.keys('enter@50')
            assert g.call('route_get', 0, cur, 'TRADESELECT') == cur


def test_a_big_maps_planes_live_outside_the_1mb():
    """a 150 x 200 map: 30,000 squares, past the original's 12,000 and past its DOS memory"""
    with Game(**DEMO) as g:
        g.run_to(turn=10, kind=2)
        g.dg.g_map_size.w, g.dg.g_map_size.h = 150, 200
        g.dg.g_map_cells = 150 * 200
        assert g.call('map_check') != 0, "the original's limit: 12,000 squares"
        assert g.set_map(150, 200)
        assert not g.set_map(229, 100), 'a side reaching the off-map markers (0xE4)'
        assert not g.set_map(200, 330), 'past 65,535 squares'
        assert g.call('map_check') == 0
        assert g.call('allocate_map_memory', 0) == 0
        for plane in (g.dg.g_plane0, g.dg.g_plane1, g.dg.g_plane2, g.dg.g_plane3):
            assert plane[0] >= 0xfff0, 'a native region: segment %#x' % plane[0]
        assert g.call('map_alloc', 150, 200) == 0
        assert g.call('map_get', 149, 199) == 25, 'the last square, the planes filled with ocean'
        g.call('feature_set', 140, 190, 0x08, 1)
        assert g.call('feature_get', 140, 190) & 0x08
        g.call('continent_set', 120, 150, 9)
        assert g.call('continent_get', 120, 150) & 0x0f == 9
        g.call('bloop', 140, 190)                       # the generator's port operations (seg_byte)
        assert g.call('site_get', 140, 190) == 1 and g.call('site_get', 141, 190) == 1, \
            'written through the plane ports'
        g.call('feature_set', 41, 59, 0x08, 0)
        assert g.call('ocean', 40, 60) == 0, 'read through the plane ports: ocean on the diagonals'
        before = [g.call('map_get', x, y) for y in range(0, 200, 7) for x in range(0, 150, 3)]
        name = b'BIGMAP'
        for k in range(len(g.dg.g_map_file_name)):
            g.dg.g_map_file_name[k] = name[k] if k < len(name) else 0
        assert g.call('save_map_file') == 0
        assert g.call('map_alloc', 150, 200) == 0
        assert g.call('map_get', 40, 60) == 25
        assert g.call('load_map_file') == 0
        assert [g.call('map_get', x, y) for y in range(0, 200, 7) for x in range(0, 150, 3)] == before, \
            'the map file written and read back'


def test_a_square_past_127_is_on_the_map():
    """the original took a unit's x with its sign bit set for off the map (Europe, the
    voyages); on a bigger map x 128-227 are squares, the markers start at 0xE4"""
    with Game(**DEMO) as g:
        g.run_to(turn=10, kind=2)
        u = a_ship(g)
        nation = g.unit(u).flags & 0x0f
        g.game_record().turn_nation = nation
        g.unit(u).moves_used = 0
        g.unit(u).x = 200
        assert g.call('enemy_is_active', u) != 0, 'x 200: a square'
        g.unit(u).x = C.UNIT_EUROPE_X + nation
        assert g.call('enemy_is_active', u) == 0, 'in Europe: off the map'


def big_ocean(g, w=150, h=200, one_sea=True):
    """the running game's map replaced by a w x h ocean (its planes outside the 1 MB), one sea"""
    assert g.set_map(w, h)
    g.dg.g_map_size.w, g.dg.g_map_size.h = w, h
    g.dg.g_map_cells = w * h
    assert g.call('allocate_map_memory', 0) == 0
    assert g.call('map_alloc', w, h) == 0
    for y in range(h if one_sea else 0):
        for x in range(w):
            g.call('continent_set', x, y, 1)


def native_plane(g, plane):
    """a plane in a native region, as bytes the test can write (mem_native_alloc: 64 KB)"""
    seg = plane[0]
    regions = (ctypes.c_void_p * 15).in_dll(g.lib, 'g_regions')
    return (ctypes.c_uint8 * 0x10000).from_address(regions[seg - 0xfff0])


def test_a_big_maps_blocks_and_a_ship_crossing_it():
    """150 x 200: 38 x 50 blocks, the original's 15 x 18 grids and 256-place queue too small"""
    with Game(**DEMO) as g:
        g.run_to(turn=10, kind=2)
        big_ocean(g)
        g.call('compute_moves')
        sea = (ctypes.c_uint8 * (59 * 57)).in_dll(g.lib, 'g_coarse_grid_sea_native')
        row = 57 + 36 * 50                              # block (36, 48): the far corner's (37 and 49
        assert sea[row + 48] != 0, 'the far corner block connects'  # start on the map's edge)
        g.dg.g_path_unit_type = C.UNIT_CARAVEL
        assert g.call('far_move', 5, 5, 145, 195) == 1, 'a path across 38 x 50 blocks'
        assert g.dg.g_grid_x < 12 and g.dg.g_grid_y < 12, 'its first step, near the start'
        grids = bytes(sea[57:57 + 38 * 50])
        assert g.call('save_game', 'COLONY07.SAV') == 0
        _, _, chunks = ocf.read(open(g.write + '/COLONY07.SVX', 'rb').read(), b'OCSV')
        head, blocks = (next(c.data for c in chunks if c.id == i) for i in (b'HEAD', b'GRID'))
        assert struct.unpack('<Hhh', head) == (0x49, 150, 200), 'its size, and no version of its own'
        assert struct.unpack_from('<I', blocks)[0] == 38 * 50, "a bigger map's blocks at its size"
        for i in range(38 * 50):
            sea[57 + i] = 0
        assert g.call('load_game_file', 'COLONY07.SAV') == 0
        assert bytes(sea[57:57 + 38 * 50]) == grids, "the map's blocks saved and loaded"


def test_a_big_maps_continents():
    """220 x 220: 48,400 squares, past the 23,616 the original's work buffer holds, with an
    ocean past 32,767"""
    with Game(**DEMO) as g:
        g.run_to(turn=10, kind=2)
        big_ocean(g, 220, 220, one_sea=False)
        terrain = native_plane(g, g.dg.g_plane0)
        for x0, y0, side in ((50, 100, 20), (150, 180, 10)):
            for y in range(y0, y0 + side):
                for x in range(x0, x0 + side):
                    terrain[y * 220 + x] = 3
        assert g.call('map_find_continents') == 0, 'no more than 15 regions'
        a, b = g.call('continent_at', 60, 110), g.call('continent_at', 155, 185)
        assert a != b and a != 0 and b != 0, 'two islands, two regions (%d, %d)' % (a, b)
        assert g.call('continent_at', 50, 100) == a and g.call('continent_at', 69, 119) == a
        sizes = [g.dg.g_region_size[i] for i in range(16)]
        assert sizes[a] == 400 and sizes[b] == 100, sizes
        assert g.call('continent_at', 10, 10) == g.call('continent_at', 210, 210), 'one ocean'


def world(g, w, h):
    """the running game's map, its terrain and its continents, as rows of bytes"""
    terrain, cont = native_plane(g, g.dg.g_plane0), native_plane(g, g.dg.g_plane2)
    return bytes(terrain[:w * h]), bytes(cont[:w * h])


def test_a_new_world_of_120_by_150():
    """a bigger New World: the original's land and climate a square, the high seas one ocean, more
    villages with their limit raised; played on by the computer, saved and loaded"""
    with Game(**DEMO) as g:
        assert g.set_map(120, 150) and g.set_limits(settlements=300)
        assert g.run_to(turn=1, kind=2)
        assert (g.dg.g_map_size.w, g.dg.g_map_size.h) == (120, 150)
        assert g.dg.g_plane0[0] >= 0xfff0, 'its planes outside the 1 MB'
        terrain, cont = world(g, 120, 150)
        land = [t & 0x1f for t in terrain if t & 0x1f < C.TERRAIN_ARCTIC]
        assert 0.12 < len(land) / len(terrain) < 0.35, 'land: %.2f of the squares' % (len(land) / len(terrain))
        tundra = sum(1 for t in land if t == C.TERRAIN_TUNDRA) / len(land)
        assert tundra < 0.1, 'the climate bands scale with the height: tundra %.2f of the land' % tundra
        east = [cont[y * 120 + 118] & 0x0f for y in range(10, 140)]
        assert all(c == 1 for c in east), 'the high seas are one ocean, region 1, reaching Europe'
        assert g.game_record().settlement_count > 84, '%d villages' % g.game_record().settlement_count
        assert g.run_to(turn=30, kind=2), 'thirty turns played'
        assert g.game_record().colony_count > 0
        assert g.call('save_game', 'COLONY07.SAV') == 0
        first = open(g.write + '/COLONY07.SVX', 'rb').read()
        assert g.call('load_game_file', 'COLONY07.SAV') == 0
        assert g.call('save_game', 'COLONY08.SAV') == 0
        assert open(g.write + '/COLONY08.SVX', 'rb').read() == first, 'loaded and saved again, byte for byte'


def test_the_same_seed_makes_the_same_bigger_world():
    maps = []
    for _ in range(2):
        with Game(**DEMO) as g:
            assert g.set_map(120, 150)
            assert g.run_to(turn=1, kind=2)
            maps.append(world(g, 120, 150))
    assert maps[0] == maps[1]


def test_the_largest_new_world_plays():
    """228 x 228, the largest side: units at x past 127 from the start (the ships come in from the
    east), forty turns played"""
    with Game(**DEMO) as g:
        assert g.set_map(228, 228)
        assert g.run_to(turn=1, kind=2)
        east = [u for u in range(g.game_record().unit_count) if 128 <= g.unit(u).x < C.UNIT_OFF_MAP_X]
        assert east, 'units at x past 127, on the map'
        assert g.run_to(turn=40, kind=2), 'forty turns played'
        assert g.game_record().colony_count > 0


def write_big_mp(w, h, out):
    """a w x h .MP file: a new world of that size, its terrain, features and continents"""
    with Game(**DEMO) as g:
        assert g.set_map(w, h)
        assert g.run_to(turn=1, kind=2)
        planes = [bytes(native_plane(g, p)[:w * h]) for p in (g.dg.g_plane0, g.dg.g_plane1, g.dg.g_plane2)]
    open(out, 'wb').write(struct.pack('<hhh', w, h, 4) + b''.join(planes))


def big_mp(w, h):
    """write_big_mp's file, made in a process of its own: the port is one per process, and the
    world's raised limits stay with it"""
    out = os.path.join(tempfile.mkdtemp(prefix='opencol-rules-'), 'BIG.MP')
    subprocess.run([sys.executable, os.path.abspath(__file__), 'big-mp', str(w), str(h), out], check=True)
    return open(out, 'rb').read()


def new_game_on(g, mp):
    """TEST.MP as the custom map of a new game (start_new_game; the debug demo asks nothing)"""
    open(os.path.join(g.write, 'TEST.MP'), 'wb').write(mp)
    ds = ctypes.c_uint16.in_dll(g.lib, 'g_ds').value * 16
    ctypes.memmove(ctypes.addressof(g.mem) + ds + 0x2166, b'TEST.MP\0', 8)   # g_map_file
    g.dg.g_custom_map = 1
    g.dg.g_no_map_file = 0                  # (the demo's world was generated: a new program's is 0)
    g.game_record().settlement_count = 0
    g.game_record().unit_count = 0
    r = g.call('start_new_game', 1)
    for n in range(4):                      # every nation the computer's, as the debug demo's start
        g.nation_text(n).control = 1
    return r


def test_a_custom_map_past_12000_squares_is_the_originals_refusal_in_the_tests_program():
    """the tests' program keeps the original's 12,000 squares (the recordings' limit)"""
    mp = big_mp(80, 160)
    with Game(**DEMO) as g:
        assert g.run_to(kind=2)
        assert new_game_on(g, mp) != 0
        assert g.dg.g_map_load_error == 9999


def test_a_custom_map_past_12000_squares_plays_in_the_players_program():
    """80 x 160 (12,800 squares), loaded as the player's program loads it (port_open_maps, main.cpp):
    a new game on it, its planes outside the 1 MB, played on, saved and loaded byte for byte"""
    mp = big_mp(80, 160)
    with Game(**DEMO) as g:
        g.lib.port_open_maps()
        assert g.run_to(kind=2)
        assert new_game_on(g, mp) == 0
        assert (g.dg.g_map_size.w, g.dg.g_map_size.h) == (80, 160)
        assert g.dg.g_plane0[0] >= 0xfff0, 'its planes outside the 1 MB'
        assert bytes(native_plane(g, g.dg.g_plane0)[80:80 * 159]) == mp[6 + 80:6 + 80 * 159], 'the map as the file has it'
        assert g.game_record().settlement_count > 0 and g.game_record().unit_count > 0
        turn = g.turn
        assert g.run_to(turn=turn + 20, kind=2), 'twenty turns played'
        assert g.call('save_game', 'COLONY07.SAV') == 0
        first = open(g.write + '/COLONY07.SVX', 'rb').read()
        assert g.call('load_game_file', 'COLONY07.SAV') == 0
        assert (g.dg.g_map_size.w, g.dg.g_map_size.h) == (80, 160)
        assert g.call('save_game', 'COLONY08.SAV') == 0
        assert open(g.write + '/COLONY08.SVX', 'rb').read() == first, 'loaded and saved again, byte for byte'


if __name__ == '__main__' and sys.argv[1:2] == ['big-mp']:
    write_big_mp(int(sys.argv[2]), int(sys.argv[3]), sys.argv[4])


def test_the_classic_check_stops_a_raised_game():
    """OPENCOL_CLASSIC_CHECK, which the corpus replays set: the first path only a raised limit
    needs stops the run and names it (here a unit past the original's 300)"""
    child = ('from test_limits import *\n'
             'with Game(**DEMO) as g:\n'
             '    g.run_to(turn=10, kind=2)\n'
             '    g.set_limits(units=1000, units_per_nation=500)\n'
             '    fill(g, 400)\n')
    env = dict(os.environ, OPENCOL_CLASSIC_CHECK='1')
    r = subprocess.run([sys.executable, '-c', child], cwd=os.path.dirname(os.path.abspath(__file__)), env=env,
                       capture_output=True, text=True, timeout=600)
    assert r.returncode != 0, 'the run went on'
    assert "classic check: a native table's entry past the original's" in r.stderr, r.stderr[-500:]


def test_the_players_program_allows_100_routes():
    """opencol's start (port_open_routes, main.cpp): 100 trade routes, not 12; the tests' program
    keeps the original's 12"""
    class Limits(ctypes.Structure):     # game_limits.h's
        _fields_ = [(n, ctypes.c_int16) for n in ('units', 'units_computer', 'units_per_nation', 'colonies',
                                                   'colonies_per_nation', 'settlements', 'routes', 'map_w',
                                                   'map_h')] + [('map_cells', ctypes.c_int32)]
    with Game(**DEMO) as g:
        limits = Limits.in_dll(g.lib, 'g_limits')
        assert limits.routes == 12, "the tests' program: the original's"
        g.lib.port_open_routes()
        assert limits.routes == 100
        g.run_to(turn=10, kind=2)
        make_routes(g, 99)
        assert g.call('save_game', 'COLONY07.SAV') == 0
        make_routes(g, 0)
        assert g.call('load_game_file', 'COLONY07.SAV') == 0
        assert g.game_record().trade_route_count == 99 and route_name(g, 98) == 'ROUTE 98'
        assert limits.routes == 100, 'a loaded game keeps the program\'s limit'
