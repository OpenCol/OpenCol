#!/usr/bin/env python3
"""The oracle: the original VICEROY.EXE, run deterministically under DOSBox-X and recorded.

    python3 tests/oracle/oracle.py run NAME --game DIR [options]   record a scenario -> build/oracle/NAME/
    python3 tests/oracle/oracle.py selftest --game DIR [--secs N]  the gate: two runs, identical
    python3 tests/oracle/oracle.py compare A B [--shift P]          two recordings, checkpoint by checkpoint
    python3 tests/oracle/oracle.py show NAME                        what a recording holds

`--game` (or COLONIZE_DIR) is the player's game directory. DOSBox-X mounts it read-only with
the run's own directory (build/oracle/NAME/drive) as an overlay on top: the patched VICEROY.EXE
and everything the game writes live there, and the player's files are never touched. The copy
of VICEROY.EXE is patched for determinism, every patch checked against its byte pattern first,
and only the SHA-256 dos-decomp rebuilds is accepted:
  * virtual time: the four tick functions count calls instead of timer interrupts, and the
    timer interrupt no longer touches the game's tick count, so every wait and timeout
    depends on the code path alone;
  * a pinned seed (--seed, default 0x1234): the game reseeds rand() from the BIOS clock at 24
    places; each reseed takes the seed instead;
  * zeroed frames: every C function's `enter` becomes a call to HOOKS.COM, which zeroes the
    frame (the original reads at least one local before setting it, plan_move's);
  * rand() ends in a call to HOOKS.COM, which counts it (and with --randlog logs it);
  * with -D (the default): the debug demo's wall-clock end is patched out.
HOOKS.COM (tests/oracle/hooks.asm) also writes a checkpoint at the start of every turn
(indian_turns) and every nation's step (new_turn_bookkeeping): the data segment, the four map
planes and the far data frame. It can also act once at the human's turn (buy_mercs):
--declare calls revolution() (a yes to the DECLARE question) and hands the human's nation to
the computer; --allai only hands it over.

The output, build/oracle/NAME/: CKPT.BIN.gz (the checkpoints), saves/ (every version of every
save the game wrote, in order), state.sav and screen.png (the end), meta.json, and with
--randlog rand.log. Recordings are derived from the game: they stay out of the repository.
"""
import argparse
import hashlib
import json
import os
import re
import shutil
import struct
import subprocess
import sys
import time
import zipfile

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
DECOMP = os.path.join(ROOT, 'decomp')
HERE = os.path.dirname(os.path.abspath(__file__))
BUILD = os.path.join(ROOT, 'build', 'oracle')
TARGET = json.load(open(os.path.join(DECOMP, 'link', 'target.json')))

COPYRIGHT = b'MS Run-Time Library - Copyright (c) 1990'
SCREEN_PORT = 0x2da8            # g_screen_port {int h, w; void far *bits}
DG_SIZE = 0xa8b0                # the data segment the checkpoints hold
FAR_SIZE = 0x380
MAP_BYTES = 0x0180              # g_map_bytes
def _keys():
    """the BIOS's key codes (INT 16h: scan code << 8 | ASCII) by name: `a`, `A`, `alt-a`, `ctrl-a`,
    `1`, `f1`, `shift-f1`, `alt-f1`, `enter`, `esc`, `up`, `pgdn`, ..."""
    k = {'esc': 0x011b, 'bksp': 0x0e08, 'tab': 0x0f09, 'enter': 0x1c0d, 'space': 0x3920,
         'home': 0x4700, 'up': 0x4800, 'pgup': 0x4900, 'left': 0x4b00, 'center': 0x4c00, 'right': 0x4d00,
         'end': 0x4f00, 'down': 0x5000, 'pgdn': 0x5100, 'ins': 0x5200, 'del': 0x5300,
         'minus': 0x0c2d, 'equals': 0x0d3d, 'comma': 0x332c, 'period': 0x342e, 'slash': 0x352f,
         'plus': 0x4e2b, 'kpminus': 0x4a2d}
    rows = {0x10: 'qwertyuiop', 0x1e: 'asdfghjkl', 0x2c: 'zxcvbnm'}
    for base, letters in rows.items():
        for i, c in enumerate(letters):
            sc = base + i
            k[c] = sc << 8 | ord(c)
            k[c.upper()] = sc << 8 | ord(c.upper())
            k['alt-' + c] = sc << 8
            k['ctrl-' + c] = sc << 8 | (ord(c) - 0x60)
    for i, c in enumerate('1234567890'):
        k[c] = (0x02 + i) << 8 | ord(c)
    for i in range(10):
        k['f%d' % (i + 1)] = (0x3b + i) << 8
        k['shift-f%d' % (i + 1)] = (0x54 + i) << 8
        k['ctrl-f%d' % (i + 1)] = (0x5e + i) << 8
        k['alt-f%d' % (i + 1)] = (0x68 + i) << 8
    return k


KEYS = _keys()
HOOKED = {'indian_turns': 0xf3, 'new_turn_bookkeeping': 0xf4, 'buy_mercs': 0xf5, 'human_turn': 0xf6}
F_RANDLOG, F_CKPT, F_DECLARE, F_ALLAI, F_TRACE, F_SCREENS = 1, 2, 4, 8, 16, 32
SCREEN_SIZE = 64000                     # a kind 3 checkpoint's screen bitmap


def tsv(name):
    lines = open(os.path.join(DECOMP, 'link', name)).read().rstrip('\n').split('\n')
    head = lines[0].split('\t')
    return [dict(zip(head, l.split('\t'))) for l in lines[1:]]


# ---------------------------------------------------------------------------- patches

def one(raw, pat, what):
    hits = [m.start() for m in re.finditer(pat, raw, re.S)]
    if len(hits) != 1:
        raise SystemExit('%s: the byte pattern is found %d times, not once: not the expected VICEROY.EXE?'
                         % (what, len(hits)))
    return hits[0]


def pin_seed(raw, seed):
    """random_seed_now's `and ah,7fh` after bios_ticks becomes `mov ax,seed`, and game_main's
    `g_seed_base = bios_ticks()` stores become `mov ax,seed; cwd; mov [g_seed_base],ax`."""
    s = struct.pack('<H', seed & 0x7fff)
    at = one(raw, rb'\x9a....\x80\xe4\x7f\x50\x9a....\x83\xc4\x02\xcb', 'random_seed_now')
    raw[at + 5:at + 8] = b'\xb8' + s
    # mov [8d80],ax; mov [8d82],dx  ->  mov ax,seed; cwd; mov [8d80],ax
    at = one(raw, re.escape(b'\xa3\x80\x8d\x89\x16\x82\x8d'), 'the g_seed_base store')
    raw[at:at + 7] = b'\xb8' + s + b'\x99\xa3\x80\x8d'
    return raw


def no_chain(raw):
    """The debug demo's `if (get_ticks() >= 0x3840)` end: both jumps to it become +0."""
    at = one(raw, re.escape(b'\x0b\xd2\x7f\x0e\x7c\x05\x3d\x40\x38\x73\x07'), 'the demo time test')
    raw[at + 3] = 0
    raw[at + 10] = 0
    return raw


def vtime(raw):
    """get_ticks, bios_ticks, fast_ticks and timer_ticks all add one to the game tick count
    (DS:0x92e8) and return it; the timer interrupt stops adding to it and stops calling the
    palette cycler."""
    old = bytes.fromhex('c41e7a26268b07268b5702cb' 'bb40008ec3bb6c00268b07268b5702cb'
                        'a138838b163a83cb' 'a1e8928b16ea92cb')
    new = bytes.fromhex('bbe892eb0a' '90909090909090' 'bbe892' '830701' '83570200' '8b07' '8b5702'
                        'cb' 'bbe892ebee' '909090' 'bbe892ebe6' '909090')
    at = one(raw, re.escape(old), 'the tick functions')
    raw[at:at + len(old)] = new
    old = bytes.fromhex('8306e89201' '8316ea9200' '833ef09200' '745d')
    at = one(raw, re.escape(old), 'the timer interrupt')
    raw[at:at + len(old)] = bytes.fromhex('90' * 10 + '833ef09200' 'eb5d')
    return raw


def rand_hook(raw):
    """rand()'s `and ah,7fh; retf` becomes `int 0f1h; retf; nop`."""
    at = one(raw, rb'\x05\xc3\x9e\x83\xd2\x26\xa3..\x89\x16..\x8b\xc2\x80\xe4\x7f\xcb', 'rand')
    raw[at + 15:at + 19] = b'\xcd\xf1\xcb\x90'
    return raw


def frames(raw, hooked=True, trace=None):
    """Every C function's `enter N,0` (N > 0) becomes `int 0f2h; dw N`, or the hook's own
    interrupt for the functions in HOOKED. Returns the number patched."""
    n = 0
    seen = set()
    for f in tsv('functions.tsv'):
        fo = int(f['file_offset'], 16)
        if raw[fo] != 0xc8 or raw[fo + 3] != 0 or raw[fo + 1:fo + 3] == b'\0\0':
            continue
        # c8 NN NN 00 -> cd XX NN NN: the frame size moves to the interrupt's operand
        hook = 0xf7 if f['name'] == trace else HOOKED.get(f['name'], 0xf2) if hooked else 0xf2
        raw[fo:fo + 4] = bytes([0xcd, hook]) + raw[fo + 1:fo + 3]
        seen.add(f['name'])
        n += 1
    missing = (set(HOOKED) - seen) if hooked else set()
    if missing:
        raise SystemExit('no `enter` to hook in %s' % ', '.join(sorted(missing)))
    return n


MOUSE = {'click': ((0, 0), (1, 0), (0, 0)), 'rclick': ((0, 0), (2, 0), (0, 0)), 'press': ((0, 0), (1, 0)),
         'move': ((0, 0),), 'drag': ((0, 0), (1, 0), (1, 1), (1, 1), (0, 1))}


def parse_script(script):
    """'down down enter@300 click@160,100' -> [(polls, key)]: a key name, and the polls to answer
    "no key" before it (default 200); or the mouse's steps: click@X,Y (the left button down
    there, then up), rclick@X,Y, press@X,Y (down, kept down), move@X,Y, drag@X1,Y1,X2,Y2, in the
    screen's pixels, and a last number N for the mouse reads before each step (20); mouse@X,Y,B,N
    is one step (buttons B) and 0xSSAA@N a key by its code, as opencol's recordings write
    them. A read that
    moves the mouse still returns where it was (mouse_read takes the position first), so the
    mouse moves in a step of its own before a button changes there. A step is
    two entries, (N, F000h | x in the driver's 640 units) and (buttons << 8 | y, E000h): while
    it is next there is no key, and the mouse reads take it once N of them have read the mouse
    as it was (hooks.asm)."""
    out = []
    for item in (script or '').split():
        name, _, polls = item.partition('@')
        if name == 'mouse':                 # one step: X,Y, the buttons, the reads before it
            v = [int(x) for x in polls.split(',')]
            out += [(v[3] if len(v) > 3 else 20, 0xf000 | 2 * v[0]), (v[2] << 8 | v[1], 0xe000)]
            continue
        if name.startswith('0x'):           # a raw key code (opencol's recordings)
            out.append((int(polls) if polls else 200, int(name, 16)))
            continue
        if name in MOUSE:
            v = [int(x) for x in polls.split(',')]
            pts = 4 if name == 'drag' else 2
            if len(v) not in (pts, pts + 1):
                raise SystemExit('%s: give %s[,N]' % (item, 'X1,Y1,X2,Y2' if name == 'drag' else 'X,Y'))
            reads = v[pts] if len(v) > pts else 20
            for b, k in MOUSE[name]:
                x, y = v[2 * k], v[2 * k + 1]
                out += [(reads, 0xf000 | 2 * x), (b << 8 | y, 0xe000)]
            continue
        out.append((int(polls) if polls else 200, KEYS[name] if name in KEYS else KEYS[name.lower()]))
    if len(out) > 4095:
        raise SystemExit('a key script holds at most 4095 entries')
    return out


def hooks_com(flags, t0=0, script=()):
    """HOOKS.COM, assembled from hooks.asm, its configuration filled in. Each call assembles its
    own file: runs in parallel would otherwise read each other's half-written one."""
    import tempfile
    os.makedirs(BUILD, exist_ok=True)
    fd, out = tempfile.mkstemp(prefix='HOOKS-', suffix='.COM', dir=BUILD)
    os.close(fd)
    # the script's table: 512 entries, the size every recording made before had, or more
    nkeys = 512 if len(script) < 512 else (len(script) + 1 + 255) // 256 * 256
    subprocess.run(['nasm', '-f', 'bin', '-DKEYS=%d' % nkeys, '-o', out, os.path.join(HERE, 'hooks.asm')], check=True)
    b = bytearray(open(out, 'rb').read())
    os.remove(out)
    at = b.find(b'OCFG')
    fo = {f['name']: int(f['file_offset'], 16) for f in tsv('functions.tsv')}
    struct.pack_into('<HIhH', b, at + 4, flags, t0, fo['revolution'] - fo['buy_mercs'], 0)
    keys = at + 4 + 10 + 16                 # after the flags, t0, the delta, the file name
    assert b[keys - 16:keys - 4] == b'C:\\CKPT.BIN\0'
    for i, (polls, key) in enumerate(script):
        struct.pack_into('<HH', b, keys + 4 * i, polls, key)
    return bytes(b)


# ---------------------------------------------------------------------------- running

def save_when(b):
    """(year, season, turn) from a save's header."""
    return struct.unpack_from('<HHH', b, 0x1a) if len(b) > 0x20 else (0, 0, 0)


def run(name, game, secs, seed=0x1234, demo=True, args='-C:N', keys='', load=None, slot=0,
        declare=False, allai=False, randlog=False, t0=0, loadfix=0, cycles='max', _rand=True, _hooks=True,
        opening=True, script=None, trace=None):
    exe = os.path.join(game, 'VICEROY.EXE')
    raw = bytearray(open(exe, 'rb').read())
    if hashlib.sha256(raw).hexdigest() != TARGET['exe']['sha256']:
        raise SystemExit('%s is not the VICEROY.EXE dos-decomp rebuilds (sha256 %s)'
                         % (exe, TARGET['exe']['sha256']))
    out = os.path.join(BUILD, name)
    shutil.rmtree(out, ignore_errors=True)
    drive = os.path.join(out, 'drive')
    gname = os.path.basename(os.path.abspath(game).rstrip(os.sep)).upper()
    gdir = os.path.join(drive, gname)
    os.makedirs(gdir)
    if seed is not None:
        pin_seed(raw, seed)
    if demo:
        no_chain(raw)
        args = ('-D ' + args).strip()
    vtime(raw)
    if _rand:
        rand_hook(raw)
    nframes = frames(raw, _hooks, trace)
    if len(raw) != os.path.getsize(exe):
        raise SystemExit('a patch changed the EXE\'s length')
    open(os.path.join(gdir, 'VICEROY.EXE'), 'wb').write(raw)
    flags = F_CKPT | (F_RANDLOG if randlog else 0) | (F_DECLARE if declare else 0) | (F_ALLAI if allai else 0) | \
        (F_TRACE if trace else 0) | (F_SCREENS if script else 0)
    open(os.path.join(drive, 'HOOKS.COM'), 'wb').write(hooks_com(flags, t0, parse_script(script)))
    if load:
        shutil.copy(load, os.path.join(gdir, 'COLONY%02d.SAV' % slot))
    shipped_saves = {f for f in os.listdir(game) if f.upper().endswith('.SAV')}
    state, log = os.path.join(out, 'state.sav'), os.path.join(out, 'rand.log')
    conf = os.path.join(out, 'dosbox.conf')
    open(conf, 'w').write(
        '[dosbox]\nmemsize=16\nautosave=%d\nsavefile=%s\ncompresssaveparts=true\n%s'
        '[cpu]\ncore=auto\ncycles=%s\n[autoexec]\nMOUNT C "%s"\nMOUNT C "%s" -t overlay\nC:\n'
        'C:\\HOOKS.COM\nCD %s\n%s%s\nEXIT\n'
        % (max(secs - 4, 1), state,
           ('bochs debug port e9=true\n[log]\nlogfile=%s\n' % log) if randlog or trace else '',
           cycles, os.path.dirname(os.path.abspath(game).rstrip(os.sep)), drive, gname,
           ('AUTOTYPE %s\n' % keys) if keys else '',
           # -D starts the game itself; a player's start goes through the intro, as
           # COLONIZE.BAT does (OPENING.EXE -g), which then starts VICEROY.EXE by name
           ('LOADFIX -%d ' % loadfix if loadfix else '') + (('VICEROY.EXE ' if demo or not opening
                                                              else 'OPENING.EXE -g ') + args).strip()
           + ' > RUNOUT.TXT'))
    proc = subprocess.Popen(['dosbox-x', '-silent'] + ([] if randlog or trace else ['-nolog']) +
                            ['-time-limit', str(secs), '-conf', conf],
                            stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    # every version of every save the game writes: one that has stood unchanged for a second
    seen, pending, versions, t_start = {}, {}, [], time.time()
    while proc.poll() is None and time.time() - t_start < secs + 30:
        time.sleep(0.25)
        for f in os.listdir(gdir):
            if not f.upper().endswith('.SAV') or (f in shipped_saves and not load):
                continue
            try:
                st = os.stat(os.path.join(gdir, f))
            except FileNotFoundError:
                continue
            k = (st.st_mtime_ns, st.st_size)
            if seen.get(f) == k:
                continue
            if pending.get(f, (None,))[0] != k:
                pending[f] = (k, time.time())
            elif time.time() - pending[f][1] >= 1.0:
                seen[f] = k
                versions.append((f.upper(), open(os.path.join(gdir, f), 'rb').read()))
    if proc.poll() is None:
        proc.kill()
    sd = os.path.join(out, 'saves')
    os.makedirs(sd)
    for i, (f, b) in enumerate(versions):
        y, sea, turn = save_when(b)
        open(os.path.join(sd, '%03d_%s_%d_%d_t%d.SAV' % (i, f[:-4], y, sea, turn)), 'wb').write(b)
    ck = os.path.join(drive, 'CKPT.BIN')
    if os.path.exists(ck):                  # about 60 KB a checkpoint; gzip keeps a tenth
        import gzip
        with open(ck, 'rb') as fi, gzip.open(os.path.join(out, 'CKPT.BIN.gz'), 'wb', compresslevel=6) as fo:
            shutil.copyfileobj(fi, fo)
        os.remove(ck)
    printed = open(os.path.join(gdir, 'RUNOUT.TXT'), errors='replace').read().strip() \
        if os.path.exists(os.path.join(gdir, 'RUNOUT.TXT')) else ''
    meta = dict(name=name, secs=secs, seed=seed, args=args, keys=keys, script=script,
                load=os.path.basename(load) if load else None,
                slot=slot, declare=declare, allai=allai, loadfix=loadfix, frames_zeroed=nframes,
                screens=bool(script), checkpoints=len(checkpoints(out)), saves=len(versions),
                printed=printed[-500:])
    json.dump(meta, open(os.path.join(out, 'meta.json'), 'w'), indent=1)
    if os.path.exists(state):
        try:
            pix, pal, size = screen(state)
            png(pix, pal, size, os.path.join(out, 'screen.png'))
        except SystemExit as e:
            meta['screen'] = str(e)
    return meta


# ---------------------------------------------------------------------------- reading

def checkpoints(out):
    """[dict(kind, ncall, dgroup, planes, far, screen)] from a recording's CKPT.BIN: kinds 1 (a
    turn), 2 (a nation's step) and 3 (an input step of a key script, with the screen)."""
    import gzip
    p = os.path.join(out, 'CKPT.BIN.gz')
    if not os.path.exists(p):
        return []
    b = gzip.open(p, 'rb').read()
    recs, i = [], 0
    while i + 10 <= len(b):
        if b[i:i + 4] != b'CKPT':
            raise SystemExit('%s: no checkpoint at byte %d' % (p, i))
        kind, ncall = struct.unpack_from('<HI', b, i + 4)
        i += 10
        dg = b[i:i + DG_SIZE]
        i += DG_SIZE
        mb = struct.unpack_from('<H', dg, MAP_BYTES)[0]
        planes = [b[i + k * mb:i + (k + 1) * mb] for k in range(4)]
        i += 4 * mb
        far = b[i:i + FAR_SIZE]
        i += FAR_SIZE
        screen = None
        if kind == 3:                   # an input step: the screen too
            screen = b[i:i + SCREEN_SIZE]
            i += SCREEN_SIZE
        recs.append(dict(kind=kind, ncall=ncall, dgroup=dg, planes=planes, far=far, screen=screen))
    return recs


def names():
    """[(DS offset, name)] of the data segment's names, by offset (link/symbols.tsv)."""
    out = []
    for s in tsv('symbols.tsv'):
        if re.fullmatch(r'[0-9a-f]{4}', s['address']):
            out.append((int(s['address'], 16), s['name'].lstrip('_')))
    return sorted(out)


def name_of(off, table):
    best = None
    for o, n in table:
        if o > off:
            break
        best = (o, n)
    return '%s+0x%x' % (best[1], off - best[0]) if best else 'DS:%04x' % off


G_GAME = 0x5380                 # g_game: year at +0x0a, season +0x0c, turn +0x0e (as in a save's header)
G_TURN_NATION = 0x5394


def when(rec):
    """(turn, year, season, nation) of a checkpoint, from its data segment."""
    year, season, turn = struct.unpack_from('<HHH', rec['dgroup'], G_GAME + 0x0a)
    return turn, year, season, struct.unpack_from('<h', rec['dgroup'], G_TURN_NATION)[0]


def mask():
    """The DS ranges a comparison skips (tests/oracle/mask.txt): [(start, end, reason)]."""
    out = []
    for line in open(os.path.join(HERE, 'mask.txt')):
        line = line.split('#')[0].strip()
        if line:
            lo, hi, why = line.split(None, 2)
            out.append((int(lo, 16), int(hi, 16), why))
    return out


STACK = (0xa8b0, 0xe946)                # the original's stack: SS = DS, SP from E946 down


def stale():
    """The pointers that may point into a returned stack frame (tests/oracle/stale.txt): [(DS
    offset, far?)]."""
    out = []
    for line in open(os.path.join(HERE, 'stale.txt')):
        line = line.split('#')[0].strip()
        if line:
            off, kind = line.split()[:2]
            out.append((int(off, 16), kind == 'far'))
    return out


def both_in_stack(a, b, o, far, ds):
    """do the pointers at DS:o in the two data segments (both at segment ds) point into the
    stack?"""
    for x in (a, b):
        off, seg = struct.unpack_from('<HH', x, o) if far else (struct.unpack_from('<H', x, o)[0], ds)
        rel = seg * 16 + off - ds * 16
        if not STACK[0] <= rel < STACK[1]:
            return False
    return True


def compare(a, b):
    """The first difference between two recordings' checkpoints, or None, and what was set
    aside. The masked ranges are skipped (mask.txt). A far pointer's segment differs between
    two runs loaded at different addresses by the load shift, which is learned from the first
    checkpoint (the commonest difference there); a word that differs by exactly that is not a
    difference."""
    ra, rb = checkpoints(a), checkpoints(b)
    table = names()
    skip = bytearray(DG_SIZE)
    for lo, hi, _ in mask():
        skip[lo:hi] = b'\1' * (hi - lo)

    def words(x, y):
        for o in range(0, DG_SIZE, 2):
            if not skip[o] and x[o:o + 2] != y[o:o + 2]:
                yield o, struct.unpack_from('<H', x, o)[0], struct.unpack_from('<H', y, o)[0]
    shift, pointers = None, set()
    if ra and rb:
        import collections
        c = collections.Counter((q - p) & 0xffff for _, p, q in words(ra[0]['dgroup'], rb[0]['dgroup']))
        shift = c.most_common(1)[0][0] if c else None
    for k, (x, y) in enumerate(zip(ra, rb)):
        t = '%d (kind %d, turn %d %d%s, nation %d)' % ((k, x['kind']) + tuple(when(x)[:2])
                                                     + ('b' if when(x)[2] else 'a', when(x)[3]))
        if x['ncall'] != y['ncall']:
            return 'checkpoint %s: %d rand() calls against %d' % (t, x['ncall'], y['ncall']), shift, pointers
        dead = set()
        for p, far in stale():
            dsx, dsy = (struct.unpack_from('<H', r, 0x27b2)[0] + 0x10 + 0x1b5a for r in (x['dgroup'], y['dgroup']))
            if both_in_stack(x['dgroup'], x['dgroup'], p, far, dsx) and both_in_stack(y['dgroup'], y['dgroup'], p, far, dsy):
                dead |= {p, p + 2} if far else {p}
        for o, p, q in words(x['dgroup'], y['dgroup']):
            if o in dead:
                continue
            if shift is not None and (q - p) & 0xffff == shift:
                pointers.add(o)
                continue
            return 'checkpoint %s: DS:%04x %s: %04x against %04x' % (t, o, name_of(o, table), p, q), shift, pointers
        for p in range(4):
            if x['planes'][p] != y['planes'][p]:
                j = next(j for j in range(len(x['planes'][p])) if x['planes'][p][j] != y['planes'][p][j])
                return 'checkpoint %s: map plane %d, byte %d' % (t, p, j), shift, pointers
        if x['far'] != y['far']:
            j = next(j for j in range(FAR_SIZE) if x['far'][j] != y['far'][j])
            return 'checkpoint %s: far data +0x%x' % (t, j), shift, pointers
    if len(ra) != len(rb):
        return ('the recordings agree for %d checkpoints, then one has %d and the other %d'
                % (min(len(ra), len(rb)), len(ra), len(rb))), shift, pointers
    return None, shift, pointers


# ---------------------------------------------------------------------------- the screen

def screen(state):
    """(pixels, palette, (w, h)) of the game's screen port, from a DOSBox-X state."""
    z = zipfile.ZipFile(state)
    mem, vga = z.read('Memory'), z.read('Vga')
    # the guest's RAM follows a header whose size depends on DOSBox-X's version: the one that
    # puts the data segment's copyright at DS:0008, its _psp (DS:27B2) at a PSP (CD 20), and
    # the screen port at 320 x 200. A wrong size off by whole paragraphs still finds the data
    # segment, so the PSP decides.
    k = mem.find(COPYRIGHT)
    while k >= 0:
        for hdr in range((k - 8) % 16, 0x400, 16):
            ds = (k - 8 - hdr) // 16
            a = hdr + ds * 16 + SCREEN_PORT
            h, w, off, seg = struct.unpack('<hhHH', mem[a:a + 8])
            psp = struct.unpack_from('<H', mem, hdr + ds * 16 + 0x27b2)[0]
            if (w, h) == (320, 200) and mem[hdr + psp * 16:hdr + psp * 16 + 2] == b'\xcd\x20':
                break
        else:
            k = mem.find(COPYRIGHT, k + 1)
            continue
        break
    else:
        raise SystemExit('the game is not in memory')
    pal = bytes(768)
    i = vga.find(bytes(range(16)))
    while i >= 0:
        n = 0
        while i + n < len(vga) and n < 16 + 768 and vga[i + n] <= 63:
            n += 1
        if n >= 16 + 768:
            pal = vga[i + 16:i + 16 + 768]
            break
        i = vga.find(bytes(range(16)), i + 1)
    a = hdr + seg * 16 + off
    return mem[a:a + w * h], pal, (w, h)


def png(pixels, pal, size, out):
    import zlib
    w, h = size
    rgb = bytearray()
    for y in range(h):
        rgb.append(0)
        for x in range(w):
            c = pixels[y * w + x] * 3
            rgb += bytes(min(255, v * 4) for v in pal[c:c + 3])

    def chunk(t, d):
        return struct.pack('>I', len(d)) + t + d + struct.pack('>I', zlib.crc32(t + d) & 0xffffffff)
    open(out, 'wb').write(b'\x89PNG\r\n\x1a\n' + chunk(b'IHDR', struct.pack('>IIBBBBB', w, h, 8, 2, 0, 0, 0))
                          + chunk(b'IDAT', zlib.compress(bytes(rgb), 9)) + chunk(b'IEND', b''))


# ---------------------------------------------------------------------------- the command

def main(argv):
    ap = argparse.ArgumentParser(description=__doc__.split('\n')[0])
    sub = ap.add_subparsers(dest='cmd', required=True)
    r = sub.add_parser('run')
    r.add_argument('name')
    st = sub.add_parser('selftest')
    for p in (r, st):
        p.add_argument('--game', default=os.environ.get('COLONIZE_DIR'))
        p.add_argument('--secs', type=int, default=120)
        p.add_argument('--seed', type=lambda s: int(s, 0), default=0x1234)
    r.add_argument('--no-demo', action='store_true', help='without -D: start as a player would')
    r.add_argument('--args', default='-C:N', help='the game\'s command line (default -C:N, sound off)')
    r.add_argument('--keys', default='', help='DOSBox-X AUTOTYPE arguments, e.g. "-w 20 -p 2 esc enter" '
                                              '(by the wall clock: not deterministic)')
    r.add_argument('--script', help='keys fed by HOOKS.COM, deterministically: "down down enter@300" '
                                    '(the polls before each key, default 200)')
    r.add_argument('--direct', action='store_true', help='without -D, start VICEROY.EXE itself, '
                                                       'not through the intro (OPENING.EXE -g)')
    r.add_argument('--load', help='a saved game, copied in as COLONYnn.SAV (--slot) to be loaded')
    r.add_argument('--slot', type=int, default=0)
    r.add_argument('--declare', action='store_true', help='at the human\'s turn: revolution(), then all AI')
    r.add_argument('--allai', action='store_true', help='at the human\'s turn: hand every nation to the AI')
    r.add_argument('--randlog', action='store_true')
    r.add_argument('--trace', help='log a function\'s first six argument words at each call (rand.log, "A" lines)')
    r.add_argument('--t0', type=lambda s: int(s, 0), default=0, help='log rand() from this tick')
    r.add_argument('--loadfix', type=int, default=0, help='load the game this many KB higher')
    c = sub.add_parser('compare')
    c.add_argument('a')
    c.add_argument('b')
    sh = sub.add_parser('show')
    sh.add_argument('name')
    a = ap.parse_args(argv)
    if a.cmd in ('run', 'selftest') and not a.game:
        raise SystemExit('--game DIR (or COLONIZE_DIR): the directory holding VICEROY.EXE')
    if a.cmd == 'run':
        meta = run(a.name, a.game, a.secs, a.seed, not a.no_demo, a.args, a.keys, a.load, a.slot,
                   a.declare, a.allai, a.randlog, a.t0, a.loadfix, opening=not a.direct, script=a.script,
                     trace=a.trace)
        print(json.dumps(meta, indent=1))
        return 0
    if a.cmd == 'selftest':
        import concurrent.futures
        with concurrent.futures.ThreadPoolExecutor(2) as ex:
            fa = ex.submit(run, 'selftest_a', a.game, a.secs, a.seed)
            fb = ex.submit(run, 'selftest_b', a.game, a.secs, a.seed, loadfix=64)
            ma, mb = fa.result(), fb.result()
        n = min(ma['checkpoints'], mb['checkpoints'])
        d, shift, ptrs = compare(os.path.join(BUILD, 'selftest_a'), os.path.join(BUILD, 'selftest_b'))
        if d and d.startswith('the recordings agree'):
            d = None                         # one run got further in the time: not a difference
        print('selftest: %d and %d checkpoints, %s; %d far pointers moved with the load (+%04x)' % (
            ma['checkpoints'], mb['checkpoints'], 'identical over %d' % n if not d else 'FAILED: ' + d,
            len(ptrs), shift or 0))
        return 0 if not d and n > 0 else 1
    if a.cmd == 'compare':
        d, shift, ptrs = compare(os.path.join(BUILD, a.a) if not os.path.isdir(a.a) else a.a,
                                 os.path.join(BUILD, a.b) if not os.path.isdir(a.b) else a.b)
        print(d or 'identical (%d far pointers moved with the load)' % len(ptrs))
        return 1 if d else 0
    out = os.path.join(BUILD, a.name)
    meta = json.load(open(os.path.join(out, 'meta.json')))
    recs = checkpoints(out)
    print(json.dumps(meta, indent=1))
    for rc in recs[:5] + recs[-3:] if len(recs) > 8 else recs:
        turn, year, season, nation = when(rc)
        print('kind %d  turn %3d  %d %s  nation %d  rand calls %d' % (
            rc['kind'], turn, year, 'autumn' if season else 'spring', nation, rc['ncall']))
    return 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
