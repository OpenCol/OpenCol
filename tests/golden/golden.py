#!/usr/bin/env python3
"""The port's own state at every checkpoint of the lockstep corpus, as hashes anyone can check.

    build/venv/bin/python tests/golden/golden.py check --game DIR [--exe VICEROY.EXE] [NAME...]
    build/venv/bin/python tests/golden/golden.py write --game DIR [--exe VICEROY.EXE] [NAME...]
    build/venv/bin/python tests/golden/golden.py fetch-saves [--from ARCHIVE]
    build/venv/bin/python tests/golden/golden.py pack-saves [--out ARCHIVE]

The lockstep (tests/lockstep) proves the port plays exactly like the original by comparing it
with recordings of the original (build/oracle): 1.1 GB, made with DOSBox-X, holding the game's
memory, so they stay on the machine that made them. Since the port is identical to the original
at every checkpoint, the port's own state there is as good a reference: a hash of it, per
checkpoint, is a few bytes, says nothing of the game, and lives in the repository
(tests/golden/NAME.json, with what it takes to start the run: seed, arguments, key script).

`check` replays each recording on the port with nothing but the player's game, hashes the same
state at every checkpoint (the data segment outside tests/oracle/mask.txt and the stale stack
pointers, the map's planes, the far data segment, the screen at an input step, the count of
rand() calls) and every saved game the port writes, and names the first checkpoint that differs:
"your change altered recording ai_0x2b67 at checkpoint 412". The state is hashed in parts too
(the record tables, the rest of the data segment in 16 blocks named by their globals, each map
plane, the far data, the screen), so the check says which parts differ there: "colonies
5D46-8325 (g_colonies[48])", or "globals 917A-95B1 (g_event_seed .. g_region_attack)".

The original's saved games, which the recordings caught, are a player's files: published as a
release asset (`fetch-saves` puts them in build/golden-saves, checked against tests/golden/
saves.txt). With them, a saved game the port wrote otherwise is compared with the original's by
record and field (savediff.py): "colony 1 ('Isabella') .stock[GOODS_FOOD]: 9, the original 8";
and a state that differs names the original's next saved game, to load and look at. The
full lockstep, against the recordings, still says the most: the first byte that differs.

`write` makes the files. Run it only on a tree whose lockstep is green, so that a hash here is
always a state the original had: tools/gate.py --write-golden runs it after its lockstep, and
only when every recording was identical. A recording that loads a saved game (meta "load") copies that save from tests/scenarios/
(_DECLARE.SAV, a game on the eve of the declaration: a player's file, published with the tests).
`pack-saves` makes the reference saves' archive (build/) and its manifest from the recordings,
for the maintainer to upload.
"""
import concurrent.futures
import ctypes
import hashlib
import json
import os
import re
import shutil
import struct
import subprocess
import sys
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(os.path.dirname(HERE))
sys.path.insert(0, os.path.join(ROOT, 'tests', 'oracle'))
sys.path.insert(0, os.path.join(ROOT, 'tools'))
import oracle                           # noqa: E402
import ocf                              # noqa: E402

BUILD = os.path.join(ROOT, 'build', 'cmake')
LIB = os.environ.get('LOCKSTEP_LIB') or os.path.join(BUILD, 'libport.dylib' if sys.platform == 'darwin' else 'libport.so')
# every recording is the original's game: the port must not take a path only a raised limit
# needs (src/port/mem.h, classic_check); one that does stops the run, naming it
os.environ.setdefault('OPENCOL_CLASSIC_CHECK', '1')
os.environ.setdefault('OPENCOL_INDEX_CHECK', '1')     # the square index against the original's scan
os.environ.setdefault('OPENCOL_TABLE_CHECK', '1')     # the side tables follow the original's tables
os.environ.setdefault('OPENCOL_PROJECTION_TRAP', '1')  # nothing reads a moved table's projection by address
os.environ.setdefault('OPENCOL_DRAW_CHECK', '1')      # every pure draw changes nothing (docs/render-plan.md)
CHECKPOINT = ctypes.CFUNCTYPE(None, ctypes.c_int, ctypes.c_uint32)
JOBS = int(os.environ.get('OPENCOL_GATE_JOBS') or 4)     # recordings at once: under the gate, its slots
# what starts a run, from the recording's meta.json
START = ('seed', 'args', 'script', 'load', 'slot', 'declare', 'allai', 'screens')


def golden_path(name):
    return os.path.join(HERE, name + '.json')


def names_written():
    return sorted(f[:-5] for f in os.listdir(HERE) if f.endswith('.json'))


def corpus():
    """the gate's lockstep corpus: the recordings in build/oracle, less those made for tracing"""
    if not os.path.isdir(oracle.BUILD):
        return []
    out = []
    for n in sorted(os.listdir(oracle.BUILD)):
        m = os.path.join(oracle.BUILD, n, 'meta.json')
        if not os.path.exists(m) or not os.path.exists(os.path.join(oracle.BUILD, n, 'CKPT.BIN.gz')):
            continue
        meta = json.load(open(m))
        if meta.get('randlog') or meta.get('trace') or n.endswith(('_r', '_t')):
            continue
        out.append(n)
    return out


_MASKS = None


def masked_dgroup(read, ds):
    """the data segment as the hashes take it: the machine's state, not the game's, zeroed
    (tests/oracle/mask.txt), and a pointer left in a dead stack frame cleared"""
    global _MASKS
    if _MASKS is None:
        _MASKS = [(lo, hi) for lo, hi, _ in oracle.mask()], oracle.stale()
    masked, stale = _MASKS
    dg = bytearray(read(ds * 16, oracle.DG_SIZE))
    for lo, hi in masked:
        dg[lo:hi] = bytes(hi - lo)
    for p, far in stale:
        if oracle.both_in_stack(dg, dg, p, far, ds):
            dg[p:p + (4 if far else 2)] = b'\0' * (4 if far else 2)
    return dg


# A checkpoint's state is hashed whole (the checkpoint's hash, as it always was) and in parts, so
# that a check names what differs: the record tables, the rest of the data segment in blocks named
# by the globals they hold, each map plane, the far data segment and the screen. A file names its
# parts once ("parts"); each checkpoint's line has, after its hash, every part's hash, PART_DIGITS
# hex digits each, in the parts' order, as one word. Most parts change at most checkpoints (a
# nation's step moves its units, its colonies, the game record and the computer players' globals),
# so listing only the changed ones saves little; 4 digits a part keep the files at about four times
# their size without parts (8 would be seven times), and miss a part that differs once in 65536.
# A part's hash only names what differs: the checkpoint's own hash is the check.
PART_DIGITS = 4
TABLES = (('units', 'g_units'), ('colonies', 'g_colonies'), ('nations', 'g_nations'),
          ('tribes', 'g_tribes'), ('settlements', 'g_settlements'))
BLOCKS = 16
SPAN = re.compile(r' ([0-9A-F]{4})-([0-9A-F]{4})\b')


def dgroup_globals():
    """[(DS offset, name)] of the data segment's globals, by offset (src/include/dgroup.h, its
    DG_AT lines)"""
    text = open(os.path.join(ROOT, 'src', 'include', 'dgroup.h')).read()
    return sorted((int(o, 16), n) for n, o in re.findall(r'^DG_AT\((\w+), 0x([0-9a-fA-F]+)\);', text, re.M))


def table_spans():
    """[(part name, DS offset, end)] of the record tables: each global's offset and count in
    dgroup.h, its record's size in records.h (the original's tables, classic lengths)"""
    inc = os.path.join(ROOT, 'src', 'include')
    text = open(os.path.join(inc, 'dgroup.h')).read()
    sizes = {n: int(v, 0) for n, v in re.findall(r'static_assert\(sizeof\((\w+)\) == (0x[0-9a-fA-F]+|\d+)',
                                                 open(os.path.join(inc, 'records.h')).read())}
    out = []
    for part, g in TABLES:
        t, n, off = re.search(r'^\s+(\w+) %s\[(\d+)\];\s+/\* ([0-9a-f]{4})' % g, text, re.M).groups()
        lo = int(off, 16)
        out.append(('%s %04X-%04X (%s[%s])' % (part, lo, lo + int(n) * sizes[t] - 1, g, n), lo, lo + int(n) * sizes[t]))
    return out


def make_parts():
    """the names of a new file's parts: the tables, the rest of the data segment in BLOCKS blocks
    of about as many compared bytes each, cut where a global starts, the map planes, the far data
    segment, the screen"""
    tables = table_spans()
    skip = bytearray(oracle.DG_SIZE)                # what the blocks do not compare: masked, or a table's
    for lo, hi, _ in oracle.mask():
        skip[lo:hi] = b'\1' * (hi - lo)
    for _, lo, hi in tables:
        skip[lo:hi] = b'\1' * (hi - lo)
    glob = [(o, n) for o, n in dgroup_globals() if o < oracle.DG_SIZE]
    total = skip.count(0)
    cuts, seen = [0], 0
    starts = {o for o, _ in glob}
    for o in range(oracle.DG_SIZE):
        if o in starts and seen >= total * len(cuts) / BLOCKS and len(cuts) < BLOCKS:
            cuts.append(o)
        seen += not skip[o]
    cuts.append(oracle.DG_SIZE)

    def covering(o):                                # the global at or before o
        return max(((g, n) for g, n in glob if g <= o), default=(0, 'DS:0000'))[1]
    blocks = []
    for lo, hi in zip(cuts, cuts[1:]):
        inside = [n for g, n in glob if lo <= g < hi and not any(a <= g < b for _, a, b in tables)]
        first = inside[0] if inside else covering(lo)
        last = inside[-1] if inside else first
        blocks.append('globals %04X-%04X (%s .. %s)' % (lo, hi - 1, first, last))
    return [t[0] for t in tables] + blocks + ['map plane %d' % p for p in range(4)] + ['far data', 'screen']


def part_spans(parts):
    """what each part hashes: ('ds', [(lo, hi)...]) for the data segment's, a "globals" block less
    the tables inside it; ('plane', p); ('far',); ('screen',)"""
    tables = [tuple(int(x, 16) for x in SPAN.search(n).groups()) for n in parts
              if SPAN.search(n) and not n.startswith('globals')]
    out = []
    for n in parts:
        m = SPAN.search(n)
        if n.startswith('map plane'):
            out.append(('plane', int(n.split()[-1])))
        elif n == 'far data':
            out.append(('far',))
        elif n == 'screen':
            out.append(('screen',))
        elif m and n.startswith('globals'):
            lo, hi = int(m.group(1), 16), int(m.group(2), 16) + 1
            spans = [(lo, hi)]
            for a, b in tables:
                spans = [x for s0, s1 in spans for x in ((s0, min(s1, a)), (max(s0, b + 1), s1)) if x[0] < x[1]]
            out.append(('ds', spans))
        elif m:
            out.append(('ds', [(int(m.group(1), 16), int(m.group(2), 16) + 1)]))
        else:
            raise SystemExit('golden: a part named %r' % n)
    return out


def short(chunks, digits):
    h = hashlib.blake2b(digest_size=digits // 2)
    for c in chunks:
        h.update(c)
    return h.hexdigest()


def encode(checkpoints):
    """the file's lines: "kind ncall hash", then the parts' hashes as one word"""
    return ['%d %d %s' % c[:3] + (' ' + ''.join(c[3]) if c[3] is not None else '') for c in checkpoints]


def decode(lines, digits):
    """[(kind, ncall, hash, [the parts' hashes] or None)] of a file's lines"""
    out = []
    for line in lines:
        w = line.split()
        out.append((w[0], w[1], w[2], [w[3][i:i + digits] for i in range(0, len(w[3]), digits)]
                    if len(w) > 3 else None))
    return out


def hash_state(read, ds, kind, ncall, screens, spans, digits=PART_DIGITS):
    """a checkpoint's state as a golden file holds it, read from the port's memory (read(linear
    address, length), the data segment's paragraph ds): (kind, rand calls, hash, [the parts'
    hashes] or None, turn). The lockstep's --golden takes it at its own checkpoints."""
    dg = masked_dgroup(read, ds)
    h = hashlib.sha256(struct.pack('<BI', kind, ncall))
    h.update(dg)
    mb = struct.unpack_from('<H', dg, oracle.MAP_BYTES)[0]
    planes = []
    for p in range(4):
        off, seg = struct.unpack_from('<HH', dg, 0x15c + 4 * p)
        planes.append(read(seg * 16 + off, mb))
        h.update(planes[-1])
    lin = (ds - 0x1b5a + 0x1b22) * 16
    far = read(lin, oracle.FAR_SIZE)
    h.update(far)
    scr = b''
    if kind == 3 and screens:
        hh, w, off, seg = struct.unpack_from('<hhHH', dg, oracle.SCREEN_PORT)
        scr = read(seg * 16 + off, oracle.SCREEN_SIZE)
        h.update(scr)
    ph = None
    if spans:
        ph = [short([dg[a:b] for a, b in sp[1]] if sp[0] == 'ds' else [planes[sp[1]]] if sp[0] == 'plane'
                    else [far] if sp[0] == 'far' else [scr], digits) for sp in spans]
    turn = struct.unpack_from('<H', dg, oracle.G_GAME + 0x0e)[0]
    return (kind, ncall, h.hexdigest()[:16], ph, turn)


def saves_written(folder):
    """[(name, sha, bytes)] of the saved games in folder (the port's, projected to .SAV), by name"""
    written = []
    for f in sorted(os.listdir(folder)):
        b = open(os.path.join(folder, f), 'rb').read()
        written.append((f, hashlib.sha256(b).hexdigest()[:16], b))
    return written


def ending(lib, r, seen, limit):
    """how a replay ended, as a golden file says it ("end")"""
    end = 'stopped: %s' % lib.port_stall_reason().decode() if r == -1000 else 'ended: exit %d' % r
    if len(seen) >= limit:
        end = 'all %d checkpoints' % limit
    return end


def replay(start, exe, game, limit, parts=None, digits=PART_DIGITS):
    """run the port as the recording started the original, until `limit` checkpoints or its end:
    ([(kind, rand calls, hash, [the parts' hashes] or None, turn)], [(name, sha, bytes) of each
    saved game written], how it ended)"""
    if start.get('script'):
        os.environ.setdefault('OPENCOL_IDLE_STOP', '100000')   # as the lockstep: the script spent, stop
    lib = ctypes.CDLL(LIB)
    lib.port_load.argtypes = [ctypes.c_char_p, ctypes.c_uint16, ctypes.c_uint16]
    lib.port_configure.argtypes = [ctypes.c_int, ctypes.c_int32]
    lib.port_run.argtypes = [ctypes.c_char_p, ctypes.c_char_p, ctypes.c_int, ctypes.POINTER(ctypes.c_char_p)]
    lib.port_stall_reason.restype = ctypes.c_char_p
    if lib.port_load(exe.encode(), start['psp'], 0xa000) != 0:
        sys.exit('%s: cannot load' % exe)
    lib.port_configure(1, start['seed'] & 0x7fff)
    lib.port_scenario(int(bool(start.get('declare'))), int(bool(start.get('allai'))))
    keys = oracle.parse_script(start.get('script'))
    pairs = (ctypes.c_uint16 * (2 * len(keys) or 1))(*[v for pk in keys for v in pk])
    lib.port_keys(pairs, len(keys))
    lib.port_screens(int(bool(start.get('screens'))))
    mem = (ctypes.c_uint8 * 0x110000).in_dll(lib, 'g_mem')
    mem_at = ctypes.addressof(mem)

    def read(lin, n):                           # bytes, at C speed (a ctypes slice is a list of ints)
        return ctypes.string_at(mem_at + lin, n)
    ds = ctypes.c_uint16.in_dll(lib, 'g_ds')
    seen = []
    spans = part_spans(parts) if parts else None

    def checkpoint(kind, ncall):
        if len(seen) >= limit:
            lib.port_request_stop()
            return
        seen.append(hash_state(read, ds.value, kind, ncall, start.get('screens'), spans, digits))

    cb = CHECKPOINT(checkpoint)
    lib.port_set_checkpoint(cb)
    write = tempfile.mkdtemp(prefix='opencol-golden-')
    saves = tempfile.mkdtemp(prefix='opencol-golden-saves-')
    os.environ['PORT_SAVES'] = saves
    try:
        if start.get('load'):
            shutil.copy(os.path.join(ROOT, 'tests', 'scenarios', start['load']),
                        os.path.join(write, 'COLONY%02d.SAV' % start.get('slot', 0)))
        args = ['VICEROY.EXE'] + start['args'].split()
        argv = (ctypes.c_char_p * len(args))(*[a.encode() for a in args])
        r = lib.port_run(game.encode(), write.encode(), len(args), argv)
        ocf.project_saves(saves)                # the .SVX saves as the .SAV they project to: the hashes stay
        written = saves_written(saves)
    finally:
        shutil.rmtree(write, ignore_errors=True)
        shutil.rmtree(saves, ignore_errors=True)
    return seen, written, ending(lib, r, seen, limit)


def needs(start):
    """what a run needs that the repository cannot hold, missing, or None"""
    if start.get('load') and not os.path.exists(os.path.join(ROOT, 'tests', 'scenarios', start['load'])):
        return 'tests/scenarios/%s' % start['load']
    return None


def write_one(name, exe, game):
    rdir = os.path.join(oracle.BUILD, name)
    meta = json.load(open(os.path.join(rdir, 'meta.json')))
    recs = oracle.checkpoints(rdir)
    start = {k: meta.get(k) for k in START}
    start['psp'] = struct.unpack_from('<H', recs[0]['dgroup'], 0x27b2)[0]
    if needs(start):
        return 'skipped: needs %s' % needs(start)
    parts = make_parts()
    seen, written, end = replay(start, exe, game, len(recs), parts)
    out = dict(name=name, start=start, parts=parts, part_digits=PART_DIGITS, checkpoints=encode(seen),
               saves=[w[1] for w in written], end=end)
    with open(golden_path(name), 'w') as f:
        json.dump(out, f, indent=0)
        f.write('\n')
    return 'written: %d checkpoints, %d saved games' % (len(seen), len(written))


# ---------------------------------------------------------------------------- the reference saves

# Every saved game the original wrote while the recordings were made (build/oracle/NAME/saves):
# a player's files, not the game's, published as one archive, a release asset of the project
# (pack-saves makes it, fetch-saves downloads it). tests/golden/saves.txt is its manifest: the
# archive's sha256, then each file, by recording, with the first 16 digits of its sha256, the
# same as a golden file's "saves" list holds, so a saved game the port wrote differently is found
# among them by the hash the golden run had.
SAVES_TAG = 'test-saves-1'
SAVES_ASSET = 'opencol-test-saves-1.tar.xz'
SAVES_REPO = 'OpenCol/OpenCol'
SAVES_URL = 'https://github.com/%s/releases/download/%s/%s' % (SAVES_REPO, SAVES_TAG, SAVES_ASSET)
SAVES_DIR = os.path.join(ROOT, 'build', 'golden-saves')
MANIFEST = os.path.join(HERE, 'saves.txt')


def manifest():
    """(the archive's sha256 or None, {recording: [(file, sha)]}) of tests/golden/saves.txt"""
    if not os.path.exists(MANIFEST):
        return None, {}
    archive, files, rec = None, {}, None
    for line in open(MANIFEST):
        line = line.rstrip('\n')
        if not line or line.startswith('#'):
            continue
        w = line.split()
        if w[0] == 'archive':
            archive = w[2]
        elif line.startswith(' '):
            files[rec].append((w[0], w[1]))
        else:
            rec = w[0]
            files[rec] = []
    return archive, files


def reference_saves(name):
    """[(path, sha)] of the original's saved games for a recording: build/golden-saves (fetch-saves),
    else the recording's own saves/ when the recordings are here; [] without either"""
    for d in (os.path.join(SAVES_DIR, name), os.path.join(oracle.BUILD, name, 'saves')):
        if os.path.isdir(d):
            return [(os.path.join(d, f), hashlib.sha256(open(os.path.join(d, f), 'rb').read()).hexdigest()[:16])
                    for f in sorted(os.listdir(d)) if f.upper().endswith('.SAV')]
    return []


def shown(path):
    return os.path.relpath(path, ROOT) if path.startswith(ROOT) else path


def save_report(name, written, want):
    """lines on the first saved game the port wrote otherwise than the golden run: which, and,
    with the reference saves, how, by record and field (savediff.py)"""
    got = [w[1] for w in written]
    i = next((i for i, (a, b) in enumerate(zip(got, want)) if a != b), min(len(got), len(want)))
    if i >= len(got):
        return ['the port wrote %d saved games, the golden run %d' % (len(got), len(want))]
    fname, _, mine = written[i]
    year, season, turn = oracle.save_when(mine)
    lines = ['saved game %d of %d differs: %s, turn %d (%d%s)' % (i, len(want), fname.split('_', 1)[-1], turn, year,
                                                                 'b' if season else 'a')]
    if i >= len(want):
        return lines + ['  the golden run wrote no more']
    refs = reference_saves(name)
    ref = next((p for p, sha in refs if sha == want[i]), None)
    if not refs:
        return lines + ['  (the reference saves say how: golden.py fetch-saves)']
    if ref is None:
        return lines + ['  the original\'s is not among the reference saves (%s)' % want[i]]
    import savediff
    diff = savediff.diff(mine, open(ref, 'rb').read())
    return lines + ['  against the original\'s %s:' % shown(ref)] + ['    ' + x for x in diff]


def nearest_save(name, turn):
    """the original's first saved game of a turn at or after `turn`, as a line, or None"""
    best = None
    for p, _ in reference_saves(name):
        t = oracle.save_when(open(p, 'rb').read())[2]
        if t >= turn and (best is None or t < best[1]):
            best = (p, t)
    return best and 'the original\'s nearest saved game: %s (turn %d)' % (shown(best[0]), best[1])


def check_one(name, exe, game):
    g = json.load(open(golden_path(name)))
    if needs(g['start']):
        return None, 'skipped: needs %s' % needs(g['start'])
    seen, written, end = replay(g['start'], exe, game, len(g['checkpoints']), g.get('parts'),
                                g.get('part_digits', PART_DIGITS))
    return verdict(name, g, seen, written, end)


def verdict(name, g, seen, written, end):
    """(True, "identical ...") or (False, what differs, in lines) of a replay's hashes (seen),
    saved games (written) and end against the golden file g: check_one's, and the lockstep's
    with --golden, which hashes its own replay"""
    parts = g.get('parts')
    digits = g.get('part_digits', PART_DIGITS)
    want = decode(g['checkpoints'], digits)
    for i, (a, b) in enumerate(zip(seen, want)):
        if (str(a[0]), str(a[1]), a[2]) != b[:3]:
            what = 'kind %s against %s' % (a[0], b[0]) if str(a[0]) != b[0] else \
                '%s rand() calls against %s' % (a[1], b[1]) if str(a[1]) != b[1] else 'the state'
            lines = ['DIFFERS at checkpoint %d of %d (turn %d): %s' % (i, len(want), a[4], what)]
            if parts and b[3]:
                differ = [n for n, x, y in zip(parts, a[3], b[3]) if x != y]
                lines.append('  the parts that differ: %s' % ('; '.join(differ) if differ else 'none (the same state)'))
            hint = nearest_save(name, a[4])
            if hint:
                lines.append('  ' + hint)
            if [w[1] for w in written] != g['saves']:
                lines += ['  ' + x for x in save_report(name, written, g['saves'])]
            return False, '\n'.join(lines)
    if len(seen) != len(want):
        return False, 'DIFFERS: %d checkpoints, the golden run %d (%s)' % (len(seen), len(want), end)
    if [w[1] for w in written] != g['saves']:
        report = save_report(name, written, g['saves'])
        return False, '\n'.join(['DIFFERS in the saved games'] + ['  ' + x for x in report])
    return True, 'identical at all %d checkpoints, and %d saved games' % (len(want), len(written))


def pack_saves(out):
    """the reference saves of every recording with a golden file, from build/oracle, as one
    archive (out) and its manifest (tests/golden/saves.txt). The archive is the same bytes from the
    same files: sorted, no times, no owners."""
    import io
    import lzma
    import tarfile
    names = [n for n in names_written() if os.path.isdir(os.path.join(oracle.BUILD, n, 'saves'))]
    if not names:
        sys.exit('golden: pack-saves needs the recordings (build/oracle/NAME/saves)')
    lines, nfiles = [], 0
    os.makedirs(os.path.dirname(out), exist_ok=True)
    with lzma.open(out + '.part', 'wb', preset=9 | lzma.PRESET_EXTREME) as xz, \
            tarfile.open(fileobj=xz, mode='w', format=tarfile.USTAR_FORMAT) as tar:
        for n in names:
            lines.append(n)
            d = os.path.join(oracle.BUILD, n, 'saves')
            for f in sorted(os.listdir(d)):
                b = open(os.path.join(d, f), 'rb').read()
                info = tarfile.TarInfo('%s/%s' % (n, f))
                info.size, info.mode, info.mtime = len(b), 0o644, 0
                tar.addfile(info, io.BytesIO(b))
                lines.append('  %s %s' % (f, hashlib.sha256(b).hexdigest()[:16]))
                nfiles += 1
    os.replace(out + '.part', out)
    sha = hashlib.sha256(open(out, 'rb').read()).hexdigest()
    with open(MANIFEST, 'w') as f:
        f.write('# the reference saves: every saved game the original wrote while the recordings were made\n'
                '# (tests/golden/golden.py fetch-saves); a recording, then its files, each with the first 16\n'
                '# digits of its sha256\n')
        f.write('archive %s %s %d\n' % (SAVES_ASSET, sha, os.path.getsize(out)))
        f.write('\n'.join(lines) + '\n')
    return '%s: %d saved games of %d recordings, %d bytes; manifest %s' % (
        shown(out), nfiles, len(names), os.path.getsize(out), shown(MANIFEST))


def fetch_saves(local=None):
    """the reference saves into build/golden-saves: the release asset (gh, else https), or a local
    archive, checked against the manifest file by file"""
    import tarfile
    archive, files = manifest()
    if not files:
        sys.exit('golden: no manifest (tests/golden/saves.txt)')
    path = local or os.path.join(ROOT, 'build', SAVES_ASSET)
    if not local and (not os.path.exists(path) or hashlib.sha256(open(path, 'rb').read()).hexdigest() != archive):
        os.makedirs(os.path.dirname(path), exist_ok=True)
        gh = ['gh', 'release', 'download', SAVES_TAG, '-R', SAVES_REPO, '-p', SAVES_ASSET, '-D', os.path.dirname(path),
              '--clobber']
        if not shutil.which('gh') or subprocess.run(gh).returncode != 0:
            # no gh, or it failed (not logged in): the public download
            import urllib.error
            import urllib.request
            print('golden: downloading %s' % SAVES_URL, flush=True)
            try:
                with urllib.request.urlopen(SAVES_URL) as r, open(path + '.part', 'wb') as f:
                    shutil.copyfileobj(r, f)
            except (urllib.error.URLError, OSError) as e:
                sys.exit('golden: cannot download %s: %s' % (SAVES_URL, e))
            os.replace(path + '.part', path)
    if hashlib.sha256(open(path, 'rb').read()).hexdigest() != archive:
        sys.exit('golden: %s is not the archive the manifest names (sha256 %s)' % (shown(path), archive))
    want = {'%s/%s' % (n, f): sha for n, fs in files.items() for f, sha in fs}
    tmp = SAVES_DIR + '.part'
    shutil.rmtree(tmp, ignore_errors=True)
    for n in files:                     # a recording whose game was never saved has its folder too
        os.makedirs(os.path.join(tmp, n))
    with tarfile.open(path, 'r:xz') as tar:
        for m in tar:
            if not m.isfile() or m.name not in want:
                sys.exit('golden: %s holds %s, which the manifest does not name' % (shown(path), m.name))
            b = tar.extractfile(m).read()
            if hashlib.sha256(b).hexdigest()[:16] != want.pop(m.name):
                sys.exit('golden: %s in %s is not the manifest\'s' % (m.name, shown(path)))
            os.makedirs(os.path.join(tmp, os.path.dirname(m.name)), exist_ok=True)
            with open(os.path.join(tmp, m.name), 'wb') as f:
                f.write(b)
    if want:
        sys.exit('golden: %s lacks %d of the manifest\'s files (%s, ...)' % (shown(path), len(want), next(iter(want))))
    shutil.rmtree(SAVES_DIR, ignore_errors=True)
    os.replace(tmp, SAVES_DIR)
    return 'golden: %d saved games of %d recordings in %s' % (
        sum(len(v) for v in files.values()), len(files), shown(SAVES_DIR))


RESULT = 'golden| '                    # the lines a recording's own process reports, among the port's


def main(argv):
    import argparse
    p = argparse.ArgumentParser(description=__doc__.split('\n')[0])
    p.add_argument('mode', choices=('check', 'write', 'pack-saves', 'fetch-saves'))
    p.add_argument('names', nargs='*')
    p.add_argument('--game', default=os.environ.get('COLONIZE_DIR'))
    p.add_argument('--exe')
    p.add_argument('--out', default=os.path.join(ROOT, 'build', SAVES_ASSET), help='pack-saves: the archive')
    p.add_argument('--from', dest='local', metavar='ARCHIVE', help='fetch-saves: this archive, not the download')
    p.add_argument('--one', action='store_true', help=argparse.SUPPRESS)   # one recording, in this process
    a = p.parse_args(argv)
    if a.mode == 'pack-saves':
        print(pack_saves(os.path.abspath(a.out)))
        return 0
    if a.mode == 'fetch-saves':
        print(fetch_saves(a.local and os.path.abspath(a.local)))
        return 0
    if not a.game:
        sys.exit('golden.py: --game DIR (your copy of the game)')
    exe = a.exe or os.path.join(a.game, 'VICEROY.EXE')
    if a.one:
        if a.mode == 'write':
            print(RESULT + write_one(a.names[0], exe, a.game))
            return 0
        ok, msg = check_one(a.names[0], exe, a.game)
        print('\n'.join(RESULT + x for x in msg.split('\n')))
        return 0 if ok in (True, None) else 1
    names = a.names or (corpus() if a.mode == 'write' else names_written())
    if not names:
        print('golden: nothing to %s' % a.mode)
        return 1 if a.mode == 'check' else 0

    def one(n):                         # each recording in a process of its own: the port is one
        cmd = [sys.executable, os.path.abspath(__file__), a.mode, n, '--one', '--game', a.game, '--exe', exe]
        try:
            r = subprocess.run(cmd, capture_output=True, text=True, timeout=1800)
            out = [x[len(RESULT):] for x in r.stdout.split('\n') if x.startswith(RESULT)]
            return n, r.returncode, out or (r.stdout + r.stderr).strip().split('\n')[-1:]
        except subprocess.TimeoutExpired:
            return n, 124, ['no end after 1800s: it hangs']
    bad = []
    with concurrent.futures.ThreadPoolExecutor(JOBS) as ex:
        for n, rc, out in ex.map(one, names):
            # the verdict on the recording's line; what it found, indented, below it
            print('%-24s %s' % (n, out[0]) + ''.join('\n%-24s %s' % ('', x) for x in out[1:]), flush=True)
            if rc:
                bad.append(n)
    print('golden: ok' if not bad else 'golden: FAILED (%s)' % ', '.join(bad))
    return 1 if bad else 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
