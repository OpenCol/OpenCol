/* map_api.h -- the game's map code, for the map editor (docs/editor-plan.md). C and C++.
 *
 * The editor keeps its four planes (terrain, features, continents, sites) and the map's size.
 * For each call here the game takes them as its own -- g_plane0..3 point at them (native regions
 * the game reaches by far pointers), g_map_size is the editor's -- runs its own code, and gives
 * its own planes back. So the editor's map follows the game's rules, one copy of them. */
#ifndef PORT_MAP_API_H
#define PORT_MAP_API_H
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif

/* the editor's planes (each at most 64 KB) and its map's size: what the calls below work on */
void map_api_planes(uint8_t *map, uint8_t *feature, uint8_t *continent, uint8_t *site, int16_t w, int16_t h);
/* the game's is_village: the tribe whose settlement the square holds, or -1 (off the map too) */
int16_t map_api_is_village(int16_t x, int16_t y);
/* the game's map_find_continents: the continent plane numbered; sizes[16] the regions' squares
 * (32,767 at most), the return the overflow flags (1: land, 2: sea, past 15 regions) */
int16_t map_api_find_continents(int16_t *sizes);
/* the game's tests for a map's own village and start square (natives/settle.cpp,
 * europe/voyages.cpp): nonzero when the game places one there */
int16_t map_api_village_square(int16_t x, int16_t y);
int16_t map_api_start_square(int16_t x, int16_t y);
/* the most villages the game makes (its settlements' limit, src/port/game_limits.h) */
int16_t map_api_villages_room(void);

/* the resource a terrain carries (the game's g_terrain_bonus, as resource_at reads it: an offset
 * into the map icons, a 0 read as 6), -1 for a number that is no terrain */
int16_t map_api_resource_kind(int16_t terrain);
/* the resources and rumours the game places from `seed` (its resource_at and lost_city_at, no
 * layers) on the map as a new game makes it: map width * height bytes each, 1 placed */
void map_api_seeded(int16_t seed, uint8_t *resources, uint8_t *rumours);
/* a European nation's colour (the game's g_nation_colour) */
uint8_t map_api_nation_colour(int16_t nation);

/* the units a scenario places (docs/proposals/mpx-scenario.md): the game's tables, as NAMES.TXT
 * filled them when the program started. A type is UNIT_COLONISTS .. UNIT_MAN_O_WAR (units.h), a
 * job a JOB_* (jobs.h). */
const char *map_api_unit_name(int16_t type);          /* "Soldiers" */
const char *map_api_job_name(int16_t job);            /* the expert's words: "Expert Farmers" */
int16_t map_api_unit_icon(int16_t type, int16_t job); /* the icon the map draws it with (ICONS) */
int16_t map_api_unit_holds(int16_t type);             /* what a ship or wagon train carries */
int16_t map_api_units_room(void);                     /* the most units a game holds */
const char *map_api_father_name(int16_t father);      /* a Founding Father's name (0-24, fathers.h) */

/* The game's map view and minimap, drawn for the editor: view/terrain.cpp and view/minimap.cpp on
 * the editor's planes, onto the editor's screens. Each call runs as a pure draw
 * (docs/render-plan.md) on the map as a new game makes it -- no square owned, no unit or
 * settlement on it (map_init; the game places its own) -- with the editor's seed 0, so the
 * resources and rumours shown are the layers' (NULL: none shown). The game's own state is given
 * back as it was. */
/* the records as the game lays them out, whatever packing the includer set: the editor's modules
 * include this under #pragma pack(2), and a packed MapApiView had the game write its minimap
 * corner past the editor's copy, over its stack */
#pragma pack(push, 8)
typedef struct {
    uint8_t *px; /* w * h pixels, row by row */
    int16_t w, h;
} MapApiScreen;
typedef struct {
    /* in */
    int16_t center_x, center_y, zoom; /* the view's centre square and zoom (0-3) */
    int16_t pixel_w, pixel_h;         /* the view's size in pixels */
    const uint8_t *resources;         /* the layers shown (w * h bytes, 1 placed), or NULL */
    const uint8_t *rumours;
    /* out: the view (ComputeViewParameters) */
    int16_t cols, rows;       /* squares shown */
    int16_t x0, y0;           /* the top left square */
    int16_t x1, y1;           /* the bottom right square */
    int16_t inset_x, inset_y; /* squares from the screen's edge to x0, y0 (a map smaller than the view) */
    int16_t tile;             /* a square's pixels */
    int16_t area_x, area_y, area_w, area_h; /* the planes the renderer walks */
    int16_t scale;                          /* the sprites' percent */
    int16_t scroll;                         /* the scroll step */
    /* out: the minimap's top left square (map_api_minimap) */
    int16_t mini_x, mini_y;
} MapApiView;
#pragma pack(pop)

/* the view's squares and corners */
void map_api_view(MapApiView *v);
/* the squares (x, y, w, h), clipped to the view, rendered into `orig` as the game's map view
 * draws them (GenerateTerrainMapRegion, nation -1: everything seen) */
void map_api_draw_region(MapApiView *v, const MapApiScreen *orig, int16_t x, int16_t y, int16_t w, int16_t h);
/* the minimap drawn into `work` at the screen's top right, as the game's (mini_redraw) */
void map_api_minimap(MapApiView *v, const MapApiScreen *work);

#ifdef __cplusplus
}
#endif
#endif
