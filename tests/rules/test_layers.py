"""A map's own layers (src/port/map_layers.h): resources and rumours placed square by square, the
European nations' start squares, and villages placed exactly -- docs/proposals/svx-mpx.md, step 7.

Each test writes TEST.MPX (the America map with its layers), names it as a custom map in the
game's memory and calls the game's own functions, as a new game on it does (start_new_game:
load_map_file, map_layers_load, build_map, start_indians).
"""
import ctypes
import os
import struct
import sys

from game import C, Game, ROOT

sys.path.insert(0, os.path.join(ROOT, 'tools'))
import ocf  # noqa: E402

DEMO = dict(seed=0x0101, args='-D -D -C:N')


def america(g):
    return open(os.path.join(g.game_dir, 'AMER2.MP'), 'rb').read()


def land(mp, n, step=3):
    """n different squares of open land (plains to marsh, no hills) spread over the map"""
    w, h = struct.unpack_from('<hh', mp)
    out = [(x, y) for y in range(12, h - 12, step) for x in range(8, w - 8, step)
           if mp[6 + y * w + x] & 0x1f <= 7 and not mp[6 + y * w + x] & 0x20]
    assert len(out) >= n, len(out)
    return [out[k * len(out) // n] for k in range(n)]


def use_map(g, mpx):
    """TEST.MPX as the custom map, loaded as start_new_game loads it"""
    open(os.path.join(g.write, 'TEST.MPX'), 'wb').write(mpx)
    ds = ctypes.c_uint16.in_dll(g.lib, 'g_ds').value * 16
    for off in (0x2166, 0x8554):                 # g_map_file, g_map_file_name
        ctypes.memmove(ctypes.addressof(g.mem) + ds + off, b'TEST.MP\0', 8)
    g.dg.g_custom_map = 1
    g.game_record().america_map = 1
    assert g.call('load_map_file') == 0
    g.call('map_init')                          # owners cleared, as a new game clears them
    g.lib.map_layers_load.argtypes = [ctypes.c_char_p]
    return g.lib.map_layers_load(b'TEST.MP')


def plane(w, h, squares):
    p = bytearray(w * h)
    for x, y in squares:
        p[y * w + x] = 1
    return bytes(p)


def test_layers_resources_and_rumours_are_where_the_map_puts_them():
    with Game(**DEMO) as g:
        assert g.run_to(kind=2)
        mp = america(g)
        w, h = struct.unpack_from('<hh', mp)
        assert g.call('load_map_file') == 0     # the America map, the hash's resources first
        g.call('map_init')
        hashed = [(x, y) for y in range(1, h - 1) for x in range(1, w - 1) if g.call('resource_at', x, y) >= 0]
        rumoured = [(x, y) for y in range(1, h - 1) for x in range(1, w - 1) if g.call('lost_city_at', x, y)]
        assert hashed and rumoured, 'the hash places some on the America map'
        painted = [s for s in land(mp, 12) if s not in hashed and s not in rumoured]
        water = next((x, y) for y in range(2, h - 2) for x in range(2, w - 2) if mp[6 + y * w + x] & 0x1f == 25)
        mpx = ocf.from_mp(mp, resources=plane(w, h, painted), rumours=plane(w, h, painted + [water]))
        assert use_map(g, mpx) == 1
        for x, y in painted:
            assert g.call('resource_at', x, y) >= 0, ('a painted resource', x, y)
            assert g.call('lost_city_at', x, y) == 1, ('a painted rumour', x, y)
        for x, y in hashed[:20]:
            assert g.call('resource_at', x, y) == -1, ('the hash\'s, not painted: none', x, y)
        for x, y in rumoured[:20]:
            assert g.call('lost_city_at', x, y) == 0, ('the hash\'s rumour, not painted: none', x, y)
        assert g.call('lost_city_at', *water) == 0, 'never a rumour at sea, painted or not'


def test_layers_go_into_the_saved_game_and_come_back():
    with Game(**DEMO) as g:
        assert g.run_to(kind=2)
        mp = america(g)
        w, h = struct.unpack_from('<hh', mp)
        painted = land(mp, 10)
        assert use_map(g, ocf.from_mp(mp, resources=plane(w, h, painted), rumours=plane(w, h, painted[:4]))) == 1
        assert g.call('save_game', 'COLONY07.SAV') == 0
        svx = open(os.path.join(g.write, 'COLONY07.SVX'), 'rb').read()
        chunks = {c.id: c for c in ocf.read(svx, b'OCSV')[2]}
        assert chunks[b'RSRC'].flags == ocf.REQUIRED and chunks[b'RSRC'].data == plane(w, h, painted)
        assert chunks[b'RUMR'].data == plane(w, h, painted[:4])
        assert chunks[b'INFO'].data.endswith(b'features=map:layers\n'), chunks[b'INFO'].data
        g.lib.map_layers_clear()
        assert g.call('load_game_file', 'COLONY07.SAV') == 0
        for x, y in painted:
            assert g.call('resource_at', x, y) >= 0, ('loaded: the painted resource', x, y)
        assert [g.call('lost_city_at', x, y) for x, y in painted[4:]] == [0] * 6, 'and only the painted rumours'
        assert g.call('save_game', 'COLONY08.SAV') == 0
        again = open(os.path.join(g.write, 'COLONY08.SVX'), 'rb').read()
        assert {c.id: c.data for c in ocf.read(again, b'OCSV')[2]}[b'RSRC'] == chunks[b'RSRC'].data, 'and again'


def test_layers_a_map_without_them_keeps_the_hash():
    with Game(**DEMO) as g:
        assert g.run_to(kind=2)
        mp = america(g)
        w, h = struct.unpack_from('<hh', mp)
        assert g.call('load_map_file') == 0
        before = [g.call('resource_at', x, y) for y in range(h) for x in range(w)]
        assert use_map(g, ocf.from_mp(mp)) == 0, 'an .MPX with no layers'
        assert [g.call('resource_at', x, y) for y in range(h) for x in range(w)] == before


def test_layers_start_squares_are_where_the_map_puts_them():
    with Game(**DEMO) as g:
        assert g.run_to(kind=2)
        mp = america(g)
        w, h = struct.unpack_from('<hh', mp)
        sea = [(x, y) for y in range(10, h - 10, 9) for x in range(w - 12, w - 4) if mp[6 + y * w + x] & 0x1f == 25]
        starts = [sea[0], None, sea[len(sea) // 2], None]
        assert use_map(g, ocf.from_mp(mp, starts=starts)) == 1
        g.call('build_map', 1)
        for n, s in enumerate(starts):
            got = (g.nation_record(n).start_x, g.nation_record(n).start_y)
            if s:
                assert got == s, ('the map\'s start square', n, got, s)
            else:
                assert got[1] in [(h // 5) * (i + 1) for i in range(4)], ('a computed row', n, got)


def test_layers_villages_are_placed_exactly():
    with Game(**DEMO) as g:
        assert g.run_to(kind=2)
        mp = america(g)
        w, h = struct.unpack_from('<hh', mp)
        squares = land(mp, 9)
        water = next((x, y) for y in range(2, h - 2) for x in range(2, w - 2) if mp[6 + y * w + x] & 0x1f == 25)
        villages = [(t % 8, x, y, t < 8) for t, (x, y) in enumerate(squares)] + [(3, water[0], water[1], False)]
        assert use_map(g, ocf.from_mp(mp, villages=villages)) == 1
        g.game_record().settlement_count = 0
        g.call('start_indians')
        placed = {(g.settlement(i).x, g.settlement(i).y): g.settlement(i)
                  for i in range(g.game_record().settlement_count)}
        assert g.game_record().settlement_count == len(squares), 'each on its square, the one at sea left out, no others'
        for t, x, y, capital in villages[:-1]:
            s = placed[(x, y)]
            assert s.owner == t + 4, ('its tribe', x, y, s.owner)
            assert bool(s.flags & C.SETTLEMENT_CAPITAL) == capital, ('its capital flag', x, y)


def test_layers_a_new_game_on_the_map_has_them_all():
    """start_new_game itself (the debug demo asks nothing) on TEST.MPX with every layer"""
    with Game(**DEMO) as g:
        assert g.run_to(kind=2)
        mp = america(g)
        w, h = struct.unpack_from('<hh', mp)
        squares = land(mp, 20, step=2)
        resources, rumours, homes = squares[:8], squares[8:12], squares[12:]
        sea = [(x, y) for y in range(10, h - 10, 9) for x in range(w - 12, w - 4) if mp[6 + y * w + x] & 0x1f == 25]
        starts = [None, sea[1], None, sea[-1]]
        villages = [(t, x, y, True) for t, (x, y) in enumerate(homes)]
        open(os.path.join(g.write, 'TEST.MPX'), 'wb').write(ocf.from_mp(
            mp, resources=plane(w, h, resources), rumours=plane(w, h, rumours), starts=starts, villages=villages))
        ds = ctypes.c_uint16.in_dll(g.lib, 'g_ds').value * 16
        ctypes.memmove(ctypes.addressof(g.mem) + ds + 0x2166, b'TEST.MP\0', 8)   # g_map_file
        g.dg.g_custom_map = 1
        g.game_record().settlement_count = 0        # (the demo's game's; a new game's program starts with none)
        assert g.call('start_new_game', 1) == 0
        found = [(x, y) for y in range(h) for x in range(w) if g.call('resource_at', x, y) >= 0]
        assert found == sorted(resources, key=lambda s: (s[1], s[0])), found
        assert [(x, y) for y in range(h) for x in range(w) if g.call('lost_city_at', x, y)] == sorted(
            rumours, key=lambda s: (s[1], s[0]))
        for n in (1, 3):
            assert (g.nation_record(n).start_x, g.nation_record(n).start_y) == starts[n], n
        at = {(g.settlement(i).x, g.settlement(i).y): g.settlement(i).owner
              for i in range(g.game_record().settlement_count)}
        assert g.game_record().settlement_count == 8 and all(at[(x, y)] == t + 4 for t, x, y, _ in villages), at


def test_layers_the_first_ships_land_on_the_maps_start_squares_exactly():
    """a start square on plain ocean: the nation's first ship lands on it (stack_to_board), not on
    the high seas nearest it, as the original's ships do -- and a nation the map leaves computed
    still lands on the high seas"""
    with Game(**DEMO) as g:
        assert g.run_to(kind=2)
        mp = america(g)
        w, h = struct.unpack_from('<hh', mp)
        ocean = [(x, y) for y in range(10, h - 10, 6) for x in range(w - 14, w - 6)
                 if mp[6 + y * w + x] & 0x1f == 25 and all(mp[6 + y * w + x + d] & 0x1f != 26 for d in (-1, 1))]
        starts = [ocean[0], ocean[len(ocean) // 2], None, ocean[-1]]
        open(os.path.join(g.write, 'TEST.MPX'), 'wb').write(ocf.from_mp(mp, starts=starts))
        ds = ctypes.c_uint16.in_dll(g.lib, 'g_ds').value * 16
        ctypes.memmove(ctypes.addressof(g.mem) + ds + 0x2166, b'TEST.MP\0', 8)
        g.dg.g_custom_map = 1
        g.game_record().settlement_count = 0
        g.game_record().unit_count = 0
        assert g.call('start_new_game', 1) == 0
        landed = {}
        for u in range(g.game_record().unit_count):
            unit = g.unit(u)
            if unit.type == C.UNIT_CARAVEL or unit.type == C.UNIT_MERCHANTMAN:
                n = unit.flags & 0xf
                g.call('stack_to_board', u)
                landed[n] = (g.unit(u).x, g.unit(u).y)
        for n, s in enumerate(starts):
            if s:
                assert landed[n] == s, ('on the map\'s square, plain ocean', n, landed[n], s)
            else:
                x, y = landed[n]
                assert mp[6 + y * w + x] & 0x1f == 26, ('computed: on the high seas', n, landed[n])


def test_layers_a_scenarios_roads_and_units():
    """docs/proposals/mpx-scenario.md, step 8: a new game on TEST.MPX with roads, plowed squares
    and placed units. England's placed units replace its standard start; France's come as well.
    Each keeps its job; the caravel's passengers ride it, sentried, and a third, past its two
    holds, is left out. Then the game plays."""
    with Game(**DEMO) as g:
        assert g.run_to(kind=2)
        mp = america(g)
        w, h = struct.unpack_from('<hh', mp)
        squares = land(mp, 12, step=2)
        roads, plowed, (a, b, c) = squares[:4], squares[4:7], squares[7:10]
        impr = bytearray(w * h)
        for x, y in roads:
            impr[y * w + x] |= 0x08                 # MAP1_ROAD
        for x, y in plowed:
            impr[y * w + x] |= 0x40                 # MAP1_PLOWED
        sea = next((x, y) for y in range(20, h - 20) for x in range(w - 12, w - 4)
                   if mp[6 + y * w + x] & 0x1f == 25)
        AS_MADE = 0xff
        units = [(0, C.UNIT_SOLDIERS, C.JOB_SOLDIER, *a), (0, C.UNIT_COLONISTS, C.JOB_FARMER, *b),
                 (0, C.UNIT_CARAVEL, AS_MADE, *sea), (0, C.UNIT_COLONISTS, AS_MADE, *sea),
                 (0, C.UNIT_PIONEERS, C.JOB_PIONEER, *sea), (0, C.UNIT_COLONISTS, AS_MADE, *sea),
                 (1, C.UNIT_DRAGOONS, AS_MADE, *c)]
        open(os.path.join(g.write, 'TEST.MPX'), 'wb').write(ocf.from_mp(
            mp, improvements=bytes(impr), units=units, instead=[1, 0, 0, 0]))
        ds = ctypes.c_uint16.in_dll(g.lib, 'g_ds').value * 16
        ctypes.memmove(ctypes.addressof(g.mem) + ds + 0x2166, b'TEST.MP\0', 8)   # g_map_file
        g.dg.g_custom_map = 1
        g.game_record().settlement_count = 0
        g.game_record().unit_count = 0
        control = [g.nation_text(n).control for n in range(4)]
        assert g.call('start_new_game', 1) == 0
        for n in range(4):                          # the demo's computer players (start_new_game makes
            g.nation_text(n).control = control[n]  # one human, who would wait for keys)
        feat = lambda x, y: g.call('feature_get', x, y)
        assert all(feat(x, y) & 0x08 for x, y in roads) and all(feat(x, y) & 0x40 for x, y in plowed)
        made = [g.unit(u) for u in range(g.game_record().unit_count)]
        england = [(u.type, u.spec, u.x, u.y, u.orders) for u in made if u.flags & 0x0f == 0]
        assert sorted(england) == sorted([
            (C.UNIT_SOLDIERS, C.JOB_SOLDIER, *a, C.ORDERS_NONE), (C.UNIT_COLONISTS, C.JOB_FARMER, *b, C.ORDERS_NONE),
            (C.UNIT_CARAVEL, C.JOB_FARMER, *sea, C.ORDERS_NONE),          # (create_unit: a ship's is the farmer)
            (C.UNIT_COLONISTS, C.JOB_COLONIST_ALT, *sea, C.ORDERS_SENTRY),
            (C.UNIT_PIONEERS, C.JOB_PIONEER, *sea, C.ORDERS_SENTRY)]), england
        france = [u.type for u in made if u.flags & 0x0f == 1]
        assert sorted(france) == sorted([C.UNIT_CARAVEL, C.UNIT_PIONEERS, C.UNIT_SOLDIERS, C.UNIT_DRAGOONS]), france
        assert g.run_to(turn=4, kind=2), 'and the game plays it'
        assert all(feat(x, y) & 0x08 for x, y in roads), 'the roads stay'
        units = [g.unit(u) for u in range(g.game_record().unit_count)]
        water = lambda u: u.x < w and u.y < h and g.call('terrain_at', u.x, u.y) in (C.TERRAIN_OCEAN, C.TERRAIN_SEA_LANE)
        for u in units:                             # no one at sea but on a ship of their nation
            if not C.UNIT_SHIP_FIRST <= u.type <= C.UNIT_SHIP_LAST and u.flags & 0x0f < 4 and water(u):
                assert any(C.UNIT_SHIP_FIRST <= s.type <= C.UNIT_SHIP_LAST and (s.x, s.y) == (u.x, u.y)
                           and s.flags & 0x0f == u.flags & 0x0f for s in units), ('adrift', u.type, u.x, u.y)


def test_layers_a_scenarios_year_and_nations():
    """step 9 (mpx-scenario.md): the start year, and the gold, tax and Founding Fathers the map
    gives England and Spain; France and the Netherlands keep the new game's"""
    with Game(**DEMO) as g:
        assert g.run_to(kind=2)
        mp = america(g)
        nations = [(7, 15, 2500, (1 << C.FATHER_ADAM_SMITH) | (1 << C.FATHER_PETER_MINUIT)), (0, 0, 0, 0),
                   (1, 0, 123, 0), (0, 0, 0, 0)]
        open(os.path.join(g.write, 'TEST.MPX'), 'wb').write(ocf.from_mp(mp, year=1650, nations=nations))
        ds = ctypes.c_uint16.in_dll(g.lib, 'g_ds').value * 16
        ctypes.memmove(ctypes.addressof(g.mem) + ds + 0x2166, b'TEST.MP\0', 8)   # g_map_file
        g.dg.g_custom_map = 1
        g.game_record().settlement_count = 0
        g.game_record().unit_count = 0
        control = [g.nation_text(n).control for n in range(4)]
        assert g.call('start_new_game', 1) == 0
        for n in range(4):
            g.nation_text(n).control = control[n]
        assert g.game_record().year == 1650
        eng, fra, spa = g.nation_record(0), g.nation_record(1), g.nation_record(2)
        assert (eng.gold, eng.tax, eng.fathers) == (2500, 15, 2), (eng.gold, eng.tax, eng.fathers)
        assert g.call('has_father', 0, C.FATHER_ADAM_SMITH) and g.call('has_father', 0, C.FATHER_PETER_MINUIT)
        assert not g.call('has_father', 0, C.FATHER_JAKOB_FUGGER)
        owner = g.game_record().father_owner
        assert owner[C.FATHER_ADAM_SMITH] == 0 and owner[C.FATHER_PETER_MINUIT] == 0
        assert spa.gold == 123 and spa.fathers == 0, 'only the gold set'
        assert fra.fathers == 0
        assert g.run_to(turn=3, kind=2), 'and the game plays it'
