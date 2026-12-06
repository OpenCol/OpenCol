/* natives/settle.cpp -- placing the natives' villages in a new world.
 *
 * From decomp/src/ovl20_65d26. */
#include "port.h"
#include "natives/natives.h"
#include "data/data.h"
#include "lib/lib.h"
#include "map/map.h"
#include "politics/politics.h"
#include "ui/ui.h"
#include "units/units.h"
#include "map_layers.h" /* opencol: a map's villages, exactly */

/* The villages' grid, 5 x 5 squares a cell, over the computer's sketch (g_sketch): the original's
 * 15 x 18 cells, 75 x 90 squares. A bigger map's (docs/map-size-plan.md) is the port's. */
static int8_t s_village_grid_big[(228 / 5 + 1) * (228 / 5 + 1)];
static bool village_grid_big(void)
{
    if (g_map_size.w <= 75 && g_map_size.h <= 90)
        return false;
    classic_check("a village grid past 75 x 90");
    return true;
}
static int16_t village_grid_w(void)
{
    return village_grid_big() ? (int16_t)(((int16_t)(g_map_size.w + 4)) / 5) : (int16_t)15;
}
static int16_t village_grid_h(void)
{
    return village_grid_big() ? (int16_t)(((int16_t)(g_map_size.h + 4)) / 5) : (int16_t)18;
}
static int8_t *village_grid(void)
{
    return village_grid_big() ? s_village_grid_big : g_sketch__i8;
}

/* opencol: tribe t's villages where the map places them (map_layers.h), exactly: each on its
 * square when a village can stand there as on the .MPP's (on the map, land below the arctic, no
 * unit or village on it), with no jitter and no other try; the map's capital marked, as the
 * .MPP's first village is. A village that cannot stand is left out, as the .MPP's is. */
/* A square a map's own village stands on (the map editor places them by it too: map_api.h): on
 * the map, with no unit or settlement, land below the arctic. */
int16_t exact_village_square(int16_t x, int16_t y)
{
    return on_map(x, y) && !(feature_get(x, y) & (MAP1_UNIT | MAP1_SETTLEMENT))
        && terrain_at(x, y) < TERRAIN_ARCTIC;
}

static void place_exact_villages(int16_t t)
{
    int16_t tribe, x, y, capital, vil;

    for (int i = 0; i < map_layer_villages(); i++) {
        map_layer_village(i, &tribe, &x, &y, &capital);
        if (tribe != t || !exact_village_square(x, y))
            continue;
        vil = create_village(t + 4, x, y);
        if (capital)
            g_settlements[vil].flags |= SETTLEMENT_CAPITAL;
    }
}

void start_indians(void)
{
    int16_t valid;
    int16_t sx_f;
    int16_t want_g;
    int16_t placed_count;
    DOS_LOCAL(char, filename, [0x50]);
    int16_t sy_f;
    DOS_LOCAL(char, name, [0x50]);
    int16_t nearest;
    int16_t kx;
    DOS_LOCAL(int16_t, neighbour, );
    int16_t more;
    int16_t yoff;
    int16_t ky;
    DOS_LOCAL(int16_t, x, );
    int16_t dxx;
    int16_t blocked;
    int16_t t;
    DOS_LOCAL(int16_t, tries, );
    int16_t i;
    int16_t y;
    DOS_LOCAL(int16_t, target_c, );
    int16_t file_ok;
    int16_t count2;
    int16_t region_h;
    int16_t first_d;
    int16_t vil;
    DOS_LOCAL(int16_t, ter, );
    int16_t dir;

    random_activate(g_random_seed);
    text_open(LIT_AT("NAMES", 0x1e8f), LIT("TRIBES"));
    target_c = (int16_t)(village_grid_w() * village_grid_h()); /* 270 */
    memset(village_grid(), 0, target_c);
    placed_count = 0;
    for (t = 0; t < 8; t++)
        g_tribe_settlement_count[t] = 0;
    for (t = 0; t < 8; t++) {
        set_tribe(t);
        text_get();
        text_item_number();
        text_item_number();
        text_item_number();
        g_cur_tribe_rec->level = text_item_number();
        g_cur_tribe_rec->x = g_cur_tribe_rec->y = 1;
        g_cur_tribe_rec->f4 = 0;
        g_cur_tribe_rec->count = 0;
        g_cur_tribe_rec->f6 = 0;
        g_cur_tribe_rec->muskets = 0;
        g_cur_tribe_rec->horse_herds = 0;
        g_cur_tribe_rec->horses = 0;
        g_cur_tribe_rec->silver_base = 0;
        for (i = 0; i < 4; i++) {
            g_cur_tribe_rec->anger[i] =
                rand_range(0, 14) + (i < 4 && nation_is_human(i) ? g_game.difficulty * 2 : 0);
            g_cur_tribe_rec->calm[i] = 0;
        }
        for (i = 0; i < 12; i++)
            g_cur_tribe_rec->b3a[i] = 0;
        for (i = 0; i < 16; i++)
            g_cur_tribe_rec->goods_drift[i] = 0;
    }
    build_check();
    file_ok = 0;
    if (g_game.america_map != 0) {
        file_ok = 1;
        strcpy(filename, LIT("TRIBE.TXT"));
        if (g_custom_map != 0) {
            strcpy(filename, port_map_file()); /* opencol: its whole name (platform.h) */
            strcat(filename, LIT("P"));
        }
        if (file_exists(filename) == 0)
            file_ok = 0;
    }
    if (map_layer_villages()) /* opencol: the map's villages, placed exactly (map_layers.h) */
        file_ok = 2;
    for (t = 0; t < 8; t++) {
        tries = 0;
        build_check();
        if (file_ok == 2)
            place_exact_villages(t);
        else if (file_ok == 0) {
            valid = 0;
            tries = 0;
            do {
                tries++;
                x = rand_range(8, g_map_size.w - 8);
                y = rand_range(12, g_map_size.h - 12);
                if (terrain_is_ocean(x, y))
                    continue;
                if (map_get(x, y) & MAP0_HILLY)
                    continue;
                find_close_village(x, y, -1, -1);
                nearest = g_nearest_dist;
                if (nearest == 0)
                    continue;
                if ((90 - (tries >> 2)) > nearest)
                    continue;
                if (nearest < 8 && (int16_t)((8 - nearest) * 1000) > tries)
                    continue;
                if (t < 2 && (int16_t)(x * 8) > tries)
                    continue;
                if (village_grid()[(int16_t)(x / 5 * village_grid_h()) + y / 5] != 0 && tries < 10000)
                    continue;
                valid = 1;
            } while (valid == 0 && tries < 12000);
            if (valid != 0) {
                g_tribes[t].x = x;
                g_tribes[t].y = y;
                vil = create_village(t + 4, x, y);
                set_village(vil);
                g_cur_settlement_rec->flags |= SETTLEMENT_CAPITAL;
                g_tribe_settlement_count[t]++;
                village_grid()[(int16_t)(x / 5 * village_grid_h()) + y / 5] = 1;
                placed_count++;
            }
        } else {
            _fstrcpy(name, strings(g_tribe[t].adjective));
            _fstrupr(name);
            if (text_open(filename, name) != 0)
                continue;
            first_d = 1;
            more = 1;
            do {
                text_get();
                x = text_item_number();
                y = text_item_number();
                if (x > 0) {
                    tries = 0;
                    do {
                        tries++;
                        dxx = rand_range(-1, 1) + rand_range(-1, 1);
                        yoff = rand_range(-1, 1) + rand_range(-1, 1);
                        sx_f = x + dxx;
                        sy_f = y + yoff;
                        valid = 0;
                        if (!on_map(sx_f, sy_f))
                            continue;
                        if (feature_get(sx_f, sy_f) & (MAP1_UNIT | MAP1_SETTLEMENT))
                            continue;
                        ter = terrain_at(sx_f, sy_f);
                        if (ter >= TERRAIN_ARCTIC)
                            continue;
                        ter &= 7;
                        if (!((ter >= TERRAIN_PLAINS && ter <= TERRAIN_MARSH) || ter == TERRAIN_TUNDRA))
                            continue;
                        blocked = find_close_village(sx_f, sy_f, -1, -1);
                        if (tries < 33)
                            want_g = 3;
                        else if (tries < 66)
                            want_g = 2;
                        else
                            want_g = 1;
                        if (g_nearest_dist <= want_g)
                            continue;
                        valid = 1;
                    } while (valid == 0 && tries < 100);
                    if (valid != 0) {
                        vil = create_village(t + 4, sx_f, sy_f);
                        if (first_d != 0) {
                            g_settlements[vil].flags |= SETTLEMENT_CAPITAL;
                            first_d = 0;
                        }
                    }
                } else
                    more = 0;
            } while (more != 0);
        }
    }
    if (file_ok == 0) {
        tries = 0;
        while (placed_count < target_c && (int16_t)(target_c * 8) > tries
               && g_game.settlement_count < g_limits.settlements) {
            do
                t = rand_range(0, 7);
            while (g_tribe_settlement_count[t] == 0);
            x = g_tribes[t].x / 5;
            y = g_tribes[t].y / 5;
            valid = 0;
            tries++;
            do {
                dir = rand_range(0, 7);
                x += g_dir_dx[dir];
                y += g_dir_dy[dir];
                if (x < 0 || x >= village_grid_w() || y < 0 || y >= village_grid_h())
                    break;
                if (village_grid()[(int16_t)(x * village_grid_h()) + y] != 0)
                    continue;
                valid = 1;
            } while (valid == 0);
            if (valid == 0)
                continue;
            count2 = 0;
            x = x * 5;
            y = y * 5;
            for (sy_f = y + 1; (int16_t)(y + 4) > sy_f; sy_f++) {
                for (sx_f = x + 1; (int16_t)(x + 4) > sx_f; sx_f++) {
                    if (on_map(sx_f, sy_f)) {
                        if (feature_get(sx_f, sy_f) & (MAP1_UNIT | MAP1_SETTLEMENT))
                            continue;
                        ter = terrain_at(sx_f, sy_f);
                        if (ter >= TERRAIN_ARCTIC)
                            continue;
                        ter &= 7;
                        if (!((ter >= TERRAIN_PLAINS && ter <= TERRAIN_MARSH) || ter == TERRAIN_TUNDRA))
                            continue;
                        blocked = 0;
                        for (neighbour = 0; blocked == 0 && neighbour < 9; neighbour++) {
                            kx = g_dir_dx[neighbour] + sx_f;
                            ky = g_dir_dy[neighbour] + sy_f;
                            if (feature_get(kx, ky) & (MAP1_UNIT | MAP1_SETTLEMENT))
                                blocked = 1;
                        }
                        if (blocked != 0)
                            continue;
                        g_queue_x[count2] = sx_f;
                        g_queue_y[count2] = sy_f;
                        count2++;
                    }
                }
            }
            if (count2 != 0) {
                vil = rand_range(0, count2 - 1);
                sx_f = g_queue_x[vil];
                sy_f = g_queue_y[vil];
                find_close_village(sx_f, sy_f, -1, -1);
                vil = create_village(g_cur_tribe_nation, sx_f, sy_f);
            }
            village_grid()[(int16_t)(x / 5 * village_grid_h()) + y / 5] = 1;
            placed_count++;
            build_check();
        }
    }
    for (i = 0; i < g_game.settlement_count; i++) {
        tries = 0;
        region_h = continent_at(g_settlements[i].x, g_settlements[i].y);
        do {
            x = rand_range(-2, 2) + g_settlements[i].x;
            y = rand_range(-2, 2) + g_settlements[i].y;
            valid = on_map(x, y);
            if (valid != 0) {
                if (continent_at(x, y) != (uint8_t)region_h)
                    valid = 0;
                if (terrain_is_ocean(x, y))
                    valid = 0;
                if (feature_get(x, y) & (MAP1_UNIT | MAP1_SETTLEMENT))
                    valid = 0;
            }
            tries++;
        } while (valid == 0 && tries < 100);
        if (valid != 0) {
            vil = create_unit(UNIT_BRAVES, g_settlements[i].owner, x, y);
            if (vil >= 0)
                unit_home(vil) = i;
        }
        build_check();
    }
    for (i = 0; i < g_game.settlement_count; i++) {
        set_village(i);
        for (y = g_cur_settlement_rec->y - 2; g_cur_settlement_rec->y + 2 >= y; y++) {
            for (x = g_cur_settlement_rec->x - 2; g_cur_settlement_rec->x + 2 >= x; x++) {
                if (on_map(x, y)) {
                    ter = terrain_at(x, y);
                    if (ter == TERRAIN_MOUNTAINS)
                        g_cur_tribe_rec->silver_base += g_cur_tribe_rec->level;
                }
            }
        }
    }
}
