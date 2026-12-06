"""OpenCol's side tables (src/port/side_tables.h, docs/state-plan.md): rows that follow the
original's units, colonies and settlements as the game creates and deletes them, saved in an .SVX's
STAT chunks; the entities' ids; the random streams (random_streams.h). OPENCOL_TABLE_CHECK is on
(game.py): every checkpoint compares each table's length with the original's count."""
import ctypes
import os
import struct

from game import Game

DEMO = dict(seed=0x0101, args='-D -D -C:N')
UNITS, COLONIES, SETTLEMENTS = 0, 1, 2           # SideKind (tables.h)
STREAM_TEST = 0                                  # random_streams.h


def ids(g, kind, count):
    g.lib.port_entity_id.restype = ctypes.c_uint32
    return [g.lib.port_entity_id(kind, i) for i in range(count)]


def index_of(g, kind, entity):
    g.lib.port_entity_index.restype = ctypes.c_int16
    g.lib.port_entity_index.argtypes = [ctypes.c_int16, ctypes.c_uint32]
    return g.lib.port_entity_index(kind, entity)


def stream(g, n):
    g.lib.random_stream.restype = ctypes.c_uint32
    g.lib.random_stream.argtypes = [ctypes.c_int16]
    return [g.lib.random_stream(STREAM_TEST) for _ in range(n)]


def test_ids_are_given_once_and_follow_their_entity():
    with Game(**DEMO) as g:
        assert g.run_to(turn=30, kind=2)
        n = g.game_record().unit_count
        before = ids(g, UNITS, n)
        assert all(before) and len(set(before)) == n, 'every unit an id of its own'
        u = n // 2
        g.call('delete_unit', u)
        after = ids(g, UNITS, n - 1)
        assert after == before[:u] + before[u + 1:], 'the units after it shift down with their ids'
        assert index_of(g, UNITS, before[u]) == -1, 'the deleted unit\'s id names nothing'
        assert index_of(g, UNITS, before[-1]) == n - 2
        x, y = g.unit(0).x, g.unit(0).y
        made = g.call('create_unit', 0, g.unit(0).flags & 0xf, x, y)
        assert made == n - 1
        assert ids(g, UNITS, n)[made] > max(before), 'a new unit a new id, never an old one'
        s = g.game_record().settlement_count
        villages = ids(g, SETTLEMENTS, s)
        assert all(villages) and len(set(villages)) == s
        assert g.run_to(turn=40, kind=2), 'the game plays on, the tables following it'
        n = g.game_record().unit_count
        now = ids(g, UNITS, n)
        assert len(set(now)) == n and all(now)


def test_ids_and_streams_are_saved_and_loaded():
    with Game(**DEMO) as g:
        assert g.run_to(turn=30, kind=2)
        units = ids(g, UNITS, g.game_record().unit_count)
        colonies = ids(g, COLONIES, g.game_record().colony_count)
        stream(g, 5)
        assert g.call('save_game', 'COLONY07.SAV') == 0
        ahead = stream(g, 3)                    # the stream, saved, then drawn on
        g.call('delete_unit', 0)                # the game changed after the save
        assert g.call('load_game_file', 'COLONY07.SAV') == 0
        assert ids(g, UNITS, g.game_record().unit_count) == units
        assert ids(g, COLONIES, g.game_record().colony_count) == colonies
        assert stream(g, 3) == ahead, 'the stream goes on from where it was saved'


def test_a_1994_save_numbers_its_entities_in_order():
    with Game(**DEMO) as g:
        assert g.run_to(turn=30, kind=2)
        assert g.call('save_game', 'COLONY07.SAV') == 0
        import ocf                              # (tools/: game.py puts it on the path)
        svx = open(os.path.join(g.write, 'COLONY07.SVX'), 'rb').read()
        open(os.path.join(g.write, 'COLONY06.SAV'), 'wb').write(ocf.to_sav(svx))
        assert g.call('load_game_file', 'COLONY06.SAV') == 0
        n = g.game_record().unit_count
        assert ids(g, UNITS, n) == list(range(1, n + 1))


def test_streams_are_the_seeds_and_leave_the_game_alone():
    def run(draw):
        with Game(**DEMO) as g:
            assert g.run_to(turn=10, kind=2)
            first = stream(g, 4) if draw else None
            assert g.run_to(turn=15, kind=2)
            return first, bytes(g.mem[g._ds.value * 16:g._ds.value * 16 + 0xa8b0]), g.rand_calls
    a, b = run(True), run(True)
    assert a[0] == b[0] and len(set(a[0])) == 4, 'the same seed, the same stream'
    c = run(False)
    assert a[1] == c[1] and a[2] == c[2], 'a stream drawn changes nothing of the original\'s game'


def test_a_save_with_a_game_changing_table_this_build_lacks_is_refused():
    """a STAT chunk is REQUIRED when its table changes the game: a build without that table (or
    with another version of it) cannot play the save and refuses it, as an unknown REQUIRED chunk"""
    import ocf
    with Game(**DEMO) as g:
        assert g.run_to(turn=10, kind=2)
        assert g.call('save_game', 'COLONY07.SAV') == 0
        _, _, chunks = ocf.read(open(os.path.join(g.write, 'COLONY07.SVX'), 'rb').read(), b'OCSV')
        unit_ids = next(c for c in chunks if c.id == b'STAT' and c.data.startswith(b'UNITID\0'))

        def stat(name, version, flags):
            head = name.ljust(8, b'\0') + struct.pack('<HHHHHH', version, flags, 0, 0, 4, 4)
            return (b'STAT', 1, ocf.REQUIRED if flags else 0, head + struct.pack('<I', 1))

        def required(c):                        # the ids' chunk, marked as changing the game
            data = c.data[:10] + struct.pack('<H', 1) + c.data[12:]
            return (c.id, c.version, ocf.REQUIRED, data)

        info = chunks[-1]
        cases = {
            'an unknown table that changes the game': ([stat(b'NEWRULE', 1, 1)], 2),
            'an unknown table that does not': ([stat(b'NEWNOTE', 1, 0)], 0),
            'a known table at another version, changing the game': ([stat(b'UNITID', 9, 1)], 2),
        }
        for name, (extra, want) in cases.items():
            data = ocf.write(b'OCSV', chunks[:-1] + extra + [info])
            open(os.path.join(g.write, 'COLONY06.SVX'), 'wb').write(data)
            assert g.call('load_game_file', 'COLONY06.SAV') == want, name
        known = ocf.write(b'OCSV', [required(c) if c is unit_ids else c for c in chunks])
        open(os.path.join(g.write, 'COLONY06.SVX'), 'wb').write(known)
        assert g.call('load_game_file', 'COLONY06.SAV') == 0, 'a REQUIRED table this build has loads'
