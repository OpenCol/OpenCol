#!/usr/bin/env python3
"""The end-to-end lockstep: the port plays a recorded scenario, and its state is compared with
the original's at every checkpoint.

    python3 tests/lockstep/lockstep.py selftest_a --exe PATH/VICEROY.EXE --game DIR

The recording (build/oracle/NAME, tests/oracle/oracle.py) says how the original was started: its
arguments, seed and key script. The port starts the same way, from the player's VICEROY.EXE
loaded at the same PSP, with the same clock (each tick read is one tick) and seed, and calls
back at the same places (indian_turns and new_turn_bookkeeping entries). Each checkpoint is
compared with the recording's: the rand() call count, the data segment outside the masked ranges
(tests/oracle/mask.txt), the map planes, the far data segment (the route table, the coarse
grids), and at a scripted session's input steps (kind 3) the screen. Every saved game the
oracle caught must be one the port wrote, byte for byte. The run stops at the first difference and names it.

With --wide WxH the port shows the map on a WxH screen (docs/resolution-plan.md), and the run
proves that changes no rule: what only says where the map is shown is skipped
(tests/oracle/mask_wide.txt, and in the saves each nation's view, the zoom and the centre), and
the screen is compared only where it is the original's 320 x 200 (the pages).

With --golden the same replay is also the golden check of the recording (tests/golden/golden.py):
at every checkpoint the port's state is hashed as golden.py hashes it, and the hashes, the saved
games and the end are compared with tests/golden/NAME.json by golden.py's own verdict, printed
in lines "golden| ...", before the lockstep's own line. The gate checks the golden files so,
without a second replay. Then a difference does not stop the run: the golden check names its
own first difference and the saved games of the whole run, as golden.py check does. When the
golden run did not start as the recording (its start, its length) the line is "golden| apart:
why", and golden.py's own check is the one to run.
"""
import ctypes
import json
import os
import shutil
import struct
import sys
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(os.path.dirname(HERE))
sys.path.insert(0, os.path.join(ROOT, 'tests', 'oracle'))
sys.path.insert(0, os.path.join(ROOT, 'tests', 'unit'))
sys.path.insert(0, os.path.join(ROOT, 'tools'))
sys.path.insert(0, os.path.join(ROOT, 'tests', 'golden'))
import oracle                       # noqa: E402
import ocf                          # noqa: E402
import golden as golden_check       # noqa: E402

BUILD = os.path.join(ROOT, 'build', 'cmake')
LIB = os.environ.get('LOCKSTEP_LIB') or os.path.join(BUILD, 'libport.dylib' if sys.platform == 'darwin' else 'libport.so')
# every recording is the original's game: the port must not take a path only a raised limit
# needs (src/port/mem.h, classic_check); one that does stops the run, naming it
os.environ.setdefault('OPENCOL_CLASSIC_CHECK', '1')
os.environ.setdefault('OPENCOL_INDEX_CHECK', '1')     # the square index against the original's scan
os.environ.setdefault('OPENCOL_TABLE_CHECK', '1')     # the side tables follow the original's tables
os.environ.setdefault('OPENCOL_PROJECTION_TRAP', '1')  # nothing reads a moved table's projection by address
os.environ.setdefault('OPENCOL_DRAW_CHECK', '1')      # every pure draw changes nothing (docs/render-plan.md)
SHOW = 60
CHECKPOINT = ctypes.CFUNCTYPE(None, ctypes.c_int, ctypes.c_uint32)


def build():
    import subprocess
    subprocess.run(['cmake', '-S', ROOT, '-B', BUILD, '-DCMAKE_BUILD_TYPE=RelWithDebInfo'], check=True,
                   stdout=subprocess.DEVNULL)
    subprocess.run(['cmake', '--build', BUILD, '--target', 'port', '-j', '4'], check=True, stdout=subprocess.DEVNULL)


def wide_mask():
    """tests/oracle/mask_wide.txt: what the wide view changes, (lo, hi, why)"""
    out = []
    for line in open(os.path.join(ROOT, 'tests', 'oracle', 'mask_wide.txt')):
        if line.strip() and not line.startswith('#'):
            lo, hi, why = line.split(None, 2)
            out.append((int(lo, 16), int(hi, 16), why.strip()))
    return out


def merged_golden(name, meta, psp, recs, limit, extra_args, wide, switch):
    """what the golden check of this replay needs ({g, spans, digits, screens, seen}), or why it
    cannot be this replay's (a string): the golden run started as the recording, as long"""
    path = golden_check.golden_path(name)
    if not os.path.exists(path):
        return 'no %s' % os.path.relpath(path, ROOT)
    g = json.load(open(path))
    start = {k: meta.get(k) for k in golden_check.START}
    start['psp'] = psp
    if g['start'] != start:
        return 'the golden run did not start as the recording'
    if golden_check.needs(start):
        return 'it needs %s' % golden_check.needs(start)
    if extra_args is not None or wide or switch or limit < len(recs):
        return 'this replay is not the golden run (--args, --wide, --wide-switch or --limit)'
    if len(g['checkpoints']) > len(recs):
        return 'the golden run has %d checkpoints, the recording %d' % (len(g['checkpoints']), len(recs))
    parts = g.get('parts')
    return dict(g=g, spans=golden_check.part_spans(parts) if parts else None, limit=len(g['checkpoints']),
                digits=g.get('part_digits', golden_check.PART_DIGITS), screens=start.get('screens'), seen=[],
                saves=None)


def run(name, exe, game, limit=None, verbose=False, extra_args=None, wide=None, switch=None, golden=False):
    rdir = os.path.join(oracle.BUILD, name)
    meta = json.load(open(os.path.join(rdir, 'meta.json')))
    recs = oracle.checkpoints(rdir)
    if not recs:
        sys.exit('%s has no checkpoints' % rdir)
    psp = struct.unpack_from('<H', recs[0]['dgroup'], 0x27b2)[0]
    if meta.get('script'):
        os.environ.setdefault('OPENCOL_IDLE_STOP', '100000')   # the script spent, the game waits for ever: stop
    lib = ctypes.CDLL(LIB)
    lib.port_load.argtypes = [ctypes.c_char_p, ctypes.c_uint16, ctypes.c_uint16]
    lib.port_configure.argtypes = [ctypes.c_int, ctypes.c_int32]
    lib.port_run.argtypes = [ctypes.c_char_p, ctypes.c_char_p, ctypes.c_int, ctypes.POINTER(ctypes.c_char_p)]
    lib.port_stall_reason.restype = ctypes.c_char_p
    if lib.port_load(exe.encode(), psp, 0xa000) != 0:
        sys.exit('%s: cannot load' % exe)
    lib.port_configure(1, meta['seed'] & 0x7fff)
    lib.port_scenario(int(bool(meta.get('declare'))), int(bool(meta.get('allai'))))
    keys = oracle.parse_script(meta.get('script'))
    pairs = (ctypes.c_uint16 * (2 * len(keys) or 1))(*[v for pk in keys for v in pk])
    lib.port_keys(pairs, len(keys))
    lib.port_screens(int(bool(meta.get('screens'))))   # kind 3: each input step, with the screen
    if wide:                                    # docs/resolution-plan.md: the map on a larger screen
        lib.port_wide(wide[0], wide[1])
    mem = (ctypes.c_uint8 * 0x110000).in_dll(lib, 'g_mem')
    mem_at = ctypes.addressof(mem)

    def read(lin, n):                           # bytes, at C speed (a ctypes slice is a list of ints)
        return ctypes.string_at(mem_at + lin, n)
    ds = ctypes.c_uint16.in_dll(lib, 'g_ds')

    skip = bytearray(oracle.DG_SIZE)
    for lo, hi, _ in oracle.mask() + (wide_mask() if wide else []):
        skip[lo:hi] = b'\1' * (hi - lo)
    # the words compared, as one number: a word at an even offset counts unless its first byte is masked
    keep = int.from_bytes(bytes(b for o in range(0, oracle.DG_SIZE, 2)
                                for b in ((0, 0) if skip[o] else (0xff, 0xff)))[:oracle.DG_SIZE], 'little')
    stale = oracle.stale()
    table = oracle.names()
    state = {'k': 0, 'verdict': None, 'done': None}
    limit = limit or len(recs)
    gold = merged_golden(name, meta, psp, recs, limit, extra_args, wide, switch) if golden else None
    if isinstance(gold, str):
        print('golden| apart: %s' % gold)
        gold = None

    def checkpoint(kind, ncall):
        k = state['k']
        state['k'] += 1
        if k >= len(recs) or k >= limit:
            lib.port_request_stop()
            return
        if gold and len(gold['seen']) < gold['limit']:     # golden.py's hashes here (golden.replay's)
            gold['seen'].append(golden_check.hash_state(read, ds.value, kind, ncall, gold['screens'], gold['spans'],
                                                        gold['digits']))
        elif gold and gold['saves'] is None:
            # the golden run is shorter (the game ran another program there): golden.replay would
            # stop here, so its saved games are those written so far
            gold['saves'] = tempfile.mkdtemp(prefix='opencol-golden-saves-')
            for f in os.listdir(saves):
                shutil.copy(os.path.join(saves, f), gold['saves'])
        if gold:
            if state['verdict']:
                return                  # the lockstep has its verdict; the golden check, the whole run
        rec = recs[k]
        base = ds.value * 16
        dg = read(base, oracle.DG_SIZE)
        where = 'checkpoint %d (kind %d against %d, %s)' % (k, kind, rec['kind'], oracle.when(rec)[:4])
        problem = None
        if kind != rec['kind']:
            problem = 'the port reached a kind %d checkpoint, the original kind %d' % (kind, rec['kind'])
        elif ncall != rec['ncall'] and not os.environ.get('LOCKSTEP_DATA_TOO'):
            problem = '%d rand() calls against %d' % (ncall, rec['ncall'])
        else:
            # the whole data segment at once; the words one by one only when something differs
            if (int.from_bytes(dg, 'little') ^ int.from_bytes(rec['dgroup'], 'little')) & keep == 0:
                diffs = []
            else:
                diffs = [o for o in range(0, oracle.DG_SIZE, 2)
                         if not skip[o] and dg[o:o + 2] != rec['dgroup'][o:o + 2]]
            if diffs:
                dead = {p + d for p, far in stale if oracle.both_in_stack(dg, rec['dgroup'], p, far, ds.value)
                        for d in ((0, 2) if far else (0,))}
                diffs = [o for o in diffs if o not in dead]
            if diffs:
                o = diffs[0]
                problem = 'DS:%04x %s: %04x, the original %04x' % (
                    o, oracle.name_of(o, table), struct.unpack_from('<H', dg, o)[0],
                    struct.unpack_from('<H', rec['dgroup'], o)[0])
                if verbose:
                    problem += ' (%d words differ)' % len(diffs)
                    for o in diffs[:SHOW]:
                        print('    DS:%04x %-28s %04x  original %04x' % (
                            o, oracle.name_of(o, table), struct.unpack_from('<H', dg, o)[0],
                            struct.unpack_from('<H', rec['dgroup'], o)[0]))
        if problem is None:
            mb = struct.unpack_from('<H', dg, oracle.MAP_BYTES)[0]
            for p in range(4):
                seg_off = struct.unpack_from('<HH', dg, 0x15c + 4 * p)
                lin = seg_off[1] * 16 + seg_off[0]
                plane = read(lin, mb)
                if plane != rec['planes'][p]:
                    j = next(j for j in range(mb) if plane[j] != rec['planes'][p][j])
                    problem = 'map plane %d, byte %d (x %d, y %d)' % (p, j, j % 58, j // 58)
                    break
        if problem is None and rec['screen'] is not None:
            # an input step: the screen port's bitmap, palette indices
            h, w, off, seg = struct.unpack_from('<hhHH', dg, oracle.SCREEN_PORT)
            pix = read(seg * 16 + off, oracle.SCREEN_SIZE)
            if wide and seg == 0xffff:
                pass                            # the map on the wide view's canvas: not the original's screen
            elif pix != rec['screen']:
                bad = [i for i in range(oracle.SCREEN_SIZE) if pix[i] != rec['screen'][i]]
                problem = 'the screen: %d pixels, the first at (%d, %d): %02x, the original %02x' % (
                    len(bad), bad[0] % 320, bad[0] // 320, pix[bad[0]], rec['screen'][bad[0]])
                if os.environ.get('LOCKSTEP_SCREEN'):          # both screens, in the port's palette
                    lib.platform_dac.restype = ctypes.c_void_p
                    pal = ctypes.string_at(lib.platform_dac(), 768)
                    oracle.png(pix, pal, (320, 200), os.environ['LOCKSTEP_SCREEN'] + '.port.png')
                    oracle.png(rec['screen'], pal, (320, 200), os.environ['LOCKSTEP_SCREEN'] + '.original.png')
        if problem is None:
            # the far data segment below DGROUP: the route table, the coarse grids
            lin = (ds.value - 0x1b5a + 0x1b22) * 16
            far = read(lin, oracle.FAR_SIZE)
            if far != rec['far']:
                j = next(j for j in range(oracle.FAR_SIZE) if far[j] != rec['far'][j])
                problem = 'far data +0x%x (the route table, the coarse grids): %02x, the original %02x' % (
                    j, far[j], rec['far'][j])
        if verbose:
            print('  %s: %s' % (where, problem or 'same'))
        if problem:
            state['verdict'] = '%s: %s' % (where, problem)
            state['done'] = state['k']
            if not gold:
                lib.port_request_stop()
        elif switch:                    # the next screen setting, as the Settings menus apply it
            w, h = switch[k % len(switch)]
            lib.port_screen_switch(w, h)

    cb = CHECKPOINT(checkpoint)
    lib.port_set_checkpoint(cb)
    write = tempfile.mkdtemp(prefix='opencol-')
    saves = tempfile.mkdtemp(prefix='opencol-saves-')
    os.environ['PORT_SAVES'] = saves            # every save the port writes (src/port/dos.cpp)
    try:
        if meta.get('load'):
            src = os.path.join(ROOT, 'tests', 'scenarios', meta['load'])
            shutil.copy(src, os.path.join(write, 'COLONY%02d.SAV' % meta.get('slot', 0)))
        args = ['VICEROY.EXE'] + (extra_args if extra_args is not None else meta['args']).split()
        argv = (ctypes.c_char_p * len(args))(*[a.encode() for a in args])
        r = lib.port_run(game.encode(), write.encode(), len(args), argv)
        ocf.project_saves(saves)                # the port's .SVX saves, as the original's .SAV
        if gold:                                # golden.py's verdict on this replay (check_one's)
            if gold['saves']:
                ocf.project_saves(gold['saves'])
            written = golden_check.saves_written(gold['saves'] or saves)
            ok, msg = golden_check.verdict(name, gold['g'], gold['seen'], written,
                                           golden_check.ending(lib, r, gold['seen'], gold['limit']))
            print('\n'.join('golden| ' + x for x in msg.split('\n')), flush=True)
        saved, nsaves = compare_saves(rdir, saves, open(src, 'rb').read() if meta.get('load') else None,
                                      view_free=bool(os.environ.get('LOCKSTEP_VIEW_FREE')),
                                      before_turn=oracle.when(recs[limit - 1])[0] if limit < len(recs) else None)
    finally:
        shutil.rmtree(write, ignore_errors=True)
        if gold and gold['saves']:
            shutil.rmtree(gold['saves'], ignore_errors=True)
        if not os.environ.get('LOCKSTEP_KEEP_SAVES'):
            shutil.rmtree(saves, ignore_errors=True)
        else:
            print('the port\'s saves:', saves)
    done = state['k'] if state['done'] is None else state['done']
    if state['verdict']:
        print('DIFFERS after %d checkpoint(s) in step: %s' % (done - 1, state['verdict']))
        return 1
    if saved:
        print('DIFFERS in the saves: %s' % saved)
        return 1
    if r == -1000 and done >= min(limit, len(recs)):
        n = min(limit, len(recs))
        print('identical at all %d checkpoints%s, and %d saved games' % (
            n, '' if n == len(recs) else ' asked for (of %d)' % len(recs), nsaves))
        return 0
    if r == -1000 and lib.port_stall_reason().decode().startswith('the game ran another program'):
        # the original's later checkpoints are the other program's run (the demo's opening starts
        # a new game): the comparison ends with the game's own run
        print('identical at all %d checkpoints, and %d saved games; then %s (the original\'s other %d '
              'checkpoints are its run)' % (done, nsaves, lib.port_stall_reason().decode(), len(recs) - done))
        return 0
    if r == -1000:
        print('the port stopped after %d checkpoint(s): %s' % (done, lib.port_stall_reason().decode()))
        return 1
    if done >= min(limit, len(recs)):
        print('identical at all %d checkpoints, and %d saved games; then the game ended (exit %d)' % (
            min(limit, len(recs)), nsaves, r))
        return 0
    print('the port ended (exit %d) after %d checkpoint(s) of %d' % (r, done, len(recs)))
    return 1


def view_bytes(data):
    """the bytes of a saved game that hold where the map is viewed (save_game): each nation's
    saved view (g_nation_views, 24 bytes after the magic, version, map size, game record and nation
    texts) and g_cursor_x/y, g_zoom, g_map_center_x/y (just before the four map planes and the
    tail)"""
    if len(data) < 16 or not data.startswith(b'COLONIZE\0\x1a'):
        return set()
    w, h = struct.unpack_from('<hh', data, 12)     # after the magic (10 bytes) and the version
    rec6 = 16 + 0x8e + 0xd0
    # the tail after the centre: the planes, the coarse grids (2 x 10Eh), the regions' farmland
    # and sizes (2 x 20h), p, g_seed_base, g_scenery_seed (4 + 4 + 2) and the routes (378h)
    end = len(data) - (4 * w * h + 0x5de)
    return set(range(rec6, rec6 + 0x18)) | set(range(end - 10, end))


def same_save(a, b, view_free):
    if a == b:
        return True
    if not view_free or len(a) != len(b):
        return False
    free = view_bytes(a)
    return all(i in free for i in range(len(a)) if a[i] != b[i])


def compare_saves(rdir, port_dir, loaded=None, view_free=False, before_turn=None):
    """Every saved game the oracle caught (saves/, each version that stood for a second) must be
    one the port wrote, byte for byte, and each slot's in the same order. (The oracle's order
    across slots is the order the files stood still, not the order they were written, and a
    version it caught while the game wrote it, empty or cut short, is skipped.) The save
    the scenario loads is not one the game wrote. The oracle runs on after the port's last
    checkpoint: its saves after the port's last of that slot are not compared. When --limit cut
    the run (before_turn: the turn of the last checkpoint compared), only the original's saves of
    earlier turns are, up to the first whose turn goes back (the demo's next game): the port did
    not play the rest. Returns (None, how many) or (what differs, how many)."""
    odir = os.path.join(rdir, 'saves')
    theirs = sorted(os.listdir(odir)) if os.path.isdir(odir) else []
    if before_turn is not None:
        kept, prev = [], -1
        for name in theirs:
            turn = oracle.save_when(open(os.path.join(odir, name), 'rb').read())[2]
            if turn < prev or turn >= before_turn:
                break
            prev = turn
            kept.append(name)
        theirs = kept
    ours = sorted(os.listdir(port_dir))
    slot_of = lambda n: n.split('_')[1].split('.')[0].upper()      # 000_COLONY08_... / 000_COLONY08.SAV
    matched, nxt = 0, {}
    for name in theirs:
        want = open(os.path.join(odir, name), 'rb').read()
        if want == loaded:
            continue
        slot = slot_of(name)
        mine = [o for o in ours if slot_of(o) == slot]
        k = nxt.get(slot, 0)
        if not want or (k < len(mine) and open(os.path.join(port_dir, mine[k]), 'rb').read().startswith(want)
                        and len(want) < os.path.getsize(os.path.join(port_dir, mine[k]))):
            continue                    # caught while it was written (empty, or the start of the next)
        while k < len(mine) and not same_save(open(os.path.join(port_dir, mine[k]), 'rb').read(), want, view_free):
            k += 1
        if k < len(mine):
            nxt[slot] = k + 1
            matched += 1
            continue
        if nxt.get(slot, 0) >= len(mine):
            if not mine:
                return 'the port wrote no %s.SAV (%s)' % (slot, name), matched
            continue                    # the port wrote no more of it: it stopped first
        last_turn = max(oracle.save_when(open(os.path.join(port_dir, o), 'rb').read())[2] for o in mine)
        if oracle.save_when(want)[2] > last_turn:
            continue                    # a turn after the port's last save: the port stopped first
        cand = mine[nxt.get(slot, 0)]
        got = open(os.path.join(port_dir, cand), 'rb').read()
        if len(got) != len(want):
            return '%s: %d bytes, the original %d (%s)' % (cand, len(got), len(want), name), matched
        free = view_bytes(want) if view_free else set()
        diff = [i for i in range(len(want)) if got[i] != want[i] and i not in free]
        return '%s: %d bytes differ, the first at 0x%x: %02x, the original %02x (%s)' % (
            cand, len(diff), diff[0], got[diff[0]], want[diff[0]], name), matched
    return None, matched


def main(argv):
    import argparse
    p = argparse.ArgumentParser(description=__doc__.split('\n')[0])
    p.add_argument('name')
    p.add_argument('--exe', default=os.environ.get('VICEROY_EXE'))
    p.add_argument('--game', default=os.environ.get('COLONIZE_DIR'))
    p.add_argument('--limit', type=int)
    p.add_argument('--no-build', action='store_true')
    p.add_argument('-v', action='store_true')
    p.add_argument('--args', help='the game\'s command line instead of the recording\'s')
    p.add_argument('--wide-switch', metavar='LIST', help='the wide view, its size switched after every '
                   'checkpoint to the next of LIST (800x600,original,1067x600): a switch changes no rule '
                   '(docs/settings-plan.md)')
    p.add_argument('--wide', metavar='WxH', help='the wide view (docs/resolution-plan.md): the map at WxH; '
                   'what only shows the map is skipped (tests/oracle/mask_wide.txt, the saves\' view bytes)')
    p.add_argument('--golden', action='store_true', help='also check tests/golden/NAME.json in this replay, as '
                   'golden.py check does (its lines "golden| ...")')
    a = p.parse_args(argv)
    wide = tuple(int(v) for v in a.wide.lower().split('x')) if a.wide else None
    switch = None
    if a.wide_switch:
        switch = [(0, 0) if v == 'original' else tuple(int(n) for n in v.lower().split('x'))
                  for v in a.wide_switch.split(',')]
        wide = wide or next((v for v in switch if v[0]), (800, 600))
    if not a.game:
        sys.exit('--game DIR (or COLONIZE_DIR)')
    exe = a.exe or os.path.join(a.game, 'VICEROY.EXE')
    if not a.no_build:
        build()
    return run(a.name, exe, a.game, a.limit, a.v, a.args, wide, switch, a.golden)


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
