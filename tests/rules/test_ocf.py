"""The file container (src/port/ocf.cpp) against its second implementation (tools/ocf.py).

Neither needs a game: these call the port library's ocf_* functions directly. Each file one
writes, the other reads back chunk for chunk; each damaged file both refuse, for the same reason.
"""
import ctypes
import os
import random
import struct
import sys
import zlib

from game import LIB

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', 'tools'))
import ocf  # noqa: E402


class Writer(ctypes.Structure):
    _fields_ = [('data', ctypes.POINTER(ctypes.c_uint8)), ('len', ctypes.c_uint32), ('cap', ctypes.c_uint32),
                ('open_at', ctypes.c_uint32), ('err', ctypes.c_int)]


class Reader(ctypes.Structure):
    _fields_ = [('data', ctypes.c_void_p), ('len', ctypes.c_uint32), ('pos', ctypes.c_uint32),
                ('major', ctypes.c_uint16), ('minor', ctypes.c_uint16), ('err', ctypes.c_int)]


class Chunk(ctypes.Structure):
    _fields_ = [('id', ctypes.c_uint8 * 4), ('version', ctypes.c_uint16), ('flags', ctypes.c_uint16),
                ('data', ctypes.POINTER(ctypes.c_uint8)), ('len', ctypes.c_uint32)]


def lib():
    L = ctypes.CDLL(LIB)
    L.ocf_crc32.restype = ctypes.c_uint32
    L.ocf_crc32.argtypes = [ctypes.c_uint32, ctypes.c_char_p, ctypes.c_uint32]
    L.ocf_error.restype = ctypes.c_char_p
    L.ocf_read.argtypes = [ctypes.POINTER(Reader), ctypes.c_char_p, ctypes.c_uint32, ctypes.c_char_p]
    L.ocf_next.argtypes = [ctypes.POINTER(Reader), ctypes.POINTER(Chunk)]
    L.ocf_unknown.argtypes = [ctypes.POINTER(Reader), ctypes.POINTER(Chunk)]
    L.ocf_begin.argtypes = [ctypes.POINTER(Writer), ctypes.c_char_p]
    L.ocf_chunk.argtypes = [ctypes.POINTER(Writer), ctypes.c_char_p, ctypes.c_uint16, ctypes.c_uint16,
                            ctypes.c_char_p, ctypes.c_uint32]
    L.ocf_open.argtypes = [ctypes.POINTER(Writer), ctypes.c_char_p, ctypes.c_uint16, ctypes.c_uint16]
    L.ocf_put.argtypes = [ctypes.POINTER(Writer), ctypes.c_char_p, ctypes.c_uint32]
    L.ocf_put_u16.argtypes = [ctypes.POINTER(Writer), ctypes.c_uint16]
    L.ocf_put_u32.argtypes = [ctypes.POINTER(Writer), ctypes.c_uint32]
    for name in ('ocf_close', 'ocf_end', 'ocf_free'):
        getattr(L, name).argtypes = [ctypes.POINTER(Writer)]
    return L


def c_read(L, data, magic=b'OCSV'):
    """the C++ reader's verdict: (error, [(id, version, flags, data)]), every chunk judged unknown"""
    buf = ctypes.create_string_buffer(data, len(data))
    r, c = Reader(), Chunk()
    out = []
    err = L.ocf_read(ctypes.byref(r), buf, len(data), magic)
    if err:
        return err, out
    while True:
        n = L.ocf_next(ctypes.byref(r), ctypes.byref(c))
        if n < 0:
            return r.err, out
        if n == 0:
            return 0, out
        out.append((bytes(c.id), c.version, c.flags, ctypes.string_at(c.data, c.len)))


def py_read(data, magic=b'OCSV'):
    """tools/ocf.py's verdict, in c_read's form"""
    try:
        _, _, chunks = ocf.read(data, magic)
    except ocf.Refused as e:
        return e.err, None
    return 0, [(c.id, c.version, c.flags, c.data) for c in chunks]


SAMPLE = [(b'HEAD', 1, ocf.REQUIRED, struct.pack('<HHH', 0x49, 58, 72)),
          (b'INFO', 1, ocf.KEEP, b'OpenCol test'),
          (b'UNIT', 1, ocf.REQUIRED, bytes(range(256)) * 3),
          (b'EMPT', 2, 0, b'')]


def c_write(L, magic, chunks, pieces=False):
    w = Writer()
    L.ocf_begin(ctypes.byref(w), magic)
    for cid, version, flags, data in chunks:
        if pieces:  # ocf_open, ocf_put in pieces, ocf_close
            L.ocf_open(ctypes.byref(w), cid, version, flags)
            for i in range(0, len(data), 7):
                L.ocf_put(ctypes.byref(w), data[i:i + 7], len(data[i:i + 7]))
            L.ocf_close(ctypes.byref(w))
        else:
            L.ocf_chunk(ctypes.byref(w), cid, version, flags, data, len(data))
    err = L.ocf_end(ctypes.byref(w))
    out = ctypes.string_at(w.data, w.len)
    L.ocf_free(ctypes.byref(w))
    return err, out


def test_ocf_crc_is_zlibs():
    L = lib()
    for data in (b'', b'a', b'COLONIZE', bytes(range(256)) * 17):
        assert L.ocf_crc32(0, data, len(data)) == zlib.crc32(data), data[:8]
    # continued over two pieces, as zlib's
    assert L.ocf_crc32(L.ocf_crc32(0, b'COLO', 4), b'NIZE', 4) == zlib.crc32(b'COLONIZE')


def test_ocf_each_reads_what_the_other_writes():
    L = lib()
    for magic in (b'OCSV', b'OCMP'):
        py = ocf.write(magic, SAMPLE)
        for pieces in (False, True):
            err, cpp = c_write(L, magic, SAMPLE, pieces)
            assert err == 0, L.ocf_error(err)
            assert cpp == py, 'the two writers agree byte for byte (pieces=%s)' % pieces
        assert c_read(L, py, magic) == (0, SAMPLE)
        assert py_read(py, magic) == (0, SAMPLE)
        assert c_read(L, py, b'OCMP' if magic == b'OCSV' else b'OCSV')[0] == ocf.E_MAGIC, 'the other kind'


def test_ocf_refusals():
    L = lib()
    good = ocf.write(b'OCSV', SAMPLE)
    end = len(good) - 16  # where "END " starts
    cases = {
        'a .SAV': (b'COLONIZE\0\x1a' + b'\0' * 40, ocf.E_MAGIC),
        'text-mode copy (its CR dropped)': (good[:4] + good[5:], ocf.E_GUARD),
        'newer container': (good[:8] + struct.pack('<H', ocf.MAJOR + 1) + good[10:], ocf.E_NEWER),
        'no END': (good[:end], ocf.E_SHORT),
        'bytes after END': (good + b'\0', ocf.E_TRAILING),
        'a flipped data byte': (good[:100] + bytes([good[100] ^ 1]) + good[101:], ocf.E_CRC),
        'a flag nobody knows': (ocf.write(b'OCSV', [(b'NEWF', 1, 4, b'x')]), ocf.E_NEWER),
    }
    for name, (data, want) in cases.items():
        assert c_read(L, data)[0] == want, (name, c_read(L, data)[0])
        assert py_read(data)[0] == want, (name, py_read(data)[0])
    # an older minor version and a lower major read as today's
    older = good[:8] + struct.pack('<HH', 0, 7) + good[12:]
    assert c_read(L, older) == (0, SAMPLE) and py_read(older) == (0, SAMPLE)


def test_ocf_unknown_required_refuses_unknown_optional_skips():
    L = lib()
    data = ocf.write(b'OCSV', [(b'ABCD', 1, ocf.REQUIRED, b'x'), (b'WXYZ', 1, ocf.KEEP, b'y')])
    buf = ctypes.create_string_buffer(data, len(data))
    r, c = Reader(), Chunk()
    assert L.ocf_read(ctypes.byref(r), buf, len(data), b'OCSV') == 0
    assert L.ocf_next(ctypes.byref(r), ctypes.byref(c)) == 1 and bytes(c.id) == b'ABCD'
    assert L.ocf_unknown(ctypes.byref(r), ctypes.byref(c)) == ocf.E_REQUIRED
    assert L.ocf_next(ctypes.byref(r), ctypes.byref(c)) == -1, 'nothing more is read once refused'
    assert L.ocf_read(ctypes.byref(r), buf, len(data), b'OCSV') == 0
    L.ocf_next(ctypes.byref(r), ctypes.byref(c))
    assert L.ocf_next(ctypes.byref(r), ctypes.byref(c)) == 1 and bytes(c.id) == b'WXYZ'
    assert L.ocf_unknown(ctypes.byref(r), ctypes.byref(c)) == 0, 'an optional chunk is skipped'
    for chunk, want in ((ocf.Chunk(b'ABCD', 1, ocf.REQUIRED, b''), ocf.E_REQUIRED),
                        (ocf.Chunk(b'WXYZ', 1, ocf.KEEP, b''), None)):
        try:
            ocf.unknown(chunk)
            got = None
        except ocf.Refused as e:
            got = e.err
        assert got == want


def test_ocf_writer_refuses_calls_out_of_order():
    L = lib()
    for steps in (['put'], ['open', 'open'], ['close'], ['open', 'end'], ['u16'], ['begin', 'begin']):
        w = Writer()
        L.ocf_begin(ctypes.byref(w), b'OCSV')
        for s in steps:
            if s == 'put':
                L.ocf_put(ctypes.byref(w), b'x', 1)
            elif s == 'u16':
                L.ocf_put_u16(ctypes.byref(w), 1)
            elif s == 'open':
                L.ocf_open(ctypes.byref(w), b'ABCD', 1, 0)
            elif s == 'close':
                L.ocf_close(ctypes.byref(w))
            elif s == 'begin':
                L.ocf_begin(ctypes.byref(w), b'OCSV')
        assert L.ocf_end(ctypes.byref(w)) == ocf.E_USAGE, steps
        L.ocf_free(ctypes.byref(w))


def test_ocf_every_cut_and_every_flipped_byte_is_refused_alike():
    L = lib()
    good = ocf.write(b'OCSV', SAMPLE)
    for n in range(len(good)):
        got = c_read(L, good[:n])[0]
        assert got != 0 and got == py_read(good[:n])[0], ('cut at', n, got)
    for i in range(len(good)):
        if 8 <= i < 12:
            continue  # the version: test_ocf_refusals reads an older one
        bad = good[:i] + bytes([good[i] ^ 0x5a]) + good[i + 1:]
        got = c_read(L, bad)[0]
        assert got != 0 and got == py_read(bad)[0], ('byte', i, got)


def test_ocf_fuzz_both_readers_agree():
    """random damage to a file: the two readers never crash and always give the same verdict"""
    L = lib()
    rng = random.Random(1492)
    good = ocf.write(b'OCSV', SAMPLE)
    for _ in range(20000):
        data = bytearray(good)
        for _ in range(rng.randint(1, 4)):
            op = rng.randrange(4)
            i = rng.randrange(len(data) + 1)
            if op == 0 and data:
                data[i % len(data)] = rng.randrange(256)
            elif op == 1:
                data[i:i] = bytes(rng.randrange(256) for _ in range(rng.randint(1, 8)))
            elif op == 2:
                del data[i:i + rng.randint(1, 8)]
            else:  # a length field, as damage that passes the bounds most often hits
                at = rng.choice([12 + 4, 12 + 16 + 6 + 4])
                if at + 4 <= len(data):
                    data[at:at + 4] = struct.pack('<I', rng.choice([0, 1, 0xffffffff, 0x7fffffff, len(data)]))
        data = bytes(data)
        c, py = c_read(L, data), py_read(data)
        assert c[0] == py[0] and (c[0] != 0 or c[1] == py[1]), (c[0], py[0], data[:24])
