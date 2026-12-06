#!/usr/bin/env python3
"""OpenCol's file container: the .SVX saved game and the .MPX map (docs/proposals/svx-mpx.md).

    python3 tools/ocf.py dump FILE...     the header and every chunk: id, version, flags, length;
                                          an INFO chunk's lines (the writer, the features, the
                                          rule options) and a RULE chunk's options too
    python3 tools/ocf.py check FILE...    "ok", or why the file is refused; exit 1 if any is
    python3 tools/ocf.py to-sav SVX OUT   an .SVX's stream: for a game the original can hold, the
                                          original's .SAV byte for byte (the projection rule)
    python3 tools/ocf.py from-sav SAV OUT a .SAV (or OpenCol's stream) as an .SVX
    python3 tools/ocf.py from-mp MP OUT   a .MP (and the .MPP beside it) as an .MPX
    python3 tools/ocf.py to-mp MPX OUT    an .MPX as the .MP the game reads (and OUT's .MPP)

A second implementation of src/port/ocf.cpp, written from the format and not from the C++, so
that each checks the other: tests/rules/test_ocf.py reads every file one writes with the
other, and gives both the same damaged files, which they must refuse for the same reason.

    header: magic (4)  guard 0D 0A 1A 0A  major u16  minor u16
    chunk:  id (4)  length u32  version u16  flags u16  data  crc32 u32 (over id .. data)
    the last chunk is "END ", with no data and nothing after it
"""
import struct
import sys
import zlib

MAJOR, MINOR = 1, 0
GUARD = b'\r\n\x1a\n'
REQUIRED, KEEP = 1, 2
FLAGS_KNOWN = REQUIRED | KEEP
MAGICS = {b'OCSV': '.SVX', b'OCMP': '.MPX'}

# ocf.h's error numbers, and their texts (ocf_error); the last two are only a writer's
OK, E_MAGIC, E_GUARD, E_NEWER, E_SHORT, E_CRC, E_TRAILING, E_REQUIRED, E_FULL, E_USAGE = range(10)
ERRORS = {OK: 'ok', E_MAGIC: 'not this kind of file', E_GUARD: 'damaged in a text-mode copy or a transfer',
          E_NEWER: 'made by a newer OpenCol', E_SHORT: 'cut short', E_CRC: 'damaged',
          E_TRAILING: 'bytes after its end', E_REQUIRED: 'needs something this OpenCol does not know'}


class Refused(Exception):
    """a file the container refuses: .err is ocf.h's number"""

    def __init__(self, err, at=None):
        super().__init__(ERRORS[err] + ('' if at is None else ' (at byte %d)' % at))
        self.err = err


class Chunk:
    def __init__(self, cid, version, flags, data):
        self.id, self.version, self.flags, self.data = cid, version, flags, data

    def __repr__(self):
        return 'Chunk(%r, v%d, flags %d, %d bytes)' % (self.id, self.version, self.flags, len(self.data))


def write(magic, chunks):
    """the file: magic (4 bytes) and chunks, each a Chunk or (id, version, flags, data)"""
    out = [magic, GUARD, struct.pack('<HH', MAJOR, MINOR)]
    for c in list(chunks) + [Chunk(b'END ', 0, 0, b'')]:
        if not isinstance(c, Chunk):
            c = Chunk(*c)
        head = c.id + struct.pack('<IHH', len(c.data), c.version, c.flags)
        out += [head, c.data, struct.pack('<I', zlib.crc32(head + c.data))]
    return b''.join(out)


PICTURE = b'THMB'   # the save browser's map picture (src/port/save_browser.cpp): drawn at save time,
                    # not cut from the stream, so a file's cut is the file without it


def without(svx, *ids):
    """an .SVX (or .MPX) written again without the chunks of those ids"""
    magic = svx[:4]
    return write(magic, [(c.id, c.version, c.flags, c.data) for c in read(svx, magic)[2] if c.id not in ids])


def read(data, magic):
    """(major, minor, [Chunk]) of a file, or Refused with ocf.h's reason. Unknown chunks are the
    caller's to judge (unknown())."""
    if len(data) < 4 or data[:4] != magic:
        raise Refused(E_MAGIC)
    if len(data) < 12:
        raise Refused(E_SHORT)
    if data[4:8] != GUARD:
        raise Refused(E_GUARD)
    major, minor = struct.unpack_from('<HH', data, 8)
    if major > MAJOR:
        raise Refused(E_NEWER)
    pos, chunks = 12, []
    while True:
        if len(data) - pos < 16:
            raise Refused(E_SHORT, pos)
        cid = data[pos:pos + 4]
        length, version, flags = struct.unpack_from('<IHH', data, pos + 4)
        if length > len(data) - pos - 16:
            raise Refused(E_SHORT, pos)
        body = data[pos + 12:pos + 12 + length]
        crc, = struct.unpack_from('<I', data, pos + 12 + length)
        if zlib.crc32(data[pos:pos + 12 + length]) != crc:
            raise Refused(E_CRC, pos)
        if flags & ~FLAGS_KNOWN:
            raise Refused(E_NEWER, pos)
        pos += 16 + length
        if cid == b'END ':
            if length or pos != len(data):
                raise Refused(E_TRAILING, pos)
            return major, minor, chunks
        chunks.append(Chunk(cid, version, flags, body))


def unknown(chunk):
    """a chunk the reader does not know: Refused for a REQUIRED one, else it is skipped"""
    if chunk.flags & REQUIRED:
        raise Refused(E_REQUIRED)


# ---- the .SVX saved game (src/port/svx.cpp): the stream save_game writes, one chunk a record ----

SAV_MAGIC = b'COLONIZE\0\x1a'
VERSION, VERSION_BIG = 0x0049, 0x0100
PART = b'OPENCOL\0'
PART_CHUNKS = {1: b'UEXT', 2: b'WIDE', 3: b'RSRC', 4: b'RUMR'}   # the stream's OpenCol part: its record types
PART_SIDE_TABLE, SIDE_CHANGES_GAME = 5, 1     # a side table's record (side_tables.h): a STAT chunk,
                                              # REQUIRED only when it changes the game; to_sav skips it
PART_RULES, RULE_REQUIRED = 6, 1              # the game's rule options (src/port/rules.h): a RULE chunk,
                                              # REQUIRED when one changes the simulation, and
                                              # then to_sav refuses it: the original cannot play it
PART_VILLAGE_NOTES = 7                        # the village notes (src/port/village_notes.h): a VNOT chunk no
                                              # reader needs; to_sav (the gate's projection) skips it
# the records after the header, in save_game's order: (id, kind, size), where a table's size is a
# row's, and its rows are a number or the game record's count at that offset
RECORDS = [(b'GAME', 'raw', 142), (b'NTXT', 'table', 52, 4), (b'VIEW', 'table', 6, 4),
           (b'COLO', 'table', 202, 30), (b'UNIT', 'table', 28, 28), (b'NATN', 'table', 316, 4),
           (b'SETL', 'table', 18, 26), (b'TRIB', 'table', 78, 8), (b'LEAD', 'table', 3, 4),
           (b'AIST', 'raw', 705), (b'CURS', 'raw', 10), (b'PLAN', 'planes', 0), (b'GRID', 'blocks', 0),
           (b'REGN', 'raw', 64), (b'SEED', 'raw', 10), (b'ROUT', 'routes', 74)]
COUNTED = (b'COLO', b'UNIT', b'SETL')       # whose rows are the game record's count (its offset)


class Unfit(Exception):
    """a stream or an .SVX that is not a saved game's"""


def big(w, h):
    return w > 60 or h > 72


def grid(w, h):
    return ((w + 3) // 4) * ((h + 3) // 4) if big(w, h) else 270


def rows(rec, game):
    if rec[1] == 'routes':
        n, = struct.unpack_from('<h', game, 32)
        if n < 0:
            raise Unfit('a negative route count')
        return max(n, 12)
    if rec[0] in COUNTED:
        n, = struct.unpack_from('<h', game, rec[3])
        if n < 0:
            raise Unfit('a negative count in %s' % rec[0].decode())
        return n
    return rec[3]


def rules_of(record):
    """a RULE record's entries: [(number, value, flags, name)]; Unfit when it is not one"""
    if len(record) < 2:
        raise Unfit('a RULE record')
    n, = struct.unpack_from('<H', record)
    out, at = [], 2
    for _ in range(n):
        if len(record) - at < 7 or len(record) - at - 7 < record[at + 6]:
            raise Unfit('a RULE record')
        number, value, flags = struct.unpack_from('<HhH', record, at)
        out.append((number, value, flags, record[at + 7:at + 7 + record[at + 6]].decode('ascii')))
        at += 7 + record[at + 6]
    if at != len(record):
        raise Unfit('a RULE record')
    return out


def from_sav(data, writer=None):
    """a .SAV's bytes (or OpenCol's stream) as an .SVX; writer ("OpenCol 0.6.0"): an INFO chunk
    last, with it and the features the file needs, as svx.cpp writes it"""
    if data[:10] != SAV_MAGIC or len(data) < 16:
        raise Unfit('not a saved game')
    ver, w, h = struct.unpack_from('<Hhh', data, 10)
    if w <= 0 or h <= 0 or ver != (VERSION_BIG if big(w, h) else VERSION):
        raise Unfit('version %#x for a %d x %d map' % (ver, w, h))
    chunks = [(b'HEAD', 1, REQUIRED, struct.pack('<Hhh', VERSION, w, h))]
    pos, game, kinds, rules = 16, data[16:16 + 142], set(), []
    for rec in RECORDS:
        kind = rec[1]
        if kind == 'raw':
            n, head = rec[2], b''
        elif kind == 'planes':
            n, head = 4 * w * h, struct.pack('<HI', 4, w * h)
        elif kind == 'blocks':
            n, head = 2 * grid(w, h), struct.pack('<I', grid(w, h))
        else:
            r = rows(rec, game)
            n, head = r * rec[2], struct.pack('<HH', r, rec[2])
        if pos + n > len(data):
            raise Unfit('cut short in %s' % rec[0].decode())
        chunks.append((rec[0], 1, REQUIRED, head + data[pos:pos + n]))
        pos += n
    if pos < len(data):
        if data[pos:pos + 8] != PART or struct.unpack_from('<H', data, pos + 8)[0] != 1:
            raise Unfit('bytes after the routes')
        count, = struct.unpack_from('<H', data, pos + 10)
        pos += 12
        for _ in range(count):
            kind, length = struct.unpack_from('<HI', data, pos)
            pos += 6
            if kind == PART_SIDE_TABLE and length >= 12 and pos + length <= len(data):
                changes, = struct.unpack_from('<H', data, pos + 10)
                chunks.append((b'STAT', 1, REQUIRED if changes & SIDE_CHANGES_GAME else 0,
                               data[pos:pos + length]))
                pos += length
                continue
            if kind == PART_RULES and pos + length <= len(data):
                rules = rules_of(data[pos:pos + length])
                chunks.append((b'RULE', 1, REQUIRED if any(r[2] & RULE_REQUIRED for r in rules) else 0,
                               data[pos:pos + length]))
                pos += length
                continue
            if kind == PART_VILLAGE_NOTES and pos + length <= len(data):
                chunks.append((b'VNOT', 1, 0, data[pos:pos + length]))
                pos += length
                continue
            if kind not in PART_CHUNKS or pos + length > len(data):
                raise Unfit('an OpenCol record %d' % kind)
            chunks.append((PART_CHUNKS[kind], 1, REQUIRED, data[pos:pos + length]))
            kinds.add(kind)
            pos += length
        if pos != len(data):
            raise Unfit('bytes after the OpenCol part')
    if writer is not None:
        features = [f for f, on in (('limits', kinds & {1, 2}), ('map:big', big(w, h)),
                                    ('map:layers', kinds & {3, 4})) if on]
        features += ['rule:' + r[3] for r in rules if r[2] & RULE_REQUIRED]
        info = 'writer=%s\nfeatures=%s\n' % (writer, ','.join(features))
        if rules:
            info += 'rules=%s\n' % ','.join('%s:%d' % (r[3], r[1]) for r in rules)
        chunks.append((b'INFO', 1, KEEP, info.encode('ascii')))
    return write(b'OCSV', chunks)


def to_sav(svx):
    """an .SVX's stream: the original's .SAV byte for byte while the game fits the original.
    Refused (Refused) as the container refuses, or Unfit."""
    _, _, chunks = read(svx, b'OCSV')
    out, part, game, w = [], [], None, None
    want = [b'HEAD'] + [r[0] for r in RECORDS]
    for c in chunks:
        if want and c.id == want[0]:
            if c.version != 1:
                raise Refused(E_NEWER)
            want.pop(0)
            if c.id == b'HEAD':
                ver, w, h = struct.unpack('<Hhh', c.data)
                if ver != VERSION or w <= 0 or h <= 0:
                    raise Unfit('HEAD')
                out.append(SAV_MAGIC + struct.pack('<Hhh', VERSION_BIG if big(w, h) else VERSION, w, h))
                continue
            rec = next(r for r in RECORDS if r[0] == c.id)
            if rec[1] == 'raw':
                body = c.data
                if len(body) != rec[2]:
                    raise Unfit(c.id.decode())
                if c.id == b'GAME':
                    game = body
            elif rec[1] == 'planes':
                n, size = struct.unpack_from('<HI', c.data)
                body = c.data[6:]
                if n != 4 or size != w * h or len(body) != 4 * size:
                    raise Unfit('PLAN')
            elif rec[1] == 'blocks':
                size, = struct.unpack_from('<I', c.data)
                body = c.data[4:]
                if size != grid(w, h) or len(body) != 2 * size:
                    raise Unfit('GRID')
            else:
                r, size = struct.unpack_from('<HH', c.data)
                body = c.data[4:]
                if size != rec[2] or r != rows(rec, game) or len(body) != r * size:
                    raise Unfit(c.id.decode())
            out.append(body)
        elif c.id in PART_CHUNKS.values() and not want:
            if c.version != 1:
                raise Refused(E_NEWER)
            part.append(c)
        elif c.id == b'HEAD' or c.id in [r[0] for r in RECORDS] or c.id in PART_CHUNKS.values():
            raise Unfit('%s out of its place' % c.id.decode())
        else:
            unknown(c)
    if want:
        raise Unfit('no %s' % want[0].decode())
    if part:
        kinds = {v: k for k, v in PART_CHUNKS.items()}
        out.append(PART + struct.pack('<HH', 1, len(part)))
        for c in part:
            out.append(struct.pack('<HI', kinds[c.id], len(c.data)) + c.data)
    return b''.join(out)


def project_saves(folder):
    """every .SVX in folder replaced by its stream, named .SAV (the tests compare those with the
    oracle's); one that cannot be is left, and so compares as different"""
    import os
    for f in sorted(os.listdir(folder)):
        if f.upper().endswith('.SVX'):
            path = os.path.join(folder, f)
            try:
                sav = to_sav(open(path, 'rb').read())
            except (Refused, Unfit):
                continue
            open(path[:-4] + '.SAV', 'wb').write(sav)
            os.remove(path)


# ---- the .MPX map (src/port/mpx.cpp): the .MP's planes and its villages' .MPP ----

def from_mp(mp, mpp=None, writer=None, resources=None, rumours=None, starts=None, villages=None,
            improvements=None, units=None, instead=None, year=None, nations=None):
    """an .MP's bytes (and its .MPP's) as an .MPX; the layers (src/port/map_layers.h): resources
    and rumours as w*h bytes, starts as four (x, y) or None, villages as (tribe, x, y, capital);
    the scenario's (docs/proposals/mpx-scenario.md): improvements as w*h bytes (the road and
    plowed bits), units as (nation, type, job or 0xff, x, y) with instead four 0 or 1; the start
    year (0 or None: the game's) and four nations as (what is set, tax, gold, fathers' bits)"""
    if len(mp) < 6:
        raise Unfit('not a map')
    w, h, ver = struct.unpack_from('<hhH', mp)
    n = w * h
    if ver != 4 or w <= 0 or h <= 0 or len(mp) != 6 + 3 * n:
        raise Unfit('not a version 4 map')
    terr, feat, cont = mp[6:6 + n], mp[6 + n:6 + 2 * n], mp[6 + 2 * n:]
    chunks = [(b'HEAD', 1, REQUIRED, struct.pack('<HH', w, h)), (b'TERR', 1, REQUIRED, terr)]
    if any(feat):
        chunks.append((b'FEAT', 1, KEEP, feat))
    if any(cont):
        chunks.append((b'CONT', 1, KEEP, cont))
    if mpp:
        chunks.append((b'VILL', 1, REQUIRED, mpp))
    for cid, plane in ((b'RSRC', resources), (b'RUMR', rumours)):
        if plane is not None:
            chunks.append((cid, 1, REQUIRED, bytes(plane)))
    if starts is not None:
        chunks.append((b'STRT', 1, REQUIRED, struct.pack('<H', len(starts)) + b''.join(
            struct.pack('<hh', *(s if s else (-1, -1))) for s in starts)))
    if villages is not None:
        chunks.append((b'VILL', 2, REQUIRED, struct.pack('<H', len(villages)) + b''.join(
            struct.pack('<BBHH', t, 1 if cap else 0, x, y) for t, x, y, cap in villages)))
    if improvements is not None and any(improvements):
        chunks.append((b'IMPR', 1, REQUIRED, bytes(improvements)))
    if units is not None or instead is not None:
        units, instead = units or [], instead or [0, 0, 0, 0]
        chunks.append((b'UNIT', 1, REQUIRED, bytes(instead) + struct.pack('<H', len(units)) + b''.join(
            struct.pack('<BBBBHH', n, t, s, 0, x, y) for n, t, s, x, y in units)))
    if year or nations is not None:
        nations = nations or [(0, 0, 0, 0)] * 4
        chunks.append((b'SCEN', 1, REQUIRED, struct.pack('<HH', year or 0, 0) + b''.join(
            struct.pack('<BBHiI', s, t, 0, g, f) for s, t, g, f in nations)))
    if writer is not None:
        chunks.append((b'INFO', 1, KEEP, ('writer=%s\nfeatures=\n' % writer).encode('ascii')))
    return write(b'OCMP', chunks)


def to_mp(mpx):
    """an .MPX as (the .MP the game reads, its villages' .MPP or None)"""
    _, _, chunks = read(mpx, b'OCMP')
    got, w, h = {}, None, None
    for c in chunks:
        if c.id == b'HEAD':
            if c.version != 1:
                raise Refused(E_NEWER)
            if w is not None or len(c.data) != 4:
                raise Unfit('HEAD')
            w, h = struct.unpack('<HH', c.data)
        elif c.id in (b'RSRC', b'RUMR', b'STRT', b'IMPR', b'UNIT', b'SCEN') or (c.id == b'VILL' and c.version == 2):
            if c.version not in (1, 2) or (c.id != b'VILL' and c.version != 1):
                raise Refused(E_NEWER)          # the layers: the new game's, not the .MP's
        elif c.id in (b'TERR', b'FEAT', b'CONT', b'VILL'):
            if w is None or c.id in got:
                raise Unfit('%s out of its place' % c.id.decode())
            if c.version != 1:
                raise Refused(E_NEWER)
            got[c.id] = c.data
        else:
            unknown(c)
    if w is None or b'TERR' not in got:
        raise Unfit('no map')
    n = w * h
    planes = [got.get(k, bytes(n)) for k in (b'TERR', b'FEAT', b'CONT')]
    if any(len(p) != n for p in planes) or w <= 0 or h <= 0 or w > 0x7fff or h > 0x7fff:
        raise Unfit('a plane of the wrong size')
    return struct.pack('<hhH', w, h, 4) + b''.join(planes), got.get(b'VILL')


def magic_of(data):
    return next((m for m in MAGICS if data[:4] == m), None)


def flags_text(flags):
    names = [n for b, n in ((REQUIRED, 'REQUIRED'), (KEEP, 'KEEP')) if flags & b]
    return ' '.join(names) or '-'


def main(argv):
    if len(argv) == 3 and argv[0] in ('to-sav', 'from-sav', 'to-mp', 'from-mp'):
        import os
        data = open(argv[1], 'rb').read()
        try:
            if argv[0] == 'to-mp':
                out, mpp = to_mp(data)
                if mpp is not None:
                    open(os.path.splitext(argv[2])[0] + '.MPP', 'wb').write(mpp)
            elif argv[0] == 'from-mp':
                beside = os.path.splitext(argv[1])[0] + '.MPP'
                out = from_mp(data, open(beside, 'rb').read() if os.path.exists(beside) else None)
            else:
                out = to_sav(data) if argv[0] == 'to-sav' else from_sav(data)
        except (Refused, Unfit) as e:
            print('%s: %s' % (argv[1], e))
            return 1
        open(argv[2], 'wb').write(out)
        return 0
    if len(argv) < 2 or argv[0] not in ('dump', 'check'):
        print(__doc__.strip().split('\n\n')[1])
        return 2
    bad = 0
    for path in argv[1:]:
        data = open(path, 'rb').read()
        magic = magic_of(data) or b'OCSV'
        try:
            major, minor, chunks = read(data, magic)
        except Refused as e:
            print('%s: refused: %s' % (path, e))
            bad += 1
            continue
        if argv[0] == 'check':
            print('%s: ok' % path)
            continue
        print('%s: %s, container %d.%d, %d bytes, %d chunks' % (path, MAGICS[magic], major, minor, len(data),
                                                              len(chunks)))
        for c in chunks:
            print('  %s  v%-3d %-13s %8d' % (c.id.decode('ascii', 'replace'), c.version, flags_text(c.flags),
                                           len(c.data)))
            if c.id == b'INFO':
                for line in c.data.decode('ascii', 'replace').splitlines():
                    print('        ' + line)
            elif c.id == b'RULE':
                try:
                    for number, value, flags, name in rules_of(c.data):
                        print('        #%d %s:%d%s' % (number, name, value, ' REQUIRED' if flags & RULE_REQUIRED else ''))
                except Unfit:
                    print('        (not a RULE record)')
    return 1 if bad else 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
