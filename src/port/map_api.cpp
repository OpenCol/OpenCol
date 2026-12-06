/* map_api.cpp -- the game's map code, for the map editor (map_api.h). */
#define MSC_IMPL
#include "port.h"
#include "map_api.h"
#include "map/map.h"
#include "data/data.h" /* strings: the game's words */
#include "natives/natives.h"
#include "europe/europe.h"
#include "view/view.h"
#include "canvas.h"
#include "draw_check.h"
#include "map_layers.h"
#include <string.h>

static uint8_t *s_planes[4]; /* the editor's, registered as native regions */
static int16_t s_w, s_h;

extern "C" void map_api_planes(uint8_t *map, uint8_t *feature, uint8_t *continent, uint8_t *site, int16_t w,
                               int16_t h)
{
    uint8_t *planes[4] = {map, feature, continent, site};
    for (int p = 0; p < 4; p++)
        if (s_planes[p] != planes[p]) {
            if (s_planes[p])
                mem_region_drop(s_planes[p]);
            s_planes[p] = planes[p];
            mem_region(planes[p], MAP_CELLS_ROOM);
        }
    s_w = w;
    s_h = h;
}

/* For a call: the editor's planes are the game's, then the game's own come back. */
struct EditorMap {
    far_ptr<uint8_t> planes[4];
    MapSize size;
    int32_t bytes;
    DosPort ports[4];
    EditorMap(uint8_t *feature = nullptr, uint8_t *continent = nullptr)
    {
        planes[0] = g_plane0, planes[1] = g_plane1, planes[2] = g_plane2, planes[3] = g_plane3;
        size = g_map_size;
        bytes = g_map_bytes__i32;
        ports[0] = g_plane0_port, ports[1] = g_plane1_port, ports[2] = g_plane2_port,
        ports[3] = g_plane3_port;
        g_plane0 = (void *)s_planes[0];
        g_plane1 = (void *)(feature ? feature : s_planes[1]);
        g_plane2 = (void *)(continent ? continent : s_planes[2]);
        g_plane3 = (void *)s_planes[3];
        g_map_size.w = s_w;
        g_map_size.h = s_h;
        g_map_bytes__i32 = (int32_t)s_w * s_h;
        set_plane_ports();
    }
    ~EditorMap()
    {
        g_plane0 = planes[0], g_plane1 = planes[1], g_plane2 = planes[2], g_plane3 = planes[3];
        g_map_size = size;
        g_map_bytes__i32 = bytes;
        g_plane0_port = ports[0], g_plane1_port = ports[1], g_plane2_port = ports[2],
        g_plane3_port = ports[3];
    }
};

extern "C" int16_t map_api_is_village(int16_t x, int16_t y)
{
    EditorMap m;
    return is_village(x, y);
}

extern "C" int16_t map_api_find_continents(int16_t *sizes)
{
    EditorMap m;
    int16_t overflow = map_find_continents();
    for (int i = 0; i < 16; i++)
        sizes[i] = g_region_size[i];
    return overflow;
}

extern "C" int16_t map_api_village_square(int16_t x, int16_t y)
{
    EditorMap m;
    return exact_village_square(x, y);
}

extern "C" int16_t map_api_start_square(int16_t x, int16_t y)
{
    EditorMap m;
    return exact_start_square(x, y);
}

extern "C" int16_t map_api_villages_room(void)
{
    return g_limits.settlements;
}

/* The map as a new game makes it, for the view: the owners cleared (map_init), no unit or
 * settlement (the game places its own). */
static uint8_t s_view_feature[MAP_CELLS_ROOM], s_view_continent[MAP_CELLS_ROOM];

static void view_planes(void)
{
    static bool registered;
    if (!registered) {
        mem_region(s_view_feature, MAP_CELLS_ROOM);
        mem_region(s_view_continent, MAP_CELLS_ROOM);
        registered = true;
    }
    int32_t n = (int32_t)s_w * s_h;
    for (int32_t i = 0; i < n; i++) {
        s_view_feature[i] = s_planes[1][i] & ~(MAP1_UNIT | MAP1_SETTLEMENT);
        s_view_continent[i] = s_planes[2][i] | 0xf0;
    }
}

/* For a draw: the editor's map and screens are the game's, then everything the game had comes
 * back -- its planes, its ports, every global of the data segment. */
struct EditorView {
    static uint8_t s_ds[DS_GLOBALS];
    DosPort orig, work;
    bool ok = true;
    EditorView(const MapApiView *v, const MapApiScreen *o, const MapApiScreen *w)
    {
        memcpy(s_ds, g_dgroup, DS_GLOBALS);
        memset(&orig, 0, sizeof orig);
        memset(&work, 0, sizeof work);
        if (o && (ok = canvas_wrap(&orig, o->px, o->w, o->h)))
            g_europe_port = orig;
        if (w && (ok = canvas_wrap(&work, w->px, w->w, w->h)))
            g_screen_port = work;
        g_view_pw = v->pixel_w;
        g_view_ph = v->pixel_h;
        g_zoom = v->zoom;
        g_map_center_x = v->center_x;
        g_map_center_y = v->center_y;
        g_redraw_mode = 0;
        g_map_oversize = 0;
        g_map_frame = 0;
        g_scenery_seed = 0;
        map_layers_lend(v->resources, v->rumours, s_w, s_h);
    }
    void out(MapApiView *v) const
    {
        v->cols = g_view_cols, v->rows = g_view_rows;
        v->x0 = g_view_x0, v->y0 = g_view_y0, v->x1 = g_view_x1, v->y1 = g_view_y1;
        v->inset_x = g_map_scr_x, v->inset_y = g_map_scr_y;
        v->tile = g_tile_w;
        v->area_x = g_gen_x, v->area_y = g_gen_y, v->area_w = g_gen_w, v->area_h = g_gen_h;
        v->scale = g_map_scale;
        v->scroll = g_scroll_step;
        v->mini_x = g_mini_x, v->mini_y = g_mini_y;
    }
    ~EditorView()
    {
        map_layers_unlend();
        if (orig.bits.seg)
            canvas_unwrap(orig);
        if (work.bits.seg)
            canvas_unwrap(work);
        memcpy(g_dgroup, s_ds, DS_GLOBALS);
    }
};
uint8_t EditorView::s_ds[DS_GLOBALS];

extern "C" void map_api_view(MapApiView *v)
{
    EditorView ev(v, nullptr, nullptr);
    EditorMap m; /* (the view's size reads no plane) */
    ComputeViewParameters();
    ev.out(v);
}

extern "C" void map_api_draw_region(MapApiView *v, const MapApiScreen *orig, int16_t x, int16_t y, int16_t w,
                                    int16_t h)
{
    EditorView ev(v, orig, nullptr);
    view_planes();
    EditorMap m(s_view_feature, s_view_continent);
    if (ev.ok) {
        PURE_DRAW("map_api_draw_region");
        GenerateTerrainMapRegion(x, y, w, h, -1);
    }
    ev.out(v);
}

extern "C" void map_api_minimap(MapApiView *v, const MapApiScreen *work)
{
    EditorView ev(v, nullptr, work);
    view_planes();
    EditorMap m(s_view_feature, s_view_continent);
    ComputeViewParameters();
    if (ev.ok) {
        PURE_DRAW("map_api_minimap");
        mini_redraw(0, -1);
    }
    ev.out(v);
}

extern "C" int16_t map_api_resource_kind(int16_t terrain)
{
    if (terrain < 0 || terrain >= TERRAIN_COUNT)
        return -1;
    int16_t r = g_terrain_bonus[terrain];
    return r == 0 ? 6 : r;
}

extern "C" void map_api_seeded(int16_t seed, uint8_t *resources, uint8_t *rumours)
{
    MapApiView v;
    memset(&v, 0, sizeof v);
    EditorView ev(&v, nullptr, nullptr);
    view_planes();
    EditorMap m(s_view_feature, s_view_continent);
    g_scenery_seed = seed;
    for (int16_t y = 0; y < s_h; y++)
        for (int16_t x = 0; x < s_w; x++) {
            resources[(size_t)y * s_w + x] = resource_at(x, y) >= 0;
            rumours[(size_t)y * s_w + x] = lost_city_at(x, y) != 0;
        }
}

extern "C" const char *map_api_unit_name(int16_t type)
{
    return type >= 0 && type <= UNIT_SHIP_LAST ? strings(g_unit_types[type].name) : "";
}

extern "C" const char *map_api_job_name(int16_t job)
{
    return job >= 0 && job < JOB_COUNT ? strings(g_spec_recs[job].expert) : "";
}

/* unit_icon (view/pieces.cpp) for a unit of this type and job, undamaged */
extern "C" int16_t map_api_unit_icon(int16_t type, int16_t job)
{
    if (type < 0 || type > UNIT_SHIP_LAST)
        return 0;
    if (type == UNIT_COLONISTS)
        return ColonistIcon(job);
    if (type == UNIT_PIONEERS && job != JOB_PIONEER)
        return 74;
    if (type == UNIT_SOLDIERS && job != JOB_SOLDIER)
        return 75;
    if (type == UNIT_DRAGOONS && job != JOB_SOLDIER)
        return 77;
    if (type == UNIT_SCOUTS && job != JOB_SCOUT)
        return 76;
    if (type == UNIT_MISSIONARIES && job != JOB_MISSIONARY)
        return 78;
    return g_unit_types[type].icon;
}

extern "C" int16_t map_api_unit_holds(int16_t type)
{
    return type >= 0 && type <= UNIT_SHIP_LAST ? g_unit_types[type].holds : 0;
}

extern "C" const char *map_api_father_name(int16_t father)
{
    return father >= 0 && father < 25 ? strings(g_fathers[father].name) : "";
}

extern "C" int16_t map_api_units_room(void)
{
    return g_limits.units;
}

extern "C" uint8_t map_api_nation_colour(int16_t nation)
{
    return nation >= 0 && nation < 4 ? g_nation_colour[nation] : 0;
}
