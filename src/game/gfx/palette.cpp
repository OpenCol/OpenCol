/* gfx/palette.cpp -- the palette: the DAC, fades, colour cycling, the retrace.
 *
 * From decomp/src/root_0a0a, decomp/src/root_0ade, decomp/src/root_0c2e, decomp/src/ovl30_77ed0,
 * decomp/src/ovl30_78242. */
#include "port.h"
#include "gfx/gfx.h"
#include "data/data.h"
#include "lib/lib.h"

void cycle_start(int16_t on)
{
    int32_t now;
    int16_t i;

    now = get_ticks();
    for (i = 0; i < 8; i++)
        g_cycle_due[i] = now;
    g_cycle_colors = 0;
    for (i = 0; i < g_color_cycle.n; i++) {
        g_cycle_colors += g_color_cycle.r[i].count;
        g_color_cycle.r[i].pos = 0;
    }
    g_cycle_delay = 3;
    if (g_cycle_colors <= 16)
        g_cycle_delay = 0;
    g_water_cycling = on;
}

void cycle_tick(void)
{
    int16_t cnt;
    int16_t changed;
    int32_t now;
    uint16_t posl;
    int16_t i5;
    int16_t start;

    if (g_water_cycling == 0)
        return;
    if (++g_cycle_wait < g_cycle_delay)
        return;
    if (g_palette_busy != 0)
        return;
    now = get_ticks();
    changed = 0;
    for (i5 = 0; i5 < g_color_cycle.n; i5++) {
        if (g_color_cycle.r[i5].speed + g_cycle_due[i5] <= now) {
            g_cycle_due[i5] = now;
            cnt = g_color_cycle.r[i5].count;
            start = g_color_cycle.r[i5].start;
            posl = g_color_cycle.r[i5].pos;
            changed = 1;
            if (cnt > 1) {
                /* Rotate the range's colours up by one, all moves byte by byte downward
                 * (std): the last colour to g_cycle_rgb, colours start..start+cnt-2 up
                 * three bytes (an overlapping backward move), g_cycle_rgb to colour start. */
                uint8_t *pal = g_palette;
                uint8_t *rgb = g_cycle_rgb;
                uint16_t ax = ((cnt + start) << 1) + cnt + start;
                uint16_t bx = ((uint16_t)cnt << 1) + cnt;
                uint8_t *si = pal + ax - 1;
                uint8_t *di = rgb + 2;
                uint8_t *end = si;
                uint16_t cx;
                for (cx = 3; cx; cx--)
                    *di-- = *si--;
                di = end;
                for (cx = bx - 3; cx; cx--)
                    *di-- = *si--;
                si = rgb + 2;
                for (cx = 3; cx; cx--)
                    *di-- = *si--;
                /* cld */
                posl++;
                if (!((uint16_t)(posl) < (uint16_t)cnt))
                    posl = 0;
            }
            g_color_cycle.r[i5].pos = (uint8_t)posl;
        }
    }
    if (changed)
        set_palette_range(g_color_cycle.r[0].start, g_cycle_colors, (char *)(g_palette));
    g_cycle_wait = 0;
}

void vram_stash(int16_t save)
{
    char *p1m;
    char *p2l;
    int16_t n;

    p1m = (char *)mem_far(0xa000ff00);
    p2l = (char *)mem_far(0xa000fd50);
    n = 0x60;
    if (save)
        _fmemcpy(p1m, p2l, n);
    else
        _fmemcpy(p2l, p1m, n);
}

void set_palette(uint8_t *pal)
{
    g_palette_busy = 1;
    {
        /* The asm loads bx from g_dac_budget3 and then overwrites it with 300h: the whole
         * palette goes out in one burst after one retrace. */
        uint16_t bx = 0x300;
        uint16_t di = 0x300;
        uint8_t *si = pal;

        platform_outb(0x3c8, 0);
        do {
            while (platform_inb(0x3da) & 8)
                ;
            while (!(platform_inb(0x3da) & 8))
                ;
            /* cli ... sti */
            uint16_t cx = di;
            if ((uint16_t)(cx) > (uint16_t)(bx))
                cx = bx;
            uint16_t n = cx;
            do /* outsb; loop (cx 0 would run 65536 times) */
                platform_outb(0x3c9, *si++);
            while (--cx);
            di -= n;
        } while (di);
    }
    g_palette_busy = 0;
}

void vsync(void)
{
    /* wait out a retrace in progress, then wait for the next one to begin (3DA bit 3) */
    while (platform_inb(0x3da) & 8)
        ;
    while (!(platform_inb(0x3da) & 8))
        ;
}

void set_palette_range(int16_t first, int16_t count, char *pal)
{
    int16_t off;
    int16_t n3n;

    off = first * 3;
    n3n = count * 3;
    g_palette_busy = 1;
    {
        /* at most g_dac_budget3 bytes per vertical retrace */
        uint16_t bx = (uint16_t)g_dac_budget3;
        uint16_t di = (uint16_t)n3n;
        uint8_t *si = (uint8_t *)pal + off;

        platform_outb(0x3c8, (uint8_t)first);
        do {
            while (platform_inb(0x3da) & 8)
                ;
            while (!(platform_inb(0x3da) & 8))
                ;
            /* cli ... sti */
            uint16_t cx = di;
            if ((uint16_t)(cx) > (uint16_t)(bx))
                cx = bx;
            uint16_t n = cx;
            do /* outsb; loop: a count of 0 runs 65536 times */
                platform_outb(0x3c9, *si++);
            while (--cx);
            di -= n;
        } while (di);
    }
    g_palette_busy = 0;
}

int16_t dac_write_range(int16_t first, int16_t count, char *pal)
{
    int16_t off;
    int16_t n;

    off = first * 3;
    n = count * 3;
    {
        /* Times a write of `count` colours to the DAC on PIT channel 0: latch the counter
         * (43h <- 0), read it low then high (40h), before and after; returns the ticks spent
         * (the counter counts down: before - after). Interrupts are off throughout. */
        const uint8_t *si = (const uint8_t *)pal + off;
        uint16_t bx, dx, cx;

        platform_outb(0x43, 0);
        bx = platform_inb(0x40);
        bx |= (uint16_t)platform_inb(0x40) << 8;
        platform_outb(0x3c8, (uint8_t)first);
        cx = (uint16_t)n;
        if (g_fast_dac != 0) {
            for (; cx; cx--) /* rep outsb: a count of 0 writes nothing */
                platform_outb(0x3c9, *si++);
        } else {
            do /* outsb, two short jumps; loop: 0 runs 65536 times */
                platform_outb(0x3c9, *si++);
            while (--cx);
        }
        platform_outb(0x43, 0);
        dx = platform_inb(0x40);
        dx |= (uint16_t)platform_inb(0x40) << 8;
        return (int16_t)(bx - dx);
    }
}

void dac_calibrate(void)
{
    DOS_LOCAL(char, saved, [0x300]);
    int16_t cnt;
    DOS_LOCAL(int16_t, tries, );
    int16_t good;
    uint16_t spent;
    int16_t step;

    g_fast_dac = 0;
    {
        /* The length of a frame in PIT ticks, averaged over 32 frames: at the start of a
         * vertical retrace latch channel 0 (43h <- 0, read 40h low then high), wait for the
         * retrace to end, latch again; the counter counts down, so before - after. */
        uint16_t di = 0;
        uint16_t cx = 0x20;
        do {
            uint16_t bx, dx;
            /* cli */
            while (platform_inb(0x3da) & 8)
                ;
            while (!(platform_inb(0x3da) & 8))
                ;
            platform_outb(0x43, 0);
            bx = platform_inb(0x40);
            bx |= (uint16_t)platform_inb(0x40) << 8;
            while (platform_inb(0x3da) & 8)
                ;
            platform_outb(0x43, 0);
            dx = platform_inb(0x40);
            dx |= (uint16_t)platform_inb(0x40) << 8;
            /* sti */
            bx -= dx;
            di += bx;
        } while (--cx);
        g_frame_ticks = di >> 5;
    }
    read_palette(saved);
    step = 0x40;
    cnt = 0x80;
    tries = good = 0;
    while ((step > 2 || good == 0) && tries < 0x40) {
        spent = dac_write_range(0, cnt, saved);
        if (g_frame_ticks >= spent) {
            cnt = (int16_t)(cnt + step) > 0x100 ? 0x100 : (int16_t)(cnt + step);
            good = 1;
        } else {
            cnt = (int16_t)(cnt - step) < 1 ? 1 : (int16_t)(cnt - step);
            good = 0;
        }
        if (step > 2)
            step >>= 1;
        tries++;
    }
    if (good == 0)
        g_dac_budget = 0x20;
    else
        g_dac_budget = cnt * 14;
    g_dac_budget3 = g_dac_budget * 3;
    g_dac_calibrated = 1;
}

void palette_scale(char *src, char *dst, int16_t shift)
{
    /* dst[i] = src[i] >> shift, rounded (adc of the last bit shifted out), at least 1.
     * shr al, cl masks the count to 5 bits; a count of 0 leaves CF as it was: from the
     * previous byte's `or al, al` (0), and for the first byte whatever the caller left
     * (taken as 0; every caller passes 3). */
    const uint8_t *si = (const uint8_t *)src;
    uint8_t *di = (uint8_t *)dst;
    uint8_t cl = (uint8_t)shift & 0x1f;
    uint8_t cf = 0;
    uint16_t cx = 0x300;

    do {
        uint8_t al = *si++;
        if (cl) {
            cf = cl <= 8 ? (al >> (cl - 1)) & 1 : 0;
            al = cl < 8 ? (uint8_t)(al >> cl) : 0;
        }
        al = (uint8_t)(al + cf);
        cf = 0; /* or al, al */
        if (al == 0)
            al++;
        *di++ = al;
    } while (--cx);
}

void palette_fade_out(int16_t delay, char *pal)
{
    char *dp;
    char *src;
    int16_t changed;
    DOS_LOCAL(char, step, [0x300]);
    int32_t due;
    int32_t time;

    src = pal;
    dp = (char *)step;
    g_fast_ticks = 0;
    palette_scale(src, dp, 3);
    do {
        changed = 0;
        due = fast_ticks() + delay;
        {
            /* src[i] -= step[i], clamped at 0 (in place); changed when a byte stays nonzero.
             * The xor that clamps sets ZF, so a clamped byte does not count. */
            const uint8_t *bx = (const uint8_t *)dp;
            uint8_t *p = (uint8_t *)src;
            uint16_t cx = 0x300;
            do {
                uint8_t al = *p;
                uint8_t dl = *bx++;
                if (al < dl)
                    al = 0;
                else
                    al = (uint8_t)(al - dl);
                *p++ = al;
                if (al != 0)
                    changed = 1;
            } while (--cx);
        }
        set_palette((uint8_t *)(pal));
        do
            time = fast_ticks();
        while (time < due);
    } while (changed);
}

void palette_fade_in(int16_t delay, char *pal)
{
    char *dest;
    char *dp;
    char *src;
    int16_t changed;
    DOS_LOCAL(char, step, [0x300]);
    int32_t due;
    int32_t time;

    src = (char *)mem_far(0xa000fc00);
    dp = (char *)step;
    dest = pal;
    g_fast_ticks = 0;
    palette_scale(src, dp, 3);
    do {
        changed = 0;
        due = fast_ticks() + delay;
        {
            /* dest[i] += step[i] (8-bit), up to the target src[i]; changed while a byte is
             * still at or below the target (an equal byte counts too). */
            const uint8_t *bx = (const uint8_t *)dp;
            const uint8_t *si = (const uint8_t *)src;
            uint8_t *di = (uint8_t *)dest;
            uint16_t cx = 0x300;
            do {
                uint8_t ah = *si++; /* lodsb; mov ah, es:[di]; xchg al, ah */
                uint8_t al = *di;
                al = (uint8_t)(al + *bx++);
                if (al <= ah)
                    changed = 1;
                else
                    al = ah;
                *di++ = al;
            } while (--cx);
        }
        set_palette((uint8_t *)(pal));
        do
            time = fast_ticks();
        while (time < due);
    } while (changed);
}
