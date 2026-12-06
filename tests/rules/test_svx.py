"""The .SVX saved game around the game's own save and load (src/port/svx.cpp, tools/ocf.py).

The game writes and reads the original's stream; the port cuts it into chunks and joins them
back. These check the cut against its second implementation on every save the oracle caught,
and that loading an .SVX leaves the game's memory exactly as loading its .SAV does.
"""
import ctypes
import ctypes.util
import glob
import os
import struct
import sys

from game import LIB, Game, ROOT
from test_ocf import Writer

sys.path.insert(0, os.path.join(ROOT, 'tools'))
import ocf  # noqa: E402

DEMO = dict(seed=0x0101, args='-D -D -C:N')


def lib():
    L = ctypes.CDLL(LIB)
    L.svx_from_stream.argtypes = [ctypes.c_char_p, ctypes.c_uint32, ctypes.POINTER(Writer), ctypes.c_char_p]
    L.svx_slot.argtypes = [ctypes.c_char_p, ctypes.POINTER(ctypes.c_char_p), ctypes.c_char_p, ctypes.c_int]
    L.svx_prefer_sav.argtypes = [ctypes.c_int]
    L.opencol_version.restype = ctypes.c_char_p
    L.svx_to_stream.argtypes = [ctypes.c_char_p, ctypes.c_uint32, ctypes.POINTER(ctypes.POINTER(ctypes.c_uint8)),
                                ctypes.POINTER(ctypes.c_uint32)]
    L.ocf_free.argtypes = [ctypes.POINTER(Writer)]
    return L


LIBC = ctypes.CDLL(ctypes.util.find_library('c'))
LIBC.free.argtypes = [ctypes.c_void_p]


def c_from(L, sav, writer=None):
    w = Writer()
    err = L.svx_from_stream(sav, len(sav), ctypes.byref(w), writer)
    out = ctypes.string_at(w.data, w.len) if not err else None
    L.ocf_free(ctypes.byref(w))
    return err, out


def c_to(L, svx):
    p, n = ctypes.POINTER(ctypes.c_uint8)(), ctypes.c_uint32()
    err = L.svx_to_stream(svx, len(svx), ctypes.byref(p), ctypes.byref(n))
    out = ctypes.string_at(p, n.value) if not err else None
    if p:
        LIBC.free(p)
    return err, out


def oracle_saves():
    return sorted(glob.glob(os.path.join(ROOT, 'build', 'oracle', '*', 'saves', '*.SAV')))


def test_svx_both_cut_every_oracle_save_alike():
    L = lib()
    saves = oracle_saves()
    assert len(saves) > 1000, 'the oracle\'s saves (build/oracle): %d' % len(saves)
    whole = 0
    for path in saves:
        sav = open(path, 'rb').read()
        err, mine = c_from(L, sav)
        try:
            theirs = ocf.from_sav(sav)
        except ocf.Unfit:
            theirs = None                   # caught while it was written: empty or cut short
        assert (mine is None) == (theirs is None), (path, err)
        if theirs is None:
            continue
        assert mine == theirs, ('the two cut it differently', path)
        assert ocf.to_sav(theirs) == sav and c_to(L, theirs) == (0, sav), ('joined back', path)
        whole += 1
    assert whole > 1000, whole


def memory(g):
    return ctypes.string_at(ctypes.addressof(g.mem), len(g.mem))


def oracle_save(name='ai_0x0101'):
    """a whole save of the 58 x 72 New World the demo plays"""
    return whole_saves(name)[0]


def test_svx_loading_one_is_loading_its_sav():
    sav = oracle_save()
    with Game(**DEMO) as g:
        assert g.run_to(kind=2)
        open(os.path.join(g.write, 'COLONY03.SAV'), 'wb').write(sav)
        open(os.path.join(g.write, 'COLONY04.SVX'), 'wb').write(ocf.from_sav(sav))
        start = memory(g)                       # both loads from this memory (the clock moves on)
        assert g.call('load_game_file', 'COLONY03.SAV') == 0, 'the .SAV loads'
        a = memory(g)
        ctypes.memmove(ctypes.addressof(g.mem), start, len(start))
        assert g.call('load_game_file', 'COLONY04.SAV') == 0, 'the .SVX loads, for the slot\'s .SAV name'
        b = memory(g)
        assert a != start, 'a load changes the memory'
        diff = [i for i in range(len(a)) if a[i] != b[i]]
        assert not diff, 'the memory differs at %d bytes, the first at %#x' % (len(diff), diff[0])
        left = sorted(f.upper() for f in os.listdir(g.write))
        assert not any(f.startswith('OPENCOL$') for f in left), ('no scratch file left', left)


def whole_saves(name='ai_0x0101'):
    out = []
    for path in sorted(glob.glob(os.path.join(ROOT, 'build', 'oracle', name, 'saves', '*.SAV'))):
        sav = open(path, 'rb').read()
        try:
            ocf.from_sav(sav)
            out.append(sav)
        except ocf.Unfit:
            pass                                # caught while it was written
    return out


def year(sav):
    return struct.unpack_from('<h', sav, 16 + 10)[0]


def test_svx_a_slot_with_both_loads_its_svx():
    saves = whole_saves()
    first = saves[0]
    later = next(s for s in saves if year(s) != year(first))
    with Game(**DEMO) as g:
        assert g.run_to(kind=2)
        open(os.path.join(g.write, 'COLONY05.SAV'), 'wb').write(first)
        open(os.path.join(g.write, 'COLONY05.SVX'), 'wb').write(ocf.from_sav(later))
        assert g.call('load_game_file', 'COLONY05.SAV') == 0
        assert g.game_record().year == year(later), 'the .SVX, not the .SAV beside it'


def test_svx_refused_and_skipped():
    svx = ocf.from_sav(oracle_save())
    _, _, chunks = ocf.read(svx, b'OCSV')
    with Game(**DEMO) as g:
        assert g.run_to(kind=2)
        cases = {
            'damaged': (svx[:200] + bytes([svx[200] ^ 1]) + svx[201:], 2),
            'an unknown REQUIRED chunk': (ocf.write(b'OCSV', chunks + [(b'ZZZZ', 1, ocf.REQUIRED, b'x')]), 2),
            'a newer GAME': (ocf.write(b'OCSV', [(c.id, 2 if c.id == b'GAME' else c.version, c.flags, c.data)
                                                 for c in chunks]), 2),
            'an unknown optional chunk': (ocf.write(b'OCSV', chunks + [(b'NOTE', 1, ocf.KEEP, b'hello')]), 0),
            'GAME missing': (ocf.write(b'OCSV', [c for c in chunks if c.id != b'GAME']), 2),
        }
        for name, (data, want) in cases.items():
            open(os.path.join(g.write, 'COLONY06.SVX'), 'wb').write(data)
            assert g.call('load_game_file', 'COLONY06.SAV') == want, name
            game, text = ctypes.create_string_buffer(142), ctypes.create_string_buffer(208)
            g.lib.read_save_header.argtypes = [ctypes.c_char_p, ctypes.c_void_p, ctypes.c_void_p]
            assert g.lib.read_save_header(b'COLONY06.SAV', game, text) == want, ('the header', name)


def test_svx_a_sav_never_reads_an_opencol_part():
    """the OpenCol part is the stream's between the game and an .SVX only: after a .SAV's records
    the game reads nothing, as the original"""
    sav = oracle_save()
    part = sav + b'OPENCOL\0' + struct.pack('<HH', 1, 1) + struct.pack('<HI', 2, 2) + struct.pack('<H', 0)
    with Game(**DEMO) as g:
        assert g.run_to(kind=2)
        open(os.path.join(g.write, 'COLONY02.SAV'), 'wb').write(part)
        assert g.call('load_game_file', 'COLONY02.SAV') == 0, 'the original reads its records and stops'
        assert g.game_record().year == year(sav)
        assert g.call('get_unit_route', 0) == g.call('get_unit_route', 0) & 0xf, 'no route bits past 15 read'


def test_svx_a_save_says_what_wrote_it():
    with Game(**DEMO) as g:
        assert g.run_to(kind=2)
        assert g.call('save_game', 'COLONY07.SAV') == 0
        svx = open(os.path.join(g.write, 'COLONY07.SVX'), 'rb').read()
        L = lib()
        writer = b'OpenCol ' + L.opencol_version()
        info = ocf.read(svx, b'OCSV')[2][-1]
        assert info.id == b'INFO' and info.flags == ocf.KEEP, info
        assert info.data == b'writer=' + writer + b'\nfeatures=\n', info.data
        sav = ocf.to_sav(svx)
        # OpenCol's side tables (side_tables.h) are STAT chunks no reader needs, and the map's
        # picture a THMB chunk (save_browser.h): the rest is the .SAV's .SVX, as both writers make it
        chunks = ocf.read(svx, b'OCSV')[2]
        stats = [c for c in chunks if c.id == b'STAT']
        assert sorted(c.data[:8].rstrip(b'\0') for c in stats) == [b'COLONYID', b'FOUNDED', b'RANDOM', b'SETTLID',
                                                                 b'UNITID']   # FOUNDED: src/features/founding.cpp
        assert not any(c.flags for c in stats), 'no side table of the classic game is REQUIRED'
        classic = ocf.without(svx, b'STAT', ocf.PICTURE)
        assert ocf.from_sav(sav, writer.decode()) == classic and c_from(L, sav, writer) == (0, classic), 'both'


def test_svx_a_save_has_the_maps_picture():
    """save_browser.h: the minimap of the whole map, as the human's nation knew it, in a THMB chunk
    no reader needs; the game saved again without it is the same game"""
    with Game(**DEMO) as g:
        assert g.run_to(turn=20, kind=2)
        assert g.call('save_game', 'COLONY07.SAV') == 0
        svx = open(os.path.join(g.write, 'COLONY07.SVX'), 'rb').read()
        chunks = ocf.read(svx, b'OCSV')[2]
        assert [c.id for c in chunks][-2:] == [ocf.PICTURE, b'INFO'], 'just before INFO'
        t = chunks[-2]
        assert t.version == 1 and t.flags == 0, 'neither REQUIRED nor KEEP: it goes stale'
        w, h, viewer, n = struct.unpack_from('<HHBB', t.data)
        mw, mh = g.dg.g_map_size.w, g.dg.g_map_size.h
        assert (w, h) == (mw, mh) and 0 <= viewer < 4 and n > 1, (w, h, viewer, n)
        px = t.data[6 + 3 * n:]
        assert len(px) == w * h and max(px) < n
        unknown = px[1 + w * (h // 2)]                       # the demo's nations have not seen it all
        assert px.count(unknown) < w * h, 'not one colour'
        assert ocf.to_sav(svx) == ocf.to_sav(ocf.without(svx, ocf.PICTURE)), 'the same game without it'
        open(os.path.join(g.write, 'COLONY06.SVX'), 'wb').write(ocf.without(svx, ocf.PICTURE))
        assert g.call('load_game_file', 'COLONY06.SAV') == 0, 'an older file, with no picture, loads'


def test_svx_a_refused_slot_says_why():
    svx = ocf.from_sav(oracle_save(), 'OpenCol 0.6.0')
    _, _, chunks = ocf.read(svx, b'OCSV')
    newer = [(c.id, c.version, c.flags, b'writer=OpenCol 9.9.9\nfeatures=portugal\n' if c.id == b'INFO' else c.data)
             for c in chunks] + [(b'NAT5', 1, ocf.REQUIRED, b'x')]
    cases = {
        'COLONY01': (svx, 1, b'', b''),
        'COLONY02': (svx[:300] + bytes([svx[300] ^ 1]) + svx[301:], 2, b'(DAMAGED)', b'COLONY02.SVX is damaged'),
        'COLONY03': (ocf.write(b'OCSV', newer), 3, b'(NEWER OPENCOL)',
                     b'COLONY03.SVX was saved by OpenCol 9.9.9 (it needs: portugal). This OpenCol cannot load it.'),
        'COLONY04': (b'COLONIZE\0\x1a not this', 4, b'(NOT A SAVED GAME)', b'COLONY04.SVX is not a saved game.'),
    }
    with Game(**DEMO) as g:
        assert g.run_to(kind=2)
        for name, (data, *_) in cases.items():
            open(os.path.join(g.write, name + '.SVX'), 'wb').write(data)
        L = g.lib
        L.svx_slot.argtypes = [ctypes.c_char_p, ctypes.POINTER(ctypes.c_char_p), ctypes.c_char_p, ctypes.c_int]
        for name, (_, verdict, label, why) in cases.items():
            lab, buf = ctypes.c_char_p(), ctypes.create_string_buffer(200)
            assert L.svx_slot((name + '.SAV').encode(), ctypes.byref(lab), buf, 200) == verdict, name
            assert lab.value == label and buf.value.startswith(why), (name, lab.value, buf.value)
        lab = ctypes.c_char_p()
        assert L.svx_slot(b'COLONY09.SAV', ctypes.byref(lab), None, 0) == 0, 'no .SVX: SVX_NONE'


def test_svx_import_reads_the_sav_beside_an_svx():
    saves = whole_saves()
    first = saves[0]
    later = next(s for s in saves if year(s) != year(first))
    with Game(**DEMO) as g:
        assert g.run_to(kind=2)
        open(os.path.join(g.write, 'COLONY05.SAV'), 'wb').write(first)
        open(os.path.join(g.write, 'COLONY05.SVX'), 'wb').write(ocf.from_sav(later))
        g.lib.svx_prefer_sav.argtypes = [ctypes.c_int]
        g.lib.svx_prefer_sav(1)
        assert g.call('load_game_file', 'COLONY05.SAV') == 0
        g.lib.svx_prefer_sav(0)
        assert g.game_record().year == year(first), 'the .SAV, as Import 1994 save... asks'
        g.lib.svx_slot_is_sav.argtypes = [ctypes.c_char_p]
        assert g.lib.svx_slot_is_sav(b'COLONY05.SAV') == 0, 'beside an .SVX the slot is no 1994 save'
        os.remove(os.path.join(g.write, 'COLONY05.SVX'))
        assert g.lib.svx_slot_is_sav(b'COLONY05.SAV') == 1, 'alone it is'
