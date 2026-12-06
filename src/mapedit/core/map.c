/* map.c -- the map's four planes, reading and writing a square, and what stands on it.
 *
 * The map is four byte arrays of map_file.w x map_file.h squares, each indexed
 * y * map_file.w + x:
 *
 *   map        terrain: the low five bits are the terrain type (TERRAIN_*), unless
 *              MAP0_HILLY marks hills or mountains; MAP0_RIVER and MAP0_MAJOR_RIVER
 *              add a river (terrain.h has the bits)
 *   feature    MAP1_* bits: a unit, a settlement, a depleted resource, a road, ...
 *   continent  the low nibble is the region number Find Continents gives (land and sea
 *              are numbered separately), the high nibble the owner (0xf: nobody)
 *   site       the sight bits: 0x10 << nation where that nation has seen the square
 *
 * The first three are what a .MP file holds (mapfile.c); the editor neither loads nor
 * saves the site plane. The outermost ring of squares is a border: on_map excludes it, and
 * terrain_at reports it as ocean.
 *
 * opencol: the map's rules are the game's (src/port/map_api.h): is_village here, and the
 * resources, rumours, continents and placement where the editor asks (layers.c, continents.c).
 *
 * The rest is the map view's geometry (the visible window, the scale, the tile size), which
 * mapview.c computes and the editor's commands read.
 */
#include "msc.h"
#pragma pack(2)   /* 2-byte record packing, as in 1994: the file formats depend on it */
#include "font.h"
#include "game.h"
#include "menu.h"
#include "pal.h"
#include "popup.h"
#include "error.h"
#include "loader.h"
#include "map.h"
#include "mapedit.h"
#include "units.h"

#include "terrain.h"
#include "records.h"
#include "../../port/map_api.h" /* opencol: the game's map code */


/* Is (x, y) a playable square? 0 on the border ring and beyond, 1 inside it. */
i16 on_map(i16 x, i16 y)
{
    i16 r;

    r = 1;
    if (x < 1 || y < 1 || map_file.w - 1 <= x || map_file.h - 1 <= y)
        r = 0;
    return r;
}

i16 map_file_version = 0;   /* the version word of the loaded map file (4) */
char map_ext[4] = "mp";     /* the map files' extension */
i16 map_error = 0;          /* why the last map file operation failed (mapfile.c), or 0 */
/* Set by map_check for a map of more than 12000 squares, which the editor refuses. The map
 * view keeps the game's branch for such a map (the planes then hold only the area around the
 * view, map_area_*), but after any successful load or new map this is 0. */
i16 map_high_memory_mode = 0;
u8 *map = 0;                /* the terrain plane */

/* The address of a square's byte in a plane (map_loc, feature_loc, site_loc), and its value
 * (map_get, feature_get). None of them checks the coordinates. */
u8 *map_loc(i16 x, i16 y)
{
    u8 *p;

    p = map + y * map_file.w + x;
    return p;
}

u8 map_get(i16 x, i16 y)
{
    u8 *p;

    p = map + y * map_file.w + x;
    return *p;
}

u8 *feature = 0;            /* the feature plane: MAP1_* bits */

u8 *feature_loc(i16 x, i16 y)
{
    u8 *p;

    p = feature + y * map_file.w + x;
    return p;
}

u8 feature_get(i16 x, i16 y)
{
    u8 *p;

    p = feature + y * map_file.w + x;
    return *p;
}

u8 *continent = 0;          /* the continent plane: region number | owner << 4 */
u8 *site = 0;               /* the sight plane: 0x10 << nation where that nation has seen */
void *terrain_1 = 0;        /* the terrain tile sheet */
void *tiles = 0;            /* the map icon sheet (PHYS0): hills, rivers, resources, ... */
void *tiles2 = 0;           /* the same sheet as tiles once it has loaded */
i16 map_center_x = 0;       /* the square the view is centred on */
i16 map_center_y = 0;
i32 map_memory = 0;         /* the bytes allocated for each plane */
i16 map_scale = 0;          /* the view's zoom level: 0 (16-pixel squares) to 3 (2-pixel) */
i16 map_sprite_scale = 100; /* the percentage icons are drawn at, from map_scale */
i16 map_scroll_speed = 10;  /* set from map_scale; the editor does not read it */
i16 map_force = 0;          /* nonzero: map_startup skips the file's header (always, here) */
u8 *site_loc(i16 x, i16 y)
{
    u8 *p;

    p = site + y * map_file.w + x;
    return p;
}

/* A settlement whose owner is a tribe (4 and up): the tribe, or -1. opencol: the game's own
 * (map_api.h, docs/editor-plan.md), which says -1 off the map too. */
i16 is_village(i16 x, i16 y)
{
    map_api_planes(map, feature, continent, site, map_file.w, map_file.h);
    return map_api_is_village(x, y);
}

/* The view's geometry is compute_view_parameters' (mapview.c): the visible window runs from
 * map_corner_x, map_corner_y to map_corner_x2, map_corner_y2 (inclusive). */
i16 map_corner_x;
i16 map_corner_y;
char map_name[80];          /* the map file's name, given an .MP extension when it is opened */
DosPort scr_feature;        /* the feature plane as a w x h port, for buffer_get and buffer_put */
MapSize map_file;           /* the map's width and height in squares: a .MP file's header */
/* The part of the map the planes hold: the whole map (map_area_size_x, _y are its width and
 * height), unless map_high_memory_mode. Strides through the planes use map_area_size_x. */
i16 map_area_size_x;
i16 map_area_size_y;
i16 map_tile_size_x;        /* the pixels a square takes in the view (16 >> map_scale) */
i16 map_tile_size_y;
DosPort scr_map;            /* the terrain plane as a port (set_plane_ports) */
i32 map_size;               /* map_file.w * map_file.h, the squares in each plane */
i16 region_size[16];        /* the squares in each land region (1-15) Find Continents numbered */
/* The squares the view shows across and down: (15 x 12) << map_scale, less for a map smaller
 * than that. */
i16 map_view_size_x;
i16 map_view_size_y;
DosPort scr_site;           /* the sight plane as a port */
/* The view's margin in squares when the map is narrower or shorter than the view, which
 * centres it. */
i16 map_tile_inset_x;
i16 map_tile_inset_y;
i16 map_area_base_x;        /* the first column and row the planes hold, in that mode */
i16 map_area_base_y;
DosPort scr_continent;      /* the continent plane as a port */
i16 map_corner_x2;
i16 map_corner_y2;
i16 map_pixel_size_x;       /* the view's size in pixels (240 x 192) */
i16 map_pixel_size_y;

