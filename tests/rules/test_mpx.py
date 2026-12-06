"""The .MPX map (src/port/mpx.cpp, tools/ocf.py) and the DOS layer's serving of it (dos.cpp).

The game names a map NAME.MP and reads NAME.MP and NAME.MPP; when NAME.MPX is there, those reads
get the .MPX's bytes. These check the cut against its second implementation, the serving, and
that the game's own map loading and village placing leave its memory the same from an .MPX as
from the .MP and .MPP it was made of.
"""
import ctypes
import os
import struct
import sys

from game import LIB, Game, ROOT
from test_ocf import Writer
from test_svx import LIBC, memory

sys.path.insert(0, os.path.join(ROOT, 'tools'))
import ocf  # noqa: E402

DEMO = dict(seed=0x0101, args='-D -D -C:N')
# villages as a .MPP holds them: a section per tribe, "x, y" lines, the capital first, x <= 0 ends
VILLAGES = (b'@INCA\r\n24, 60\r\n27, 63\r\n0, 0\r\n@AZTEC\r\n20, 44\r\n18, 40\r\n0, 0\r\n'
            b'@SIOUX\r\n22, 20\r\n0, 0\r\n')


def america(game):
    return open(os.path.join(game, 'AMER2.MP'), 'rb').read()


def lib():
    L = ctypes.CDLL(LIB)
    L.mpx_from_mp.argtypes = [ctypes.c_char_p, ctypes.c_uint32, ctypes.c_char_p, ctypes.c_uint32, ctypes.c_char_p,
                              ctypes.POINTER(Writer)]
    L.mpx_to_mp.argtypes = [ctypes.c_char_p, ctypes.c_uint32] + [ctypes.POINTER(ctypes.POINTER(ctypes.c_uint8)),
                                                                   ctypes.POINTER(ctypes.c_uint32)] * 2
    L.ocf_free.argtypes = [ctypes.POINTER(Writer)]
    return L


def c_from(L, mp, mpp=None, writer=None):
    w = Writer()
    err = L.mpx_from_mp(mp, len(mp), mpp, len(mpp or b''), writer, ctypes.byref(w))
    out = ctypes.string_at(w.data, w.len) if not err else None
    L.ocf_free(ctypes.byref(w))
    return err, out


def c_to(L, mpx):
    mp, mpp = ctypes.POINTER(ctypes.c_uint8)(), ctypes.POINTER(ctypes.c_uint8)()
    n, m = ctypes.c_uint32(), ctypes.c_uint32()
    err = L.mpx_to_mp(mpx, len(mpx), ctypes.byref(mp), ctypes.byref(n), ctypes.byref(mpp), ctypes.byref(m))
    out = (ctypes.string_at(mp, n.value), ctypes.string_at(mpp, m.value) if mpp else None) if not err else None
    for p in (mp, mpp):
        if p:
            LIBC.free(p)
    return err, out


def test_mpx_both_cut_a_map_alike():
    with Game(**DEMO) as g:                     # (for the player's game folder)
        mp = america(g.game_dir)
    L = lib()
    feat = bytearray(mp)
    feat[6 + 58 * 72 + 100] = 0x08              # a road, as some editors write
    for data, mpp, writer in ((mp, None, None), (mp, VILLAGES, None), (bytes(feat), VILLAGES, 'OpenCol 0.6.0')):
        theirs = ocf.from_mp(data, mpp, writer)
        assert c_from(L, data, mpp, writer.encode() if writer else None) == (0, theirs), 'the two cut it alike'
        assert ocf.to_mp(theirs) == (data, mpp) and c_to(L, theirs) == (0, (data, mpp)), 'and join it back'
    ids = [c.id for c in ocf.read(ocf.from_mp(bytes(feat), VILLAGES, 'x'), b'OCMP')[2]]
    assert ids == [b'HEAD', b'TERR', b'FEAT', b'CONT', b'VILL', b'INFO'], ids
    assert b'FEAT' not in [c.id for c in ocf.read(ocf.from_mp(mp), b'OCMP')[2]], 'no feature plane when none is set'


def dos(g):
    L = g.lib
    L.dos_open.argtypes = [ctypes.c_char_p, ctypes.c_int, ctypes.POINTER(ctypes.c_int16)]
    L.dos_read.argtypes = [ctypes.c_int16, ctypes.c_void_p, ctypes.c_uint16, ctypes.POINTER(ctypes.c_uint16)]
    L.dos_seek.argtypes = [ctypes.c_int16, ctypes.c_int32, ctypes.c_int, ctypes.POINTER(ctypes.c_int32)]
    L.dos_close.argtypes = [ctypes.c_int16]
    L.dos_find.argtypes = [ctypes.c_char_p, ctypes.POINTER(ctypes.c_int), ctypes.c_char_p,
                           ctypes.POINTER(ctypes.c_uint32)]

    def read(name):
        h = ctypes.c_int16()
        err = L.dos_open(name.encode(), 0, ctypes.byref(h))
        if err:
            return err
        out, buf, got = b'', ctypes.create_string_buffer(1000), ctypes.c_uint16()
        while L.dos_read(h, buf, 1000, ctypes.byref(got)) == 0 and got.value:
            out += buf.raw[:got.value]
        pos = ctypes.c_int32()
        assert L.dos_seek(h, 2, 0, ctypes.byref(pos)) == 0 and L.dos_read(h, buf, 4, ctypes.byref(got)) == 0
        assert buf.raw[:got.value] == out[2:6], 'a seek, then a read from there'
        assert L.dos_close(h) == 0
        return out

    def find(pattern):
        i, name, size, out = ctypes.c_int(0), ctypes.create_string_buffer(13), ctypes.c_uint32(), []
        while L.dos_find(pattern.encode(), ctypes.byref(i), name, ctypes.byref(size)) == 0:
            out.append(name.value.decode())
        return out
    return read, find


def test_mpx_the_game_reads_an_mpx_as_its_mp_and_mpp():
    with Game(**DEMO) as g:
        assert g.run_to(kind=2)
        mp = america(g.game_dir)
        read, find = dos(g)
        open(os.path.join(g.write, 'TEST.MPX'), 'wb').write(ocf.from_mp(mp, VILLAGES))
        assert read('TEST.MP') == mp, 'TEST.MP is the .MPX\'s planes'
        assert read('TEST.MPP') == VILLAGES, 'TEST.MPP its villages'
        open(os.path.join(g.write, 'BARE.MPX'), 'wb').write(ocf.from_mp(mp))
        open(os.path.join(g.write, 'BARE.MPP'), 'wb').write(VILLAGES)
        assert read('BARE.MPP') == 2, 'an .MPX with no villages: the .MPP beside it is not read'
        open(os.path.join(g.write, 'TEST.MP'), 'wb').write(b'not this one')
        assert read('TEST.MP') == mp, 'the .MPX over the .MP beside it'
        maps = find('*.MP')
        assert maps.count('TEST.MP') == 1 and 'BARE.MP' in maps and 'AMER2.MP' in maps, maps
        assert not any(m.endswith('.MPX') for m in maps), maps
        assert 'TEST.MPX' in find('*.MPX'), 'asked for, the .MPX by its own name'
        open(os.path.join(g.write, 'BAD.MPX'), 'wb').write(b'OCMP' + bytes(20))
        assert read('BAD.MP') == 5, 'an .MPX that cannot be read is no map'


def land_villages(mp):
    """a .MPP of eight villages, each tribe's on open land of the map (plains to marsh, no hills),
    far from the others"""
    w, h = struct.unpack_from('<hh', mp)
    land = [(x, y) for y in range(12, h - 12, 7) for x in range(8, w - 8, 5)
            if mp[6 + y * w + x] & 0x1f <= 7 and not mp[6 + y * w + x] & 0x20]
    text = b''
    for t, name in enumerate((b'INCA', b'AZTEC', b'ARAWAK', b'IROQUOIS', b'CHEROKEE', b'APACHE', b'SIOUX', b'TUPI')):
        x, y = land[t * len(land) // 8]
        text += b'@%s\r\n%d, %d\r\n0, 0\r\n' % (name, x, y)
    return text


def placed(game, files, out):
    """in this process: a game to its first turn, the map files written, the game's own map loading
    and village placing on TEST.MP; its memory into out, and the villages placed"""
    with Game(game=game, **DEMO) as g:
        assert g.run_to(kind=2)
        for f, data in files.items():
            open(os.path.join(g.write, f), 'wb').write(data)
        ds = ctypes.c_uint16.in_dll(g.lib, 'g_ds').value * 16
        for off, text in ((0x2166, b'TEST.MP\0'), (0x8554, b'TEST.MP\0')):   # g_map_file, g_map_file_name
            ctypes.memmove(ctypes.addressof(g.mem) + ds + off, text, len(text))
        g.dg.g_custom_map = 1
        g.game_record().america_map = 1
        g.game_record().settlement_count = 0
        assert g.call('load_map_file') == 0, list(files)
        g.call('start_indians')
        open(out, 'wb').write(memory(g))
        return g.game_record().settlement_count


def test_mpx_a_new_game_on_an_mpx_is_one_on_its_mp_and_mpp():
    """the game's own map loading and village placing, from the .MP and .MPP, then from the .MPX
    made of them, each in a process of its own: the same memory after. And from an .MPX with no
    villages: another."""
    import pickle
    import subprocess
    import tempfile
    with Game(**DEMO) as g:
        game = g.game_dir
    mp = america(game)
    villages = land_villages(mp)
    work = tempfile.mkdtemp(prefix='opencol-mpx-')
    runs = [{'TEST.MP': mp, 'TEST.MPP': villages}, {'TEST.MPX': ocf.from_mp(mp, villages)},
            {'TEST.MPX': ocf.from_mp(mp)}]
    mems, counts = [], []
    for k, files in enumerate(runs):
        arg, out = os.path.join(work, '%d.in' % k), os.path.join(work, '%d.mem' % k)
        pickle.dump((game, files, out), open(arg, 'wb'))
        r = subprocess.run([sys.executable, os.path.abspath(__file__), arg], capture_output=True, text=True,
                           env=dict(os.environ, COLONIZE_DIR=game), timeout=600)
        assert r.returncode == 0, r.stdout[-500:] + r.stderr[-1500:]
        counts.append(int(r.stdout.strip().split()[-1]))
        mems.append(open(out, 'rb').read())
    a, b, random = mems
    assert counts[0] >= 8 and counts[0] == counts[1], 'the eight villages placed, and the rest: %s' % counts
    diff = [i for i in range(len(a)) if a[i] != b[i]]
    assert not diff, 'the memory differs at %d bytes, the first at %#x' % (len(diff), diff[0])
    assert random != a, 'with no villages in the .MPX they are placed at random: %s' % counts


if __name__ == '__main__':                      # a run of test_mpx_a_new_game_on_an_mpx_is_one_..., alone
    import pickle
    print(placed(*pickle.load(open(sys.argv[1], 'rb'))))


class MpxVillage(ctypes.Structure):
    _fields_ = [('tribe', ctypes.c_uint8), ('capital', ctypes.c_uint8), ('x', ctypes.c_int16), ('y', ctypes.c_int16)]


class MpxUnit(ctypes.Structure):
    _fields_ = [('nation', ctypes.c_uint8), ('type', ctypes.c_uint8), ('spec', ctypes.c_uint8), ('x', ctypes.c_int16),
                ('y', ctypes.c_int16)]


class MpxNation(ctypes.Structure):
    _fields_ = [('set', ctypes.c_uint8), ('tax', ctypes.c_uint8), ('gold', ctypes.c_int32), ('fathers', ctypes.c_uint32)]


class MpxLayers(ctypes.Structure):
    _fields_ = [('resources', ctypes.c_void_p), ('rumours', ctypes.c_void_p), ('has_starts', ctypes.c_int),
                ('starts', (ctypes.c_int16 * 2) * 4), ('has_villages', ctypes.c_int), ('n_villages', ctypes.c_uint16),
                ('villages', ctypes.POINTER(MpxVillage)), ('improvements', ctypes.c_void_p), ('has_units', ctypes.c_int),
                ('unit_instead', ctypes.c_uint8 * 4), ('n_units', ctypes.c_uint16), ('units', ctypes.POINTER(MpxUnit)),
                ('has_scenario', ctypes.c_int), ('year', ctypes.c_uint16), ('nations', MpxNation * 4)]


def test_mpx_the_editors_writer_is_the_tested_format():
    """mpx_from_map, which the editor saves with (src/mapedit/port/mpx_files.c), writes every layer
    byte for byte as tools/ocf.py does, and mpx_read_layers (the game's and the editor's reader)
    reads them back"""
    with Game(**DEMO) as g:
        mp = america(g.game_dir)
    L = lib()
    w, h = struct.unpack_from('<hh', mp)
    n = w * h
    res, rum = bytes((i * 7) % 5 == 0 for i in range(n)), bytes((i * 11) % 13 == 0 for i in range(n))
    starts = [(50, 10), None, (51, 30), None]
    vil = [(0, 20, 30, True), (0, 22, 33, False), (6, 40, 50, True)]
    imp = bytes(0x08 if i % 17 == 0 else 0x48 if i % 29 == 0 else 0 for i in range(n))
    units, instead = [(0, 1, 21, 30, 40), (2, 13, 0xff, 55, 60), (3, 0, 5, 31, 41)], [1, 0, 0, 1]
    nations = [(7, 15, 2500, 5), (0, 0, 0, 0), (1, 0, 123, 0), (4, 0, 0, 1 << 24)]
    keep = ctypes.create_string_buffer(res, n), ctypes.create_string_buffer(rum, n), ctypes.create_string_buffer(imp, n)
    lay = MpxLayers(ctypes.addressof(keep[0]), ctypes.addressof(keep[1]), 1, ((ctypes.c_int16 * 2) * 4)(*[(ctypes.c_int16 * 2)(*(s or (-1, -1))) for s in starts]),
                    1, len(vil), (MpxVillage * len(vil))(*[MpxVillage(t, c, x, y) for t, x, y, c in vil]),
                    ctypes.addressof(keep[2]), 1, (ctypes.c_uint8 * 4)(*instead), len(units),
                    (MpxUnit * len(units))(*[MpxUnit(*u) for u in units]), 1, 1650,
                    (MpxNation * 4)(*[MpxNation(*n) for n in nations]))
    L.mpx_from_map.argtypes = [ctypes.c_int16, ctypes.c_int16] + [ctypes.c_char_p] * 4 + [
        ctypes.c_uint32, ctypes.POINTER(MpxLayers), ctypes.c_char_p, ctypes.POINTER(Writer)]
    out = Writer()
    planes = mp[6:6 + n], mp[6 + n:6 + 2 * n], mp[6 + 2 * n:]
    assert L.mpx_from_map(w, h, *planes, None, 0, ctypes.byref(lay), b'OpenCol 0.6.0', ctypes.byref(out)) == 0
    mine = ctypes.string_at(out.data, out.len)
    L.ocf_free(ctypes.byref(out))
    theirs = ocf.from_mp(mp, writer='OpenCol 0.6.0', resources=res, rumours=rum, starts=starts, villages=vil,
                         improvements=imp, units=units, instead=instead, year=1650, nations=nations)
    assert mine == theirs, 'the editor\'s writer and the tested one agree'
    back = MpxLayers()
    L.mpx_read_layers.argtypes = [ctypes.c_char_p, ctypes.c_uint32, ctypes.c_int16, ctypes.c_int16,
                                  ctypes.POINTER(MpxLayers)]
    assert L.mpx_read_layers(mine, len(mine), w, h, ctypes.byref(back)) == 0
    assert ctypes.string_at(back.resources, n) == res and ctypes.string_at(back.rumours, n) == rum
    assert [tuple(back.starts[i]) for i in range(4)] == [s or (-1, -1) for s in starts]
    assert [(back.villages[i].tribe, back.villages[i].x, back.villages[i].y, bool(back.villages[i].capital))
            for i in range(back.n_villages)] == vil
    assert ctypes.string_at(back.improvements, n) == imp
    assert back.has_scenario and back.year == 1650 and [
        (x.set, x.tax, x.gold, x.fathers) for x in back.nations] == nations
    assert list(back.unit_instead) == instead and [(u.nation, u.type, u.spec, u.x, u.y)
                                                    for u in back.units[:back.n_units]] == units
    mp_back, _ = ocf.to_mp(mine)
    assert mp_back[:6 + n] == mp[:6 + n], 'the game still reads it as its .MP (to_mp knows the new chunks)'
    L.mpx_free_layers.argtypes = [ctypes.POINTER(MpxLayers)]
    L.mpx_free_layers(ctypes.byref(back))
    assert L.mpx_read_layers(mine, len(mine), w + 1, h, ctypes.byref(back)) != 0, 'refused for a map of another size'
