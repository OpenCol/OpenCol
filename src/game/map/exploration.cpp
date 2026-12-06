/* map/exploration.cpp -- exploring: what a unit sees.
 *
 * From decomp/src/root_03f1. */
#include "port.h"
#include "map/map.h"
#include "colony/colony.h"
#include "politics/politics.h"
#include "screens/screens.h"
#include "units/units.h"

void explore_map_square(int16_t x, int16_t y, int16_t nation, int16_t flag)
{
    int16_t u;

    *site_loc(x, y) |= (int16_t)(1 << ((int16_t)(nation + 4)));
    if (owner_of(x, y) < 0 && lost_city_at(x, y) == 0)
        owner_set(x, y, nation);
    u = top_unit_in_square(x, y);
    if (flag == 0 || unit_nation(u) < 4)
        spot_stack(u, nation);
    u = find_colony(x, y);
    if (u >= 0)
        set_see(u, nation);
}

void coronado_colony(int16_t colony, int16_t nation)
{
    int16_t cx = g_colonies[colony].x;
    int16_t cy = g_colonies[colony].y;
    int16_t x;
    int16_t y;

    for (x = cx - 5; (int16_t)(cx + 5) >= x; x++) {
        for (y = cy - 5; (int16_t)(cy + 5) >= y; y++) {
            if (!on_map(x, y))
                continue;
            *site_loc(x, y) |= (int16_t)(1 << ((int16_t)(nation + 4)));
            colony = find_colony(x, y);
            if (colony >= 0) {
                if (g_colonies[colony].hist_pop[nation] == 0) {
                    g_colonies[colony].hist_pop[nation] = 1;
                    g_colonies[colony].hist_bld[nation] = 0;
                }
            }
        }
    }
}

void explore_around_square(int16_t x, int16_t y, int16_t nation, int16_t radius, int16_t is_ship)
{
    int16_t dy;
    int16_t ty;
    int16_t region;
    int16_t outer;
    int16_t dx;
    int16_t tx;

    if (on_map(x, y) == 0)
        return;
    if (nation >= NATION_EUROPEAN_COUNT)
        return;
    region = land_region_at(x, y);
    for (dy = -radius; dy <= radius; dy++) {
        for (dx = -radius; dx <= radius; dx++) {
            tx = x + dx;
            ty = y + dy;
            if (on_map(tx, ty) == 0)
                continue;
            outer = (dy > 0 ? dy : (int16_t)(~dy + 1)) > 1 || (dx > 0 ? dx : (int16_t)(~dx + 1)) > 1;
            if (outer) {
                if (terrain_is_ocean(tx, ty) != is_ship)
                    continue;
                if (is_ship == 0 && land_region_at(tx, ty) != region)
                    continue;
            } else if (g_hint6_shown == 0 && nation < NATION_EUROPEAN_COUNT && nation_is_human(nation)
                       && terrain_is_ocean(tx, ty) && (feature_get(tx, ty) & MAP1_BIT5)) {
                g_hint6_shown = 1;
                woodcut(WOODCUT_DISCOVERY_OF_THE_PACIFIC_OCEAN);
            }
            explore_map_square(tx, ty, nation, outer);
        }
    }
}

void explore_area(int16_t u, int16_t radius)
{
    explore_around_square(g_units[u].x, g_units[u].y, unit_nation(u), radius, unit_is_ship(u));
}

void explore_square(int16_t u)
{
    int16_t radius;

    radius = 1;
    if (g_units[u].type == UNIT_GALLEON || g_units[u].type == UNIT_PRIVATEER
        || g_units[u].type == UNIT_FRIGATE)
        radius = 2;
    if (has_father(unit_nation(u), FATHER_HERNANDO_DE_SOTO) && !unit_is_ship(u))
        radius = 2;
    if (g_units[u].type == UNIT_SCOUTS)
        radius++;
    explore_area(u, radius);
}
