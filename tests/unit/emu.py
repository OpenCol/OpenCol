"""Run one original function in an emulator: unicorn in 16-bit real mode, over build/flat/FLAT.EXE.

    m = Machine()                                 # FLAT.EXE loaded and relocated
    m.load_state(checkpoint)                      # a data segment (and map planes) from the oracle
    ax, dx = m.call('job_of_building', [3])       # cdecl; Machine.call(..., conv='fastcall') too
    m.dgroup()                                    # the data segment afterwards

The image is loaded at segment LOAD; DS = SS = ES = DGROUP, as Microsoft C's medium model
expects, with the stack at the top of DGROUP's STACK segment. A call pushes its arguments
and a far return address to a stop address, and runs to it. An interrupt the function issues
stops the run with an error naming it: the functions tested here should issue none.
"""
import os
import re
import struct

from unicorn import Uc, UC_ARCH_X86, UC_MODE_16, UC_HOOK_INTR, UC_HOOK_INSN
from unicorn.x86_const import (UC_X86_REG_AX, UC_X86_REG_BX, UC_X86_REG_CS, UC_X86_REG_CX,
                               UC_X86_REG_DS, UC_X86_REG_DX, UC_X86_REG_ES, UC_X86_REG_IP,
                               UC_X86_REG_SI, UC_X86_REG_DI, UC_X86_REG_BP, UC_X86_REG_SP,
                               UC_X86_REG_SS, UC_X86_INS_IN, UC_X86_INS_OUT)

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
FLAT = os.path.join(ROOT, 'build', 'flat')
LOAD = 0x1000                   # the load segment
STOP = 0xF000                   # segment of the stop address (its offset 0)
PLANES = 0xE000                 # where the map planes are put (segment), 0x1000 apart
MEM = 0x110000


class Image:
    """FLAT.EXE's load module and relocations, and FLAT.MAP's publics and DGROUP."""

    def __init__(self, path=os.path.join(FLAT, 'FLAT.EXE')):
        raw = open(path, 'rb').read()
        cblp, cp, nrel, hdr = struct.unpack_from('<HHHH', raw, 2)
        relo = struct.unpack_from('<H', raw, 0x18)[0]
        size = (cp - 1) * 512 + (cblp or 512)
        self.module = raw[hdr * 16:size]
        self.relocs = [struct.unpack_from('<HH', raw, relo + 4 * i) for i in range(nrel)]
        mp = open(path[:-4] + '.MAP', errors='replace').read()
        self.publics = {}
        for m in re.finditer(r'^ ([0-9A-F]{4}):([0-9A-F]{4})(?:\s+Abs)?\s+(\S+)$', mp, re.M):
            self.publics.setdefault(m.group(3), (int(m.group(1), 16), int(m.group(2), 16)))
        self.dgroup = int(re.search(r'^ ([0-9A-F]{4}):0\s+DGROUP$', mp, re.M).group(1), 16)
        st = re.search(r'^ ([0-9A-F]{5})H ([0-9A-F]{5})H [0-9A-F]{5}H STACK\s', mp, re.M)
        self.stack_top = int(st.group(2), 16) + 1 - self.dgroup * 16


class Machine:
    def __init__(self, image=None):
        self.img = image or Image()
        self.uc = Uc(UC_ARCH_X86, UC_MODE_16)
        self.uc.mem_map(0, MEM)
        self.uc.mem_write(LOAD * 16, self.img.module)
        for off, seg in self.img.relocs:
            a = LOAD * 16 + seg * 16 + off
            v = struct.unpack('<H', self.uc.mem_read(a, 2))[0]
            self.uc.mem_write(a, struct.pack('<H', (v + LOAD) & 0xffff))
        self.base = bytes(self.uc.mem_read(0, MEM))          # the image as loaded, to restore
        self.ds = LOAD + self.img.dgroup
        self.uc.mem_write(STOP * 16, b'\xf4')                 # hlt, never reached: the run stops at it
        self.intr = None
        self.uc.hook_add(UC_HOOK_INTR, self._intr)
        # IN: the VGA's status (3DAh) alternates as the port's headless backend has it, so that a
        # wait for the retrace ends; other ports read 0. OUT goes nowhere.
        self.status = 0
        self.uc.hook_add(UC_HOOK_INSN, self._in, None, 1, 0, UC_X86_INS_IN)
        self.uc.hook_add(UC_HOOK_INSN, self._out, None, 1, 0, UC_X86_INS_OUT)

    def _in(self, uc, port, size, data):
        if port == 0x3da:
            self.status ^= 0x09
            return self.status
        return 0

    def _out(self, uc, port, size, value, data):
        pass

    def _intr(self, uc, n, data):
        self.intr = n
        uc.emu_stop()

    def reset(self):
        """The machine as loaded: code, data, nothing from an earlier call."""
        self.uc.mem_write(0, self.base)

    def lin(self, seg, off):
        return seg * 16 + off

    def load_state(self, rec):
        """A checkpoint's data segment (DS:0000-a8af, the game's part: the run-time library's
        own data is elsewhere in this image) and its map planes, at PLANES with the plane
        pointers (g_plane0..3, DS:015c) pointing there."""
        dg = bytearray(rec['dgroup'])
        for k, plane in enumerate(rec.get('planes', [])):
            seg = PLANES + k * 0x100
            self.uc.mem_write(seg * 16, bytes(plane))
            struct.pack_into('<HH', dg, 0x15c + 4 * k, 0, seg)
        self.uc.mem_write(self.ds * 16, bytes(dg))

    def dgroup(self, n=0xa8b0):
        return bytes(self.uc.mem_read(self.ds * 16, n))

    def planes(self, size):
        return [bytes(self.uc.mem_read((PLANES + k * 0x100) * 16, size)) for k in range(4)]

    def address(self, name, conv='cdecl'):
        sym = {'cdecl': '_' + name, 'fastcall': '@' + name, 'pascal': name.upper()}[conv]
        if sym not in self.img.publics:
            raise KeyError('%s is not in FLAT.MAP' % sym)
        seg, off = self.img.publics[sym]
        return LOAD + seg, off

    def call(self, name, args=(), conv='cdecl', limit=5_000_000):
        """Call the original `name` with int arguments; returns (ax, dx)."""
        uc = self.uc
        cs, ip = self.address(name, conv)
        for r in (UC_X86_REG_DS, UC_X86_REG_SS, UC_X86_REG_ES):
            uc.reg_write(r, self.ds)
        sp = self.img.stack_top & ~1
        words = [a & 0xffff for a in args]
        if conv == 'fastcall':                  # the first three in ax, dx, bx; the rest pushed
            for r, v in zip((UC_X86_REG_AX, UC_X86_REG_DX, UC_X86_REG_BX), words[:3]):
                uc.reg_write(r, v)
            stack = list(reversed(words[3:]))
        elif conv == 'pascal':
            stack = list(words)
        else:
            stack = list(reversed(words))
        for w in stack + [STOP, 0]:             # the arguments, then the far return address
            sp -= 2
            uc.mem_write(self.ds * 16 + sp, struct.pack('<H', w))
        uc.reg_write(UC_X86_REG_SP, sp)
        uc.reg_write(UC_X86_REG_BP, 0)
        for r in (UC_X86_REG_SI, UC_X86_REG_DI, UC_X86_REG_CX):
            uc.reg_write(r, 0)
        self.intr = None
        uc.reg_write(UC_X86_REG_CS, cs)
        uc.reg_write(UC_X86_REG_IP, ip)
        uc.emu_start(self.lin(cs, ip), self.lin(STOP, 0), count=limit)
        if self.intr is not None:
            raise RuntimeError('%s issued int %02xh' % (name, self.intr))
        if self.lin(uc.reg_read(UC_X86_REG_CS), uc.reg_read(UC_X86_REG_IP)) != self.lin(STOP, 0):
            raise RuntimeError('%s did not return within %d instructions' % (name, limit))
        return uc.reg_read(UC_X86_REG_AX), uc.reg_read(UC_X86_REG_DX)
