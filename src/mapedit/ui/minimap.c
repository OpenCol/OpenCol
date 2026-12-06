/* minimap.c -- the minimap: the map at a pixel a square, and the view's rectangle on it. */
/*
 * The minimap sits at the top right of the screen: 56 x 39 squares, one pixel each, drawn
 * into the work screen with its top-left square at pixel (0xfc, 9), inside a frame and on the
 * backdrop tile. It shows the squares from mini_x, mini_y, which follow the view's centre
 * and stay inside the map's border; a white rectangle marks the squares the map view shows.
 * Each square is the colour of its terrain. opencol: the game draws it (view/minimap.cpp), with
 * its colours, the centre pixels of the terrains' tiles and icons.
 */
#include "msc.h"
#pragma pack(2)   /* records packed on 2-byte boundaries, as the 1994 compiler did */
#include "assets.h"
#include "font.h"
#include "menu.h"
#include "popup.h"
#include "buffer.h"
#include "loader.h"
#include "map.h"
#include "mapedit.h"
#include "mouse.h"
#include "screen.h"
#include "sprite.h"

#include "units.h"
#include "terrain.h"
#include "records.h"
#include <string.h>
#include "../../port/map_api.h" /* opencol: the game's minimap */

/* Places the minimap: its top-left square 28 columns left of and 19 rows above the view's
 * centre, kept inside the map's border. */
void generate_mini(void)
{
    mini_x = map_center_x - 28;
    mini_y = map_center_y - 19;
    mini_x = minimax(mini_x, 1, map_file.w - 57);
    mini_y = minimax(mini_y, 1, map_file.h - 40);
}
/* Redraws the whole minimap with the game's (mini_redraw, through src/port/map_api.h): its corner
 * of the screen filled with the backdrop tile, its frame, the squares as everybody sees them and
 * the view's rectangle in white; with `update` set, copies the corner to the screen. The game
 * places it as generate_mini does. */
void show_mini(i16 update, i16 viewer)
{
    MapApiView v;
    MapApiScreen work;

    (void)viewer;
    memset(&v, 0, sizeof v);
    v.center_x = map_center_x;
    v.center_y = map_center_y;
    v.zoom = map_scale;
    v.pixel_w = map_pixel_size_x;
    v.pixel_h = map_pixel_size_y;
    work.px = (u8 *)scr_work.bits;
    work.w = scr_work.w;
    work.h = scr_work.h;
    map_api_planes(map, feature, continent, site, map_file.w, map_file.h);
    map_api_minimap(&v, &work);
    mini_x = v.mini_x;
    mini_y = v.mini_y;
    if (update)
        mouse_video_update(SCREEN_RIGHT(0xf1), 8, SCREEN_RIGHT(0xf1), 8, 0x4f, 0x29);
}
/* Re-places the minimap for a new or newly loaded map. */
void new_mini(void)
{
    generate_mini();
}

i16 mini_y;                               /* the map row of the minimap's top row */
i16 mini_x;                               /* the map column of the minimap's left column */

