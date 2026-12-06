/* gfx/icons.cpp -- icons: plain, scaled, under, shadowed.
 *
 * From decomp/src/root_0c36, decomp/src/root_0c56, decomp/src/root_0c83, decomp/src/root_0c89,
 * decomp/src/root_0caa, decomp/src/root_0cd8, decomp/src/root_0cf8. */
#include "port.h"
#include "gfx/gfx.h"

void draw_icon(int16_t icon, IconSheet__v2 *sheet, DosPort *port, int16_t x, int16_t y)
{
    if (port_is_canvas(*port)) { /* the wide view's canvas (canvas.h) */
        canvas_draw_icon(icon, sheet, port, x, y);
        return;
    }
    /* names chosen for the frame slots (the _asm block turns /Oe off) */
    int16_t eol8;
    int16_t pitch;
    int16_t visw;
    IconRec__v2 *rec;
    int16_t skipyo;
    int16_t maxy;
    int16_t endyo;
    int16_t skipx;
    int16_t maxx1;
    int16_t endx;
    int16_t ihn;
    int16_t iwo;
    int16_t dir;

    maxx1 = port->w - 1;
    maxy = port->h - 1;

    /* The icon's rows: the first byte 0xff = an empty row, 0xfd = run-length row (count, colour
     * pairs), anything else = a plain row (that byte skipped; then 0xfe count colour = a repeat,
     * other bytes one pixel each). 0xff ends a row, colour 0xfd is transparent (the pixel is
     * passed over). A negative icon number draws it mirrored (dir = -1). */
    uint16_t ax, bx, cx, dx, di, si, es, ds;
    uint8_t al, ah;

    dir = icon < 0 ? -1 : 1;
    icon &= 0x7fff;
    {
        uint32_t sp = mem_far_of(sheet);
        bx = (icon * 12) + (uint16_t)sp + 0x36;
        rec = (IconRec__v2 *)&seg_byte(sp >> 16, bx);
    }
    uint16_t data_off = rec->data.off, data_seg = rec->data.seg;   /* data5 */
    uint16_t bits_off = port->bits.off, bits_seg = port->bits.seg; /* pbitsm */
    pitch = port->w;
    iwo = rec->w;
    ihn = rec->h;

    /* clip x */
    bx = (uint16_t)iwo;
    cx = 0;
    ax = (uint16_t)x;
    dx = ax + bx - 1;
    if ((int16_t)ax < 0) {
        bx += ax;
        cx -= ax;
    }
    if ((int16_t)dx > maxx1) /* sub dx, maxx1; jle */
        bx -= (uint16_t)(dx - maxx1);
    skipx = (int16_t)cx;
    visw = (int16_t)bx;
    cx += bx;
    endx = (int16_t)cx;
    if ((int16_t)bx <= 0)
        return;
    if (dir != 1) {
        /* mirrored: x = the icon's right column, skipx/endx in mirrored source columns */
        di = (uint16_t)iwo;
        ax = ax + di - 1;
        x = (int16_t)ax;
        di = di - cx;
        di = (uint16_t)-di;
        skipx = (int16_t)di;
        di = (uint16_t)-di;
        di += (uint16_t)visw;
        endx = (int16_t)di;
    }

    /* clip y */
    bx = (uint16_t)ihn;
    cx = 0;
    ax = (uint16_t)y;
    dx = ax + bx - 1;
    if ((int16_t)ax < 0) {
        bx += ax;
        cx -= ax;
    }
    if ((int16_t)dx > maxy)
        bx -= (uint16_t)(dx - maxy);
    skipyo = (int16_t)cx;
    endyo = cx + bx;
    if ((int16_t)bx <= 0)
        return;

    /* the first row drawn: step down y + skipyo rows, renormalising the far pointer whenever
     * its offset reaches 0x8000 (offset - 0x7000, segment + 0x700: the same address) */
    bx = bits_off;
    dx = bits_seg;
    di = (uint16_t)pitch;
    cx = cx + ax;
    if ((uint16_t)(cx) != 0) {
        do {
            bx += di;
            if (bx & 0x8000) {
                bx -= 0x7000;
                dx += 0x700;
            }
        } while (--cx); /* loop */
    }
    bx += (uint16_t)x;
    bx += (uint16_t)skipx;
    es = dx;
    ds = data_seg;
    si = data_off;
    cx = skipx * dir;    /* imul dir: the first source column drawn */
    di = (uint16_t)endx; /* the column past the last drawn */
    dx = 0xffff;

    for (;;) {
        /* row_top */
        eol8 = 0;
        dx++;
        if ((int16_t)dx >= endyo)
            return;
        if ((int16_t)dx >= skipyo) {
            /* row_draw: dx = the source column */
            uint16_t row_bx = bx, row_dx = dx;
            dx = 0;
            al = seg_byte(ds, si++);
            if (al == 0xff) {
                eol8 = -1;
            } else if (al == 0xfd) {
                /* runs: count, colour pairs */
                while ((int16_t)dx < (int16_t)di) {
                    al = seg_byte(ds, si++);
                    if (al == 0xff) {
                        eol8 = -1;
                        break;
                    }
                    ah = al;
                    al = seg_byte(ds, si++);
                    do { /* a count of 0 runs 256 times */
                        if ((int16_t)dx >= (int16_t)cx && (int16_t)dx < (int16_t)di) {
                            if (al != 0xfd)
                                seg_byte(es, bx) = al;
                            bx += (uint16_t)dir;
                        }
                        dx++;
                    } while (--ah);
                }
            } else {
                /* plain (the first byte is not drawn) */
                while ((int16_t)dx < (int16_t)di) {
                    al = seg_byte(ds, si++);
                    if (al == 0xff) {
                        eol8 = -1;
                        break;
                    }
                    if (al == 0xfe) {
                        /* a repeat: count, colour */
                        al = seg_byte(ds, si++);
                        ah = al;
                        al = seg_byte(ds, si++);
                        do {
                            if ((int16_t)dx >= (int16_t)cx && (int16_t)dx < (int16_t)di) {
                                if (al != 0xfd)
                                    seg_byte(es, bx) = al;
                                bx += (uint16_t)dir;
                            }
                            dx++;
                        } while (--ah);
                    } else {
                        /* literal */
                        if ((int16_t)dx >= (int16_t)cx && (int16_t)dx < (int16_t)di) {
                            if (al != 0xfd)
                                seg_byte(es, bx) = al;
                            bx += (uint16_t)dir;
                        }
                        dx++;
                    }
                }
            }
            /* row_end */
            dx = row_dx;
            bx = row_bx;
            bx += (uint16_t)pitch;
            if (bx & 0x8000) {
                bx -= 0x7000;
                es += 0x700;
            }
        }
        /* row_next: a row not ended by its 0xff (clipped, or above the top) is skipped to it */
        if (eol8 != -1) {
            do
                al = seg_byte(ds, si++);
            while (al != 0xff);
        }
    }
}

void draw_icon_scaled(int16_t icon, IconSheet__v2 *sheet, DosPort *port, int16_t x, int16_t y, int16_t scale)
{
    if (port_is_canvas(*port)) { /* the wide view's canvas (canvas.h) */
        canvas_draw_icon_scaled(icon, sheet, port, x, y, scale);
        return;
    }
    /* names chosen for the frame slots (the _asm block turns /Oe off) */
    int16_t eol8;
    int16_t pitch;
    int16_t visw;
    IconRec__v2 *rec;
    int16_t skipyo;
    int16_t maxy;
    int16_t endyo;
    int16_t skipx;
    int16_t maxdimo;
    int16_t ihn;
    int16_t maxx1;
    int16_t endx;
    int16_t iwo;
    int16_t outho;
    char tab[320];
    int16_t out;
    int16_t dir;

    maxx1 = port->w - 1;
    maxy = port->h - 1;

    /* draw_icon's row format (0xff empty row, 0xfd run-length row, else a plain row whose first
     * byte is skipped, 0xfe count colour repeats, colour 0xfd transparent, negative icon =
     * mirrored), scaled to scale percent by dropping source rows and columns: tab[i] != 0
     * keeps source row/column i. The scaled icon is centred on x and bottom-aligned on y. */
    uint16_t ax, bx, cx, dx, di, si, es, ds;
    uint8_t al, ah, cl;

    dir = icon < 0 ? -1 : 1;
    icon &= 0x7fff;
    {
        uint32_t sp = mem_far_of(sheet);
        bx = (icon * 12) + (uint16_t)sp + 0x36;
        rec = (IconRec__v2 *)&seg_byte(sp >> 16, bx);
    }
    uint16_t data_off = rec->data.off, data_seg = rec->data.seg;   /* data5 */
    uint16_t bits_off = port->bits.off, bits_seg = port->bits.seg; /* pbitsm */
    pitch = port->w;
    iwo = rec->w;
    ihn = rec->h;
    maxdimo = iwo >= ihn ? iwo : ihn;

    /* the kept rows/columns: an accumulator from 50 gains scale each step and keeps the
     * step when it reaches 100 (one 100 taken off); out/outho count those below iwo/ihn */
    di = 0;
    si = (uint16_t)scale;
    out = 0;
    outho = 0;
    ax = 50;
    bx = (uint16_t)iwo;
    dx = (uint16_t)ihn;
    do {
        ax += si;
        if ((int16_t)ax < 100) {
            tab[(int16_t)di] = 0;
        } else {
            tab[(int16_t)di] = (char)0xff;
            ax -= 100;
            if ((int16_t)di < (int16_t)bx)
                out++;
            if ((int16_t)di < (int16_t)dx)
                outho++;
        }
        di++;
    } while ((int16_t)di < maxdimo);
    x -= (uint16_t)out >> 1; /* shr */
    y -= outho;
    y++;

    /* clip x */
    bx = (uint16_t)out;
    cx = 0;
    ax = (uint16_t)x;
    dx = ax + bx - 1;
    if ((int16_t)ax < 0) {
        bx += ax;
        cx -= ax;
    }
    if ((int16_t)dx > maxx1) /* sub dx, maxx1; jle */
        bx -= (uint16_t)(dx - maxx1);
    skipx = (int16_t)cx;
    visw = (int16_t)bx;
    cx += bx;
    endx = (int16_t)cx;
    if ((int16_t)bx <= 0)
        return;
    if (dir != 1) {
        /* mirrored: x = the icon's right column, skipx/endx in mirrored output columns */
        di = (uint16_t)out;
        ax = ax + di - 1;
        x = (int16_t)ax;
        di = di - cx;
        di = (uint16_t)-di;
        skipx = (int16_t)di;
        di = (uint16_t)-di;
        di += (uint16_t)visw;
        endx = (int16_t)di;
    }

    /* clip y */
    bx = (uint16_t)outho;
    cx = 0;
    ax = (uint16_t)y;
    dx = ax + bx - 1;
    if ((int16_t)ax < 0) {
        bx += ax;
        cx -= ax;
    }
    if ((int16_t)dx > maxy)
        bx -= (uint16_t)(dx - maxy);
    skipyo = (int16_t)cx;
    endyo = cx + bx;
    if ((int16_t)bx <= 0)
        return;

    /* the first row drawn: step down y + skipyo rows, renormalising the far pointer whenever
     * its offset reaches 0x8000 (offset - 0x7000, segment + 0x700: the same address) */
    bx = bits_off;
    dx = bits_seg;
    di = (uint16_t)pitch;
    cx = cx + ax;
    if ((uint16_t)(cx) != 0) {
        do {
            bx += di;
            if (bx & 0x8000) {
                bx -= 0x7000;
                dx += 0x700;
            }
        } while (--cx); /* loop */
    }
    bx += (uint16_t)x;
    bx += (uint16_t)skipx;
    es = dx;
    ds = data_seg;
    si = data_off;
    skipx = skipx * dir; /* imul dir: the first output column drawn */
    di = 0xffff;         /* the source row */
    dx = 0xffff;         /* the output row */

    for (;;) {
        /* row_top */
        eol8 = 0;
        di++;
        if ((int16_t)di >= ihn)
            return;
        if (tab[(int16_t)di] != 0) {
            dx++;
            if ((int16_t)dx >= endyo)
                return;
            if ((int16_t)dx >= skipyo) {
                /* row_draw: di = the source column, dx = the output column */
                uint16_t row_d = di, row_bx = bx, row_dx = dx;
                di = 0;
                dx = 0;
                al = seg_byte(ds, si++);
                if (al == 0xff) {
                    eol8 = -1;
                } else if (al == 0xfd) {
                    /* runs: count, colour pairs */
                    while ((int16_t)dx < endx) {
                        al = seg_byte(ds, si++);
                        if (al == 0xff) {
                            eol8 = -1;
                            break;
                        }
                        ah = al;
                        al = seg_byte(ds, si++);
                        do { /* a count of 0 runs 256 times */
                            cl = (uint8_t)tab[(int16_t)di];
                            if (cl != 0) {
                                if ((int16_t)dx >= skipx && (int16_t)dx < endx) {
                                    if (al != 0xfd)
                                        seg_byte(es, bx) = al;
                                    bx += (uint16_t)dir;
                                }
                                dx++;
                            }
                            di++;
                        } while (--ah);
                    }
                } else {
                    /* plain (the first byte is not drawn) */
                    while ((int16_t)dx < endx) {
                        al = seg_byte(ds, si++);
                        if (al == 0xff) {
                            eol8 = -1;
                            break;
                        }
                        if (al == 0xfe) {
                            /* a repeat: count, colour */
                            al = seg_byte(ds, si++);
                            ah = al;
                            al = seg_byte(ds, si++);
                            do {
                                cl = (uint8_t)tab[(int16_t)di];
                                if (cl != 0) {
                                    if ((int16_t)dx >= skipx && (int16_t)dx < endx) {
                                        if (al != 0xfd)
                                            seg_byte(es, bx) = al;
                                        bx += (uint16_t)dir;
                                    }
                                    dx++;
                                }
                                di++;
                            } while (--ah);
                        } else {
                            /* literal */
                            cl = (uint8_t)tab[(int16_t)di];
                            if (cl != 0) {
                                if ((int16_t)dx >= skipx && (int16_t)dx < endx) {
                                    if (al != 0xfd)
                                        seg_byte(es, bx) = al;
                                    bx += (uint16_t)dir;
                                }
                                dx++;
                            }
                            di++;
                        }
                    }
                }
                /* row_end */
                dx = row_dx;
                bx = row_bx;
                di = row_d;
                bx += (uint16_t)pitch;
                if (bx & 0x8000) {
                    bx -= 0x7000;
                    es += 0x700;
                }
            }
        }
        /* row_next: a row not ended by its 0xff (dropped, clipped, above the top) is skipped */
        if (eol8 != -1) {
            do
                al = seg_byte(ds, si++);
            while (al != 0xff);
        }
    }
}

/* The icon's width and height scaled to pct percent, rounded (out[4], out[5]), placed centred
 * on x (out[2]) and bottom-aligned on y (out[3]). mul keeps only the low word of the product
 * (DX is cleared before the div), so the + 50 and / 100 work on it modulo 65536. */
void icon_scaled_rect(int16_t icon, int16_t x, int16_t y, void *sheet, int16_t pct, int16_t *out)
{
    uint32_t sp = mem_far_of(sheet);
    uint16_t si = (icon * 12) + (uint16_t)sp + 0x36;
    IconRec__v2 *rec = (IconRec__v2 *)(g_mem + ((sp >> 16) << 4) + si);
    uint16_t ax, w;

    ax = (uint16_t)rec->w * (uint16_t)pct;
    ax += 50;
    ax /= 100;
    out[4] = (int16_t)ax; /* es:[bx+8] */
    w = ax;
    ax = (uint16_t)rec->h * (uint16_t)pct;
    ax += 50;
    ax /= 100;
    out[5] = (int16_t)ax;  /* es:[bx+0ah] */
    out[2] = x - (w >> 1); /* shr: es:[bx+4] */
    out[3] = (y - ax) + 1; /* es:[bx+6] */
}

void draw_icon_under(int16_t icon, IconSheet__v2 *sheet, DosPort *port, int16_t x, int16_t y)
{
    if (port_is_canvas(*port)) { /* the wide view's canvas (canvas.h) */
        canvas_draw_icon_under(icon, sheet, port, x, y);
        return;
    }
    /* names chosen for the frame slots (the _asm block turns /Oe off) */
    int16_t eol8;
    int16_t pitch;
    int16_t visw;
    IconRec__v2 *rec;
    int16_t skipyo;
    int16_t maxy;
    int16_t endyo;
    int16_t skipx;
    int16_t maxx1;
    int16_t endx;
    int16_t ihn;
    int16_t iwo;
    int16_t dir;

    maxx1 = port->w - 1;
    maxy = port->h - 1;

    /* The icon's rows: the first byte 0xff = an empty row, 0xfd = run-length row (count, colour
     * pairs), anything else = a plain row (that byte skipped; then 0xfe count colour = a repeat,
     * other bytes one pixel each). 0xff ends a row, colour 0xfd is transparent (the pixel is
     * passed over). A negative icon number draws it mirrored (dir = -1).
     * Under: a pixel is written only where the port holds 0. */
    uint16_t ax, bx, cx, dx, di, si, es, ds;
    uint8_t al, ah;

    dir = icon < 0 ? -1 : 1;
    icon &= 0x7fff;
    {
        uint32_t sp = mem_far_of(sheet);
        bx = (icon * 12) + (uint16_t)sp + 0x36;
        rec = (IconRec__v2 *)&seg_byte(sp >> 16, bx);
    }
    uint16_t data_off = rec->data.off, data_seg = rec->data.seg;   /* data5 */
    uint16_t bits_off = port->bits.off, bits_seg = port->bits.seg; /* pbitsm */
    pitch = port->w;
    iwo = rec->w;
    ihn = rec->h;

    /* clip x */
    bx = (uint16_t)iwo;
    cx = 0;
    ax = (uint16_t)x;
    dx = ax + bx - 1;
    if ((int16_t)ax < 0) {
        bx += ax;
        cx -= ax;
    }
    if ((int16_t)dx > maxx1) /* sub dx, maxx1; jle */
        bx -= (uint16_t)(dx - maxx1);
    skipx = (int16_t)cx;
    visw = (int16_t)bx;
    cx += bx;
    endx = (int16_t)cx;
    if ((int16_t)bx <= 0)
        return;
    if (dir != 1) {
        /* mirrored: x = the icon's right column, skipx/endx in mirrored source columns */
        di = (uint16_t)iwo;
        ax = ax + di - 1;
        x = (int16_t)ax;
        di = di - cx;
        di = (uint16_t)-di;
        skipx = (int16_t)di;
        di = (uint16_t)-di;
        di += (uint16_t)visw;
        endx = (int16_t)di;
    }

    /* clip y */
    bx = (uint16_t)ihn;
    cx = 0;
    ax = (uint16_t)y;
    dx = ax + bx - 1;
    if ((int16_t)ax < 0) {
        bx += ax;
        cx -= ax;
    }
    if ((int16_t)dx > maxy)
        bx -= (uint16_t)(dx - maxy);
    skipyo = (int16_t)cx;
    endyo = cx + bx;
    if ((int16_t)bx <= 0)
        return;

    /* the first row drawn: step down y + skipyo rows, renormalising the far pointer whenever
     * its offset reaches 0x8000 (offset - 0x7000, segment + 0x700: the same address) */
    bx = bits_off;
    dx = bits_seg;
    di = (uint16_t)pitch;
    cx = cx + ax;
    if ((uint16_t)(cx) != 0) {
        do {
            bx += di;
            if (bx & 0x8000) {
                bx -= 0x7000;
                dx += 0x700;
            }
        } while (--cx); /* loop */
    }
    bx += (uint16_t)x;
    bx += (uint16_t)skipx;
    es = dx;
    ds = data_seg;
    si = data_off;
    cx = skipx * dir;    /* imul dir: the first source column drawn */
    di = (uint16_t)endx; /* the column past the last drawn */
    dx = 0xffff;

    for (;;) {
        /* row_top */
        eol8 = 0;
        dx++;
        if ((int16_t)dx >= endyo)
            return;
        if ((int16_t)dx >= skipyo) {
            /* row_draw: dx = the source column */
            uint16_t row_bx = bx, row_dx = dx;
            dx = 0;
            al = seg_byte(ds, si++);
            if (al == 0xff) {
                eol8 = -1;
            } else if (al == 0xfd) {
                /* runs: count, colour pairs */
                while ((int16_t)dx < (int16_t)di) {
                    al = seg_byte(ds, si++);
                    if (al == 0xff) {
                        eol8 = -1;
                        break;
                    }
                    ah = al;
                    al = seg_byte(ds, si++);
                    do { /* a count of 0 runs 256 times */
                        if ((int16_t)dx >= (int16_t)cx && (int16_t)dx < (int16_t)di) {
                            if (al != 0xfd && seg_byte(es, bx) == 0)
                                seg_byte(es, bx) = al;
                            bx += (uint16_t)dir;
                        }
                        dx++;
                    } while (--ah);
                }
            } else {
                /* plain (the first byte is not drawn) */
                while ((int16_t)dx < (int16_t)di) {
                    al = seg_byte(ds, si++);
                    if (al == 0xff) {
                        eol8 = -1;
                        break;
                    }
                    if (al == 0xfe) {
                        /* a repeat: count, colour */
                        al = seg_byte(ds, si++);
                        ah = al;
                        al = seg_byte(ds, si++);
                        do {
                            if ((int16_t)dx >= (int16_t)cx && (int16_t)dx < (int16_t)di) {
                                if (al != 0xfd && seg_byte(es, bx) == 0)
                                    seg_byte(es, bx) = al;
                                bx += (uint16_t)dir;
                            }
                            dx++;
                        } while (--ah);
                    } else {
                        /* literal */
                        if ((int16_t)dx >= (int16_t)cx && (int16_t)dx < (int16_t)di) {
                            if (al != 0xfd && seg_byte(es, bx) == 0)
                                seg_byte(es, bx) = al;
                            bx += (uint16_t)dir;
                        }
                        dx++;
                    }
                }
            }
            /* row_end */
            dx = row_dx;
            bx = row_bx;
            bx += (uint16_t)pitch;
            if (bx & 0x8000) {
                bx -= 0x7000;
                es += 0x700;
            }
        }
        /* row_next: a row not ended by its 0xff (clipped, or above the top) is skipped to it */
        if (eol8 != -1) {
            do
                al = seg_byte(ds, si++);
            while (al != 0xff);
        }
    }
}

void draw_icon_scaled_under(int16_t icon, IconSheet__v2 *sheet, DosPort *port, int16_t x, int16_t y,
                            int16_t scale)
{
    if (port_is_canvas(*port)) { /* the wide view's canvas (canvas.h) */
        canvas_draw_icon_scaled_under(icon, sheet, port, x, y, scale);
        return;
    }
    /* names chosen for the frame slots (the _asm block turns /Oe off) */
    int16_t eol8;
    int16_t pitch;
    int16_t visw;
    IconRec__v2 *rec;
    int16_t skipyo;
    int16_t maxy;
    int16_t endyo;
    int16_t skipx;
    int16_t maxdimo;
    int16_t ihn;
    int16_t maxx1;
    int16_t endx;
    int16_t iwo;
    int16_t outho;
    char tab[320];
    int16_t out;
    int16_t dir;

    maxx1 = port->w - 1;
    maxy = port->h - 1;

    /* draw_icon's row format (0xff empty row, 0xfd run-length row, else a plain row whose first
     * byte is skipped, 0xfe count colour repeats, colour 0xfd transparent, negative icon =
     * mirrored), scaled to scale percent by dropping source rows and columns: tab[i] != 0
     * keeps source row/column i. The scaled icon is centred on x and bottom-aligned on y.
     * Under: a pixel is written only where the port holds 0. */
    uint16_t ax, bx, cx, dx, di, si, es, ds;
    uint8_t al, ah, cl;

    dir = icon < 0 ? -1 : 1;
    icon &= 0x7fff;
    {
        uint32_t sp = mem_far_of(sheet);
        bx = (icon * 12) + (uint16_t)sp + 0x36;
        rec = (IconRec__v2 *)&seg_byte(sp >> 16, bx);
    }
    uint16_t data_off = rec->data.off, data_seg = rec->data.seg;   /* data5 */
    uint16_t bits_off = port->bits.off, bits_seg = port->bits.seg; /* pbitsm */
    pitch = port->w;
    iwo = rec->w;
    ihn = rec->h;
    maxdimo = iwo >= ihn ? iwo : ihn;

    /* the kept rows/columns: an accumulator from 50 gains scale each step and keeps the
     * step when it reaches 100 (one 100 taken off); out/outho count those below iwo/ihn */
    di = 0;
    si = (uint16_t)scale;
    out = 0;
    outho = 0;
    ax = 50;
    bx = (uint16_t)iwo;
    dx = (uint16_t)ihn;
    do {
        ax += si;
        if ((int16_t)ax < 100) {
            tab[(int16_t)di] = 0;
        } else {
            tab[(int16_t)di] = (char)0xff;
            ax -= 100;
            if ((int16_t)di < (int16_t)bx)
                out++;
            if ((int16_t)di < (int16_t)dx)
                outho++;
        }
        di++;
    } while ((int16_t)di < maxdimo);
    x -= (uint16_t)out >> 1; /* shr */
    y -= outho;
    y++;

    /* clip x */
    bx = (uint16_t)out;
    cx = 0;
    ax = (uint16_t)x;
    dx = ax + bx - 1;
    if ((int16_t)ax < 0) {
        bx += ax;
        cx -= ax;
    }
    if ((int16_t)dx > maxx1) /* sub dx, maxx1; jle */
        bx -= (uint16_t)(dx - maxx1);
    skipx = (int16_t)cx;
    visw = (int16_t)bx;
    cx += bx;
    endx = (int16_t)cx;
    if ((int16_t)bx <= 0)
        return;
    if (dir != 1) {
        /* mirrored: x = the icon's right column, skipx/endx in mirrored output columns */
        di = (uint16_t)out;
        ax = ax + di - 1;
        x = (int16_t)ax;
        di = di - cx;
        di = (uint16_t)-di;
        skipx = (int16_t)di;
        di = (uint16_t)-di;
        di += (uint16_t)visw;
        endx = (int16_t)di;
    }

    /* clip y */
    bx = (uint16_t)outho;
    cx = 0;
    ax = (uint16_t)y;
    dx = ax + bx - 1;
    if ((int16_t)ax < 0) {
        bx += ax;
        cx -= ax;
    }
    if ((int16_t)dx > maxy)
        bx -= (uint16_t)(dx - maxy);
    skipyo = (int16_t)cx;
    endyo = cx + bx;
    if ((int16_t)bx <= 0)
        return;

    /* the first row drawn: step down y + skipyo rows, renormalising the far pointer whenever
     * its offset reaches 0x8000 (offset - 0x7000, segment + 0x700: the same address) */
    bx = bits_off;
    dx = bits_seg;
    di = (uint16_t)pitch;
    cx = cx + ax;
    if ((uint16_t)(cx) != 0) {
        do {
            bx += di;
            if (bx & 0x8000) {
                bx -= 0x7000;
                dx += 0x700;
            }
        } while (--cx); /* loop */
    }
    bx += (uint16_t)x;
    bx += (uint16_t)skipx;
    es = dx;
    ds = data_seg;
    si = data_off;
    skipx = skipx * dir; /* imul dir: the first output column drawn */
    di = 0xffff;         /* the source row */
    dx = 0xffff;         /* the output row */

    for (;;) {
        /* row_top */
        eol8 = 0;
        di++;
        if ((int16_t)di >= ihn)
            return;
        if (tab[(int16_t)di] != 0) {
            dx++;
            if ((int16_t)dx >= endyo)
                return;
            if ((int16_t)dx >= skipyo) {
                /* row_draw: di = the source column, dx = the output column */
                uint16_t row_d = di, row_bx = bx, row_dx = dx;
                di = 0;
                dx = 0;
                al = seg_byte(ds, si++);
                if (al == 0xff) {
                    eol8 = -1;
                } else if (al == 0xfd) {
                    /* runs: count, colour pairs */
                    while ((int16_t)dx < endx) {
                        al = seg_byte(ds, si++);
                        if (al == 0xff) {
                            eol8 = -1;
                            break;
                        }
                        ah = al;
                        al = seg_byte(ds, si++);
                        do { /* a count of 0 runs 256 times */
                            cl = (uint8_t)tab[(int16_t)di];
                            if (cl != 0) {
                                if ((int16_t)dx >= skipx && (int16_t)dx < endx) {
                                    if (al != 0xfd && seg_byte(es, bx) == 0)
                                        seg_byte(es, bx) = al;
                                    bx += (uint16_t)dir;
                                }
                                dx++;
                            }
                            di++;
                        } while (--ah);
                    }
                } else {
                    /* plain (the first byte is not drawn) */
                    while ((int16_t)dx < endx) {
                        al = seg_byte(ds, si++);
                        if (al == 0xff) {
                            eol8 = -1;
                            break;
                        }
                        if (al == 0xfe) {
                            /* a repeat: count, colour */
                            al = seg_byte(ds, si++);
                            ah = al;
                            al = seg_byte(ds, si++);
                            do {
                                cl = (uint8_t)tab[(int16_t)di];
                                if (cl != 0) {
                                    if ((int16_t)dx >= skipx && (int16_t)dx < endx) {
                                        if (al != 0xfd && seg_byte(es, bx) == 0)
                                            seg_byte(es, bx) = al;
                                        bx += (uint16_t)dir;
                                    }
                                    dx++;
                                }
                                di++;
                            } while (--ah);
                        } else {
                            /* literal */
                            cl = (uint8_t)tab[(int16_t)di];
                            if (cl != 0) {
                                if ((int16_t)dx >= skipx && (int16_t)dx < endx) {
                                    if (al != 0xfd && seg_byte(es, bx) == 0)
                                        seg_byte(es, bx) = al;
                                    bx += (uint16_t)dir;
                                }
                                dx++;
                            }
                            di++;
                        }
                    }
                }
                /* row_end */
                dx = row_dx;
                bx = row_bx;
                di = row_d;
                bx += (uint16_t)pitch;
                if (bx & 0x8000) {
                    bx -= 0x7000;
                    es += 0x700;
                }
            }
        }
        /* row_next: a row not ended by its 0xff (dropped, clipped, above the top) is skipped */
        if (eol8 != -1) {
            do
                al = seg_byte(ds, si++);
            while (al != 0xff);
        }
    }
}

void draw_icon_shadow(int16_t icon, IconSheet__v2 *sheet, DosPort *port, int16_t x, int16_t y, char color)
{
    if (port_is_canvas(*port)) { /* the wide view's canvas (canvas.h) */
        canvas_draw_icon_shadow(icon, sheet, port, x, y, color);
        return;
    }
    /* names chosen for the frame slots (the _asm block turns /Oe off) */
    int16_t eol8;
    int16_t pitch;
    int16_t visw;
    IconRec__v2 *rec;
    int16_t skipyo;
    int16_t maxy;
    int16_t endyo;
    int16_t skipx;
    int16_t maxx1;
    int16_t endx;
    int16_t ihn;
    int16_t iwo;
    int16_t dir;

    maxx1 = port->w - 1;
    maxy = port->h - 1;

    /* The icon's rows: the first byte 0xff = an empty row, 0xfd = run-length row (count, colour
     * pairs), anything else = a plain row (that byte skipped; then 0xfe count colour = a repeat,
     * other bytes one pixel each). 0xff ends a row, colour 0xfd is transparent (the pixel is
     * passed over). A negative icon number draws it mirrored (dir = -1).
     * Shadow: every opaque pixel is written as color. The asm loads color into AL, so in a run
     * or repeat the pixels after the first opaque one compare color against 0xfd. */
    uint16_t ax, bx, cx, dx, di, si, es, ds;
    uint8_t al, ah;

    dir = icon < 0 ? -1 : 1;
    icon &= 0x7fff;
    {
        uint32_t sp = mem_far_of(sheet);
        bx = (icon * 12) + (uint16_t)sp + 0x36;
        rec = (IconRec__v2 *)&seg_byte(sp >> 16, bx);
    }
    uint16_t data_off = rec->data.off, data_seg = rec->data.seg;   /* data5 */
    uint16_t bits_off = port->bits.off, bits_seg = port->bits.seg; /* pbitsm */
    pitch = port->w;
    iwo = rec->w;
    ihn = rec->h;

    /* clip x */
    bx = (uint16_t)iwo;
    cx = 0;
    ax = (uint16_t)x;
    dx = ax + bx - 1;
    if ((int16_t)ax < 0) {
        bx += ax;
        cx -= ax;
    }
    if ((int16_t)dx > maxx1) /* sub dx, maxx1; jle */
        bx -= (uint16_t)(dx - maxx1);
    skipx = (int16_t)cx;
    visw = (int16_t)bx;
    cx += bx;
    endx = (int16_t)cx;
    if ((int16_t)bx <= 0)
        return;
    if (dir != 1) {
        /* mirrored: x = the icon's right column, skipx/endx in mirrored source columns */
        di = (uint16_t)iwo;
        ax = ax + di - 1;
        x = (int16_t)ax;
        di = di - cx;
        di = (uint16_t)-di;
        skipx = (int16_t)di;
        di = (uint16_t)-di;
        di += (uint16_t)visw;
        endx = (int16_t)di;
    }

    /* clip y */
    bx = (uint16_t)ihn;
    cx = 0;
    ax = (uint16_t)y;
    dx = ax + bx - 1;
    if ((int16_t)ax < 0) {
        bx += ax;
        cx -= ax;
    }
    if ((int16_t)dx > maxy)
        bx -= (uint16_t)(dx - maxy);
    skipyo = (int16_t)cx;
    endyo = cx + bx;
    if ((int16_t)bx <= 0)
        return;

    /* the first row drawn: step down y + skipyo rows, renormalising the far pointer whenever
     * its offset reaches 0x8000 (offset - 0x7000, segment + 0x700: the same address) */
    bx = bits_off;
    dx = bits_seg;
    di = (uint16_t)pitch;
    cx = cx + ax;
    if ((uint16_t)(cx) != 0) {
        do {
            bx += di;
            if (bx & 0x8000) {
                bx -= 0x7000;
                dx += 0x700;
            }
        } while (--cx); /* loop */
    }
    bx += (uint16_t)x;
    bx += (uint16_t)skipx;
    es = dx;
    ds = data_seg;
    si = data_off;
    cx = skipx * dir;    /* imul dir: the first source column drawn */
    di = (uint16_t)endx; /* the column past the last drawn */
    dx = 0xffff;

    for (;;) {
        /* row_top */
        eol8 = 0;
        dx++;
        if ((int16_t)dx >= endyo)
            return;
        if ((int16_t)dx >= skipyo) {
            /* row_draw: dx = the source column */
            uint16_t row_bx = bx, row_dx = dx;
            dx = 0;
            al = seg_byte(ds, si++);
            if (al == 0xff) {
                eol8 = -1;
            } else if (al == 0xfd) {
                /* runs: count, colour pairs */
                while ((int16_t)dx < (int16_t)di) {
                    al = seg_byte(ds, si++);
                    if (al == 0xff) {
                        eol8 = -1;
                        break;
                    }
                    ah = al;
                    al = seg_byte(ds, si++);
                    do { /* a count of 0 runs 256 times */
                        if ((int16_t)dx >= (int16_t)cx && (int16_t)dx < (int16_t)di) {
                            if (al != 0xfd) {
                                al = (uint8_t)color; /* mov al, color: the rest of the run is color */
                                seg_byte(es, bx) = al;
                            }
                            bx += (uint16_t)dir;
                        }
                        dx++;
                    } while (--ah);
                }
            } else {
                /* plain (the first byte is not drawn) */
                while ((int16_t)dx < (int16_t)di) {
                    al = seg_byte(ds, si++);
                    if (al == 0xff) {
                        eol8 = -1;
                        break;
                    }
                    if (al == 0xfe) {
                        /* a repeat: count, colour */
                        al = seg_byte(ds, si++);
                        ah = al;
                        al = seg_byte(ds, si++);
                        do {
                            if ((int16_t)dx >= (int16_t)cx && (int16_t)dx < (int16_t)di) {
                                if (al != 0xfd) {
                                    al = (uint8_t)color; /* mov al, color: the rest of the run is color */
                                    seg_byte(es, bx) = al;
                                }
                                bx += (uint16_t)dir;
                            }
                            dx++;
                        } while (--ah);
                    } else {
                        /* literal */
                        if ((int16_t)dx >= (int16_t)cx && (int16_t)dx < (int16_t)di) {
                            if (al != 0xfd) {
                                al = (uint8_t)color; /* mov al, color */
                                seg_byte(es, bx) = al;
                            }
                            bx += (uint16_t)dir;
                        }
                        dx++;
                    }
                }
            }
            /* row_end */
            dx = row_dx;
            bx = row_bx;
            bx += (uint16_t)pitch;
            if (bx & 0x8000) {
                bx -= 0x7000;
                es += 0x700;
            }
        }
        /* row_next: a row not ended by its 0xff (clipped, or above the top) is skipped to it */
        if (eol8 != -1) {
            do
                al = seg_byte(ds, si++);
            while (al != 0xff);
        }
    }
}

/* An insertion sort of key[0..n-1], payload[] moved with it. From i, the first j with
 * key[j+1] < key[j] (unsigned); i follows the scan, so a restart resumes there. key[j+1]
 * (AL/AX) and payload[j+1] (DL) are lifted out: both arrays close the gap with a forward
 * copy (rep movsw / rep movsb). Then the first k in [0, n-1) with key[k] >= the lifted
 * key (k = n-1 when none); both arrays open a gap at k with a backward copy (std; rep), and
 * the pair goes in. The rep copies run element by element in the asm's direction. */
template <class P> static void sort_keyed(int16_t n, P *payload, uint16_t *key)
{
    int16_t i = 0;
    for (;;) {
        int16_t si = i;
        int16_t dx = n - 1;
        for (;;) {
            if (!(si < dx))
                return;
            if ((uint16_t)(key[si + 1]) < (uint16_t)(key[si]))
                break;
            si++;
            i = si;
        }
        /* lift */
        uint16_t ax = key[si + 1];
        uint16_t cx = (dx - si) - 1;
        for (uint16_t k = 0; (uint16_t)(k) < (uint16_t)(cx); k++)
            key[(int16_t)(si + 1) + k] = key[(int16_t)(si + 2) + k];
        P dl = payload[si + 1];
        for (uint16_t k = 0; (uint16_t)(k) < (uint16_t)(cx); k++)
            payload[(int16_t)(si + 1) + k] = payload[(int16_t)(si + 2) + k];
        /* find */
        int16_t pos = 0;
        int16_t lim = n - 1;
        while (pos < lim && !((uint16_t)(ax) <= (uint16_t)(key[pos])))
            pos++;
        /* place */
        uint16_t m = lim - pos;
        if ((uint16_t)(m) != 0) {
            for (uint16_t k = m; (uint16_t)(k) != 0; k--)
                key[pos + k] = key[(uint16_t)(pos + k) - 1];
            for (uint16_t k = m; (uint16_t)(k) != 0; k--)
                payload[pos + k] = payload[(uint16_t)(pos + k) - 1];
        }
        /* put */
        payload[pos] = dl;
        key[pos] = ax;
    }
}

void sort_16x16(int16_t n, char *payload, uint16_t *key)
{
    DOS_LOCAL(char, pad, [14]);

    (void)pad;
    sort_keyed(n, payload, key);
}

/* the same sort with 16-bit payloads: the whole indexes beside a byte payload of their low bits
 * (docs/limits-plan.md), put in the same order */
void sort_16x16_wide(int16_t n, int16_t *payload, uint16_t *key)
{
    sort_keyed(n, payload, key);
}
