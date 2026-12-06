/* soundcard.cpp -- the original's sound driver, run: a Sound Blaster with its AdLib chip.
 *
 * The game's music and effects are the work of a driver it loads (ASOUND.COL for the AdLib
 * and the Sound Blaster), 16-bit code that programs the card's ports. Here the driver itself
 * runs, in a CPU emulator (third_party/libx86emu) on the port's memory, on the machine it
 * expects:
 *   - the OPL2 FM chip at 388h (and 228h), synthesized by third_party/ymfm;
 *   - the Sound Blaster's DSP at 22xh, its 8-bit DMA (channel 1) and interrupt (IRQ 7);
 *   - EMS (int 67h, the page frame at D000h): the digitized effects, COLDIG.BIN, live there;
 *   - the DOS calls it makes at init (int 21h: its files, memory, vectors).
 * It is configured as INSTALL's "SoundBlaster (orig.)", whatever CONFIG.COL says (the MIDI
 * cards' drivers need a synthesizer this does not have); -C:N still means no sound.
 *
 * The original's timer handler polls the driver at 60.9 Hz and, when the poll asks for it,
 * calls its tick at 304.4 Hz (machine.cpp, the timer). Here those calls run on the audio
 * thread, at their rates in the samples it makes, so the music keeps its tempo whatever the
 * game is doing; the game's own calls (init, control, stop) come from its thread. One lock
 * serializes every run of driver code. The tests' backend has no audio: none of this runs
 * there, and the port is the original with no sound card.
 *
 * opencol's two volumes (Settings, SOUND: docs/volume-plan.md) scale the samples on their way
 * out, Music and Sound apart. The OPL2 is music: the game never asks for the four effects the
 * driver plays on it. The DSP plays both: the effects, and the samples of the tunes that have
 * them (the independence and military tunes, the closing one). So the DSP's playback is the
 * music's or the effects' by what started it: a run for the game's request of an effect (an id
 * with 0x40) starts an effect's, the driver's poll or tick a tune's, and the card's interrupt
 * goes on with the one playing. (The driver plays no effect while a tune's samples play.) */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <atomic>
#include <deque>
#include <mutex>
#include <string>
#include <vector>
#include "mem.h"
#include "log.h"
#include "dos.h"
#include "soundcard.h"
#include "backend.h"
extern "C" {
#include "x86emu.h"
}
#include "ymfm_opl.h"

#define DW(off) (*(uint16_t *)(g_dgroup + (off)))

namespace {

std::mutex s_lock;
bool s_disabled; /* --no-sound */
/* the volumes: Music's and Sound's gains, 32768 = as the card makes them (soundcard_set_volume) */
std::atomic<int32_t> s_gain_music{32768}, s_gain_sound{32768};
/* what the driver's code running now was called for, and so whose the DSP's next playback is */
enum Run { RUN_OTHER, RUN_MUSIC, RUN_EFFECT };
Run s_run = RUN_OTHER;
bool s_dsp_music; /* the DSP's playback is a tune's */
x86emu_t *s_emu;
bool s_active;             /* a driver is loaded and runs */
uint16_t s_block;          /* the driver's block (its image, relocated) */
uint16_t s_cs, s_entry[5]; /* init, control, stop, poll, tick */
uint16_t s_util;           /* our block: a HLT at 0 (calls return there), an IRET at 1, the stack */
const uint16_t UTIL_PARAS = 0x100;
const uint16_t EMS_FRAME = 0xd000, EMS_DEVICE = 0xe000;

/* ---- the OPL2 */

struct OplHost : ymfm::ymfm_interface {
    bool armed[2];
    void ymfm_set_timer(uint32_t tnum, int32_t duration) override { armed[tnum & 1] = duration >= 0; }
    /* a timer that was started overflows by the next status read: the drivers time their
     * detection loop in reads, and the music does not use the timers */
    void expire()
    {
        for (int t = 0; t < 2; t++)
            if (armed[t]) {
                armed[t] = false;
                m_engine->engine_timer_expired(t);
            }
    }
};
OplHost s_opl_host;
ymfm::ym3812 *s_opl;
const uint32_t OPL_CLOCK = 3579545;

/* The chip acts on a key's change at its next sample, and the driver's code runs between two
 * samples here: a note's key-off and its next key-on, written in the same poll, would cancel out
 * and the note would not sound again (the music fell silent, or held a note). On the card the
 * driver's waits after each write put at least one sample (20 us) between them; so a key bit
 * written a second time before the next sample runs the chip one sample first. */
uint8_t s_opl_addr;
uint8_t s_opl_keys[9 + 1]; /* the last value written to B0h-B8h, and to BDh (the drums' keys) */
uint32_t s_opl_flipped;    /* the key bits changed since the last sample: B0h-B8h's, then BDh's 5 */

void opl_write_data(uint8_t v)
{
    uint32_t flips = 0;
    if (s_opl_addr >= 0xb0 && s_opl_addr <= 0xb8) {
        int ch = s_opl_addr - 0xb0;
        flips = (s_opl_keys[ch] ^ v) & 0x20 ? 1u << ch : 0;
        s_opl_keys[ch] = v;
    } else if (s_opl_addr == 0xbd) {
        flips = (uint32_t)((s_opl_keys[9] ^ v) & 0x1f) << 9;
        s_opl_keys[9] = v;
    }
    if (flips & s_opl_flipped) {
        ymfm::ym3812::output_data o;
        s_opl->generate(&o);
        s_opl_flipped = 0;
    }
    s_opl_flipped |= flips;
    s_opl->write_data(v);
}

/* ---- the 8237 DMA controller, channel 1, and the Sound Blaster's DSP */

struct Dma {
    uint16_t base_addr, base_count, addr, count;
    uint8_t page, mode;
    bool masked = true, flip;
} s_dma;

struct Dsp {
    bool resetting;
    std::deque<uint8_t> out; /* bytes for 22Ah */
    uint8_t cmd, nargs, args[4], have;
    bool speaker;
    uint8_t time_constant = 0x83; /* about 8 kHz */
    uint16_t block = 0x7ff;       /* 48h's, for the auto-initialized transfers */
    bool playing, autoinit;
    uint32_t left;  /* bytes of this block still to play */
    uint32_t phase; /* 16.16: samples of the card per output sample */
    int16_t level;  /* the DAC's output now */
    bool irq_pending;
} s_dsp;
uint8_t s_pic_mask = 0xff;
const int SB_IRQ = 7;

void raise_irq()
{
    s_dsp.irq_pending = true;
}

uint8_t dma_next_byte(bool *tc)
{
    uint32_t lin = (uint32_t)s_dma.page << 16 | s_dma.addr;
    uint8_t v = lin < MEM_SIZE ? g_mem[lin] : 0x80;
    s_dma.addr++;
    *tc = s_dma.count-- == 0;
    if (*tc && (s_dma.mode & 0x10)) { /* auto-initialize */
        s_dma.addr = s_dma.base_addr;
        s_dma.count = s_dma.base_count;
    }
    return v;
}

void dsp_command(uint8_t c)
{
    auto args_of = [](uint8_t k) -> uint8_t { /* the bytes a command takes */
                                              switch (k) {
                                              case 0x10:
                                              case 0x40:
                                              case 0xe0:
                                              case 0xe4:
                                                  return 1;
                                              case 0x14:
                                              case 0x16:
                                              case 0x17:
                                              case 0x48:
                                                  return 2;
                                              default:
                                                  return 0;
                                              }
    };
    if (s_dsp.nargs) {
        s_dsp.args[s_dsp.have++] = c;
        if (s_dsp.have < s_dsp.nargs)
            return;
        s_dsp.nargs = 0;
    } else {
        s_dsp.cmd = c;
        s_dsp.have = 0;
        s_dsp.nargs = args_of(c);
        if (s_dsp.nargs)
            return;
    }
    uint8_t *a = s_dsp.args;
    if (s_dsp.cmd == 0x10 || s_dsp.cmd == 0x14 || s_dsp.cmd == 0x16 || s_dsp.cmd == 0x17
        || s_dsp.cmd == 0x1c) {
        if (s_run == RUN_EFFECT)
            s_dsp_music = false;
        else if (s_run == RUN_MUSIC)
            s_dsp_music = true;
    }
    switch (s_dsp.cmd) {
    case 0x10:
        s_dsp.level = (int16_t)((a[0] - 128) << 7);
        break;
    case 0x14:
    case 0x16:
    case 0x17: /* 8-bit DMA (and ADPCM, played as 8-bit) */
        s_dsp.left = (uint32_t)(a[0] | a[1] << 8) + 1;
        s_dsp.playing = true;
        s_dsp.autoinit = false;
        break;
    case 0x1c: /* auto-initialized 8-bit DMA */
        s_dsp.left = (uint32_t)s_dsp.block + 1;
        s_dsp.playing = true;
        s_dsp.autoinit = true;
        break;
    case 0x40:
        s_dsp.time_constant = a[0];
        break;
    case 0x48:
        s_dsp.block = (uint16_t)(a[0] | a[1] << 8);
        break;
    case 0xd0:
        s_dsp.playing = false;
        break;
    case 0xd4:
        s_dsp.playing = s_dsp.left != 0;
        break;
    case 0xd1:
        s_dsp.speaker = true;
        break;
    case 0xd3:
        s_dsp.speaker = false;
        break;
    case 0xd8:
        s_dsp.out.push_back(s_dsp.speaker ? 0xff : 0);
        break;
    case 0xda:
        s_dsp.autoinit = false;
        break;
    case 0xe0:
        s_dsp.out.push_back((uint8_t)~a[0]);
        break;
    case 0xe1:
        s_dsp.out.push_back(2);
        s_dsp.out.push_back(1);
        break; /* DSP 2.01 */
    case 0xe4:
        break;
    case 0xf2:
        raise_irq();
        break;
    default:
        break;
    }
}

/* ---- ports */

uint8_t port_in(uint16_t port)
{
    switch (port) {
    case 0x388:
    case 0x228:
    case 0x220:
        s_opl_host.expire();
        return s_opl->read_status();
    case 0x22a: {
        if (s_dsp.out.empty())
            return 0;
        uint8_t v = s_dsp.out.front();
        s_dsp.out.pop_front();
        return v;
    }
    case 0x22c:
        return 0x7f; /* ready for a command */
    case 0x22e:
        return s_dsp.out.empty() ? 0x7f : 0xff; /* (reading it acknowledges the IRQ) */
    case 0x21:
        return s_pic_mask;
    case 0x02:
    case 0x03: { /* channel 1's current address and count */
        uint16_t v = port == 0x02 ? s_dma.addr : s_dma.count;
        uint8_t b = s_dma.flip ? (uint8_t)(v >> 8) : (uint8_t)v;
        s_dma.flip = !s_dma.flip;
        return b;
    }
    case 0x08:
        return 0; /* the DMA status */
    default:
        return 0xff;
    }
}

void port_out(uint16_t port, uint8_t v)
{
    switch (port) {
    case 0x388:
    case 0x228:
    case 0x220:
        s_opl_addr = v;
        s_opl->write_address(v);
        break;
    case 0x389:
    case 0x229:
    case 0x221:
        opl_write_data(v);
        break;
    case 0x226:
        if (v & 1)
            s_dsp.resetting = true;
        else if (s_dsp.resetting) {
            s_dsp.resetting = false;
            s_dsp.out.clear();
            s_dsp.out.push_back(0xaa);
            s_dsp.nargs = 0;
            s_dsp.playing = false;
        }
        break;
    case 0x22c:
        dsp_command(v);
        break;
    case 0x21:
        s_pic_mask = v;
        break;
    case 0x02:
    case 0x03: {
        uint16_t &base = port == 0x02 ? s_dma.base_addr : s_dma.base_count;
        uint16_t &cur = port == 0x02 ? s_dma.addr : s_dma.count;
        base = s_dma.flip ? (uint16_t)((base & 0xff) | v << 8) : (uint16_t)((base & 0xff00) | v);
        cur = base;
        s_dma.flip = !s_dma.flip;
        break;
    }
    case 0x83:
        s_dma.page = v;
        break;
    case 0x0a:
        if ((v & 3) == 1)
            s_dma.masked = (v & 4) != 0;
        break;
    case 0x0b:
        if ((v & 3) == 1)
            s_dma.mode = v;
        break;
    case 0x0c:
        s_dma.flip = false;
        break;
    default:
        break;
    }
}

/* ---- EMS: 4.0's calls the driver makes, the pages copied in and out of the frame */

struct Ems {
    std::vector<std::vector<uint8_t>> handles[256]; /* by handle: its pages */
    bool used[256];
    struct Map {
        int handle = -1, page = -1;
    } frame[4];
    std::vector<Map> saved[256];
} s_ems;

void ems_unmap(int phys)
{
    Ems::Map &m = s_ems.frame[phys];
    if (m.handle >= 0)
        memcpy(s_ems.handles[m.handle][m.page].data(), g_mem + EMS_FRAME * 16 + phys * 0x4000, 0x4000);
    m = Ems::Map();
}

void ems_map(int phys, int handle, int page)
{
    ems_unmap(phys);
    if (handle < 0)
        return;
    memcpy(g_mem + EMS_FRAME * 16 + phys * 0x4000, s_ems.handles[handle][page].data(), 0x4000);
    s_ems.frame[phys] = {handle, page};
}

/* ---- the CPU */

#define R(x) (s_emu->x86.R_##x)

void set_carry(bool on)
{
    if (on)
        R(FLG) |= 1;
    else
        R(FLG) &= ~1u;
}

std::string dos_string(uint16_t seg, uint16_t off)
{
    std::string s;
    for (uint32_t a = (uint32_t)seg * 16 + off; a < MEM_SIZE && g_mem[a] && s.size() < 128; a++)
        s += (char)g_mem[a];
    return s;
}

uint16_t s_dta_seg, s_dta_off;
int s_find_index;
std::string s_find_pattern;

bool find_next()
{
    char name[13];
    uint32_t size;
    if (dos_find(s_find_pattern.c_str(), &s_find_index, name, &size) != 0)
        return false;
    uint8_t *dta = g_mem + (uint32_t)s_dta_seg * 16 + s_dta_off;
    dta[0x15] = 0x20;
    memset(dta + 0x16, 0, 4);
    memcpy(dta + 0x1a, &size, 4);
    memset(dta + 0x1e, 0, 13);
    memcpy(dta + 0x1e, name, strlen(name));
    return true;
}

void int21()
{
    uint8_t ah = R(AH);
    switch (ah) {
    case 0x1a:
        s_dta_seg = R(DS);
        s_dta_off = R(DX);
        break;
    case 0x2f:
        x86emu_set_seg_register(s_emu, s_emu->x86.R_ES_SEL, s_dta_seg);
        R(BX) = s_dta_off;
        break;
    case 0x4e:
        s_find_pattern = dos_string(R(DS), R(DX));
        for (auto &ch : s_find_pattern)
            ch = (char)toupper((unsigned char)ch);
        s_find_index = 0;
        if (find_next())
            set_carry(false);
        else {
            R(AX) = 0x12;
            set_carry(true);
        }
        break;
    case 0x4f:
        if (find_next())
            set_carry(false);
        else {
            R(AX) = 0x12;
            set_carry(true);
        }
        break;
    case 0x3d: {
        int16_t h;
        int e = dos_open(dos_string(R(DS), R(DX)).c_str(), DOS_READ, &h);
        if (e) {
            R(AX) = (uint16_t)e;
            set_carry(true);
        } else {
            R(AX) = (uint16_t)h;
            set_carry(false);
        }
        break;
    }
    case 0x3e:
        dos_close((int16_t)R(BX));
        set_carry(false);
        break;
    case 0x3f: {
        uint16_t got = 0;
        uint32_t at = (uint32_t)R(DS) * 16 + R(DX);
        uint16_t n = R(CX);
        if (at + n > MEM_SIZE)
            n = (uint16_t)(MEM_SIZE - at);
        int e = dos_read((int16_t)R(BX), g_mem + at, n, &got);
        if (e) {
            R(AX) = (uint16_t)e;
            set_carry(true);
        } else {
            R(AX) = got;
            set_carry(false);
        }
        break;
    }
    case 0x42: {
        int32_t pos = 0;
        int e = dos_seek((int16_t)R(BX), (int32_t)((uint32_t)R(CX) << 16 | R(DX)), R(AL), &pos);
        if (e) {
            R(AX) = (uint16_t)e;
            set_carry(true);
        } else {
            R(AX) = (uint16_t)pos;
            R(DX) = (uint16_t)(pos >> 16);
            set_carry(false);
        }
        break;
    }
    case 0x48: {
        uint16_t largest = 0, seg = dos_alloc(R(BX), &largest);
        if (seg) {
            R(AX) = seg;
            set_carry(false);
        } else {
            R(AX) = 8;
            R(BX) = largest;
            set_carry(true);
        }
        break;
    }
    case 0x49:
        dos_free(R(ES));
        set_carry(false);
        break;
    case 0x4a: {
        uint16_t largest = 0;
        if (dos_resize(R(ES), R(BX), &largest)) {
            R(AX) = 8;
            R(BX) = largest;
            set_carry(true);
        } else
            set_carry(false);
        break;
    }
    case 0x25: {
        uint8_t n = R(AL);
        memcpy(g_mem + n * 4, &R(DX), 2);
        uint16_t ds = R(DS);
        memcpy(g_mem + n * 4 + 2, &ds, 2);
        break;
    }
    case 0x35: {
        uint16_t off, seg;
        memcpy(&off, g_mem + R(AL) * 4, 2);
        memcpy(&seg, g_mem + R(AL) * 4 + 2, 2);
        if (!off && !seg) /* nobody's: an IRET */
            seg = s_util, off = 1;
        R(BX) = off;
        x86emu_set_seg_register(s_emu, s_emu->x86.R_ES_SEL, seg);
        break;
    }
    case 0x2a:
        R(CX) = 1995;
        R(DX) = 0x0101;
        R(AL) = 0;
        break;
    case 0x2c: {
        uint64_t cs = backend_now_us() / 10000;
        R(CH) = (uint8_t)(cs / 360000 % 24);
        R(CL) = (uint8_t)(cs / 6000 % 60);
        R(DH) = (uint8_t)(cs / 100 % 60);
        R(DL) = (uint8_t)(cs % 100);
        break;
    }
    case 0x2b:
    case 0x2d:
        R(AL) = 0;
        break; /* setting the date or time: not ours */
    case 0x30:
        R(AX) = 0x0005;
        break;
    default:
        log_msg(LOG_WARN, "the sound driver called int 21h %02xh (not served)", ah);
        set_carry(true);
        break;
    }
}

void int67()
{
    uint8_t ah = R(AH);
    uint16_t dx = R(DX);
    switch (ah) {
    case 0x40:
        R(AH) = 0;
        break;
    case 0x41:
        R(AH) = 0;
        R(BX) = EMS_FRAME;
        break;
    case 0x42: {
        int used = 0;
        for (auto &h : s_ems.handles)
            used += (int)h.size();
        R(AH) = 0;
        R(DX) = 512;
        R(BX) = (uint16_t)(512 - used); /* 8 MB */
        break;
    }
    case 0x43: {
        int h = 1;
        while (h < 256 && s_ems.used[h])
            h++;
        if (h == 256 || R(BX) > 512) {
            R(AH) = 0x85;
            break;
        }
        s_ems.used[h] = true;
        s_ems.handles[h].assign(R(BX), std::vector<uint8_t>(0x4000));
        R(AH) = 0;
        R(DX) = (uint16_t)h;
        break;
    }
    case 0x44: {
        int phys = R(AL), page = R(BX);
        if (phys > 3 || dx > 255 || !s_ems.used[dx]) {
            R(AH) = 0x83;
            break;
        }
        if (page == 0xffff) {
            ems_unmap(phys);
            R(AH) = 0;
            break;
        }
        if (page >= (int)s_ems.handles[dx].size()) {
            R(AH) = 0x8a;
            break;
        }
        ems_map(phys, dx, page);
        R(AH) = 0;
        break;
    }
    case 0x45:
        if (dx < 256 && s_ems.used[dx]) {
            for (int p = 0; p < 4; p++)
                if (s_ems.frame[p].handle == dx)
                    s_ems.frame[p] = Ems::Map();
            s_ems.used[dx] = false;
            s_ems.handles[dx].clear();
        }
        R(AH) = 0;
        break;
    case 0x46:
        R(AX) = 0x0040;
        break;
    case 0x47:
        if (dx < 256)
            s_ems.saved[dx].assign(s_ems.frame, s_ems.frame + 4);
        R(AH) = 0;
        break;
    case 0x48:
        if (dx < 256 && s_ems.saved[dx].size() == 4)
            for (int p = 0; p < 4; p++)
                ems_map(p, s_ems.saved[dx][p].handle, s_ems.saved[dx][p].page);
        R(AH) = 0;
        break;
    case 0x4b: {
        int n = 0;
        for (bool u : s_ems.used)
            n += u;
        R(AH) = 0;
        R(BX) = (uint16_t)n;
        break;
    }
    default:
        log_msg(LOG_WARN, "the sound driver called int 67h %02xh (not served)", ah);
        R(AH) = 0x84;
        break;
    }
}

int on_interrupt(x86emu_t *, u8 num, unsigned type)
{
    if ((type & 0xff) != INTR_TYPE_SOFT)
        return 0;
    switch (num) {
    case 0x21:
        int21();
        return 1;
    case 0x67:
        int67();
        return 1;
    case 0x2f:
        return 1; /* nothing is installed */
    case 0x1a:
        R(CX) = 0;
        R(DX) = (uint16_t)(backend_now_us() / 54925);
        R(AL) = 0;
        return 1;
    default:
        return 0; /* through the vector (the driver's own, an IRQ) */
    }
}

unsigned on_memio(x86emu_t *, u32 addr, u32 *val, unsigned type)
{
    unsigned bits = type & 0xff, n = bits == X86EMU_MEMIO_16 ? 2 : bits == X86EMU_MEMIO_32 ? 4 : 1;
    switch (type & ~0xffu) {
    case X86EMU_MEMIO_R:
    case X86EMU_MEMIO_X:
        *val = 0;
        for (unsigned i = 0; i < n; i++)
            *val |= (u32)(addr + i < MEM_SIZE ? g_mem[addr + i] : 0xff) << (8 * i);
        break;
    case X86EMU_MEMIO_W:
        for (unsigned i = 0; i < n; i++)
            if (addr + i < MEM_SIZE)
                g_mem[addr + i] = (uint8_t)(*val >> (8 * i));
        break;
    case X86EMU_MEMIO_I:
        *val = 0;
        for (unsigned i = 0; i < n; i++)
            *val |= (u32)port_in((uint16_t)(addr + i)) << (8 * i);
        break;
    case X86EMU_MEMIO_O:
        for (unsigned i = 0; i < n; i++)
            port_out((uint16_t)(addr + i), (uint8_t)(*val >> (8 * i)));
        break;
    }
    return 0;
}

/* the card's own time while the driver's code runs (the audio thread waits for the lock):
 * an instruction is a microsecond, and a DMA transfer that falls due ends and raises its IRQ
 * -- the driver times the card's IRQ with a short one at init */
uint32_t s_run_us;

void dma_advance_in_run()
{
    if (!s_dsp.playing || s_dma.masked)
        return;
    uint32_t rate = 1000000 / (256 - s_dsp.time_constant);
    if ((uint64_t)++s_run_us * rate < (uint64_t)s_dsp.left * 1000000)
        return;
    s_run_us = 0;
    bool tc;
    while (s_dsp.left) {
        dma_next_byte(&tc);
        s_dsp.left--;
    }
    if (s_dsp.autoinit)
        s_dsp.left = (uint32_t)s_dsp.block + 1;
    else
        s_dsp.playing = false;
    raise_irq();
}

/* an interrupt the card raised, delivered while the driver's code runs with IF set */
int on_code(x86emu_t *)
{
    dma_advance_in_run();
    if (s_dsp.irq_pending && (R(FLG) & 0x200) && !(s_pic_mask & (1 << SB_IRQ))) {
        s_dsp.irq_pending = false;
        x86emu_intr_raise(s_emu, (u8)(8 + SB_IRQ), INTR_TYPE_SOFT, 0); /* (a type of 0 is none) */
    }
    return 0;
}

void push(uint16_t v)
{
    R(SP) = (uint16_t)(R(SP) - 2);
    uint32_t a = (uint32_t)R(SS) * 16 + R(SP);
    memcpy(g_mem + a, &v, 2);
}

/* run from cs:ip until it returns to our HLT: a far call (args pushed as C pushes them) or an
 * interrupt (iret); the AX it leaves */
uint16_t run(uint16_t cs, uint16_t ip, const uint16_t *args, int n, bool interrupt)
{
    x86emu_set_seg_register(s_emu, s_emu->x86.R_SS_SEL, s_util);
    R(SP) = (uint16_t)(UTIL_PARAS * 16 - 2);
    for (int i = n - 1; i >= 0; i--)
        push(args[i]);
    if (interrupt)
        push(0x0202);
    push(s_util);
    push(0);
    x86emu_set_seg_register(s_emu, s_emu->x86.R_CS_SEL, cs);
    R(IP) = ip;
    x86emu_set_seg_register(s_emu, s_emu->x86.R_DS_SEL, g_ds);
    x86emu_set_seg_register(s_emu, s_emu->x86.R_ES_SEL, g_ds);
    R(FLG) = 0x0202;
    s_run_us = 0;
    for (int waits = 0;; waits++) {
        s_emu->max_instr = s_emu->x86.R_TSC + 50000000; /* (its count of every instruction run) */
        unsigned why = x86emu_run(s_emu, X86EMU_RUN_MAX_INSTR);
        if (R(CS) == s_util && R(IP) == 1) /* our HLT (IP past it) */
            break;
        if (!(why & X86EMU_RUN_MAX_INSTR) && s_dsp.irq_pending && waits < 100)
            continue; /* its own HLT, waiting for the IRQ it asked for */
        log_msg(LOG_WARN, "the sound driver did not return (%04x:%04x); sound off", R(CS), R(IP));
        s_active = false;
        break;
    }
    return R(AX);
}

uint16_t call(int entry, const uint16_t *args, int n)
{
    if (!s_active)
        return 0;
    /* control (1): the game's request, an effect's if its id has 0x40; poll (3) and tick (4):
     * the driver playing its tune */
    Run was = s_run;
    if (entry == 1 && n)
        s_run = args[0] & 0x40 ? RUN_EFFECT : RUN_MUSIC;
    else if (entry == 3 || entry == 4)
        s_run = RUN_MUSIC;
    else
        s_run = RUN_OTHER;
    uint16_t r = run(s_cs, s_entry[entry], args, n, false);
    s_run = was;
    return r;
}

/* the card's IRQ, between the driver's calls (the audio thread's) */
void deliver_irq()
{
    if (!s_dsp.irq_pending || (s_pic_mask & (1 << SB_IRQ)))
        return;
    s_dsp.irq_pending = false;
    uint16_t off, seg;
    memcpy(&off, g_mem + (8 + SB_IRQ) * 4, 2);
    memcpy(&seg, g_mem + (8 + SB_IRQ) * 4 + 2, 2);
    Run was = s_run;
    s_run = RUN_OTHER; /* (the playback goes on: whose it is stays) */
    if (seg || off)
        run(seg, off, nullptr, 0, true);
    s_run = was;
}

/* ---- the audio thread */

uint32_t s_timer_acc; /* 1193182 Hz clocks toward the next timer step */
int s_divider = 5;
bool s_tick_due; /* the polls' answer, the original's 92f4: tick the driver */

void timer_step()
{
    /* the original's handler, at every other interrupt of its 608.8 Hz (machine.cpp) */
    if (s_tick_due)
        call(4, nullptr, 0);
    if (--s_divider == 0) {
        s_divider = 5;
        if (DW(0x92f6)) {
            /* a poll that answers 0 changes nothing; above 0 the ticks start, below they stop
             * (ASOUND's first poll answers -1, its others 0) */
            int16_t r = (int16_t)call(3, nullptr, 0);
            if (r)
                s_tick_due = r > 0;
        }
    }
}

int32_t scaled(int32_t v, int32_t gain)
{
    return (int32_t)((int64_t)v * gain / 32768);
}

/* a sample: the OPL2's and the DSP's, each at its volume, clipped */
int16_t mix(int32_t opl, int32_t dsp, bool dsp_music, int32_t music, int32_t sound)
{
    int32_t v = scaled(opl, music) + scaled(dsp, dsp_music ? music : sound);
    return (int16_t)(v > 32767 ? 32767 : v < -32768 ? -32768 : v);
}

void fill(int16_t *out, int frames)
{
    std::lock_guard<std::mutex> hold(s_lock);
    const int32_t music = s_gain_music.load(std::memory_order_relaxed);
    const int32_t sound = s_gain_sound.load(std::memory_order_relaxed);
    const uint32_t step = 2 * 0x7a8; /* the PIT's clocks per handler run */
    const uint32_t rate = OPL_CLOCK / 72;
    for (int i = 0; i < frames; i++) {
        if (s_active) {
            s_timer_acc += 1193182;
            while (s_timer_acc >= step * rate) {
                s_timer_acc -= step * rate;
                timer_step();
            }
        }
        ymfm::ym3812::output_data o;
        s_opl->generate(&o);
        s_opl_flipped = 0;
        if (s_dsp.playing && !s_dma.masked) {
            uint32_t sb_rate = 1000000 / (256 - s_dsp.time_constant);
            s_dsp.phase += (uint32_t)(((uint64_t)sb_rate << 16) / rate);
            while (s_dsp.phase >= 0x10000 && s_dsp.playing) {
                s_dsp.phase -= 0x10000;
                bool tc;
                uint8_t b = dma_next_byte(&tc);
                s_dsp.level = (int16_t)((b - 128) << 7);
                if (--s_dsp.left == 0) {
                    if (s_dsp.autoinit)
                        s_dsp.left = (uint32_t)s_dsp.block + 1;
                    else {
                        s_dsp.playing = false;
                        s_dsp.level = 0; /* (the DAC holds its last value: silence, not a click) */
                    }
                    raise_irq();
                }
            }
        }
        int32_t dsp = s_dsp.speaker ? s_dsp.level : 0;
        bool dsp_music = s_dsp_music;
        if (s_dsp.irq_pending && s_active)
            deliver_irq();
        out[i] = mix(o.data[0], dsp, dsp_music, music, sound);
    }
}

} // namespace

/* ---- machine.cpp's (soundcard.h) */

extern "C" void soundcard_disable(void)
{
    s_disabled = true;
}

/* a volume's gain: the square of its share, so that the ear hears each step alike (50%: a quarter,
 * -12 dB; 10%: -40 dB) */
static int32_t gain_of(int percent)
{
    percent = percent < 0 ? 0 : percent > 100 ? 100 : percent;
    return (int32_t)(32768 * percent * percent / 10000);
}

extern "C" void soundcard_set_volume(int music, int sound)
{
    s_gain_music.store(gain_of(music), std::memory_order_relaxed);
    s_gain_sound.store(gain_of(sound), std::memory_order_relaxed);
}

extern "C" int16_t soundcard_mix(int32_t opl, int32_t dsp, int dsp_music)
{
    return mix(opl, dsp, dsp_music != 0, s_gain_music.load(), s_gain_sound.load());
}

extern "C" uint16_t soundcard_load(const char *path)
{
    if (s_disabled || !backend_audio_available())
        return 0;
    /* ...\#SOUND.COL with the configured letter: N (no card) stays silent, any other is A */
    std::string p = path;
    size_t slash = p.find_last_of("\\/:");
    size_t at = slash == std::string::npos ? 0 : slash + 1;
    if (at < p.size() && (p[at] == 'N' || p[at] == 'n'))
        return 0;
    if (at < p.size())
        p[at] = 'A';
    int16_t h;
    if (dos_open(p.c_str(), DOS_READ, &h) != 0)
        return 0;
    std::vector<uint8_t> f;
    uint8_t buf[4096];
    uint16_t got;
    while (dos_read(h, buf, sizeof buf, &got) == 0 && got)
        f.insert(f.end(), buf, buf + got);
    dos_close(h);
    if (f.size() < 0x20 || f[0] != 'M' || f[1] != 'Z')
        return 0;
    auto w = [&](size_t o) { return (uint16_t)(f[o] | f[o + 1] << 8); };
    uint32_t hdr = (uint32_t)w(8) * 16;
    uint32_t size = (uint32_t)(w(4) - (w(2) ? 1 : 0)) * 512 + w(2) - hdr;
    if (hdr + size > f.size())
        size = (uint32_t)f.size() - hdr;
    uint16_t paras = (uint16_t)((size + 15) / 16 + w(0x0a));
    uint16_t largest;
    std::lock_guard<std::mutex> hold(s_lock);
    s_block = dos_alloc(paras, &largest);
    s_util = s_block ? dos_alloc(UTIL_PARAS, &largest) : 0;
    if (!s_block || !s_util) {
        if (s_block)
            dos_free(s_block);
        return 0;
    }
    uint8_t *img = g_mem + (uint32_t)s_block * 16;
    memset(img, 0, (size_t)paras * 16);
    memcpy(img, f.data() + hdr, size);
    for (int i = 0; i < w(6); i++) {
        uint32_t r = w(0x18) + 4u * i;
        uint32_t a = (uint32_t)w(r + 2) * 16 + w(r);
        uint16_t v;
        memcpy(&v, img + a, 2);
        v = (uint16_t)(v + s_block);
        memcpy(img + a, &v, 2);
    }
    uint8_t *util = g_mem + (uint32_t)s_util * 16;
    util[0] = 0xf4; /* hlt */
    util[1] = 0xcf; /* iret */
    /* EMS: its device name where int 67h points */
    memcpy(g_mem + EMS_DEVICE * 16 + 0x0a, "EMMXXXX0", 8);
    g_mem[EMS_DEVICE * 16] = 0xcf;
    uint16_t v67[2] = {0, EMS_DEVICE};
    memcpy(g_mem + 0x67 * 4, v67, 4);
    if (!s_emu) {
        s_emu = x86emu_new(X86EMU_PERM_RWX, X86EMU_PERM_RW);
        x86emu_set_memio_handler(s_emu, on_memio);
        x86emu_set_intr_handler(s_emu, on_interrupt);
        x86emu_set_code_handler(s_emu, on_code);
        s_opl = new ymfm::ym3812(s_opl_host);
    }
    s_opl->reset();
    memset(s_opl_keys, 0, sizeof s_opl_keys);
    s_opl_flipped = 0;
    s_dsp = Dsp();
    s_dma = Dma();
    s_cs = *(uint16_t *)(img + 0x28);
    for (int i = 0; i < 5; i++)
        s_entry[i] = *(uint16_t *)(img + 0x32 + 2 * i);
    s_active = true;
    return s_block;
}

extern "C" uint16_t soundcard_call(int entry, const uint16_t *args, int n)
{
    std::lock_guard<std::mutex> hold(s_lock);
    return call(entry, args, n);
}

extern "C" void soundcard_start(void)
{
    static bool started;
    if (s_active && !started)
        started = backend_audio_start(OPL_CLOCK / 72, fill) == 0;
}

extern "C" void soundcard_free(void)
{
    std::lock_guard<std::mutex> hold(s_lock);
    s_active = false;
    s_tick_due = 0;
    if (s_util)
        dos_free(s_util);
    s_util = 0;
    s_block = 0;
}

extern "C" int soundcard_active(void)
{
    return s_active;
}
