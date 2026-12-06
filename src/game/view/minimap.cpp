/* view/minimap.cpp -- the minimap.
 *
 * From decomp/src/ovl21_66850. */
#include "port.h"
#include "view/view.h"
#include "gfx/gfx.h"
#include "map/map.h"
#include "units/units.h"

uint8_t icon_centre_colour(int16_t icon)
{
    DOS_LOCAL(uint8_t, buf, [256]);
    DOS_LOCAL(DosPort, port, );

    port.w = port.h = 16;
    port.bits = buf;
    draw_icon(icon, (IconSheet__v2 *)(g_map_icons), &port, 0, 0);
    return buf[136];
}

uint8_t tile_centre_colour(int16_t tile)
{
    DOS_LOCAL(uint8_t, buf, [256]);
    DOS_LOCAL(DosPort, port, );

    port.w = port.h = 16;
    port.bits = buf;
    tile_draw((char *)(g_terrain_tiles), tile, &port, 0, 0);
    return buf[136];
}

void init_terrain_colours(void)
{
    int16_t i;

    for (i = 0; i < 8; i++) {
        g_terrain_colour[i] = tile_centre_colour(i);
        g_terrain_colour[i + 16] = tile_centre_colour(i);
        g_terrain_colour[i + 8] = tile_centre_colour(i);
    }
    g_terrain_colour[24] = tile_centre_colour(24);
    g_terrain_colour[25] = tile_centre_colour(25);
    g_terrain_colour[26] = tile_centre_colour(26);
    g_terrain_colour[TERRAIN_MOUNTAINS] = icon_centre_colour(33);
    g_terrain_colour[TERRAIN_HILLS] = icon_centre_colour(49);
}

int16_t mini_zero(void)
{
    return 0;
}

void mini_recenter(void)
{
    g_mini_x = g_map_center_x - 28;
    g_mini_y = g_map_center_y - 19;
    g_mini_x = minimax(g_mini_x, 1, g_map_size.w - 57);
    g_mini_y = minimax(g_mini_y, 1, g_map_size.h - 40);
}

void BlastMiniRegion(int16_t x, int16_t y, int16_t cols, int16_t rows, int16_t viewer, int16_t white)
{
    DRAW_SURVEY("BlastMiniRegion");
    uint8_t *p0;
    uint8_t *p1;
    uint8_t *p3;
    uint8_t *p2;
    uint8_t *dst;
    uint8_t terrain;
    uint8_t feature;
    uint8_t colour;
    DOS_LOCAL(uint8_t, site, );
    uint8_t t2;
    int16_t map;
    int16_t port;
    int16_t col;
    int16_t row;
    int16_t mask;
    int16_t n;
    int16_t u;

    if (x < 0 || y < 0 || (int16_t)(x + cols) > g_map_size.w || (int16_t)(y + rows) > g_map_size.h) {
        /* opencol: a map narrower or shorter than the minimap (58 x 41; the original's maps never
         * were) puts it at a negative corner: the squares off the map are black, not the bytes
         * before and after the planes */
        classic_check("a map smaller than the minimap");
        fill_rect(x - g_mini_x + LAYOUT_R(252), y - g_mini_y + 9, cols, g_screen_port, rows, 0);
        int16_t x0 = max(x, (int16_t)0), y0 = max(y, (int16_t)0);
        int16_t x1 = min((int16_t)(x + cols), (int16_t)g_map_size.w),
                y1 = min((int16_t)(y + rows), (int16_t)g_map_size.h);
        if (x1 > x0 && y1 > y0)
            BlastMiniRegion(x0, y0, x1 - x0, y1 - y0, viewer, white);
        return;
    }
    if (viewer >= 0)
        mask = 0x10 << viewer;
    else
        mask = 0;
    p0 = map_loc(x, y);
    p1 = feature_loc(x, y);
    p3 = site_loc(x, y);
    p2 = continent_loc(x, y);
    dst = (uint8_t *)(port_pixel(&g_screen_port, x - g_mini_x + LAYOUT_R(252), y - g_mini_y + 9));
    map = g_map_size.w;
    port = g_screen_port.w;
    for (row = 0; row < rows; row++) {
        for (col = 0; col < cols; col++) {
            terrain = *p0++;
            t2 = *p2++;
            feature = *p1++;
            site = *p3++;
            if (white) {
                colour = 15;
            } else if (mask && !(mask & site)) {
                colour = 0;
            } else {
                colour = 0;
                if (feature & MAP1_SETTLEMENT) {
                    n = t2 >> 4;
                    colour = n < 4 ? g_nation_colour[n] : g_tribe_colour[n - 4];
                } else if (feature & MAP1_UNIT) {
                    u = top_unit_in_square(x + col, y + row);
                    if (u >= 0) {
                        if ((UNIT_SEEN_BY(viewer) & g_units[u].flags) || g_game.reveal_all != 0) {
                            n = t2 >> 4;
                            colour = n < 4 ? g_nation_colour[n] : g_tribe_colour[n - 4];
                            if (g_units[u].type == UNIT_PRIVATEER && (char)unit_nation(u) != (char)viewer
                                && g_game.reveal_all == 0 && g_units[u].link2 < 0)
                                colour = 8;
                        }
                    }
                }
                if (colour == 0) {
                    if (terrain & MAP0_HILLY) {
                        if (terrain & MAP0_MOUNTAINS)
                            terrain = TERRAIN_MOUNTAINS;
                        else
                            terrain = TERRAIN_HILLS;
                    } else {
                        terrain = terrain & MAP0_TERRAIN_MASK;
                    }
                    colour = g_terrain_colour[terrain];
                }
            }
            *dst++ = colour;
        }
        p0 += (int16_t)(map - cols);
        p1 += (int16_t)(map - cols);
        p2 += (int16_t)(map - cols);
        p3 += (int16_t)(map - cols);
        dst += (int16_t)(port - cols);
    }
}

void mini_draw(int16_t viewer)
{
    BlastMiniRegion(g_mini_x, g_mini_y, 56, 39, viewer, 0);
}

void mini_update_region(int16_t x, int16_t y, int16_t w, int16_t h, int16_t update, int16_t viewer,
                        int16_t white)
{
    int16_t x0;
    int16_t y0;

    mini_recenter();
    x0 = max(x, g_mini_x);
    w = max((int16_t)((min((int16_t)((x + w) - 1), (int16_t)(g_mini_x + 55)) - x0) + 1), 0);
    y0 = max(y, g_mini_y);
    h = max((int16_t)((min((int16_t)((y + h) - 1), (int16_t)(g_mini_y + 38)) - y0) + 1), 0);
    if (w == 0 || h == 0)
        return;
    BlastMiniRegion(x0, y0, w, h, viewer, white);
    frame_rect(max(g_mini_x, g_view_x0) - g_mini_x + LAYOUT_R(252), max(g_mini_y, g_view_y0) - g_mini_y + 9,
               min((int16_t)(g_mini_x + 55), g_view_x1) - g_mini_x + LAYOUT_R(252), g_screen_port,
               min((int16_t)(g_mini_y + 38), g_view_y1) - g_mini_y + 9, 15);
    if (update)
        screen_update(x0 - g_mini_x + LAYOUT_R(252), y0 - g_mini_y + 9, x0 - g_mini_x + LAYOUT_R(252),
                      y0 - g_mini_y + 9, w, h);
}

void mini_redraw(int16_t update, int16_t viewer)
{
    DRAW_SURVEY("mini_redraw");
    mini_recenter();
    if (g_wood_tile == 0)
        fill_rect(LAYOUT_R(241), 8, 79, g_screen_port, 41, 0);
    else
        fill_rect_tiled(g_screen_port, *g_wood_tile, LAYOUT_R(241), 8, 79, 41, 0, 0);
    frame_rect(LAYOUT_R(251), 8, LAYOUT_R(308), g_screen_port, 48, 6);
    mini_draw(viewer);
    frame_rect(max(g_mini_x, g_view_x0) - g_mini_x + LAYOUT_R(252), max(g_mini_y, g_view_y0) - g_mini_y + 9,
               min((int16_t)(g_mini_x + 55), g_view_x1) - g_mini_x + LAYOUT_R(252), g_screen_port,
               min((int16_t)(g_mini_y + 38), g_view_y1) - g_mini_y + 9, 15);
    if (update)
        screen_update(LAYOUT_R(241), 8, LAYOUT_R(241), 8, 79, 41);
}

void mini_recenter_far(void)
{
    mini_recenter();
}
