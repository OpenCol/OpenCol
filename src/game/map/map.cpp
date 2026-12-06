/* map/map.cpp -- the map's planes: terrain, features, continents, sites.
 *
 * From decomp/src/root_037f. */
#include "port.h"
#include "map/map.h"
#include "lib/lib.h"
#include "start/start.h"
#include "map_layers.h" /* opencol: a map's own resources and rumours */

int16_t on_map(int16_t x, int16_t y)
{
    int16_t r;

    r = 1;
    if (x < 1 || y < 1 || (int16_t)(g_map_size.w - 1) <= x || (int16_t)(g_map_size.h - 1) <= y)
        r = 0;
    return r;
}

int16_t near_enough(int16_t dx, int16_t dy, int16_t mode)
{
    int16_t r;

    dx = ABS(dx);
    dy = ABS(dy);
    r = (int16_t)(dx + dy) <= 1;
    if (mode == 1)
        return r;
    if (dx < 2 && dy < 2)
        r |= 1;
    if (mode == 2)
        return r;
    r |= (int16_t)(dx + dy) <= 2;
    if (mode == 3)
        return r;
    if (dx < 2 || dy < 2)
        r |= 1;
    return r;
}

int16_t on_screen(int16_t x, int16_t y)
{
    int16_t r;

    r = 1;
    if (x < g_view_x0 || x > g_view_x1)
        r = 0;
    if (y < g_view_y0 || y > g_view_y1)
        r = 0;
    return r;
}

uint8_t *map_loc(int16_t x, int16_t y)
{
    uint8_t *p;

    p = plane_byte(0, y * g_map_size.w + x); /* g_plane0 + y * w + x, native (dgroup.h) */
    return p;
}

uint8_t map_get(int16_t x, int16_t y)
{
    uint8_t *p;

    p = plane_byte(0, y * g_map_size.w + x); /* g_plane0 + y * w + x, native (dgroup.h) */
    return *p;
}

uint8_t *feature_loc(int16_t x, int16_t y)
{
    uint8_t *p;

    p = plane_byte(1, y * g_map_size.w + x); /* g_plane1 + y * w + x, native (dgroup.h) */
    return p;
}

uint8_t feature_get(int16_t x, int16_t y)
{
    uint8_t *p;

    p = plane_byte(1, y * g_map_size.w + x); /* g_plane1 + y * w + x, native (dgroup.h) */
    return *p;
}

void feature_set(int16_t x, int16_t y, int16_t mask, int16_t on)
{
    uint8_t *p;

    p = feature_loc(x, y);
    if (on)
        *p |= mask;
    else
        *p &= ~mask;
}

uint8_t *continent_loc(int16_t x, int16_t y)
{
    uint8_t *p;

    p = plane_byte(2, y * g_map_size.w + x); /* g_plane2 + y * w + x, native (dgroup.h) */
    return p;
}

uint8_t continent_get(int16_t x, int16_t y)
{
    uint8_t *p;

    p = plane_byte(2, y * g_map_size.w + x); /* g_plane2 + y * w + x, native (dgroup.h) */
    return *p;
}

uint8_t continent_at(int16_t x, int16_t y)
{
    return continent_get(x, y) & 0xf;
}

void continent_set(int16_t x, int16_t y, int16_t c)
{
    uint8_t *p;

    p = continent_loc(x, y);
    *p ^= (*p ^ c) & 0xf;
}

char owner_of(int16_t x, int16_t y)
{
    int16_t v;

    v = continent_get(x, y) >> 4;
    if (v == 15)
        v = -1;
    return v;
}

void owner_set(int16_t x, int16_t y, int16_t n)
{
    uint8_t *p;

    if (n < 4 && is_village(x, y) >= 0) {
        bad_defense(LIT("Illegal entry into village"), n, x, y);
        demo_stop(5);
        fatal_error(-84, 1, 45, (int32_t)x, (int32_t)y);
    }
    p = continent_loc(x, y);
    *p = (*p & 0xf) | (n << 4);
}

int16_t land_region_at(int16_t x, int16_t y)
{
    int16_t n;

    n = -1;
    if (on_map(x, y) && !terrain_is_ocean(x, y))
        n = continent_at(x, y);
    return n;
}

uint8_t *site_loc(int16_t x, int16_t y)
{
    uint8_t *p;

    p = plane_byte(3, y * g_map_size.w + x); /* g_plane3 + y * w + x, native (dgroup.h) */
    return p;
}

uint8_t site_get(int16_t x, int16_t y)
{
    uint8_t *p;

    p = plane_byte(3, y * g_map_size.w + x); /* g_plane3 + y * w + x, native (dgroup.h) */
    return *p;
}

int16_t is_unit(int16_t x, int16_t y)
{
    int16_t n;

    n = -1;
    if (!on_map(x, y))
        return -1;
    if (feature_get(x, y) & MAP1_UNIT)
        n = owner_of(x, y);
    return n;
}

int16_t is_colony(int16_t x, int16_t y)
{
    int16_t n;

    n = -1;
    if (feature_get(x, y) & MAP1_SETTLEMENT) {
        n = owner_of(x, y);
        if (n >= 4)
            n = -1;
    }
    return n;
}

int16_t is_village(int16_t x, int16_t y)
{
    int16_t n;

    n = -1;
    if (!on_map(x, y))
        return -1;
    if (feature_get(x, y) & MAP1_SETTLEMENT) {
        n = owner_of(x, y);
        if (n < 4)
            n = -1;
    }
    return n;
}

int16_t is_city(int16_t x, int16_t y)
{
    int16_t n;

    n = -1;
    if (!on_map(x, y))
        return -1;
    if (feature_get(x, y) & MAP1_SETTLEMENT)
        n = owner_of(x, y);
    return n;
}

int16_t is_anything(int16_t x, int16_t y)
{
    int16_t n;

    n = is_city(x, y);
    if (n < 0)
        n = is_unit(x, y);
    return n;
}

int16_t is_hostile(int16_t x, int16_t y, int16_t me)
{
    DOS_LOCAL(int16_t, n2, );
    int16_t r;

    r = -1;
    if (!on_map(x, y))
        return -1;
    if (feature_get(x, y) & (MAP1_ROAD | MAP1_PLOWED)) {
        n2 = owner_of(x, y);
        if (n2 >= 0 && n2 < 4 && n2 != me && (g_nations[me].rel[n2] & 0x40))
            r = n2;
    }
    return r;
}

int16_t resource_at(int16_t x, int16_t y)
{
    int16_t r;
    int16_t nhash;
    int16_t cls;
    DOS_LOCAL(int16_t, terrain, );
    int16_t h;
    int16_t placed = map_layer_at(LAYER_RESOURCES, x, y); /* opencol: the map's own (map_layers.h), else -1 */

    r = -1;
    if (g_scenery_seed == 0 && placed < 0)
        return r;
    if (is_village(x, y) >= 0)
        return r;
    terrain = map_get(x, y);
    terrain &= 0xff3f;
    if ((terrain >= 8 && terrain < 16) || (terrain >= 16 && terrain < 24))
        cls = 1;
    else
        cls = 0;
    nhash = (((((y >> 2) * 3) + (x >> 2)) - cls) + g_scenery_seed) & 0xf;
    h = ((x & 3) << 2) + (y & 3);
    if (placed == 0 || (placed < 0 && nhash != h && (nhash ^ 0xa) != h))
        return r;
    r = g_terrain_bonus[terrain_at(x, y)];
    if (r == RESOURCE_DEPLETED_MINE)
        r = RESOURCE_MINERALS;
    if (feature_get(x, y) & MAP1_DEPLETED) {
        if (r == RESOURCE_SILVER_DEPOSIT)
            r = RESOURCE_DEPLETED_MINE;
        else
            r = -1;
    }
    return r;
}

int16_t lost_city_at(int16_t x, int16_t y)
{
    int16_t r;
    int16_t his;
    int16_t hash;
    int16_t terrain;

    int16_t placed = map_layer_at(LAYER_RUMOURS, x, y); /* opencol: the map's own (map_layers.h), else -1 */

    r = 0;
    if (g_scenery_seed == 0 && placed < 0)
        return r;
    terrain = terrain_at(x, y);
    if (terrain == TERRAIN_OCEAN || terrain == TERRAIN_SEA_LANE)
        return r;
    if (terrain == TERRAIN_ARCTIC)
        return r;
    his = owner_of(x, y);
    if (his >= 0)
        return r;
    hash = (((y >> 2) * 19) + ((x >> 2) * 17)) + g_scenery_seed + 8;
    if (placed == 0 || (placed < 0 && (((x & 3) << 2) + (y & 3)) != (hash & 0x1f)))
        return r;
    r = 1;
    return r;
}

uint8_t frame_terrain(int16_t t)
{
    t = (uint8_t)t & 0x1f;
    switch (g_map_frame) {
    case 2:
        if (t < 24 && t >= 8)
            t = (t & 7) | 8;
        break;
    case 3:
        if (t < 24)
            t &= 7;
        break;
    }
    return t;
}
