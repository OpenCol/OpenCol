/* view/show_map.cpp -- showing the map.
 *
 * From decomp/src/ovl21_66e0c. */
#include "port.h"
#include "view/view.h"
#include "gfx/gfx.h"
#include "lib/lib.h"

void ConformToView(int16_t *x0, int16_t *y0, int16_t *x1, int16_t *y1)
{
    *x0 = max(*x0, g_view_x0);
    *y0 = max(*y0, g_view_y0);
    *x1 = min(*x1, g_view_x1);
    *y1 = min(*y1, g_view_y1);
}

void ConformToViewSize(int16_t *x, int16_t *y, int16_t *w, int16_t *h)
{
    int16_t x1;
    int16_t y1;

    x1 = (*x + *w) - 1;
    y1 = (*y + *h) - 1;
    *x = max(*x, g_view_x0);
    *y = max(*y, g_view_y0);
    x1 = min(x1, g_view_x1);
    y1 = min(y1, g_view_y1);
    *w = (x1 - *x) + 1;
    *h = (y1 - *y) + 1;
    *w = max(0, *w);
    *h = max(0, *h);
}

void UpdateTerrainRegion(int16_t x, int16_t y, int16_t w, int16_t h)
{
    int16_t px;
    int16_t py;
    int16_t pw;
    int16_t ph;

    px = (x - g_view_x0 + g_map_scr_x) * g_tile_w;
    py = (y - g_view_y0 + g_map_scr_y) * g_tile_h;
    pw = g_tile_w * w;
    ph = g_tile_h * h;
    CanvasLayer layer(TAG_MAP); /* opencol: the map's own pixels (canvas.h) */
    port_blit_xy(px, py, px, g_europe_port, g_screen_port, py + 8, pw, ph);
}

void UpdateTerrain(void)
{
    CanvasLayer layer(TAG_MAP); /* opencol: the map's own pixels (canvas.h) */
    port_blit_xy(0, 0, 0, g_europe_port, g_screen_port, 8, g_view_pw, g_view_ph);
}

void show_map_dissolve(void)
{
    uint16_t lfsr;
    uint16_t total;
    uint16_t pos;
    uint16_t count;
    int32_t old;
    int16_t col;
    int16_t row;
    int16_t sx;
    int16_t sy;

    lfsr = 1;
    count = 0;
    old = 0;
    total = g_view_rows * g_view_cols;
    g_fast_ticks = 0;
    for (;;) {
        /* the LFSR step: shift right; if a 1 fell out, xor in the taps B400h */
        lfsr = (lfsr & 1) ? (uint16_t)((lfsr >> 1) ^ 0xb400) : (uint16_t)(lfsr >> 1);
        pos = lfsr - 1;
        if ((uint16_t)(pos) < (uint16_t)(total)) {
            col = (uint16_t)(pos) % (uint16_t)(g_view_cols);
            row = (uint16_t)(pos) / (uint16_t)(g_view_cols);
            sx = (col + g_map_scr_x) * g_tile_w;
            sy = (row + g_map_scr_y) * g_tile_h + 8;
            screen_update(sx, sy, sx, sy, g_tile_w, g_tile_h);
            if ((uint16_t)(total) <= 180) {
                if (old != 0)
                    do {
                        /* wait for the next tick */
                    } while (fast_ticks() - old < 1);
                old = fast_ticks();
            }
        }
        if ((uint16_t)(++count) == 0)
            break;
    }
}

void ShowMap(void)
{
    screen_update(0, 8, 0, 8, g_view_pw, g_view_ph);
}

void ShowMapRegion(int16_t x, int16_t y, int16_t w, int16_t h)
{
    int16_t px;
    int16_t py;
    int16_t pw;
    int16_t ph;

    px = (x - g_view_x0 + g_map_scr_x) * g_tile_w;
    py = (y - g_view_y0 + g_map_scr_y) * g_tile_h + 8;
    pw = g_tile_w * w;
    ph = g_tile_h * h;
    screen_update(px, py, px, py, pw, ph);
}
