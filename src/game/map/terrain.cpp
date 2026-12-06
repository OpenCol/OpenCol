/* map/terrain.cpp -- terrain types.
 *
 * From decomp/src/root_03e4. */
#include "port.h"
#include "map/map.h"

int16_t terrain_type(int16_t b)
{
    int16_t r;

    if (b & 0x20)
        r = (b & 0x80) ? 27 : 28;
    else
        r = (uint8_t)(b & 0x1f);
    return r;
}

int16_t terrain_at(int16_t x, int16_t y)
{
    int16_t terrain;

    terrain = TERRAIN_OCEAN;
    if (on_map(x, y))
        terrain = terrain_type(map_get(x, y));
    return terrain;
}

int16_t terrain_is_ocean(int16_t x, int16_t y)
{
    int16_t terrain;

    terrain = map_get(x, y);
    terrain = (uint8_t)(terrain & 0x1f);
    return terrain == TERRAIN_OCEAN || terrain == TERRAIN_SEA_LANE;
}

int16_t terrain_8_to_23(int16_t x, int16_t y)
{
    DOS_LOCAL(int16_t, terrain, );

    terrain = map_get(x, y);
    terrain = (uint8_t)(terrain & 0x1f);
    return (terrain >= 8 && terrain < 16) || (terrain >= 16 && terrain < 24);
}
