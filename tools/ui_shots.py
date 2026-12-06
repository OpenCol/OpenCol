#!/usr/bin/env python3
"""The pictures of docs/ui-kit.md, made from your copy of the game.

    build/venv/bin/python tools/ui_shots.py --game DIR [--out docs/ui-kit] [NAME...]

The UI kit's pictures are the original's screens, made by the port rather than drawn: this
makes them. Each picture is a run of the port, headless, started as a golden recording starts
(tests/golden/NAME.json: seed, arguments, PSP), playing the first keys of its script and then
a few of its own; the picture is the screen before the last key, cut out and scaled up with
square pixels. A picture whose run loads a saved game takes it from tests/scenarios/. The output is docs/ui-kit/NAME.png, which docs/ui-kit.md
names.
"""
import ctypes
import glob
import json
import os
import shutil
import struct
import subprocess
import sys
import tempfile
import zlib

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)
sys.path.insert(0, os.path.join(ROOT, 'tests', 'oracle'))
import oracle                           # noqa: E402

BUILD = os.path.join(ROOT, 'build', 'cmake')
LIB = os.environ.get('LOCKSTEP_LIB') or os.path.join(BUILD, 'libport.dylib' if sys.platform == 'darwin' else 'libport.so')

# NAME: (golden recording, its first N keys, keys of our own, crop x0,y0,x1,y1 at 320x200, scale)
SHOTS = {
    'main-menu':            ('human_c', 0, '', (0, 0, 320, 200), 2),
    'setup-cells':          ('human_c', 1, '', (0, 0, 320, 200), 2),
    'message-line':         ('human_c', 7, '', (0, 0, 320, 12), 3),
    'woodcut':              ('human_c', 11, '', (0, 0, 320, 200), 2),
    'popup-edit':           ('human_c', 12, '', (38, 38, 288, 182), 2),
    'popup-portrait-items': ('human_c', 28, '', (55, 15, 265, 185), 2),
    'europe-screen':        ('human_c', 45, '', (0, 0, 320, 200), 2),
    'buttons-europe':       ('human_c', 45, '', (270, 84, 320, 125), 4),
    'popup-columns':        ('human_c', 48, '', (52, 0, 268, 200), 2),
    'report':               ('human_b', 51, '', (0, 0, 320, 200), 2),
    'popup-text':           ('human_d', 7, '', (0, 0, 320, 200), 2),
    'colony-screen':        ('human_d', 18, '', (0, 0, 320, 200), 2),
    'buttons-colony':       ('human_d', 18, '', (205, 130, 320, 200), 4),
    'popup-sprites':        ('human_e', 27, '', (56, 5, 258, 200), 2),
    'map-screen':           ('human_m', 26, '', (0, 0, 320, 200), 2),
    'status-panel':         ('human_m', 26, '', (238, 0, 320, 200), 3),
    'menu-game':            ('human_m', 27, '', (0, 0, 120, 115), 2),
    'menu-dropdown':        ('human_m', 26, 'alt-o down', (0, 0, 190, 115), 2),
    'popup-checkboxes':     ('human_m', 26, 'alt-g enter down', (50, 30, 280, 185), 2),
    'pedia-list':           ('human_m', 26, 'alt-c enter down down', (0, 0, 320, 200), 2),
}


def start_of(rec):
    return json.load(open(os.path.join(ROOT, 'tests', 'golden', rec + '.json')))['start']


def needs(start):
    if start.get('load') and not os.path.exists(os.path.join(ROOT, 'tests', 'scenarios', start['load'])):
        return 'tests/scenarios/%s' % start['load']
    return None


def script_of(name):
    rec, n, own, _, _ = SHOTS[name]
    script = (start_of(rec).get('script') or '').split()
    # the picture is the screen before the last key, taken when the game reads it: the
    # recording's own next key keeps its wait (enter@20000 lets an animation end)
    last = script[n] if not own and n < len(script) else 'esc'
    return ' '.join(script[:n] + own.split() + [last])


def run_one(name, exe, game, tmp):
    """the port, headless, in this process: the screen before every key in tmp/s-NNNN.ppm"""
    start = start_of(SHOTS[name][0])
    os.environ['OPENCOL_IDLE_STOP'] = '3000'
    os.environ['OPENCOL_SHOTS'] = os.path.join(tmp, 's')
    lib = ctypes.CDLL(LIB)
    lib.port_load.argtypes = [ctypes.c_char_p, ctypes.c_uint16, ctypes.c_uint16]
    lib.port_configure.argtypes = [ctypes.c_int, ctypes.c_int32]
    lib.port_run.argtypes = [ctypes.c_char_p, ctypes.c_char_p, ctypes.c_int, ctypes.POINTER(ctypes.c_char_p)]
    if lib.port_load(exe.encode(), start['psp'], 0xa000) != 0:
        sys.exit('%s: cannot load' % exe)
    lib.port_configure(1, start['seed'] & 0x7fff)
    lib.port_scenario(int(bool(start.get('declare'))), int(bool(start.get('allai'))))
    keys = oracle.parse_script(script_of(name))
    pairs = (ctypes.c_uint16 * (2 * len(keys) or 1))(*[v for pk in keys for v in pk])
    lib.port_keys(pairs, len(keys))
    write = tempfile.mkdtemp(prefix='opencol-ui-')     # the game's folder is only read
    try:
        if start.get('load'):
            shutil.copy(os.path.join(ROOT, 'tests', 'scenarios', start['load']),
                        os.path.join(write, 'COLONY%02d.SAV' % (start.get('slot') or 0)))
        args = ['VICEROY.EXE'] + start['args'].split()
        argv = (ctypes.c_char_p * len(args))(*[a.encode() for a in args])
        lib.port_run(game.encode(), write.encode(), len(args), argv)
    finally:
        shutil.rmtree(write, ignore_errors=True)


def read_ppm(path):
    """a binary PPM (P6, 255): width, height, rows of RGB bytes"""
    data = open(path, 'rb').read()
    fields, pos = [], 0
    while len(fields) < 4:              # P6, width, height, maxval, each after white space
        while data[pos:pos + 1].isspace():
            pos += 1
        end = pos
        while not data[end:end + 1].isspace():
            end += 1
        fields.append(data[pos:end])
        pos = end
    w, h = int(fields[1]), int(fields[2])
    pos += 1
    return w, h, [data[pos + 3 * w * y:pos + 3 * w * (y + 1)] for y in range(h)]


def write_png(path, w, h, rows):
    """an 8-bit indexed PNG of rows of RGB bytes (the game's screens have at most 256 colours)"""
    colours, index = [], {}
    out = []
    for row in rows:
        line = bytearray([0])
        for x in range(0, len(row), 3):
            c = row[x:x + 3]
            if c not in index:
                index[c] = len(colours)
                colours.append(c)
            line.append(index[c])
        out.append(bytes(line))

    def chunk(kind, body):
        return struct.pack('>I', len(body)) + kind + body + struct.pack('>I', zlib.crc32(kind + body))
    with open(path, 'wb') as f:
        f.write(b'\x89PNG\r\n\x1a\n' + chunk(b'IHDR', struct.pack('>IIBBBBB', w, h, 8, 3, 0, 0, 0))
                + chunk(b'PLTE', b''.join(colours)) + chunk(b'IDAT', zlib.compress(b''.join(out), 9))
                + chunk(b'IEND', b''))


def make(name, exe, game, out):
    start = start_of(SHOTS[name][0])
    if needs(start):
        return 'skipped: needs %s' % needs(start)
    tmp = tempfile.mkdtemp(prefix='opencol-shots-')
    try:
        r = subprocess.run([sys.executable, __file__, '--one', name, '--game', game, '--exe', exe, '--out', tmp],
                           capture_output=True, text=True)
        shots = sorted(glob.glob(os.path.join(tmp, 's-*.ppm')))
        want = len(script_of(name).split())
        if len(shots) < want:
            return 'FAILED: the run stopped after %d of %d keys %s' % (len(shots), want, r.stderr.strip()[-200:])
        (x0, y0, x1, y1), scale = SHOTS[name][3], SHOTS[name][4]
        w, h, rows = read_ppm(shots[want - 1])
        if (w, h) != (320, 200):
            return 'FAILED: a %dx%d screen' % (w, h)
        cut = [b''.join(row[3 * x:3 * x + 3] * scale for x in range(x0, x1)) for row in rows[y0:y1]]
        write_png(os.path.join(out, name + '.png'), (x1 - x0) * scale, (y1 - y0) * scale,
                  [row for row in cut for _ in range(scale)])
        return 'written'
    finally:
        shutil.rmtree(tmp, ignore_errors=True)


def main(argv):
    import argparse
    p = argparse.ArgumentParser(description=__doc__.split('\n')[0])
    p.add_argument('names', nargs='*')
    p.add_argument('--game', default=os.environ.get('COLONIZE_DIR'))
    p.add_argument('--exe')
    p.add_argument('--out', default=os.path.join(ROOT, 'docs', 'ui-kit'))
    p.add_argument('--one', help=argparse.SUPPRESS)        # one run, in this process
    a = p.parse_args(argv)
    if not a.game:
        sys.exit('ui_shots.py: --game DIR (your copy of the game)')
    exe = a.exe or os.path.join(a.game, 'VICEROY.EXE')
    if a.one:
        return run_one(a.one, exe, a.game, a.out)
    os.makedirs(a.out, exist_ok=True)
    bad = 0
    for name in a.names or SHOTS:
        if name not in SHOTS:
            sys.exit('ui_shots.py: no picture %s (%s)' % (name, ', '.join(SHOTS)))
        verdict = make(name, exe, a.game, a.out)
        bad += verdict.startswith('FAILED')
        print('%-22s %s' % (name, verdict))
    print(a.out)
    return 1 if bad else 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
