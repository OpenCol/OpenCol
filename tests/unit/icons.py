#!/usr/bin/env python3
"""draw_icon and its family against the original, on the game's own icon sheets.

    build/venv/bin/python tests/unit/icons.py --game DIR [--exe VICEROY.EXE]

The port plays the selftest recording's start (tests/lockstep) up to its first checkpoint, when
the sheets are loaded. Each sheet -- a DOS block of the port's memory -- is copied into the
emulator's free memory (above the flat link) with its far pointers moved with it, and every
icon is drawn by the original (tests/unit/emu.py) and by the port into a 32x32 bitmap at a few
positions, mirrored and not. The bitmaps must be the same.
"""
import ctypes
import os
import struct
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(os.path.dirname(HERE))
sys.path.insert(0, HERE)
sys.path.insert(0, os.path.join(ROOT, 'tests', 'lockstep'))
sys.path.insert(0, os.path.join(ROOT, 'tests', 'oracle'))
import emu                              # noqa: E402
import lockstep                         # noqa: E402
from unicorn.x86_const import (UC_X86_REG_AX, UC_X86_REG_BX, UC_X86_REG_DX, UC_X86_REG_SP,  # noqa: E402
                               UC_X86_REG_CS, UC_X86_REG_IP, UC_X86_REG_DS, UC_X86_REG_ES, UC_X86_REG_SS,
                               UC_X86_REG_BP, UC_X86_REG_SI, UC_X86_REG_DI, UC_X86_REG_CX)

SHEET_SEG = 0x8000                      # where a sheet goes in the emulator (free above the image)
PORT_OFF, BITS_OFF = 0xc000, 0xc010     # a DosPort and its 32x32 bitmap, in DGROUP (both sides)
SHEETS = [('g_icons', 0x083e), ('g_map_icons', 0x0174), ('g_building_icons', 0x0842)]
if os.environ.get('ICON_SHEET'):
    SHEETS = [x for x in SHEETS if x[0] == os.environ['ICON_SHEET']]
SIZE = 32
SHEET = [SHEET_SEG, 0]            # the sheet's far address in the emulator (set per sheet)


def block_of(mem, seg, first=0x0893):
    """the DOS block holding seg: (block segment, paragraphs), by DOS's chain from the program's
    MCB (its PSP less one)"""
    m = first
    while True:
        kind = chr(mem[m * 16])
        size = mem[m * 16 + 3] | mem[m * 16 + 4] << 8
        if kind not in 'MZ':
            return None
        if m + 1 <= seg < m + 1 + size:
            return m + 1, size
        if kind == 'Z':
            return None
        m += 1 + size


def original_draw(m, icon, x, y):
    uc = m.uc
    ds = m.ds
    uc.mem_write(ds * 16 + BITS_OFF, bytes(SIZE * SIZE))
    uc.mem_write(ds * 16 + PORT_OFF, struct.pack('<hhHH', SIZE, SIZE, BITS_OFF, ds))
    cs, ip = m.address('draw_icon', 'fastcall')
    sp = m.img.stack_top & ~1
    # _fastcall draw_icon(int icon AX, IconSheet far *sheet, DosPort *port BX, int x DX, int y):
    # the stack arguments pushed in order (sheet, then y), the far return address
    for w in (SHEET[0], SHEET[1], y & 0xffff, emu.STOP, 0):
        sp -= 2
        uc.mem_write(ds * 16 + sp, struct.pack('<H', w))
    for r, v in ((UC_X86_REG_DS, ds), (UC_X86_REG_ES, ds), (UC_X86_REG_SS, ds), (UC_X86_REG_SP, sp),
                 (UC_X86_REG_AX, icon & 0xffff), (UC_X86_REG_BX, PORT_OFF), (UC_X86_REG_DX, x & 0xffff),
                 (UC_X86_REG_BP, 0), (UC_X86_REG_SI, 0), (UC_X86_REG_DI, 0), (UC_X86_REG_CX, 0),
                 (UC_X86_REG_CS, cs), (UC_X86_REG_IP, ip)):
        uc.reg_write(r, v)
    uc.emu_start(cs * 16 + ip, emu.STOP * 16, count=2_000_000)
    return bytes(uc.mem_read(ds * 16 + BITS_OFF, SIZE * SIZE))


def main(argv):
    import argparse
    p = argparse.ArgumentParser()
    p.add_argument('--game', default=os.environ.get('COLONIZE_DIR'))
    p.add_argument('--exe')
    a = p.parse_args(argv)
    exe = a.exe or os.path.join(a.game, 'VICEROY.EXE')
    lib = ctypes.CDLL(lockstep.LIB)
    mem = (ctypes.c_uint8 * 0x110000).in_dll(lib, 'g_mem')
    ds = ctypes.c_uint16.in_dll(lib, 'g_ds')
    lib.draw_icon.argtypes = [ctypes.c_int16, ctypes.c_void_p, ctypes.c_void_p, ctypes.c_int16, ctypes.c_int16]
    base = ctypes.addressof(mem)
    m = emu.Machine()
    result = {'bad': 0, 'n': 0}

    def at_checkpoint(kind, ncall):
        pds = ds.value
        for name, off in SHEETS:
            soff, sseg = struct.unpack_from('<HH', bytes(mem[pds * 16 + off:pds * 16 + off + 4]))
            # the sheet's block and every block its icons' data are in, copied one after another
            # into the emulator's free memory, the far pointers moved with them
            placed, image, nxt = {}, {}, SHEET_SEG

            def place(seg):
                nonlocal nxt
                blk = block_of(mem, seg)
                if not blk:
                    return None
                if blk[0] not in placed:
                    if nxt + blk[1] > 0x9fff:
                        return None
                    placed[blk[0]] = nxt
                    image[blk[0]] = bytearray(mem[blk[0] * 16:(blk[0] + blk[1]) * 16])
                    nxt += blk[1]
                return blk[0]
            sb = place(sseg)
            print('  %s at %04x:%04x, block %s; first icon data %s' % (name, sseg, soff, block_of(mem, sseg),
                  struct.unpack_from('<HH', bytes(mem[sseg * 16 + soff + 0x36:sseg * 16 + soff + 0x3a]))))
            if sb is None:
                print('%s: %04x:%04x is in no DOS block' % (name, sseg, soff))
                continue
            sheet = image[sb]
            at = (sseg - sb) * 16 + soff
            # an entry: data (far), x0, y0, w, h; the icons are the entries with a sane size whose
            # data is in a block (an empty slot has none). The table ends where the first icon's
            # data begins: past it the "entries" are pixels, and moving their "segments" would
            # change the icons.
            icons = []
            first_data = 1 << 20
            for k in range(400):
                e = at + 0x36 + 12 * k
                if e + 12 > len(sheet) or sb * 16 + e + 12 > first_data:
                    break
                po, ps, x0, y0, w, h = struct.unpack_from('<HHhhhh', sheet, e)
                if ps and 0 < w <= 320 and 0 < h <= 200:
                    first_data = min(first_data, ps * 16 + po)
                db = place(ps) if ps else None
                if db is None:
                    continue
                struct.pack_into('<H', sheet, e + 2, ps - db + placed[db])
                if 0 < w <= 320 and 0 < h <= 200:
                    icons.append(k)
            if os.environ.get('ICON_LIST'):                  # these icons, whatever their entries say
                icons = [int(x, 0) for x in os.environ['ICON_LIST'].split(',')]
            count = len(icons)
            sheet_far = (sseg - sb + placed[sb], soff)
            native_sheet = base + sseg * 16 + soff
            bad = 0
            for icon in icons:
                for x, y in ((0, 0), (5, 3), (-4, -2), (20, 25)):
                    for mirror in (False, True):
                        n = -icon - 0 if not mirror else (icon | 0x8000) - 0x10000
                        n = icon if not mirror else (icon | 0x8000) - 0x10000
                        m.reset()
                        m.uc.mem_write(m.ds * 16, bytes(mem[pds * 16:pds * 16 + 0xa8b0]))
                        for b, es in placed.items():
                            m.uc.mem_write(es * 16, bytes(image[b]))
                        SHEET[:] = list(sheet_far)
                        want = original_draw(m, n, x, y)
                        ctypes.memset(base + pds * 16 + BITS_OFF, 0, SIZE * SIZE)
                        struct.pack_into('<hhHH', mem, pds * 16 + PORT_OFF, SIZE, SIZE, BITS_OFF, pds)
                        lib.draw_icon(n, native_sheet, base + pds * 16 + PORT_OFF, x, y)
                        got = bytes(mem[pds * 16 + BITS_OFF:pds * 16 + BITS_OFF + SIZE * SIZE])
                        result['n'] += 1
                        if want != got:
                            bad += 1
                            if bad == 1 and os.environ.get('ICON_DUMP'):
                                e = at + 0x36 + 12 * icon
                                po, ps, x0, y0, w, h = struct.unpack_from('<HHhhhh', sheet, e)
                                print('    entry: data %04x:%04x x0 %d y0 %d w %d h %d' % (ps, po, x0, y0, w, h))
                                print('    rows:', bytes(m.uc.mem_read(ps * 16 + po, 96)).hex(' '))
                                for r in range(min(SIZE, 8)):
                                    print('    o', want[r * SIZE:r * SIZE + 24].hex())
                                    print('    p', got[r * SIZE:r * SIZE + 24].hex())
                            if bad <= 3:
                                j = next(j for j in range(len(want)) if want[j] != got[j])
                                print('  %s icon %d at (%d,%d)%s: pixel (%d,%d) original %02x, port %02x' % (
                                    name, icon, x, y, ' mirrored' if mirror else '', j % SIZE, j // SIZE, want[j], got[j]))
            print('%-18s %d icons: %s' % (name, count, 'agree' if not bad else '%d draws differ' % bad))
            result['bad'] += bad
        lib.port_request_stop()

    lib.port_load.argtypes = [ctypes.c_char_p, ctypes.c_uint16, ctypes.c_uint16]
    lib.port_configure.argtypes = [ctypes.c_int, ctypes.c_int32]
    lib.port_run.argtypes = [ctypes.c_char_p, ctypes.c_char_p, ctypes.c_int, ctypes.POINTER(ctypes.c_char_p)]
    lib.port_load(exe.encode(), 0x0894, 0xa000)
    lib.port_configure(1, 0x1234)
    cb = lockstep.CHECKPOINT(at_checkpoint)
    lib.port_set_checkpoint(cb)
    import tempfile
    import shutil
    w = tempfile.mkdtemp(prefix='opencol-')
    args = [b'VICEROY.EXE', b'-D', b'-C:N']
    lib.port_run(a.game.encode(), w.encode(), len(args), (ctypes.c_char_p * len(args))(*args))
    shutil.rmtree(w, ignore_errors=True)
    print('%d draws, %d differ' % (result['n'], result['bad']))
    return 1 if result['bad'] else 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
