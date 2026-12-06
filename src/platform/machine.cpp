/* machine.cpp -- the PC the game ran on: what its assembly did (platform.h), for every build.
 * The screen is drawn into the original's video memory (A000) in g_mem; the host's side -- the
 * keyboard, the clock, the mouse's movements, showing the screen -- is a backend's (backend.h:
 * headless.cpp for the tests, sdl.cpp for a window). There is no sound card (-C:N) and no XMS
 * or upper memory.
 *
 * The assembly modules kept their state in the data segment, and the tests compare it byte for
 * byte: each function here writes what its module wrote there. Only the hardware (ports,
 * interrupt vectors, the drivers' own calls) is left out. What the interrupts did between the
 * game's calls -- the timer's counts and hook, the mouse driver's movement handler -- runs at
 * the game's polling places (platform_poll), when the backend says time passed or the mouse
 * moved: with the tests' virtual clock and the headless backend, never.
 *
 * The run's settings (port_configure) come from the caller: tests/lockstep pins the seed and
 * gives the oracle's clock. */
#define MSC_IMPL /* the native C library, not the game's */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "port.h"
#include "lib/lib.h"
#include "run.h"
#include "backend.h"
#include "soundcard.h"
#include "debug_env.h"
#include "log.h"

/* the modules' cells in the data segment, by address */
#define DW(off) (*(uint16_t *)(g_dgroup + (off)))
#define DB(off) (*(uint8_t *)(g_dgroup + (off)))

/* seg:off as the 16-bit machine addresses it (the offset wraps in its segment) */
static uint8_t *lin(uint16_t seg, uint16_t off)
{
    return g_mem + ((uint32_t)seg << 4) + off;
}

/* a far code address's segment in one of the assembly modules (its frame, load relative) */
static uint16_t code_seg(uint16_t frame)
{
    return (uint16_t)(g_ds - DGROUP_SEG + frame);
}

static int s_virtual_clock = 1;
static int32_t s_seed = -1;
static int s_int8_ours;     /* INT 8 is the timer driver's (timer_install) */
static int s_mouse_handler; /* the mouse driver calls mouse_event (int 33h 14h) */
static void mouse_event(uint16_t cx, uint16_t dx);
static void run_timer(void);
#define DL(off) (*(uint32_t *)(g_dgroup + (off)))

extern "C" void port_configure(int virtual_clock, int32_t seed)
{
    s_virtual_clock = virtual_clock;
    s_seed = seed;
}

/* a tick read is a polling place: the time that passed since the last one is applied first */
extern "C" int platform_virtual_clock(void)
{
    platform_poll();
    return s_virtual_clock;
}

/* PORT_TICKLOG=from,to: every tick read in that range, with its callers (to stderr) */
static void ticklog(int32_t t)
{
    static int32_t lo = 1, hi = 0; /* off unless asked for */
    static int checked;
    if (!checked) {
        checked = 1;
        if (const char *e = debug_env(ENV_PORT_TICKLOG))
            sscanf(e, "%i,%i", &lo, &hi);
    }
    if (t < lo || t > hi)
        return;
    fprintf(stderr, "T %08x", (unsigned)t);
    mem_callers(stderr, 0, 9);
    fputc('\n', stderr);
}

extern "C" int32_t platform_vtick(void)
{
    int32_t *t = (int32_t *)(g_dgroup + 0x92e8);
    *t += 1;
    ticklog(*t);
    return *t;
}

extern "C" int32_t platform_seed(void)
{
    return s_seed;
}

extern "C" int32_t platform_ticks(void)
{
    return *(int32_t *)(g_dgroup + 0x92e8);
}

extern "C" int32_t platform_wall_time(void)
{
    if (s_virtual_clock || !backend_realtime())
        return -1;
    return (int32_t)::time(nullptr);
}

extern "C" void platform_exit(int16_t code)
{
    throw PortExit{code};
}

/* ---------------------------------------------------------------- keyboard: the backend's */

extern "C" uint16_t bios_key_peek(void)
{
    platform_poll();
    return backend_key_peek();
}

extern "C" uint16_t bios_key_read(void)
{
    return backend_key_read();
}

/* ---------------------------------------------------------------- timer
 *
 * The original's timer driver (the assembly module at frame 0a29) takes INT 8 and programs the
 * PIT with divisor 7A8h: 1193182 / 1960 = 608.8 interrupts a second. Its handler:
 *   - counts every interrupt in 8338 (a long) and returns on the odd ones: 304.4 Hz;
 *   - (on its own stack) calls the sound driver's tick when 92f4 says so;
 *   - 0376 divides by 5: at zero (reloaded with 5) it polls the sound driver if 92f6 asks, then
 *     counts the game's tick, 92e8 (a long): 60.9 a second, the count get_ticks reads;
 *     then, with a hook (92f0 not 0) that is not already running (92f2), counts 0377 down
 *     (at zero sets 92ec) and calls the hook (92e4, far) with 92f2 set, and returns without
 *     the BIOS; a running hook only counts 92ee;
 *   - the BIOS's INT 8 is chained when 0377 (counted down at every game tick without the hook)
 *     reaches zero, or at the next interrupt after the hook's count set 92ec: 0377 back to 3,
 *     NumLock's state (bit 5 of 0040:0017) cleared, and the BIOS counts 0040:006C -- every
 *     third game tick, 20.3 Hz while the driver is in.
 * Without the driver (before timer_install, after timer_remove) the PIT runs at the BIOS's
 * 18.2 Hz and only the BIOS counts.
 *
 * Here the interrupts run at the polling places (platform_poll): as many as the PIT's rate
 * gives for the backend's time since the last poll, each in order, with the same effects. With
 * the tests' virtual clock (or the headless backend, where no time passes) none run, as in the
 * tests' original, whose tick functions count reads instead.
 *
 * Its cells: 0376/0377 the interrupt's dividers, 0378, 0379 "installed", 8338 the interrupt's
 * own count, 92e4 the hook (far code), 92e8 the game's tick count, 92ec/92ee/92f2 the hook's
 * due / late / running flags, 92f0 the hook's seg|off (0: none), 92f4 the sound driver's last
 * poll, 92f6 "poll the sound driver". */

extern "C" void timer_install(void)
{
    DW(0x92f6) = 0;
    DW(0x92f4) = 0;
    DB(0x376) = 1;
    DB(0x377) = 1;
    DB(0x378) = 1;
    DW(0x92e8) = 0;
    DW(0x92ea) = 0;
    DW(0x8338) = 0;
    DW(0x833a) = 0;
    DW(0x92f2) = 0;
    /* int 21h 35h/25h: INT 8 to the driver, the old vector kept in its code segment */
    s_int8_ours = 1;
    timer_rate(0x7a8);
    DW(0x267c) = g_ds; /* g_tick_ptr: DGROUP:92E8 */
    DW(0x267a) = 0x92e8;
    DW(0x379) = 0xffff;
}

extern "C" void timer_remove(void)
{
    if (DW(0x379) != 0) {
        /* int 21h 25h: the old INT 8 back */
        s_int8_ours = 0;
        timer_rate(0);
        DW(0x267c) = 0x40; /* g_tick_ptr: the BIOS's count, 0040:006C */
        DW(0x267a) = 0x6c;
    }
    DW(0x379) = 0;
}

extern "C" void timer_poll_sound(int16_t on)
{
    DW(0x92f6) = (uint16_t)on;
    DW(0x92f4) = 0;
}

extern "C" void timer_set_hook(void (*hook)(void))
{
    uint32_t v = mem_code_of((const void *)hook); /* les di: the hook's far address */
    DW(0x92e4) = (uint16_t)v;
    DW(0x92e6) = (uint16_t)(v >> 16);
    DW(0x92f2) = 0;
    DW(0x92ee) = 0;
    DW(0x92ec) = 0;
    DW(0x92f0) = (uint16_t)((uint16_t)v | (uint16_t)(v >> 16));
}

/* the PIT's channel 0: its divisor (0 is 65536) as the port writes set it, and its count read
 * back through a latch (43h <- 00h, then 40h low and high) */
static uint32_t s_pit_divisor = 0x10000;
static uint16_t s_pit_new, s_pit_latch;
static uint8_t s_pit_write_hi, s_pit_read_hi, s_pit_latched;
static uint64_t s_pit_clock; /* the PIT's input clocks at the last poll */
static uint32_t s_pit_phase; /* clocks into the current period */

static uint64_t pit_clock_now(void)
{
    uint64_t us = backend_now_us();
    return us / 1000000 * 1193182 + us % 1000000 * 1193182 / 1000000;
}

static uint16_t pit_count(void)
{
    uint64_t into = (s_pit_phase + (pit_clock_now() - s_pit_clock)) % s_pit_divisor;
    return (uint16_t)(s_pit_divisor - into);
}

static void pit_write(uint16_t port, uint8_t value)
{
    if (port == 0x43) {
        if (value >> 6)
            return;                    /* channels 1 and 2 */
        if (((value >> 4) & 3) == 0) { /* latch */
            s_pit_latch = pit_count();
            s_pit_latched = 1;
            s_pit_read_hi = 0;
        } else
            s_pit_write_hi = 0;
        return;
    }
    if (!s_pit_write_hi) {
        s_pit_new = value;
        s_pit_write_hi = 1;
        return;
    }
    s_pit_new = (uint16_t)(s_pit_new | value << 8);
    s_pit_write_hi = 0;
    /* the new rate from now (what was due at the old one runs at the next poll's catch-up,
     * not here: a fraction of a period is lost) */
    s_pit_divisor = s_pit_new ? s_pit_new : 0x10000;
    s_pit_clock = pit_clock_now();
    s_pit_phase = 0;
}

static uint8_t pit_read(void)
{
    if (!backend_realtime())
        return 0;
    uint16_t v = s_pit_latched ? s_pit_latch : pit_count();
    if (!s_pit_read_hi) {
        s_pit_read_hi = 1;
        return (uint8_t)v;
    }
    s_pit_read_hi = 0;
    s_pit_latched = 0;
    return (uint8_t)(v >> 8);
}

/* the BIOS's INT 8: the day's tick count (0040:006C, midnight at 1800B0h sets 0040:0070) and the
 * diskette motor's count (0040:0040, the motor off at zero) */
static void bios_int8(void)
{
    uint32_t t;
    memcpy(&t, g_mem + 0x46c, 4);
    if (++t >= 0x1800b0) {
        t = 0;
        g_mem[0x470] = 1;
    }
    memcpy(g_mem + 0x46c, &t, 4);
    if (g_mem[0x440] != 0 && --g_mem[0x440] == 0)
        g_mem[0x43f] &= 0xf0;
}

/* one timer interrupt: the driver's handler (0004) when it has INT 8, else the BIOS's */
static void timer_interrupt(void)
{
    if (!s_int8_ours) {
        bios_int8();
        return;
    }
    DL(0x8338) += 1;
    if (DW(0x8338) & 1)
        return;
    /* (92f4: the sound driver's tick, 1059:0067 -- no driver) */
    if (--DB(0x376) != 0) {
        if (DW(0x92ec) == 0)
            return;
        DW(0x92ec) = 0;
        goto chain;
    }
    DB(0x376) = 5;
    /* (92f6: the sound driver's poll, 1059:0063 -- no driver: AX = 0, 92f4 kept) */
    DL(0x92e8) += 1;
    if (DW(0x92f0) != 0) {
        if (DW(0x92f2) == 0) {
            if (--DB(0x377) == 0)
                DW(0x92ec) = 0xffff;
            DW(0x92f2) = 1;
            void (*hook)(void) = (void (*)(void))mem_code((uint32_t)DW(0x92e6) << 16 | DW(0x92e4));
            hook();
            DW(0x92f2) = 0;
            return;
        }
        DW(0x92ee) += 1;
    }
    if (--DB(0x377) != 0)
        return;
chain:
    DB(0x377) = 3;
    g_mem[0x417] &= 0xdf; /* NumLock off */
    bios_int8();          /* jmp far to the old INT 8 */
}

/* the interrupts the PIT gave since the last poll (at most a second's: a host that stopped the
 * program does not make the game race to catch up) */
static void run_timer(void)
{
    uint64_t now = pit_clock_now();
    uint64_t total = s_pit_phase + (now - s_pit_clock);
    s_pit_clock = now;
    uint64_t n = total / s_pit_divisor;
    s_pit_phase = (uint32_t)(total % s_pit_divisor);
    uint64_t cap = 1193182 / s_pit_divisor + 1;
    if (n > cap)
        n = cap;
    while (n--)
        timer_interrupt();
}

/* a polling place of the game: the backend's events, the timer interrupts that fell due, the
 * mouse driver's movement handler. Not reentered (the timer's hook reads the ticks). */
static int s_polling;

extern "C" void platform_poll(void)
{
    if (s_polling)
        return;
    struct Guard {
        Guard() { s_polling = 1; }
        ~Guard() { s_polling = 0; }
    } guard;
    backend_poll();
    if (!s_virtual_clock && backend_realtime())
        run_timer();
    uint16_t x, y;
    if (backend_mouse_moved(&x, &y) && s_mouse_handler)
        mouse_event(x, y);
}

/* ---------------------------------------------------------------- I/O ports */

static uint8_t s_dac[768];
static uint16_t s_dac_write, s_dac_read; /* byte positions: index * 3 + component */

extern "C" uint8_t platform_inb(uint16_t port)
{
    switch (port) {
    case 0x3c9: {
        uint8_t v = s_dac[s_dac_read % 768];
        s_dac_read = (uint16_t)((s_dac_read + 1) % 768);
        return v;
    }
    case 0x3da: /* the retrace: the backend's */
        return backend_input_status();
    case 0x40:
        return pit_read();
    default:
        return 0;
    }
}

extern "C" void platform_outb(uint16_t port, uint8_t value)
{
    switch (port) {
    case 0x3c7:
        s_dac_read = (uint16_t)(value * 3);
        break;
    case 0x3c8:
        s_dac_write = (uint16_t)(value * 3);
        break;
    case 0x3c9:
        s_dac[s_dac_write % 768] = value & 0x3f;
        s_dac_write = (uint16_t)((s_dac_write + 1) % 768);
        break;
    case 0x40:
    case 0x43:
        pit_write(port, value);
        break;
    default:
        break;
    }
}

extern "C" const uint8_t *platform_dac(void)
{
    return s_dac;
}

/* ---------------------------------------------------------------- mouse and software cursor
 *
 * The mouse module (frame 0a58). In mode 13h it draws its own 16x16 cursor (the shape at DS:06D4,
 * FFh transparent): the screen under it saved at A000:FA00 (16 bytes a row), the cursor over
 * that composed at A000:FB00, both in video memory past the screen. Its cells:
 *   0586:0588 the cursor's top left in video memory, 058a frozen (byte), 058b moved while
 *   frozen (byte, set by the event handler only), 058c its x, 0590/0592 the hotspot, 0594/0596
 *   the clipped top left, 0598/0599 the shifts from driver to pixel coordinates (bytes), 059a
 *   "do not halve x", 059c/059e the position the handler saw while frozen, 05a0/05a2 the rows
 *   and columns shown, 05a4/05a6 the columns and rows cut at the left and top, 05a8 the shown
 *   part's offset in the 16x16 buffers, 05ab (byte), 05ac:05ae the surface (the screen port's
 *   bits), 05b0 its width, 05b2/05b6 05b4/05b8 the clip's x0/y0 x1/y1, 05ba/05bc the origin,
 *   05be/05c0 its offset (and plus the surface's), 05c2/05c4 the clip's pixel address and x,
 *   05c6/05c8/05ca what cursor_into_port saved (rows:cols, buffer offset, surface offset);
 *   07da-07e2 the code paths for mode 13h (offsets in the module); 83ac the mouse is on,
 *   92f8 the software cursor, 92fa buttons always or'd in, 92fc/92fe the position,
 *   9300 g_cursor_port (16 x 16 at DS:06D4) and 9308 the mode, a899 the hide count (byte:
 *   0 shown, FFh hidden once, ...). */

/* the module's row copy (0518): `rows` rows (a byte: 0 is 256) of `cols` bytes */
static void cur_copy(uint16_t sseg, uint16_t si, uint16_t sstride, uint16_t dseg, uint16_t di,
                     uint16_t dstride, uint16_t rows_cols)
{
    uint8_t rows = (uint8_t)(rows_cols >> 8), cols = (uint8_t)rows_cols;
    do {
        for (uint16_t c = 0; c < cols; c++)
            *lin(dseg, (uint16_t)(di + c)) = *lin(sseg, (uint16_t)(si + c));
        si = (uint16_t)(si + sstride);
        di = (uint16_t)(di + dstride);
    } while (--rows);
}

static uint16_t cur_rows_cols(void)
{
    return (uint16_t)(DB(0x5a0) << 8 | DB(0x5a2));
}

/* the shape the cursor is drawn with: the game's own (g_cursor_port, DS:06D4), or in its place
 * OpenCol's action cursor (action_cursor.h), which shares its hotspot and is never written into
 * the game's memory */
static const uint8_t *cur_shape(void)
{
    if (DW(0x590) == 0 && DW(0x592) == 0) /* the hotspot of "TO" and of every action cursor */
        if (const uint8_t *s = action_cursor_shape((int16_t)DW(0x92fc), (int16_t)DW(0x92fe)))
            return s;
    return g_dgroup + 0x6d4;
}

/* 052d: the cursor over the saved screen (FA00) into FB00 */
static void cur_compose(void)
{
    if (screen_is_map()) /* the wide view's map: the window draws the cursor */
        return;
    uint16_t es = DW(0x586);
    const uint8_t *shape = cur_shape();
    for (uint16_t i = 0; i < 0x100; i++) {
        uint8_t al = shape[i];
        if (al == 0xff)
            al = *lin(es, (uint16_t)(0xfa00 + i));
        *lin(es, (uint16_t)(0xfb00 + i)) = al;
    }
}

/* 042d (and 043a): the saved screen back over the cursor */
static void cur_erase(void)
{
    if (screen_is_map())
        return;
    cur_copy(DW(0x586), (uint16_t)(0xfa00 + DW(0x5a8)), 0x10, DW(0x586), DW(0x588), 0x140, cur_rows_cols());
}

/* 0456 (and 04cc): the cursor at the position, clipped to the screen; the screen under it saved */
static void cur_draw(void)
{
    DW(0x5a4) = 0;
    DW(0x5a6) = 0;
    uint16_t cx = (uint16_t)(DW(0x92fc) - DW(0x590));
    if (cx & 0x8000) {
        cx = (uint16_t)-cx;
        DW(0x5a4) = cx;
        cx = 0;
    }
    DW(0x594) = cx;
    uint16_t dx = (uint16_t)(DW(0x92fe) - DW(0x592));
    if (dx & 0x8000) {
        dx = (uint16_t)-dx;
        DW(0x5a6) = dx;
        dx = 0;
    }
    DW(0x596) = dx;
    uint16_t ax = 0x10;
    if ((int16_t)dx > 0xb8)
        ax = (uint16_t)(0xc8 - dx);
    DW(0x5a0) = (uint16_t)(ax - DW(0x5a6));
    ax = 0x10;
    if ((int16_t)cx > 0x130)
        ax = (uint16_t)(0x140 - cx);
    DW(0x5a2) = (uint16_t)(ax - DW(0x5a4));
    uint16_t di = (uint16_t)(dx * 320 + cx); /* vga_pixel_address */
    DW(0x586) = 0xa000;
    DW(0x588) = di;
    DW(0x58c) = cx;
    DW(0x5a8) = (uint16_t)(0x10 * DW(0x5a6) + DW(0x5a4));
    if (screen_is_map()) /* the wide view's map: the window draws the cursor */
        return;
    cur_copy(0xa000, di, 0x140, 0xa000, (uint16_t)(0xfa00 + DW(0x5a8)), 0x10, cur_rows_cols());
    cur_compose();
    cur_copy(0xa000, (uint16_t)(0xfb00 + DW(0x5a8)), 0x10, 0xa000, DW(0x588), 0x140, cur_rows_cols());
}

/* 026c cursor_redraw_at, the event handler's redraw at driver position cx, dx. (On its own
 * stack at DS:05CC-06CC, with 06CE/06D0/06D2 its saved SS:SP and busy flag: not reproduced,
 * since only a mouse event leads here.) */
static void cur_redraw_at(uint16_t cx, uint16_t dx)
{
    cur_erase();
    DW(0x92fc) = (uint16_t)(cx >> (DB(0x598) & 0x1f));
    DW(0x92fe) = dx;
    cur_draw();
}

extern "C" void mouse_init(int16_t on, int16_t mode)
{
    video_set_mode(mode, 0);
    DW(0x9300) = 0x10; /* g_cursor_port: 16 x 16 at DGROUP:06D4 */
    DW(0x9302) = 0x10;
    DW(0x9304) = 0x6d4;
    DW(0x9306) = g_ds;
    DW(0x9308) = (uint16_t)mode;
    g_mouse_on = 0;
    DW(0x92f8) = 0;
    /* INT 33h's vector is set and not an iret, the reset (AX=0) answers FFFFh, then 0Fh sets
     * the mickey ratio (8, 24) and 03h is read until no button is down: a mouse. The reset
     * takes the driver's event handler away. */
    uint16_t present = 0xffff;
    backend_mouse_reset();
    s_mouse_handler = 0;
    if (!on)
        return; /* AX = g_mouse_on = 0 */
    g_mouse_on = (int16_t)present;
    DB(0xa899) = 0xff; /* hidden */
    DB(0x58a) = 0;
    DW(0x92fc) = 0xa0;
    DW(0x92fe) = 0x64;
    DW(0x92fa) = 0;
    DB(0x5ab) = 1;
    DB(0x598) = 0;
    DB(0x599) = 0;
    uint16_t ax = DW(0x9308);
    DW(0x92f8) = 0xffff;
    if (ax == 0x13) {
        if (DW(0x59a) == 0)
            DB(0x598) = 1; /* the driver's x is 0..639 */
        DW(0x7da) = 0x43a;
        DW(0x7dc) = 0x4cc;
        DW(0x7de) = 0x682;
        DW(0x7e0) = 0x70f;
        DW(0x7e2) = 0x3fa;
    } else {
        DW(0x92f8) = 0;
        if (ax == 4) {
            DB(0x598) = 1;
            return; /* (no handler) */
        }
        if (ax <= 3 || ax == 7) {
            DB(0x598) = 3;
            DB(0x599) = 3;
        }
    }
    /* with a mouse and the software cursor, int 33h 14h (mask 1: movement only) makes
     * mouse_event_handler the driver's handler: mouse_event, at the polling places */
    if (DW(0x92f8) != 0)
        s_mouse_handler = 1;
}

/* 0207 mouse_event_handler: the driver's call when the mouse moved, with its position in CX, DX.
 * Frozen, the position is kept for the thaw (and 058b says it moved); hidden, the position is
 * only stored (but not while cursor_thaw holds a899 at 80h); shown, the cursor is redrawn
 * there. (Its busy flag and own stack, 06CE-06D2, are not reproduced: polls do not nest.) */
static void mouse_event(uint16_t cx, uint16_t dx)
{
    if (DB(0x58a) != 0) {
        DB(0x58b) = 0xff;
        DW(0x59c) = cx;
        DW(0x59e) = dx;
        return;
    }
    if (DB(0xa899) != 0) {
        if (DB(0xa899) != 0x80) {
            DW(0x92fc) = (uint16_t)(cx >> (DB(0x598) & 0x1f));
            DW(0x92fe) = dx;
        }
        return;
    }
    cur_redraw_at(cx, dx);
}

extern "C" void mouse_show(void)
{
    if (DW(0x92f8) != 0) {
        uint8_t al = DB(0xa899);
        if (al != 0) {
            al++;
            if (al == 0) /* from hidden once to shown: draw it */
                cur_draw();
        }
        DB(0xa899) = al;
    } else if (g_mouse_on != 0) {
        /* int 33h 01h: the driver's cursor */
        uint8_t al = DB(0xa899);
        if (al != 0)
            DB(0xa899) = (uint8_t)(al + 1);
    }
    /* no mouse: the original stores the caller's AL in a899; its callers do not call it then */
}

extern "C" void mouse_hide(void)
{
    if (DW(0x92f8) != 0) {
        uint8_t was = DB(0xa899);
        DB(0xa899) = (uint8_t)(was - 1);
        if (was == 0) /* it was shown: take it off the screen */
            cur_erase();
    } else if (g_mouse_on != 0) {
        /* int 33h 02h */
        DB(0xa899) = (uint8_t)(DB(0xa899) - 1);
    }
}

extern "C" void mouse_set_hotspot(int16_t x, int16_t y)
{
    DW(0x590) = (uint16_t)(x & 0xf);
    DW(0x592) = (uint16_t)(y & 0xf);
}

extern "C" int16_t mouse_read(int16_t *x, int16_t *y)
{
    uint16_t bx = 0, cx = 0, dx = 0;
    bool have = false;
    platform_poll();
    /* the software cursor's position, pushed before the driver is asked: a movement the
     * driver's handler makes during the call is this read's from the next one on */
    uint16_t cx0 = DW(0x92fc), dx0 = DW(0x92fe);
    if (g_mouse_on != 0) {
        /* int 33h 03h: the buttons and the driver's position (headless: none down, the
         * middle of DOSBox's 640 x 200 range, where the reset left it), scaled by 0598/0599 */
        uint16_t px, py;
        bx = backend_mouse(&px, &py);
        /* a movement the read brought (a script's), the driver's handler before the read
         * returns */
        uint16_t mx, my;
        if (backend_mouse_moved(&mx, &my) && s_mouse_handler)
            mouse_event(mx, my);
        cx = (uint16_t)(px >> (DB(0x598) & 0x1f));
        dx = (uint16_t)(py >> (DB(0x599) & 0x1f));
        if (DW(0x92f8) == 0) {
            DW(0x92fc) = cx;
            DW(0x92fe) = dx;
        }
        have = true;
    }
    if (DW(0x92f8) != 0) { /* the software cursor's position, as pushed */
        cx = cx0;
        dx = dx0;
        have = true;
    }
    /* without a mouse the original stores CX and DX as they came: nothing to store here */
    if (have) {
        *x = (int16_t)cx;
        *y = (int16_t)dx;
    }
    return (int16_t)(bx | DW(0x92fa));
}

extern "C" void cursor_freeze(void)
{
    if (DW(0x92f8) != 0) {
        DB(0x58b) = 0;
        DB(0x58a) = 0xff;
    }
}

extern "C" void cursor_thaw(void)
{
    if (DW(0x92f8) == 0)
        return;
    uint8_t bl = DB(0xa899);
    DB(0xa899) = 0x80;
    DB(0x58a) = 0;
    if (DB(0x58b) != 0 && bl == 0) /* the mouse moved while frozen */
        cur_redraw_at(DW(0x59c), DW(0x59e));
    DB(0xa899) = bl;
}

/* the cursor into the screen port's bitmap where it overlaps the clip, so that a blit of the
 * port shows it: what was there kept at FA00 (in place of the screen's), -1 when drawn */
extern "C" int16_t cursor_into_port(void)
{
    if (DW(0x92f8) == 0 || DB(0xa899) != 0 || screen_is_map()) /* map: the window draws it */
        return 0;
    uint16_t si = (uint16_t)(0x10 - DW(0x5a4)); /* the columns shown */
    uint16_t di = (uint16_t)(0x10 - DW(0x5a6)); /* the rows shown */
    uint16_t cx = DW(0x594);
    if ((int16_t)cx > (int16_t)DW(0x5b4))
        return 0;
    uint16_t dx = (uint16_t)(cx + si - 1);
    if ((int16_t)dx < (int16_t)DW(0x5b2))
        return 0;
    uint16_t ax = DW(0x596);
    if ((int16_t)ax > (int16_t)DW(0x5b8))
        return 0;
    uint16_t bx = (uint16_t)(ax + di - 1);
    if ((int16_t)bx < (int16_t)DW(0x5b6))
        return 0;
    uint16_t row0, skip_rows, skip_cols, col0; /* [bp-0a] [bp-2] [bp-4] [bp-0c] */
    uint8_t rows, cols;                        /* [bp-6] [bp-8] */
    if ((int16_t)ax < (int16_t)DW(0x5b6)) {
        ax = (uint16_t)(ax - DW(0x5b6));
        skip_rows = (uint16_t)-ax;
        rows = (uint8_t)(ax + di);
        row0 = 0;
    } else {
        row0 = (uint16_t)(ax - DW(0x5b6));
        skip_rows = 0;
        if ((int16_t)bx > (int16_t)DW(0x5b8))
            rows = (uint8_t)(di - (uint16_t)(bx - DW(0x5b8)));
        else
            rows = (uint8_t)di;
    }
    if ((int16_t)cx < (int16_t)DW(0x5b2)) {
        cx = (uint16_t)(cx - DW(0x5b2));
        skip_cols = (uint16_t)-cx;
        cols = (uint8_t)(cx + si);
        col0 = 0;
    } else {
        col0 = (uint16_t)(cx - DW(0x5b2));
        skip_cols = 0;
        if ((int16_t)dx > (int16_t)DW(0x5b4))
            cols = (uint8_t)(si - (uint16_t)(dx - DW(0x5b4)));
        else
            cols = (uint8_t)si;
    }
    /* 0682 */
    uint16_t surf = (uint16_t)(row0 * DW(0x5b0) + col0 + DW(0x5c0));
    uint16_t buf = (uint16_t)(0xfa00 + DW(0x5a8) + skip_rows * 0x10 + skip_cols);
    uint16_t rc = (uint16_t)(rows << 8 | cols);
    cur_copy(DW(0x5ac), surf, DW(0x5b0), DW(0x586), buf, 0x10, rc);
    cur_compose();
    DW(0x5c6) = rc;
    DW(0x5c8) = buf;
    DW(0x5ca) = surf;
    cur_copy(DW(0x586), (uint16_t)(buf + 0x100), 0x10, DW(0x5ac), surf, DW(0x5b0), rc);
    return -1;
}

/* what cursor_into_port drew over, back */
extern "C" void cursor_out_of_port(void)
{
    cur_copy(DW(0x586), DW(0x5c8), 0x10, DW(0x5ac), DW(0x5ca), DW(0x5b0), DW(0x5c6));
}

extern "C" void cursor_set_surface(char *bits, int16_t w)
{
    uint32_t v = mem_far_of(bits);
    DW(0x5ae) = (uint16_t)v;
    DW(0x5ac) = (uint16_t)(v >> 16);
    DW(0x5b0) = (uint16_t)w;
}

extern "C" void cursor_set_clip(int16_t x0, int16_t y0, int16_t x1, int16_t y1)
{
    DW(0x5b2) = (uint16_t)x0;
    DW(0x5b6) = (uint16_t)y0;
    DW(0x5b4) = (uint16_t)x1;
    DW(0x5b8) = (uint16_t)y1;
    DW(0x5c2) = (uint16_t)((uint16_t)y0 * 320 + (uint16_t)x0); /* vga_pixel_address */
    DW(0x5c4) = (uint16_t)x0;
}

extern "C" void cursor_set_origin(int16_t a, int16_t b)
{
    DW(0x5ba) = (uint16_t)a;
    DW(0x5bc) = (uint16_t)b;
    uint16_t ax = (uint16_t)((uint16_t)b * DW(0x5b0) + (uint16_t)a);
    DW(0x5be) = ax;
    DW(0x5c0) = (uint16_t)(ax + DW(0x5ae));
}

/* before the game changes the cursor's shape (g_cursor_port): frozen if it is shown */
extern "C" void cursor_change_begin(void)
{
    if (DW(0x92f8) != 0 && DB(0xa899) == 0)
        cursor_freeze();
}

/* after: the new shape over the saved screen, onto the screen, and thawed */
extern "C" void cursor_change_end(void)
{
    if (DW(0x92f8) != 0 && DB(0xa899) == 0) {
        cur_compose();
        if (!screen_is_map())
            cur_copy(DW(0x586), (uint16_t)(0xfb00 + DW(0x5a8)), 0x10, DW(0x586), DW(0x588), 0x140,
                     cur_rows_cols());
        cursor_thaw();
    }
}

/* ---------------------------------------------------------------- video: mode 13h at A000 */

/* int 10h AH=0: the BIOS clears video memory (all 64 KB at A000 in mode 13h) unless AL bit 7 */
static void bios_set_mode(uint8_t al)
{
    if ((al & 0x7f) == 0x13 && !(al & 0x80))
        memset(g_mem + 0xa0000, 0, 0x10000);
}

/* the vgablit module (frame 0d11): the mode in g_video_mode, set with int 10h when asked */
extern "C" void video_set_mode(int16_t mode, int16_t set)
{
    g_video_mode = mode;
    if (set)
        bios_set_mode((uint8_t)mode);
}

extern "C" void platform_int10(uint16_t ax)
{
    if ((ax >> 8) == 0) {
        bios_set_mode((uint8_t)ax);
        if ((uint8_t)ax == 3)
            log_text_mode(); /* the game leaves for DOS: what it writes next is its last word */
    }
}

/* a rectangle of a port's bitmap to the screen: the source row's address normalized to its
 * paragraph (sy * w as a 32-bit product), the rows copied by words (and a byte when w is odd);
 * with an even width the source offset is renormalized when it passes 8000h */
extern "C" void screen_blit(DosPort *port, int16_t sx, int16_t sy, int16_t dx, int16_t dy, int16_t w,
                            int16_t h)
{
    if (port_is_canvas(*port)) { /* the wide view's screen: to the front canvas (canvas.h) */
        canvas_to_front(*port, sx, sy, dx, dy, w, h);
        return;
    }
    uint16_t pw = (uint16_t)port->w;
    uint16_t si = port->off, ds = port->seg;
    uint32_t prod = (uint32_t)(uint16_t)sy * pw;
    uint16_t lo = (uint16_t)prod, hi = (uint16_t)(prod >> 16);
    ds = (uint16_t)(ds + (uint16_t)(hi << 12) + (uint16_t)((lo & 0xfff0) >> 4));
    si = (uint16_t)(si + (lo & 0xf) + (uint16_t)sx);
    uint16_t di = (uint16_t)((uint16_t)dx + (uint16_t)(320 * (uint16_t)dy));
    uint16_t width = (uint16_t)w;
    uint16_t bx = (uint16_t)(pw - width), bp = (uint16_t)(320 - width);
    uint16_t rows = (uint16_t)h;
    if (rows == 0)
        return;
    uint16_t half = (uint16_t)(width >> 1);
    if (width & 1) {
        do {
            for (uint16_t i = 0; i < 2 * half + 1; i++)
                *lin(0xa000, (uint16_t)(di + i)) = *lin(ds, (uint16_t)(si + i));
            si = (uint16_t)(si + 2 * half + 1 + bx);
            di = (uint16_t)(di + 2 * half + 1 + bp);
        } while (--rows);
        return;
    }
    if (half == 0)
        return;
    do {
        for (uint16_t i = 0; i < 2 * half; i++)
            *lin(0xa000, (uint16_t)(di + i)) = *lin(ds, (uint16_t)(si + i));
        si = (uint16_t)(si + 2 * half + bx);
        if (si & 0x8000) {
            si = (uint16_t)(si - 0x8000);
            ds = (uint16_t)(ds + 0x800);
        }
        di = (uint16_t)(di + 2 * half + bp);
    } while (--rows);
}

/* the vgacopy module (frame 0d1d): a dissolve of the 64000 bytes at src's SEGMENT:0000 to
 * dst's SEGMENT:0000 (the offsets are not passed on), every byte once in a shift register's
 * order; n sets only the pace. It starts by setting the BIOS's motor count (0040:0040) to 1
 * and waiting for the timer to count it down. (Its first call also calibrates the pace,
 * copying bytes to dst:FFFF as it times a retrace: not reproduced.) */
extern "C" void timed_copy(void *src, void *dst, int16_t n)
{
    (void)n;
    g_mem[0x440] = 0;
    memmove(lin(FP_SEG(dst), 0), lin(FP_SEG(src), 0), 0xfa00);
}

/* ---------------------------------------------------------------- sound
 *
 * With a backend that plays audio (sdl.cpp), the driver runs on an emulated Sound Blaster
 * (soundcard.cpp), its timer calls on the audio thread. Without one (the tests'), there is
 * no card, as follows.
 *
 * The loader (frame 1047) and the vectors (frame 1059). With no driver linked the five vectors
 * at DS:A654 (init, control, stop, poll, tick) all point at the loader's `xor ax,ax; retf`
 * (1047:0103), so each call returns 0. 26a2 is "a driver is linked" (byte); 26a3/26a5 the SS:SP
 * saved around DOS's load call, 26a7/26a9 its parameter block; 26ab "$sound$ ", the name the
 * block gets; 26b4 the deferred control queue, 26c4 its length, 26c5 "defer" (bytes). */

extern "C" int16_t sound_driver_load(char *path)
{
    if (uint16_t slot = soundcard_load(path))
        return (int16_t)slot; /* a backend with audio: the driver runs (soundcard.cpp) */
    uint16_t largest = 0;
    if (dos_alloc(0xffff, &largest) != 0)
        return 0; /* (never: the original keeps the block and fails) */
    uint16_t paras = (uint16_t)(largest - 2);
    uint16_t blk = dos_alloc(paras, &largest);
    if (blk == 0)
        return 0;
    memcpy(lin((uint16_t)(blk - 1), 8), g_dgroup + 0x26ab, 8); /* the MCB's name */
    DW(0x26a3) = g_ds;                                         /* SS (26a5, SP, not reproduced: masked) */
    DW(0x26a7) = blk; /* int 21h 4B03h: load at blk, relocated by blk */
    DW(0x26a9) = blk;
    /* the port runs no driver: the load fails (with -C:N there is no NSOUND.COL) and the
     * block is freed */
    dos_free(blk);
    return 0;
}

extern "C" void sound_driver_link(int16_t slot)
{
    DB(0x26a2) = 0xff;
    if (slot) {
        /* the driver's five entry offsets (at 0032) with its code segment (the word at 0028) */
        uint16_t seg = (uint16_t)slot, cs = *(uint16_t *)lin(seg, 0x28);
        for (int i = 0; i < 5; i++) {
            DW(0xa654 + 4 * i) = *(uint16_t *)lin(seg, (uint16_t)(0x32 + 2 * i));
            DW(0xa656 + 4 * i) = cs;
        }
    }
}

extern "C" void sound_driver_free(int16_t slot)
{
    if (slot && soundcard_active())
        soundcard_free();
    if (slot) {
        dos_free((uint16_t)slot);
        sound_driver_unlink();
    }
}

extern "C" void sound_driver_unlink(void)
{
    for (int i = 0; i < 5; i++) {
        DW(0xa654 + 4 * i) = 0x0103;
        DW(0xa656 + 4 * i) = code_seg(0x1047);
    }
}

extern "C" int16_t sound_driver_loaded(void)
{
    return DB(0x26a2);
}

extern "C" int16_t sound_driver_init(int16_t port, int16_t a, int16_t b, int16_t c, int16_t d, int16_t e,
                                     int16_t f)
{
    (void)port;
    (void)a;
    (void)b;
    (void)c;
    (void)d;
    (void)e;
    (void)f;
    if (!soundcard_active())
        return 0; /* through A654: no driver, 0 */
    /* CONFIG.COL's words as INSTALL writes them for "SoundBlaster (orig.)" at 220h, IRQ 7,
     * DMA 1 (key 17 of g_snd_recs): the card soundcard.cpp is */
    static const uint16_t sb[7] = {0x330, 17, 2, 0x220, 0x20, 7, 1};
    uint16_t r = soundcard_call(0, sb, 7);
    if (r == 0)
        soundcard_start();
    return (int16_t)r;
}

extern "C" void sound_driver_stop(void) /* through A65C */
{
    if (soundcard_active())
        soundcard_call(2, nullptr, 0);
}

extern "C" void sound_driver_poll(void) /* through A660 */
{
    if (soundcard_active())
        soundcard_call(3, nullptr, 0);
}

extern "C" int16_t sound_control(int16_t on)
{
    if (DB(0x26c5) == 0) { /* through A658 */
        uint16_t arg = (uint16_t)on;
        return soundcard_active() ? (int16_t)soundcard_call(1, &arg, 1) : 0; /* no driver: 0 */
    }
    /* deferred: queued (at most 8) for the module's flush */
    uint8_t n = DB(0x26c4);
    if (n >= 8)
        return n;
    DW(0x26b4 + 2 * n) = (uint16_t)on;
    DB(0x26c4) = (uint8_t)(n + 1);
    return on;
}

/* ---------------------------------------------------------------- memory and the rest */

/* stack_paint zeroes DS:[27E6] (STKHQQ, the stack's bottom) up to SP and stack_used counts
 * from there what is no longer zero: the original's stack (DS:A8B0 and up, not compared),
 * which the port uses for its own strings and frames, so neither is reproduced. */
extern "C" void stack_paint(void) {}
extern "C" int16_t stack_used(void)
{
    return 0;
}

/* The XMS modules (1100, 1103, 1107) call the driver's entry (DS:26E8), which the port does
 * not have (g_xms_ok is 0). 2770 counts the blocks taken, their segments at DS:A66A. */
extern "C" void *umb_alloc(int32_t size)
{
    (void)size;
    /* below 16 blocks the original asks the driver (function 10h); none: DX:AX = 0 */
    return nullptr;
}

extern "C" int16_t umb_free(void *p)
{
    /* the block's segment out of the table, which is searched by words (it was filled every
     * 4 bytes), then the driver's function 11h */
    uint16_t dx = FP_SEG(p), bx = 0xa66a, cx = DW(0x2770);
    if (cx != 0) {
        for (; cx != 0; cx--, bx = (uint16_t)(bx + 2))
            if (DW(bx) == dx)
                break;
        if (cx != 0) {
            for (cx--; cx != 0; cx--, bx = (uint16_t)(bx + 2))
                DW(bx) = DW((uint16_t)(bx + 2));
            DW(0x2770) = (uint16_t)(DW(0x2770) - 1);
        }
    }
    return 0;
}

extern "C" int32_t umb_free_size(void)
{
    /* 0 without XMS; with it, the driver's largest UMB (function 10h, DX = FFFFh) */
    return 0;
}

/* the criterr module's probe: the name built into a path, opened read-only with int 24h hooked;
 * -1 when it opens. Its name is its stack argument, which this signature does not carry
 * (file_exists does the same in C); nothing of DGROUP is written but its frame. */
extern "C" int16_t file_probe(void)
{
    return 0;
}
extern "C" void dos_175d_06b3(void) {}

extern "C" void port_asm_todo(const char *function)
{
    throw PortStall{function};
}

/* ---------------------------------------------------------------- opencol's additions
 *
 * Not the original's: the main menu offers the map editor where the program has it
 * (opencol; not the tests' program, whose menus stay the original's). */
extern "C" int16_t mapedit_offered(void)
{
    return (int16_t)backend_mapedit_available();
}

extern "C" int16_t mapedit_open(char *play)
{
    return (int16_t)backend_mapedit(nullptr, play, DOS_NAME_MAX);
}

extern "C" int16_t mapedit_open_map(const char *map, char *play)
{
    return (int16_t)backend_mapedit(map, play, DOS_NAME_MAX);
}

/* the wide view's mode changes (canvas.cpp): the software cursor, if shown, leaves video memory
 * when the map's canvas is shown, and is drawn there again (its background saved) when a page is */
void cursor_mode_change(bool to_map)
{
    if (!to_map) {
        /* the original's screen: its driver kept the cursor inside mode 13h's 320 x 200 (x 0..639
         * in its own units), and the cursor's code relies on it; a position on the larger map
         * would draw it past the screen, over A000:FC00, where the palette is kept */
        if ((int16_t)DW(0x92fc) > 319)
            DW(0x92fc) = 319;
        if ((int16_t)DW(0x92fe) > 199)
            DW(0x92fe) = 199;
        if ((int16_t)DW(0x59c) > 639) /* the position kept while frozen, in the driver's units */
            DW(0x59c) = 639;
        if ((int16_t)DW(0x59e) > 199)
            DW(0x59e) = 199;
    }
    if (DW(0x92f8) == 0 || DB(0xa899) != 0)
        return;
    if (to_map)
        cur_erase();
    else
        cur_draw();
}

/* the software cursor for a window that draws it itself (the wide view's map, canvas.h): 1 if
 * shown, with its top left and its 16 x 16 shape (FFh transparent) */
extern "C" int cursor_overlay(int *x, int *y, const uint8_t **shape)
{
    if (DW(0x92f8) == 0 || DB(0xa899) != 0)
        return 0;
    *x = (int16_t)(DW(0x92fc) - DW(0x590));
    *y = (int16_t)(DW(0x92fe) - DW(0x592));
    *shape = cur_shape();
    return 1;
}

/* the software cursor's hot spot in its shape (the point the mouse is at) */
extern "C" void cursor_hot_spot(int *x, int *y)
{
    *x = (int16_t)DW(0x590);
    *y = (int16_t)DW(0x592);
}
