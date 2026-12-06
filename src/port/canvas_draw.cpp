/* canvas_draw.cpp -- the original's icon, tile and text drawing on a canvas (canvas.h): each runs
 * unchanged on a band of the canvas's rows staged in DOS memory. The game's functions call
 * these first when their port is a canvas, and these call them back with the staged port. */
#define MSC_IMPL /* the native C library, not the game's */
#include "port.h"
#include "gfx/gfx.h"
#include "view/view.h"

/* an icon's record in its sheet, found as the drawing functions find it */
static IconRec__v2 *icon_rec(int16_t icon, IconSheet__v2 *sheet)
{
    uint32_t sp = mem_far_of(sheet);
    uint16_t bx = (uint16_t)((uint16_t)(icon & 0x7fff) * 12 + (uint16_t)sp + 0x36);
    return (IconRec__v2 *)&seg_byte((uint16_t)(sp >> 16), bx);
}

void canvas_draw_icon(int16_t icon, IconSheet__v2 *sheet, DosPort *port, int16_t x, int16_t y)
{
    IconRec__v2 *r = icon_rec(icon, sheet);
    int16_t w = r->w, h = r->h;
    canvas_band_void(*port, y, h, x, x + w,
                     [&](DosPort *p, int16_t yy) { draw_icon(icon, sheet, p, x, yy); });
}

void canvas_draw_icon_under(int16_t icon, IconSheet__v2 *sheet, DosPort *port, int16_t x, int16_t y)
{
    IconRec__v2 *r = icon_rec(icon, sheet);
    int16_t w = r->w, h = r->h;
    canvas_band_void(*port, y, h, x, x + w,
                     [&](DosPort *p, int16_t yy) { draw_icon_under(icon, sheet, p, x, yy); });
}

/* scaled: centred on x and bottom-aligned, so a generous band of whole rows */
void canvas_draw_icon_scaled(int16_t icon, IconSheet__v2 *sheet, DosPort *port, int16_t x, int16_t y,
                             int16_t scale)
{
    int h = icon_rec(icon, sheet)->h;
    int k = scale > 100 ? (scale + 99) / 100 : 1;
    canvas_band_void(
        *port, y - h * k, h * (2 * k + 1), 0, 0, /* yy: the band's top; + h * k: y's row */
        [&](DosPort *p, int16_t yy) { draw_icon_scaled(icon, sheet, p, x, (int16_t)(yy + h * k), scale); });
}

void canvas_draw_icon_scaled_under(int16_t icon, IconSheet__v2 *sheet, DosPort *port, int16_t x, int16_t y,
                                   int16_t scale)
{
    int h = icon_rec(icon, sheet)->h;
    int k = scale > 100 ? (scale + 99) / 100 : 1;
    canvas_band_void(*port, y - h * k, h * (2 * k + 1), 0, 0, [&](DosPort *p, int16_t yy) {
        draw_icon_scaled_under(icon, sheet, p, x, (int16_t)(yy + h * k), scale);
    });
}

void canvas_draw_icon_shadow(int16_t icon, IconSheet__v2 *sheet, DosPort *port, int16_t x, int16_t y,
                             char color)
{
    int h = icon_rec(icon, sheet)->h;
    canvas_band_void(*port, y - 4, h + 8, 0, 0, [&](DosPort *p, int16_t yy) {
        draw_icon_shadow(icon, sheet, p, x, (int16_t)(yy + 4), color);
    });
}

/* tiles: 16 x 16 from (x, y); the small ones (16 >> shift) bottom-aligned on y and centred on x.
 * The small one drawn under (kind 3) leaves its destination in place for each pixel it keeps,
 * so the rest of the row and the rows after land further left, up to 64 pixels: whole rows,
 * and the row above */
void canvas_tile_draw(int kind, char *tiles, int16_t t, DosPort *port, int16_t x, int16_t y, int16_t shift)
{
    int y0 = kind < 2 ? y : kind == 2 ? y - 15 : y - 16, x0 = kind < 2 ? x : x - 8;
    int rows = kind == 3 ? 17 : 16, xa = kind == 3 ? 0 : x0, xb = kind == 3 ? 0 : x0 + 16;
    canvas_band_void(*port, y0, rows, xa, xb, [&](DosPort *p, int16_t yy) {
        yy = (int16_t)(yy + (y - y0)); /* the band's row of y itself */
        switch (kind) {
        case 0:
            tile_draw(tiles, t, p, x, yy);
            break;
        case 1:
            tile_draw_under(tiles, t, p, x, yy);
            break;
        case 2:
            tile_draw_small(tiles, t, p, x, yy, shift);
            break;
        default:
            tile_draw_small_under(tiles, t, p, x, yy, shift);
            break;
        }
    });
}

/* text: the font's height in whole rows */
int16_t canvas_draw_text(DosPort *port, int16_t x, int16_t y, uint8_t *font, char *s, int16_t gap)
{
    return canvas_band(*port, y, font[0], 0, 0,
                       [&](DosPort *p, int16_t yy) { return draw_text(p, x, yy, font, s, gap); });
}
