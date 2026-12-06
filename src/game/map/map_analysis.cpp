/* map/map_analysis.cpp -- the map analysis the computer plays from.
 *
 * From decomp/src/ovl20_63f3c. */
#include "port.h"
#include "map/map.h"
#include "colony/colony.h"
#include "ui/ui.h"

void map_analysis(void)
{
    int16_t x;
    int16_t y;
    int16_t nx;
    int16_t ny;
    int16_t i;
    int16_t ax2;
    int16_t ay2;
    int16_t water;
    int16_t value;
    int16_t terr;
    int16_t dec;
    int16_t total;
    int16_t adj;
    int16_t dir;
    int16_t w;

    for (y = 0; y < g_map_size.h; y++) {
        for (x = 0; x < g_map_size.w; x++) {
            total = 0;
            if (on_map(x, y) != 0 && terrain_is_ocean(x, y) == 0) {
                for (i = 0; i < 21; i++) {
                    nx = g_ring_dx[i] + x;
                    ny = g_ring_dy[i] + y;
                    value = 0;
                    if (on_map(nx, ny) != 0) {
                        terr = terrain_at(nx, ny);
                        dec = resource_at(nx, ny);
                        if (dec != -1) {
                            value += g_resource_value[dec];
                        } else if (terr == TERRAIN_OCEAN) {
                            water = 2;
                            for (dir = 0; dir < 8; dir++) {
                                ax2 = g_dir_dx[dir] + nx;
                                ay2 = g_dir_dy[dir] + ny;
                                if (terrain_is_ocean(ax2, ay2) == 0)
                                    water += 2;
                            }
                            value = water >> 2;
                        } else {
                            value += g_terrain_rows[terr].value;
                        }
                        if (map_get(nx, ny) & 0x40)
                            value++;
                        w = 2;
                        if (i < 4) {
                            w += 3;
                            if (terr == TERRAIN_OCEAN)
                                value = ((int16_t)(value + 1)) >> 1;
                        }
                        if (i < 8)
                            w += 2;
                        if (i < 12)
                            w++;
                        if (i < 20)
                            w++;
                        if (i == 20)
                            w = 4;
                        value = (int16_t)(value * w) >> 1;
                        total = total + value;
                    }
                }
            }
            adj = water_access(x, y);
            if (adj != 0 && continent_at(g_ocean_x, g_ocean_y) != 1)
                adj = 0;
            if (adj == 0)
                total = total >> 1;
            if (terrain_at(x, y) == TERRAIN_MOUNTAINS)
                total = 0;
            if (terrain_at(x, y) == TERRAIN_HILLS)
                total = total >> 1;
            value = minimax(total / 10, 0, 15);
            *site_loc(x, y) = value;
        }
        build_check();
    }
}
