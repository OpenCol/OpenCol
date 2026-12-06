/* gfx/text.cpp -- text in a font.
 *
 * From decomp/src/root_0c11, decomp/src/root_0c28, decomp/src/root_0c2a. */
#include "port.h"
#include "gfx/gfx.h"

int16_t draw_text(DosPort *port, int16_t x, int16_t y, uint8_t *font, char *s, int16_t gap)
{
    if (port_is_canvas(*port)) { /* the wide view's canvas (canvas.h) */
        return canvas_draw_text(port, x, y, font, s, gap);
    }
    /* names chosen for the frame slots (the _asm block turns /Oe off) */
    int16_t pitch;
    DOS_LOCAL(char, buf, [80]);
    Colours cols;
    char rows;
    int16_t bottom;
    int16_t skip;
    int16_t clip;
    int16_t cursor;
    int16_t result;

    result = clip = skip = 0;
    cols = g_text_color;
    _fstrcpy(buf, s);
    if (y < 0) {
        skip = -y;
        y = 0;
    }
    rows = (int16_t)(*font - skip) >= 0 ? (int16_t)(*font - skip) : 0;
    bottom = (rows + y) - 1;
    if (bottom > (int16_t)(port->h - 1)) {
        clip = (int16_t)((bottom - port->h) + 1) > rows ? rows : (int16_t)((bottom - port->h) + 1);
        rows -= clip;
    }
    if (rows <= 0)
        return result;
    port_pixel(port, x, y); /* the original's dst: the code below computes its offset itself */
    pitch = port->w;
    cursor = x;
    {
        /* The glyphs: the font's width bytes at font + 2 + (c - 1), the glyph offsets (in the
         * font's segment) at font + 0x82 + 2 (c - 1), each glyph row (width + 3) / 4 bytes of
         * 2-bit pixels, high bits first, mapped through cols (0xff = transparent). A character
         * 0 or 0x81..0xff ends the string. The pixel offset advances with no renormalisation, so
         * it wraps in its segment as the asm's DI did. */
        uint16_t es = port->bits.seg;                       /* les di, port_pixel's */
        uint16_t doff = port->bits.off + (y * port->w) + x; /* far value */
        uint16_t di = doff;
        uint32_t fp = mem_far_of(font);
        uint16_t ds = fp >> 16, si = (uint16_t)fp; /* lds si, font */
        const char *bx = buf;                      /* ss:bx */
        uint16_t ax, cx, dx;
        uint8_t al, cl, ch, dl, dh;

        for (;;) {
            dl = (uint8_t)*bx++;
            dl--;
            if (dl & 0x80)
                break; /* done */
            const char *save_bx = bx;
            uint16_t save_si = si, save_di = di;
            uint16_t idx = dl;
            cl = g_mem[((uint32_t)ds << 4) + (uint16_t)(idx + si + 2)];
            if (cl != 0) {
                cx = cl;
                cursor += (int16_t)cx;
                if ((uint16_t)cursor > (uint16_t)pitch) { /* jbe: unsigned */
                    di = save_di;                         /* stop */
                    break;
                }
                idx <<= 1;
                uint8_t *w = g_mem + ((uint32_t)ds << 4) + (uint16_t)(idx + si + 0x82);
                si = w[0] | (w[1] << 8);
                ax = (uint16_t)skip;
                if ((uint16_t)(ax) != 0) {
                    dx = cl;
                    dx--;
                    dx >>= 2;
                    dx++;
                    ax = ax * dx; /* mul: the low word */
                    si += ax;
                }
                dh = (uint8_t)rows;
                for (;;) {
                    /* row */
                    dl = cl;
                    ch = 4;
                    al = g_mem[((uint32_t)ds << 4) + si++];
                    uint16_t row_d = di;
                    for (;;) {
                        /* pixel: shl ax, 2 moves the top two bits of al into ah */
                        uint8_t c = cols.c[al >> 6];
                        al = (uint8_t)(al << 2);
                        if (c != 0xff)
                            g_mem[((uint32_t)es << 4) + di] = c;
                        di++;
                        if (--dl == 0)
                            break;
                        if (--ch == 0) {
                            al = g_mem[((uint32_t)ds << 4) + si++];
                            ch = 4;
                        }
                    }
                    di = row_d; /* row_done */
                    if (--dh == 0)
                        break;
                    di += (uint16_t)pitch;
                }
            }
            /* skip_char */
            di = save_di;
            ax = (uint16_t)(int16_t)(int8_t)cl; /* cbw */
            if ((uint16_t)(ax) != 0) {
                di += ax;
                di += (uint16_t)gap;
                cursor += gap;
            }
            si = save_si;
            bx = save_bx;
        }
        result = x + (di - doff);
    }
    return result;
}

void text_colors(int16_t a, int16_t b, int16_t c, int16_t d)
{
    g_text_color__u8[0] = a;
    g_text_color__u8[1] = b;
    g_text_color__u8[2] = c;
    g_text_color__u8[3] = d;
}

/* The width of s in the font: each character's width byte (font + 2 + c - 1, c sign-extended,
 * the offset wrapping in the font's segment), plus spacing after every character of non-zero
 * width but the last. */
int16_t text_width(int16_t spacing, void *font, char *s)
{
    int16_t total;

    total = 0;
    if (*s != 0) {
        uint32_t fp = mem_far_of(font);
        uint16_t fseg = fp >> 16, foff = (uint16_t)fp;
        do {
            uint16_t di = (int16_t)*s - 1; /* cbw */
            s++;
            di += foff;
            uint16_t cx = g_mem[((uint32_t)fseg << 4) + (uint16_t)(di + 2)];
            if ((int16_t)cx > 0 && *s != 0)
                cx += (uint16_t)spacing;
            total += (int16_t)cx;
        } while (*s != 0);
    }
    return total;
}
