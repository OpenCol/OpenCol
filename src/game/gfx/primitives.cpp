/* gfx/primitives.cpp -- drawing: fills, blits, lines, frames, shading.
 *
 * From decomp/src/root_02dd, decomp/src/root_02e9, decomp/src/root_0a4e, decomp/src/root_0b8d,
 * decomp/src/root_0b8f, decomp/src/root_0b9e, decomp/src/root_0baa, decomp/src/root_0bb9,
 * decomp/src/root_0bbb, decomp/src/root_0bbc, decomp/src/root_0bc3, decomp/src/root_0bca,
 * decomp/src/root_0bd4, decomp/src/root_0bdd, decomp/src/root_0bf5. */
#include "port.h"
#include "gfx/gfx.h"
#include "data/data.h"
#include "lib/lib.h"

/* The original's carry of a far offset past 7FFFh into its segment (800h paragraphs). A native
 * region's segment is its tag, and its offset reaches its whole 64 KB without one. */
static inline void offset_carry(uint16_t &seg, uint16_t &off)
{
    if ((off & 0x8000) && !(seg >= REGION_SEG && seg < REGION_SEG + REGION_COUNT)) {
        off -= 0x8000;
        seg += 0x800;
    }
}

/* PTR_NORMALIZE(port_pixel(port, x, y)) as the original computed it: the offset adds in 16
 * bits inside the bits' segment, then the segment takes offset >> 4. A native region's bits (a
 * bigger map's planes, mem_native_alloc) keep their segment, the region's tag, and the whole
 * offset: the region is a segment of its own, and its tag plus offset >> 4 is no address. */
static inline void pixel_normalized(const DosPort *port, int16_t x, int16_t y, uint16_t *seg, uint16_t *off)
{
    uint16_t o = port->bits.off + (y * port->w) + x;
    if (port->bits.seg >= REGION_SEG && port->bits.seg < REGION_SEG + REGION_COUNT) {
        *seg = port->bits.seg;
        *off = o;
        return;
    }
    *seg = port->bits.seg + (o >> 4);
    *off = o & 15;
    mem_planes_redirect(seg, off); /* opencol: a projected map plane's native region (mem.h) */
}

void fill_rect_parch(DosPort port, int16_t x, int16_t y, int16_t w, int16_t h, char color)
{
    if (g_parch_tile)
        fill_rect_tiled(port, *g_parch_tile, x, y, w, h, 0, 0);
    else
        fill_rect(x, y, w, port, h, color);
}

void fill_rect_wood(DosPort port, int16_t x, int16_t y, int16_t w, int16_t h, char color)
{
    if (g_wood_tile)
        fill_rect_tiled(port, *g_wood_tile, x, y, w, h, 0, 0);
    else
        fill_rect(x, y, w, port, h, color);
}

/* shade_pixel's registers as arguments: al the colour, bl the dither position, si and di the
 * pixel's coordinates (shade_blit passes its row count and the destination offset); returns
 * the new al. Only al changes: cx and dx are saved and restored, bx, si and di are only read.
 * shade_blit, its only caller, calls this. */
extern "C" uint8_t shade_pixel_regs(uint8_t al, uint8_t bl, uint16_t si, uint16_t di)
{
    uint8_t shift = 2;
    uint8_t mask = 7;
    uint8_t dh = (uint8_t)((si & 3) + ((di & 3) << 2)); /* the 4x4 dither cell */
    uint8_t dl, cl, ch;

    if (al < 0x10 || al >= 0x88)
        return al;
    if (al <= 0x30) { /* the ramps of 32 */
        shift = 0;
        mask = 0x1f;
    } else if (al <= 0x40) { /* the ramps of 16 */
        shift = 2;
        mask = 0x0f;
    } /* above: ramps of 8, shift 2 */
    dl = (uint8_t)((bl + dh) & 0x0f);
    if (dl == 0 || dl == 8)
        return al;
    if (dl > 8) {
        dl = (uint8_t)((uint8_t)(dl - 7) >> shift);
    } else {
        dl = (uint8_t)((uint8_t)(dl + 1) >> shift);
        dl = (uint8_t)-dl;
    }
    /* a step that leaves the ramp (unsigned byte compare) goes the other way */
    ch = mask;
    cl = (uint8_t)(((uint8_t)(al - 0x10) & ch) + dl);
    ch++;
    if (cl >= ch)
        dl = (uint8_t)-dl;
    return (uint8_t)(al + dl);
}

void shade_pixel(void)
{
    char mask;
    char shift;

    shift = 2;
    mask = 7;
    (void)mask;
    (void)shift;
    /* the original takes its arguments in registers and returns al (see shade_pixel_regs,
     * which does the work); called with no registers, there is nothing to do */
}

/* shade_pixel's register interface (src/game/root_02e9/shade_pixel.cpp): al in, al out */
extern "C" uint8_t shade_pixel_regs(uint8_t al, uint8_t bl, uint16_t si, uint16_t di);

void shade_blit(DosPort sport, DosPort dport, int16_t sx, int16_t sy, int16_t dx, int16_t dy, int16_t w,
                int16_t h)
{
    int16_t skip;
    int16_t count;
    char *src;
    int16_t sw;
    char *dst;
    int16_t dw;

    if (port_is_canvas(sport) || port_is_canvas(dport)) {
        canvas_unsupported("shade_blit");
        return;
    }
    sw = sport.w;
    src = port_pixel(&sport, sx, sy);
    dw = dport.w;
    dst = port_pixel(&dport, dx, dy);
    (void)src;
    (void)dst;
    {
        /* lds si, src / les di, dst: port_pixel's far pointers, not normalized, rebuilt from
         * the records so every offset wraps in 16 bits inside its segment as it did */
        uint16_t ds_ = sport.bits.seg;
        uint16_t si = sport.bits.off + (sy * sport.w) + sx;
        uint16_t es = dport.bits.seg;
        uint16_t di = dport.bits.off + (dy * dport.w) + dx;
        uint8_t dl = 0, dh = 0, ah = 0;
        uint16_t bx = 0;
        uint8_t al;

        /* the original leaves skip unset until a row with h % 4 == 0 (its one caller starts
         * on one); 0 stands in for the stack's leftover */
        skip = 0;
        for (;;) {
            /* row: */
            uint16_t cx = (uint16_t)w;
            count = 0;
            if (((uint8_t)h & 3) == 0) {
                bx += 0x0d;
                skip = 0;
            }
            do {                          /* loop: a width of 0 runs 65536 times */
                al = seg_byte(ds_, si++); /* lodsb */
                if ((di & 3) == 0)
                    bx += 0x11;
                al = shade_pixel_regs(al, (uint8_t)bx, (uint16_t)h, di);
                seg_byte(es, di++) = al; /* stosb */
                count = count + 1;
                /* every other pixel is written twice, shaded again from the shaded colour */
                dl = (uint8_t)~dl;
                if (dl != 0) {
                    if ((di & 3) == 0) {
                        bx += 0x11;
                        skip = skip + 0x11;
                    }
                    al = shade_pixel_regs(al, (uint8_t)bx, (uint16_t)h, di);
                    seg_byte(es, di++) = al;
                    count = count + 1;
                }
            } while (--cx);
            bx -= (uint16_t)skip;
            si -= (uint16_t)w;
            di -= (uint16_t)count;
            di += (uint16_t)dw;
            /* the source rows alternate one and two destination rows, starting with one */
            if (ah != 0) {
                dh = (uint8_t)~dh;
                if (dh != 0)
                    continue; /* the same source row again */
            }
            /* down: */
            ah = (uint8_t)~ah;
            si += (uint16_t)sw;
            h = h - 1; /* dec h: the parameter itself */
            if (h == 0)
                break;
        }
    }
}

char *port_pixel(DosPort *port, int16_t x, int16_t y)
{
    if (Canvas *c = canvas_of(*port)) /* the wide view's canvas (canvas.h): its own memory */
        return (char *)c->px + (int32_t)y * c->w + x;
    return port->bits + y * port->w + x;
}

int16_t port_clip(DosPort *port, int16_t *x, int16_t *y, int16_t *w, int16_t *h)
{
    int16_t x2;
    int16_t y2;

    if (*x < 0) {
        *w += *x;
        *x = 0;
    }
    if (*y < 0) {
        *h += *y;
        *y = 0;
    }
    x2 = min((int16_t)((*w + *x) - 1), (int16_t)(port->w - 1));
    y2 = min((int16_t)((*h + *y) - 1), (int16_t)(port->h - 1));
    *w = (x2 - *x) + 1;
    *h = (y2 - *y) + 1;
    if (*w <= 0 || *h <= 0)
        return 1;
    return 0;
}

char *mouse_stack_base(void)
{
    return g_mouse_stack;
}

void port_fill(char c, DosPort port)
{
    fill_rect(0, 0, port.w, port, port.h, c);
}

int16_t port_blit(int16_t x, int16_t y, int16_t w, DosPort src, DosPort dst, int16_t h)
{
    char *s;
    char *d;
    int16_t sskip;
    int16_t ok1;
    int16_t dskip1;

    if (port_is_canvas(src) || port_is_canvas(dst))
        return canvas_blit(x, y, x, src, dst, y, w, h);
    sskip = src.w - w;
    dskip1 = dst.w - w;
    ok1 = (src.bits != 0 && dst.bits != 0) ? 1 : 0;
    if (ok1) {
        s = PTR_NORMALIZE(port_pixel(&src, x, y));
        d = PTR_NORMALIZE(port_pixel(&dst, x, y));
        (void)s;
        (void)d;
        /* lds si, s / les di, d: rebuilt from the records as seg:off, so that an offset
         * carries in 16 bits as it did */
        uint16_t ds_, si, es, di;
        pixel_normalized(&src, x, y, &ds_, &si);
        pixel_normalized(&dst, x, y, &es, &di);
        uint16_t ax = (uint16_t)h;
        uint16_t dx = (uint16_t)w >> 1;
        bool odd = (w & 1) != 0; /* shr dx, 1: the carry */
        uint16_t bx = (uint16_t)sskip;
        /* h == 0, or an even width with no words (jz after shr): nothing */
        if ((uint16_t)(ax) != 0 && (odd || (uint16_t)(dx) != 0)) {
            do {
                /* rep movsw: each word read whole, then written */
                for (uint16_t cx = dx; (uint16_t)(cx) != 0; cx--) {
                    uint8_t lo = seg_byte(ds_, si), hi = seg_byte(ds_, (uint16_t)(si + 1));
                    seg_byte(es, di) = lo;
                    seg_byte(es, (uint16_t)(di + 1)) = hi;
                    si += 2;
                    di += 2;
                }
                if (odd) /* movsb */
                    seg_byte(es, di++) = seg_byte(ds_, si++);
                /* an offset past 7FFFh drops 8000h and its segment gains 800h */
                si += bx;
                offset_carry(ds_, si);
                di += (uint16_t)dskip1;
                offset_carry(es, di);
            } while (--ax);
        }
    }
    return ok1;
}

int16_t fill_rect(int16_t x, int16_t y, int16_t w, DosPort port, int16_t h, char color)
{
    int16_t stride;
    char *pl;
    /* returned unset when clipped away: the original reads its stack slot, zeroed in the tests */
    int16_t ok3 = 0;

    if (port_is_canvas(port))
        return canvas_fill_rect(x, y, w, port, h, color);
    if (port_clip(&port, &x, &y, &w, &h))
        return ok3;
    stride = port.w - w;
    ok3 = port.bits != 0;
    if (ok3) {
        pl = PTR_NORMALIZE(port_pixel(&port, x, y));
        (void)pl;
        {
            /* les di, pl: rebuilt from the record as seg:off, so that an offset carries in
             * 16 bits as it did */
            uint16_t es, di;
            pixel_normalized(&port, x, y, &es, &di);
            uint8_t al = (uint8_t)color; /* ah = al: stosw stores it twice */
            uint16_t si = (uint16_t)h;
            uint16_t dx = (uint16_t)w >> 1;
            bool odd = (w & 1) != 0; /* shr dx, 1: the carry */
            uint16_t bx = (uint16_t)stride;
            /* h == 0, or an even width with no words (jz after shr): nothing */
            if ((uint16_t)(si) != 0 && (odd || (uint16_t)(dx) != 0)) {
                do {
                    for (uint16_t cx = dx; (uint16_t)(cx) != 0; cx--) { /* rep stosw */
                        seg_byte(es, di) = al;
                        seg_byte(es, (uint16_t)(di + 1)) = al;
                        di += 2;
                    }
                    if (odd) /* stosb */
                        seg_byte(es, di++) = al;
                    /* an offset past 7FFFh drops 8000h and its segment gains 800h */
                    di += bx;
                    offset_carry(es, di);
                } while (--si);
            }
        }
    }
    return ok3;
}

int16_t port_blit_xy(int16_t sx, int16_t sy, int16_t dx, DosPort src, DosPort dst, int16_t dy, int16_t w,
                     int16_t h)
{
    char *s;
    char *d;
    int16_t sskip;
    int16_t ok1;
    int16_t dskip1;

    if (port_is_canvas(src) || port_is_canvas(dst))
        return canvas_blit(sx, sy, dx, src, dst, dy, w, h);
    sskip = src.w - w;
    dskip1 = dst.w - w;
    ok1 = (src.bits != 0 && dst.bits != 0) ? 1 : 0;
    if (ok1) {
        s = PTR_NORMALIZE(port_pixel(&src, sx, sy));
        d = PTR_NORMALIZE(port_pixel(&dst, dx, dy));
        (void)s;
        (void)d;
        /* lds si, s / les di, d: rebuilt from the records as seg:off, so that an offset
         * carries in 16 bits as it did */
        uint16_t ds_, si, es, di;
        pixel_normalized(&src, sx, sy, &ds_, &si);
        pixel_normalized(&dst, dx, dy, &es, &di);
        uint16_t ax = (uint16_t)h;
        uint16_t words = (uint16_t)w >> 1; /* the asm's dx */
        bool odd = (w & 1) != 0;           /* shr dx, 1: the carry */
        uint16_t bx = (uint16_t)sskip;
        /* h == 0, or an even width with no words (jz after shr): nothing */
        if ((uint16_t)(ax) != 0 && (odd || (uint16_t)(words) != 0)) {
            do {
                /* rep movsw: each word read whole, then written */
                for (uint16_t cx = words; (uint16_t)(cx) != 0; cx--) {
                    uint8_t lo = seg_byte(ds_, si), hi = seg_byte(ds_, (uint16_t)(si + 1));
                    seg_byte(es, di) = lo;
                    seg_byte(es, (uint16_t)(di + 1)) = hi;
                    si += 2;
                    di += 2;
                }
                if (odd) /* movsb */
                    seg_byte(es, di++) = seg_byte(ds_, si++);
                /* an offset past 7FFFh drops 8000h and its segment gains 800h */
                si += bx;
                offset_carry(ds_, si);
                di += (uint16_t)dskip1;
                offset_carry(es, di);
            } while (--ax);
        }
    }
    return ok1;
}

void buffer_put(int16_t x, int16_t y, int16_t v, DosPort port)
{
    *port_pixel(&port, x, y) = (char)v;
}

uint8_t buffer_get(int16_t x, int16_t y, DosPort port)
{
    return *port_pixel(&port, x, y);
}

void hline(int16_t x0, int16_t x1, int16_t y, DosPort port, char color)
{
    int16_t pw;
    uint16_t poff;
    uint16_t pseg;

    if (port_is_canvas(port)) {
        canvas_hline(x0, x1, y, port, color);
        return;
    }
    if (y < 0)
        return;
    if (y >= port.h)
        return;
    x0 = max(x0, 0);
    x1 = min((int16_t)(port.w - 1), x1);
    pseg = port.seg;
    poff = port.off;
    pw = port.w;
    {
        uint16_t es = pseg;
        uint16_t di = (uint16_t)pw * (uint16_t)y + x0 + poff; /* mul: low word */
        mem_planes_redirect(&es, &di); /* opencol: a projected map plane's native region (mem.h) */
        uint16_t cx = (x1 - x0) + 1;
        uint8_t al = (uint8_t)color;
        /* loopnz: inc di sets ZF, so the line also stops where di wraps to 0; a count of 0
         * runs 65536 times */
        do {
            seg_byte(es, di) = al;
            di++;
        } while ((uint16_t)(--cx) != 0 && (uint16_t)(di) != 0);
    }
}

void vline(int16_t x, int16_t y0, int16_t y1, DosPort port, char color)
{
    int16_t pw;
    uint16_t poff;
    uint16_t pseg;

    if (port_is_canvas(port)) {
        canvas_vline(x, y0, y1, port, color);
        return;
    }
    if (x < 0)
        return;
    if (x >= port.w)
        return;
    y0 = max(y0, 0);
    y1 = min((int16_t)(port.h - 1), y1);
    pseg = port.seg;
    poff = port.off;
    pw = port.w;
    (void)poff;
    {
        /* the start offset leaves out poff: the asm never adds it */
        uint16_t es = pseg;
        uint16_t di = (uint16_t)pw * (uint16_t)y0 + x; /* mul: low word */
        mem_planes_redirect(&es, &di); /* opencol: a projected map plane's native region (mem.h) */
        uint16_t cx = (y1 - y0) + 1;
        uint16_t bx = (uint16_t)pw;
        uint8_t al = (uint8_t)color;
        /* loopnz: add di, bx sets ZF, so the line also stops where di lands on 0; a count
         * of 0 runs 65536 times */
        do {
            seg_byte(es, di) = al;
            di += bx;
        } while ((uint16_t)(--cx) != 0 && (uint16_t)(di) != 0);
    }
}

void frame_rect(int16_t x0, int16_t y0, int16_t x1, DosPort port, int16_t y1, char color)
{
    int16_t t;

    if (x1 < x0) {
        t = x0;
        x0 = x1;
        x1 = t;
    }
    if (y1 < y0) {
        t = y0;
        y0 = y1;
        y1 = t;
    }
    hline(x0, x1, y0, port, color);
    hline(x0, x1, y1, port, color);
    vline(x0, y0, y1, port, color);
    vline(x1, y0, y1, port, color);
}

int16_t replace_colour(int16_t x, int16_t y, int16_t w, DosPort port, int16_t h, char from, char to)
{
    int16_t stride;
    char *pl;
    int16_t ok3;

    if (port_is_canvas(port))
        return canvas_replace_colour(x, y, w, port, h, from, to);
    stride = port.w - w;
    ok3 = port.bits != 0;
    if (ok3) {
        pl = PTR_NORMALIZE(port_pixel(&port, x, y));
        (void)pl;
        {
            /* les di, pl: rebuilt from the record as seg:off, so that an offset carries in
             * 16 bits as it did */
            uint16_t es, di;
            pixel_normalized(&port, x, y, &es, &di);
            uint8_t ah = (uint8_t)from, al = (uint8_t)to;
            uint16_t si = (uint16_t)h;
            if ((uint16_t)(si) != 0) {
                uint16_t dx = (uint16_t)w;
                do {
                    uint16_t cx = dx;
                    do { /* loop: a width of 0 runs 65536 times */
                        if (seg_byte(es, di) == ah)
                            seg_byte(es, di) = al;
                        di++; /* inside the row the offset wraps */
                    } while (--cx);
                    /* an offset past 7FFFh drops 8000h and its segment gains 800h */
                    di += (uint16_t)stride;
                    offset_carry(es, di);
                } while (--si);
            }
        }
    }
    return ok3;
}

int16_t swap_out_rect(DosPort *port, int16_t x, int16_t y, int16_t w, int16_t h)
{
    DOS_LOCAL(char, name, [40]);
    int16_t result;
    FILE *fp;
    int16_t found;
    int16_t tries;
    int16_t i;

    result = -1;
    fp = 0;
    tries = 0;
    found = 0;
    do {
        g_swap_slot = (uint8_t)((g_swap_slot + 1) % 10);
        strcpy(name, g_swap_name);
        append_number_padded(name, g_swap_slot, 1);
        if (g_swap_used[g_swap_slot] == 0)
            found = -1;
        else if (++tries > 10)
            return result; /* no free slot; nothing is open */
    } while (!found);
    g_swap_used[g_swap_slot] = 0xff;
    fp = fopen(name, g_swap_wb);
    if (fp) {
        for (i = 0; i < h; i++)
            if (far_fwrite(port_is_canvas(*port) ? canvas_row_out(*port, x, y + i, w)
                                                 : port_pixel(port, x, y + i),
                           (int32_t)w, 1L, fp)
                == 0) {
                fclose(fp);
                return result;
            }
        result = g_swap_slot;
    }
    if (fp)
        fclose(fp);
    return result;
}

void swap_in_rect(DosPort *port, int16_t slot, int16_t keep, int16_t x, int16_t y, int16_t w, int16_t h)
{
    DOS_LOCAL(char, name, [40]);
    FILE *fp;
    int16_t i;

    strcpy(name, g_swap_name);
    append_number_padded(name, slot, 1);
    fp = fopen(name, g_swap_rb);
    if (fp)
        for (i = 0; i < h; i++) {
            if (far_fread(port_is_canvas(*port) ? canvas_row_buffer() : port_pixel(port, x, y + i),
                          (int32_t)w, 1L, fp)
                == 0)
                break;
            if (port_is_canvas(*port))
                canvas_row_in(*port, x, y + i, w);
        }
    if (fp) {
        fclose(fp);
        if (!keep) {
            g_swap_used[slot] = 0;
            remove(name);
        }
    }
}

void fill_rect_tiled(DosPort dst, DosPort src, int16_t x, int16_t y, int16_t w, int16_t h, int16_t sx,
                     int16_t sy)
{
    int16_t tw3;
    int16_t th2;
    int16_t next;
    int16_t i;
    int16_t oxc;
    int16_t oy4;
    int16_t cy;
    int16_t u27;
    int16_t ox7;
    int16_t bottom9;
    int16_t right;

    th2 = src.h;
    tw3 = src.w;
    if (tw3 == 0)
        return;
    if (th2 == 0)
        return;
    next = (int16_t)(x - sx) > 0 ? (int16_t)(x - sx) : (int16_t)(~(x - sx) + 1);
    ox7 = next % tw3;
    next = (int16_t)(y - sy) > 0 ? (int16_t)(y - sy) : (int16_t)(~(y - sy) + 1);
    oy4 = next % th2;
    u27 = x + w;
    bottom9 = y + h;
    cy = y;
    if (cy < bottom9) {
        right = u27;
        do {
            oxc = ox7;
            i = x;
            if (i < right) {
                do {
                    next = (i - oxc) + tw3;
                    port_blit_xy(
                        oxc, oy4, i, src, dst, cy, (next > right ? right : next) - i,
                        ((int16_t)((cy - oy4) + th2) > bottom9 ? bottom9 : (int16_t)((cy - oy4) + th2)) - cy);
                    i = next;
                    oxc = 0;
                } while (i < right);
            }
            cy += (int16_t)(th2 - oy4);
            oy4 = 0;
        } while (cy < bottom9);
    }
}
