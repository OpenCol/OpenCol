/* mapview.c -- the map view: its geometry, the terrain renderer, refreshing it, the cursor. */
/*
 * The view shows map_view_size_x x map_view_size_y squares, from map_corner_x, map_corner_y
 * to map_corner_x2, map_corner_y2, around map_center_x, map_center_y. map_scale is the
 * zoom: at 0 the view holds 15 x 12 squares of 16 pixels, and each step doubles the squares
 * and halves their size, down to 120 x 96 squares of 2 pixels at 3, so the view is always
 * 240 x 192 pixels. A map smaller than the view is centred in it (map_tile_inset_x/y).
 *
 * Drawing goes through two buffers: the terrain is rendered into the original screen
 * (scr_orig) and copied into the work screen (scr_work) 8 rows down, below the menu bar;
 * mouse_video_update then copies the work screen to the display. The cursor square is drawn
 * in the work screen only, so restoring a square from scr_orig erases it.
 *
 * The terrain is the game's: opencol renders it with the game's own code (view/terrain.cpp,
 * through src/port/map_api.h) on the editor's planes, as a new game will show the map: every
 * square seen, no square owned, the resources and rumours of the layers shown (the seed is 0
 * here, so the computed ones never appear). The villages' and starts' marks (layers.h) are the
 * editor's own, drawn over each square inside the map's border.
 */
#include <stdlib.h>

#include "msc.h"
#include "assets.h"
#include "buffer.h"
#include "edit.h"
#include "editstate.h"
#include "error.h"
#include "font.h"
#include "infopanel.h"
#include "input.h"
#include "loader.h"
#include "map.h"
#include "mapedit.h"
#include "mapview.h"
#include "menu.h"
#include "mouse.h"
#include "pack.h"
#include "pal.h"
#include "popup.h"
#include "records.h"
#include "screen.h"
#include "sprite.h"
#include "timer.h"
#include "units.h"
#include "w16types.h"
#include "layers.h" /* opencol */
#include <string.h>
#include "../../port/map_api.h" /* opencol: the game's renderer */
#pragma pack(2)   /* records packed on 2-byte boundaries, as the 1994 compiler did */

/* opencol: the view's geometry and its terrain are the game's (view/terrain.cpp, through
 * src/port/map_api.h): the game's ComputeViewParameters and GenerateTerrainMapRegion on the
 * editor's planes, into scr_orig. The view's state in, from the editor's globals. */
static void view_in(MapApiView *v)
{
    memset(v, 0, sizeof *v);
    v->center_x = map_center_x;
    v->center_y = map_center_y;
    v->zoom = map_scale;
    v->pixel_w = map_pixel_size_x;
    v->pixel_h = map_pixel_size_y;
    v->resources = mxl_plane_shown(MXL_RESOURCES);
    v->rumours = mxl_plane_shown(MXL_RUMOURS);
    map_api_planes(map, feature, continent, site, map_file.w, map_file.h);
}

/* the view's geometry out, into the editor's globals */
static void view_out(const MapApiView *v)
{
    map_view_size_x = v->cols;
    map_view_size_y = v->rows;
    map_tile_size_x = map_tile_size_y = v->tile;
    map_corner_x = v->x0;
    map_corner_y = v->y0;
    map_corner_x2 = v->x1;
    map_corner_y2 = v->y1;
    map_tile_inset_x = v->inset_x;
    map_tile_inset_y = v->inset_y;
    map_area_base_x = v->area_x;
    map_area_base_y = v->area_y;
    map_area_size_x = v->area_w;
    map_area_size_y = v->area_h;
    map_sprite_scale = v->scale;
    map_scroll_speed = v->scroll;
}

/* Derives the view from map_scale and the centre: the view's size in squares and the square
 * size in pixels; the corner squares, kept so that the view stays inside the map's border; the
 * insets that centre a map narrower or shorter than the view; the sprite scale and the scroll
 * speed. */
void compute_view_parameters(void)
{
    MapApiView v;

    view_in(&v);
    map_api_view(&v);
    view_out(&v);
}

/* Renders the squares (x, y, w, h), clipped to the view, into scr_orig, everything seen (the
 * nation is always -1 here), then the villages' and starts' marks (layers.h) on the squares
 * inside the map's border. Recomputes the view first; does nothing when the region starts
 * beyond the view. */
void generate_terrain_map_region(i16 x, i16 y, i16 w, i16 h, i16 nation)
{
    MapApiView v;
    MapApiScreen orig;
    i16 x1;
    i16 y1;
    i16 sx;
    i16 sy;

    (void)nation;
    view_in(&v);
    orig.px = (u8 *)scr_orig.bits;
    orig.w = scr_orig.w;
    orig.h = scr_orig.h;
    map_api_draw_region(&v, &orig, x, y, w, h);
    view_out(&v);
    if (map_corner_x2 < x || map_corner_y2 < y)
        return;
    x1 = min(x + w - 1, map_corner_x2);
    y1 = min(y + h - 1, map_corner_y2);
    for (sy = max(y, map_corner_y); sy <= y1; sy++)
        for (sx = max(x, map_corner_x); sx <= x1; sx++)
            if (sx > 0 && sy > 0 && sx < map_file.w - 1 && sy < map_file.h - 1)
                mxl_draw_square(sx, sy, (map_tile_size_x >> 1) + (map_tile_inset_x + sx - map_corner_x) * map_tile_size_x,
                                (map_tile_inset_y + sy - map_corner_y + 1) * map_tile_size_y - 1);
}
/* Renders the whole view into scr_orig for nation `nation` (-1: everything). When the map
 * does not fill the view, the original screen is first covered with the backdrop tile
 * (aligned with the screen below the menu bar), or black without one. */
void generate_terrain_map(i16 nation)
{
    compute_view_parameters();
    if (map_tile_inset_x != 0 || map_tile_inset_y != 0) {
        if (main_tile != 0)
            buffer_tile(scr_orig, *main_tile, 0, 0, scr_orig.w, scr_orig.h, 0, -8);
        else
            buffer_fill(0, scr_orig);
    }
    generate_terrain_map_region(map_corner_x, map_corner_y, map_view_size_x, map_view_size_y, nation);
}

/* Redraws the squares (x, y, w, h) of the view: clips them, renders them for nation -1,
 * copies them to the work screen and the display, and redraws the minimap. */
void draw_map_region_2(i16 x, i16 y, i16 w, i16 h)
{
    if (!scr_work.bits) /* opencol: no work screen yet (the editor's code without its session: tests/editor) */
        return;
    conform_to_view_size(&x, &y, &w, &h);
    generate_terrain_map_region(x, y, w, h, -1);
    update_terrain_region(x, y, w, h);
    show_map_region(x, y, w, h);
    show_mini(1, -1);
}
/* opencol: what a screen larger than 320 x 200 leaves beside and below the view's whole squares,
 * up to the info window, in the info window's backdrop */
static void fill_margins(void)
{
    i16 x = map_pixel_size_x + 1, y = map_pixel_size_y + 9;

    if (main_tile == 0 || (SCREEN_W == 0x140 && SCREEN_H == 0xc8))
        return;
    if (SCREEN_RIGHT(0xf0) > x) {
        buffer_tile(scr_work, *main_tile, x, 8, SCREEN_RIGHT(0xf0) - x, SCREEN_H - 8, 0, 0);
        mouse_video_update(x, 8, x, 8, SCREEN_RIGHT(0xf0) - x, SCREEN_H - 8);
    }
    if (SCREEN_H > y) {
        buffer_tile(scr_work, *main_tile, 0, y, x, SCREEN_H - y, 0, 0);
        mouse_video_update(0, y, 0, y, x, SCREEN_H - y);
    }
}

/* Redraws the whole view: a black line just outside it (along its top and right edges; the
 * rest is off the screen), the terrain for nation -1, the copy to the work screen and the
 * display, and the minimap. */
void draw_map_2(void)
{
    fill_margins();
    buffer_draw_box(-1, 7, map_pixel_size_x, scr_work, map_pixel_size_y + 8, 0);
    generate_terrain_map(-1);
    update_terrain();
    show_map();
    show_mini(1, -1);
}

/* Clips the region (*x, *y, *w, *h) to the view's squares; an empty result has w or h 0. */
void conform_to_view_size(i16 *x, i16 *y, i16 *w, i16 *h)
{
    i16 x1;
    i16 y1;

    x1 = *x + *w - 1;
    y1 = *y + *h - 1;
    *x = max(*x, map_corner_x);
    *y = max(*y, map_corner_y);
    x1 = min(x1, map_corner_x2);
    y1 = min(y1, map_corner_y2);
    *w = x1 - *x + 1;
    *h = y1 - *y + 1;
    *w = max(0, *w);
    *h = max(0, *h);
}
/* Copies the squares (x, y, w, h) of the view from scr_orig into the work screen, 8 rows
 * down. The region must already lie inside the view. */
void update_terrain_region(i16 x, i16 y, i16 w, i16 h)
{
    i16 px;
    i16 py;
    i16 pw;
    i16 ph;

    px = (x - map_corner_x + map_tile_inset_x) * map_tile_size_x;
    py = (y - map_corner_y + map_tile_inset_y) * map_tile_size_y;
    pw = map_tile_size_x * w;
    ph = map_tile_size_y * h;
    buffer_rect_copy_2(px, py, px, scr_orig, scr_work, py + 8, pw, ph);
}
/* Copies the whole view from scr_orig into the work screen. */
void update_terrain(void)
{
    buffer_rect_copy_2(0, 0, 0, scr_orig, scr_work, 8, map_pixel_size_x, map_pixel_size_y);
}
/* Copies the view from the work screen to the display. */
void show_map(void)
{
    mouse_video_update(0, 8, 0, 8, map_pixel_size_x, map_pixel_size_y);
}
/* Copies the squares (x, y, w, h) of the view from the work screen to the display. */
void show_map_region(i16 x, i16 y, i16 w, i16 h)
{
    i16 px;
    i16 py;
    i16 pw;
    i16 ph;

    px = (x - map_corner_x + map_tile_inset_x) * map_tile_size_x;
    py = (y - map_corner_y + map_tile_inset_y) * map_tile_size_y + 8;
    pw = map_tile_size_x * w;
    ph = map_tile_size_y * h;
    mouse_video_update(px, py, px, py, pw, ph);
}

/* Redraws the whole screen: clears it, then draws the menu bar, the map with the minimap,
 * and the info window. */
void main_screen_refresh(void)
{
    buffer_fill(0, scr_work);
    mouse_video_update(0, 0, 0, 0, SCREEN_W, SCREEN_H);
    menu_draw_bar(menu_bar, 0, 1);
    draw_map_2();
    info_window_draw();
}

/* Toggles the map cursor (cursor_on) and redraws the info window. When the cursor's square
 * is in the view, restores the square from scr_orig, draws the cursor icon for the zoom
 * (icon 0x13 + map_scale) over it if the cursor is now on, and shows the square. */
void cursor_update(void)
{
    i16 sx;
    i16 sy;

    info_window_draw();
    cursor_on = !cursor_on;
    if (map_corner_x <= cursor_x && map_corner_x + map_view_size_x > cursor_x
        && map_corner_y <= cursor_y && map_corner_y + map_view_size_y > cursor_y) {
        sy = (cursor_y - map_corner_y + map_tile_inset_y) * map_tile_size_y;
        sx = (cursor_x - map_corner_x + map_tile_inset_x) * map_tile_size_x;
        buffer_rect_copy_2(sx, sy, sx, scr_orig, scr_work, sy + 8, map_tile_size_x, map_tile_size_y);
        if (cursor_on)
            sprite_draw(map_scale + 0x13, icons, &scr_work, sx, sy + 8);
        mouse_video_update(sx, sy + 8, sx, sy + 8, map_tile_size_x, map_tile_size_y);
    }
}

Menu *menu_bar = 0;                         /* the editor's menu bar (construct_mapedit_menu) */
