"""The accessor API for new code (src/port/api.h, docs/memory-plan.md): the example features in
src/features, written on it alone, read the game as its records say, keep their side table beside
the colonies through the game's creations, deletions, saves and loads, and change nothing of the
original's game.

  nation_summary (src/features/summary.cpp): a nation's colonies, colonists, food, units, ships,
      missions, explored squares and gold, through the handles over every table
  colony_founded_year, colony_founded_season (src/features/founding.cpp): a side table on the
      colonies (OC_SIDE_TABLE), filled when the game founds a colony
"""
import ctypes
import os

from game import C, Game

DEMO = dict(seed=0x0101, args='-D -D -C:N')     # the debug demo: four computer players


class NationSummary(ctypes.Structure):
    """src/features/summary.h, struct NationSummary"""
    _fields_ = [('colonies', ctypes.c_int16), ('colonists', ctypes.c_int16), ('food', ctypes.c_int16),
                ('units', ctypes.c_int16), ('ships', ctypes.c_int16), ('on_map', ctypes.c_int16),
                ('missions', ctypes.c_int16), ('explored', ctypes.c_int16), ('gold', ctypes.c_int32),
                ('largest', ctypes.c_char * 24)]


def summary(g, n):
    g.lib.nation_summary.argtypes = [ctypes.c_int16, ctypes.POINTER(NationSummary)]
    g.lib.nation_summary.restype = ctypes.c_int16
    s = NationSummary()
    assert g.lib.nation_summary(n, ctypes.byref(s)) == 1
    return {f: getattr(s, f) for f, _ in NationSummary._fields_}


def founded(g):
    """[(year, season)] of every colony, by index"""
    g.lib.colony_founded_year.restype = g.lib.colony_founded_season.restype = ctypes.c_int16
    return [(g.lib.colony_founded_year(i), g.lib.colony_founded_season(i))
            for i in range(g.game_record().colony_count)]


def summary_from_records(g, n):
    """the same, read from the records by their fields (records.h), the map's plane 3 by its bytes"""
    d = g.dg
    colonies = [g.colony(i) for i in range(g.game_record().colony_count) if g.colony(i).nation == n]
    units = [g.unit(i) for i in range(g.game_record().unit_count) if g.unit(i).flags & 0xf == n]
    largest = b''
    most = -1
    for c in colonies:
        if c.pop > most:
            most, largest = c.pop, bytes(b & 0xff for b in c.name).split(b'\0')[0]
    seg, off = d.g_plane3
    w, h = d.g_map_size.w, d.g_map_size.h
    plane = g.mem[seg * 16 + off:seg * 16 + off + w * h]
    explored = sum(1 for y in range(1, h - 1) for x in range(1, w - 1) if plane[y * w + x] & (0x10 << n))
    return dict(colonies=len(colonies), colonists=sum(c.pop for c in colonies),
                food=sum(c.stock[C.GOODS_FOOD] for c in colonies), units=len(units),
                ships=sum(1 for u in units if C.UNIT_SHIP_FIRST <= u.type <= C.UNIT_SHIP_LAST),
                on_map=sum(1 for u in units if u.x < 0xe4),
                missions=sum(1 for i in range(g.game_record().settlement_count)
                             if g.settlement(i).mission >= 0 and g.settlement(i).mission & 0xf == n),
                explored=explored, gold=g.nation_record(n).gold, largest=largest)


def test_the_summary_reads_what_the_records_hold():
    with Game(**DEMO) as g:
        for turn in (10, 40):
            assert g.run_to(turn=turn, kind=2)
            for n in range(4):
                got, want = summary(g, n), summary_from_records(g, n)
                assert got == want, 'nation %d at turn %d: %s, the records %s' % (n, turn, got, want)
        assert sum(summary(g, n)['colonies'] for n in range(4)) == g.game_record().colony_count > 0
        g.lib.nation_summary.argtypes = [ctypes.c_int16, ctypes.POINTER(NationSummary)]
        assert g.lib.nation_summary(4, ctypes.byref(NationSummary())) == 0, 'a tribe is not a nation of it'


def test_a_colony_keeps_its_founding_through_deletions_saves_and_loads():
    with Game(**DEMO) as g:
        assert g.run_to(turn=40, kind=2)
        year, season = g.game_record().year, g.game_record().season
        rows = founded(g)
        assert len(rows) > 1, 'the demo has founded colonies by turn 40'
        assert all(1492 <= y <= year for y, _ in rows), rows
        assert rows == sorted(rows), 'founded in the order of the table: %s' % rows
        g.call('delete_colony', 0)
        assert founded(g) == rows[1:], 'the rows shift down with their colonies'
        rows = rows[1:]
        assert g.call('save_game', 'COLONY07.SAV') == 0
        import ocf                              # (tools/: game.py puts it on the path)
        svx = open(os.path.join(g.write, 'COLONY07.SVX'), 'rb').read()
        stats = [c for c in ocf.read(svx, b'OCSV')[2] if c.id == b'STAT']
        assert any(c.data.startswith(b'FOUNDED\0') and not c.flags for c in stats), 'its own STAT chunk'
        g.call('delete_colony', 0)
        assert g.call('load_game_file', 'COLONY07.SAV') == 0
        assert founded(g) == rows, 'loaded with its save'
        open(os.path.join(g.write, 'COLONY06.SAV'), 'wb').write(ocf.to_sav(svx))
        assert g.call('load_game_file', 'COLONY06.SAV') == 0
        assert founded(g) == [(0, 0)] * len(rows), 'an original .SAV holds no founding: not known'
        assert g.run_to(turn=60, kind=2)
        later = founded(g)
        new = [r for r in later if r != (0, 0)]
        assert all((year, season) <= r for r in new), 'colonies founded since are dated: %s' % later


def test_reading_through_the_api_leaves_the_game_alone():
    def run(read):
        with Game(**DEMO) as g:
            assert g.run_to(turn=20, kind=2)
            if read:
                for n in range(4):
                    summary(g, n)
                founded(g)
            assert g.run_to(turn=25, kind=2)
            return bytes(g.mem[g._ds.value * 16:g._ds.value * 16 + 0xa8b0]), g.rand_calls, founded(g)
    a, b = run(True), run(False)
    assert a == b, 'the same game, read through the API or not'
