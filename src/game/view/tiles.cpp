/* view/tiles.cpp -- map tiles.
 *
 * From decomp/src/root_0101. */
#include "port.h"
#include "view/view.h"
#include "gfx/gfx.h"
#include "lib/lib.h"

char *tiles_alloc(int16_t n)
{

    return (char *)(far_alloc((int32_t)n << 8));
}

int16_t tile_index(int16_t t)
{
    if (t == 17 || t == 9)
        t = 8;
    else if (t >= 8)
        t -= 15;
    return t;
}

void tile_draw(char *tiles, int16_t t, DosPort *port, int16_t x, int16_t y)
{
    if (port_is_canvas(*port)) { /* the wide view's canvas (canvas.h) */
        canvas_tile_draw(0, tiles, t, port, x, y, 0);
        return;
    }
    char *dst;
    int16_t w6;
    int16_t skip;
    char *src;

    t = tile_index(t);
    dst = port_pixel(port, x, y);
    w6 = port->w;
    skip = w6 - 16;
    src = tiles + ((int16_t)(t << 8));
    (void)dst;
    (void)src;
    {
        /* les di, dst / lds si, src as the original's far pointers: port_pixel's offset and
         * tiles' offset add in 16 bits inside their segments, and so do di and si */
        uint16_t es = port->bits.seg;
        uint16_t di = port->bits.off + (y * port->w) + x;
        uint32_t tf = mem_far_of(tiles);
        uint16_t ds_ = tf >> 16;
        uint16_t si = (uint16_t)tf + (t << 8);
        uint16_t dx = (uint16_t)skip;
        for (uint16_t bx = 16; (uint16_t)(bx) != 0; bx--) {
            for (uint16_t cx = 16; (uint16_t)(cx) != 0; cx--) /* rep movsb */
                seg_byte(es, di++) = seg_byte(ds_, si++);
            di += dx;
        }
    }
}

void tile_draw_under(char *tiles, int16_t t, DosPort *port, int16_t x, int16_t y)
{
    if (port_is_canvas(*port)) { /* the wide view's canvas (canvas.h) */
        canvas_tile_draw(1, tiles, t, port, x, y, 0);
        return;
    }
    char *dst;
    int16_t w6;
    int16_t skip;
    char *src;

    t = tile_index(t);
    dst = port_pixel(port, x, y);
    w6 = port->w;
    skip = w6 - 16;
    src = tiles + ((int16_t)(t << 8));
    (void)dst;
    (void)src;
    {
        /* les di, dst / lds si, src as the original's far pointers: port_pixel's offset and
         * tiles' offset add in 16 bits inside their segments, and so do di and si */
        uint16_t es = port->bits.seg;
        uint16_t di = port->bits.off + (y * port->w) + x;
        uint32_t tf = mem_far_of(tiles);
        uint16_t ds_ = tf >> 16;
        uint16_t si = (uint16_t)tf + (t << 8);
        uint16_t dx = (uint16_t)skip;
        for (uint16_t bx = 16; (uint16_t)(bx) != 0; bx--) {
            for (uint16_t cx = 16; (uint16_t)(cx) != 0; cx--) {
                /* only where the destination is colour 0 */
                if (seg_byte(es, di) == 0)
                    seg_byte(es, di) = seg_byte(ds_, si); /* movsb */
                di++;
                si++;
            }
            di += dx;
        }
    }
}

void tile_draw_small(char *tiles, int16_t t, DosPort *port, int16_t x, int16_t y, int16_t shift)
{
    if (port_is_canvas(*port)) { /* the wide view's canvas (canvas.h) */
        canvas_tile_draw(2, tiles, t, port, x, y, shift);
        return;
    }
    char *dst;
    int16_t rowstep;
    int16_t half;
    int16_t step;
    int16_t skip;
    int16_t w2;
    int16_t rowsrcj;
    int16_t cnt;
    int16_t rows;
    int16_t off2;
    char *src;

    t = tile_index(t);
    rows = cnt = 16 >> shift;
    step = 1 << shift;
    y -= (int16_t)(cnt - 1);
    x -= cnt >> 1;
    dst = port_pixel(port, x, y);
    w2 = port->w;
    skip = w2 - cnt;
    rowstep = 16 << shift;
    half = step >> 1;
    off2 = half << 4;
    src = tiles + ((int16_t)(t << 8));
    (void)dst;
    (void)src;
    {
        /* les di, dst / lds si, src as the original's far pointers: port_pixel's offset and
         * tiles' offset add in 16 bits inside their segments, and so do di and si */
        uint16_t es = port->bits.seg;
        uint16_t di = port->bits.off + (y * port->w) + x;
        uint32_t tf = mem_far_of(tiles);
        uint16_t ds_ = tf >> 16;
        uint16_t si = (uint16_t)tf + (t << 8);
        si += (uint16_t)half;
        si += (uint16_t)off2;
        uint16_t bx = (uint16_t)rows;
        do { /* a count of 0 runs 65536 times */
            rowsrcj = (int16_t)si;
            uint16_t cx = (uint16_t)cnt;
            do { /* every step-th pixel of the row */
                seg_byte(es, di++) = seg_byte(ds_, si);
                si += (uint16_t)step;
            } while (--cx);
            si = (uint16_t)rowsrcj;
            si += (uint16_t)rowstep;
            di += (uint16_t)skip;
        } while (--bx);
    }
}

void tile_draw_small_under(char *tiles, int16_t t, DosPort *port, int16_t x, int16_t y, int16_t shift)
{
    if (port_is_canvas(*port)) { /* the wide view's canvas (canvas.h) */
        canvas_tile_draw(3, tiles, t, port, x, y, shift);
        return;
    }
    char *dst;
    int16_t rowstep;
    int16_t half;
    int16_t step;
    int16_t skip;
    int16_t w2;
    int16_t rowsrcj;
    int16_t cnt;
    int16_t rows;
    int16_t off2;
    char *src;

    t = tile_index(t);
    rows = cnt = 16 >> shift;
    step = 1 << shift;
    y -= (int16_t)(cnt - 1);
    x -= cnt >> 1;
    dst = port_pixel(port, x, y);
    w2 = port->w;
    skip = w2 - cnt;
    rowstep = 16 << shift;
    half = step >> 1;
    off2 = half << 4;
    src = tiles + ((int16_t)(t << 8));
    (void)dst;
    (void)src;
    {
        /* les di, dst / lds si, src as the original's far pointers: port_pixel's offset and
         * tiles' offset add in 16 bits inside their segments, and so do di and si */
        uint16_t es = port->bits.seg;
        uint16_t di = port->bits.off + (y * port->w) + x;
        uint32_t tf = mem_far_of(tiles);
        uint16_t ds_ = tf >> 16;
        uint16_t si = (uint16_t)tf + (t << 8);
        si += (uint16_t)half;
        si += (uint16_t)off2;
        uint16_t bx = (uint16_t)rows;
        do { /* a count of 0 runs 65536 times */
            rowsrcj = (int16_t)si;
            uint16_t cx = (uint16_t)cnt;
            do {
                if (seg_byte(es, di) == 0) { /* only where the destination is colour 0 */
                    seg_byte(es, di++) = seg_byte(ds_, si);
                    si += (uint16_t)step;
                } else {
                    /* keep: the asm steps si by step + 1 and leaves di where it is, so the
                     * row's later pixels land one to the left for each kept one */
                    si++;
                    si += (uint16_t)step;
                }
            } while (--cx);
            si = (uint16_t)rowsrcj;
            si += (uint16_t)rowstep;
            di += (uint16_t)skip;
        } while (--bx);
    }
}
