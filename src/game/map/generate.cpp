/* map/generate.cpp -- making a New World.
 *
 * From decomp/src/ovl20_64154. */
#include "port.h"
#include "map/map.h"
#include "colony/colony.h"
#include "gfx/gfx.h"
#include "lib/lib.h"
#include "ui/ui.h"
#include "map_layers.h" /* opencol: a map's start squares */
#include "mapgen.h"     /* opencol: the New World's generator, chosen */

/* The generator's amounts were set for the 58 x 72 New World. A bigger map's (docs/map-size-plan.md)
 * scale with its squares, its width or its height: the same land, hills, rivers and climate a
 * square. Exact at 58 x 72, the original's amounts and random draws. */
static int16_t per_area(int32_t n)
{
    return (int16_t)(n * ((int32_t)g_map_size.w * g_map_size.h) / 4176L);
}
static int16_t per_width(int32_t n)
{
    return (int16_t)(n * g_map_size.w / 58);
}
/* the two for a generator (mapgen.h): the same amounts at any size */
int16_t generate_per_area(int32_t n)
{
    return per_area(n);
}
int16_t generate_per_width(int32_t n)
{
    return per_width(n);
}

void bloop(int16_t x, int16_t y)
{
    if (x != 0 && y != 0 && g_map_size.w > x && g_map_size.h > y) {
        buffer_put(x, y, 1, g_plane3_port);
        if ((int16_t)(g_map_size.w - 1) > x)
            buffer_put(x + 1, y, 1, g_plane3_port);
        if ((int16_t)(g_map_size.h - 1) > y)
            buffer_put(x, y + 1, 1, g_plane3_port);
    }
    build_check();
}

void blob(int16_t x, int16_t y)
{
    int16_t n;
    int16_t dir;

    n = rand_range(1, 64) + 2;
    while (n-- != 0 && g_x_lo < x && g_x_hi > x && g_y_lo < y && g_y_hi > y) {
        bloop(x, y);
        dir = (rand_range(1, 4) * 2) - 1;
        x += g_dir_dx[dir];
        y += g_dir_dy[dir];
    }
    build_check();
}

void blob2(int16_t x, int16_t y)
{
    int16_t n;
    int16_t dir;

    n = rand_range(1, 48) + 2;
    while (n-- != 0 && g_x_lo < x && g_x_hi > x && g_y_lo < y && g_y_hi > y) {
        bloop(x, y);
        if (rand_range(1, 4) == 1)
            bloop(x + 1, y + 1);
        if (rand_range(1, 4) == 1)
            bloop(x - 1, y + 1);
        if (rand_range(1, 4) == 1)
            bloop(x + 1, y - 1);
        if (rand_range(1, 4) == 1)
            bloop(x - 1, y - 1);
        dir = (rand_range(1, 4) * 2) - 1;
        x += g_dir_dx[dir];
        y += g_dir_dy[dir];
    }
    build_check();
}

void island(int16_t x, int16_t y)
{
    int16_t n;
    int16_t dir;

    n = rand_range(1, 16) + 2;
    while (n-- != 0 && g_x_lo < x && g_x_hi > x && g_y_lo < y && g_y_hi > y) {
        buffer_put(x, y, 1, g_plane3_port);
        dir = (rand_range(1, 4) * 2) - 2;
        x += g_dir_dx[dir];
        y += g_dir_dy[dir];
    }
    build_check();
}

void elevate(int16_t pick_land)
{
    int16_t r;
    uint8_t *sp;
    uint8_t *dp;
    int16_t x;
    int16_t y;

    port_fill(0, g_plane3_port);
    do {
        x = rand_range(1, g_map_size.w - 16) + 7;
        y = rand_range(1, g_map_size.h - 8) + 3;
    } while (pick_land != 0 && buffer_get(x, y, g_plane1_port) != 0);
    if (pick_land != 0) {
        r = rand_range(1, 10);
        island(x, y);
        if (r >= 7)
            island(x, y);
        if (r >= 8)
            island(x, y);
    } else {
        if (g_custom_choice[1] >= 2)
            blob2(x, y);
        else
            blob(x, y);
    }
    sp = g_plane3;
    dp = g_plane1;
    for (y = 0; g_map_size.h > y; y++) {
        for (x = 0; g_map_size.w > x; x++) {
            if (*sp++ != 0) {
                (*dp)++;
                g_land_count++;
            }
            dp++;
        }
    }
    build_check();
}

int16_t ocean(int16_t x, int16_t y)
{
    if (on_map(x, y) == 0)
        return 0;
    if (buffer_get(x - 1, y - 1, g_plane0_port) == 25)
        return 0;
    if (buffer_get(x - 1, y + 1, g_plane0_port) == 25)
        return 0;
    if (buffer_get(x + 1, y - 1, g_plane0_port) == 25)
        return 0;
    if (buffer_get(x + 1, y + 1, g_plane0_port) == 25)
        return 0;
    buffer_put(x, y, 25, g_plane0_port);
    return 1;
}

void do_rivers(void)
{
    int16_t rivers;
    int16_t tries;
    int16_t head_x;
    int16_t y;
    int16_t v;
    int16_t dir;
    DOS_LOCAL(int16_t, move, );
    int16_t linked;
    DOS_LOCAL(int16_t, ni, );
    int16_t pct;
    int16_t ny;
    int16_t nx;
    int16_t head_y;
    int16_t qx;
    int16_t major;
    int16_t qy;
    int16_t len;
    int16_t turn;
    int16_t x;

    rivers = 0;
    tries = 0;
    do {
        _fmemcpy(g_plane3, g_plane0, g_map_bytes__u16);
        tries++;
        len = 0;
        do {
            x = rand_range(1, g_map_size.w - 2);
            y = rand_range(1, g_map_size.h - 2);
            v = buffer_get(x, y, g_plane3_port);
        } while ((v & 0x20) || terrain_is_ocean(x, y));
        head_x = x;
        head_y = y;
        dir = rand_range(0, 3) * 2;
        turn = rand_range(0, 1);
        do {
            v |= 0x40;
            buffer_put(x, y, v, g_plane0_port);
            len++;
            linked = 0;
            for (ni = 0; linked == 0 && ni < 4; ni++) {
                nx = g_ortho_dx[ni] + x;
                ny = g_ortho_dy[ni] + y;
                if (terrain_is_ocean(nx, ny) || (buffer_get(nx, ny, g_plane3_port) & 0x40)) {
                    linked = 1;
                    v = buffer_get(nx, ny, g_plane0_port);
                    v |= 0x40;
                    buffer_put(nx, ny, v, g_plane0_port);
                    qx = x;
                    qy = y;
                }
            }
            pct = rand_range(0, 99);
            if (pct < 60)
                move = dir;
            else {
                if (pct > 95)
                    turn = !turn;
                if (turn)
                    move = ((int16_t)(dir + 2)) % 8;
                else
                    move = ((int16_t)(dir + 6)) % 8;
                turn = !turn;
            }
            x = g_dir_dx[move] + x;
            y = g_dir_dy[move] + y;
            dir = move;
            v = buffer_get(x, y, g_plane3_port);
        } while (linked == 0 && on_map(x, y) && (v & 0x40) == 0 && (v & 0x20) == 0);
        if ((linked == 0 && (v & 0x40) == 0) || len < 3) {
            _fmemcpy(g_plane0, g_plane3, g_map_bytes__u16);
        } else {
            rivers++;
            if (linked != 0 && rand_range(1, g_custom_choice[3] * 2 + 12) > 6) {
                major = rand_range(1, g_custom_choice[3] * 2 + 3);
                v = buffer_get(qx, qy, g_plane0_port);
                do {
                    v |= 0x80;
                    buffer_put(qx, qy, v, g_plane0_port);
                    move = -1;
                    for (ni = 0; move < 0 && ni < 4; ni++) {
                        x = g_ortho_dx[ni] + qx;
                        y = g_ortho_dy[ni] + qy;
                        v = buffer_get(x, y, g_plane0_port);
                        if ((v & 0x40) && (v & 0x80) == 0) {
                            move = ni;
                            qx = x;
                            qy = y;
                            break;
                        }
                    }
                    major--;
                } while (major > 0 && move >= 0);
            }
            for (ni = 0; ni < 20; ni++) {
                x = g_ring_dx[ni] + head_x;
                y = g_ring_dy[ni] + head_y;
                v = buffer_get(x, y, g_plane0_port);
                if ((uint8_t)(v & 0x1f) < 0x10 && rand_range(0, 1)) {
                    v += 8;
                    buffer_put(x, y, v, g_plane0_port);
                }
            }
        }
        build_check();
    } while (tries < per_area(512)
             && per_area((int16_t)((((g_custom_choice[0] << 2) + (g_custom_choice[3] << 2)) + 8) << 1))
                 > rivers);
}

/* build_map(0)'s block, the New World's making (opencol: taken out of build_map, as it was, for
 * mapgen.h: a generator replaces this and nothing else). x is build_map's: a DOS_LOCAL, kept in
 * build_map's frame where the original keeps it, so this function has none of its own and the
 * functions it calls find the original's stack. */
void generate_new_world(int16_t *at_x)
{
    int16_t &x = *at_x;
    int16_t fflag;
    int16_t fert;
    int16_t ice;
    int16_t hy;
    int16_t equator;
    int16_t type;
    int16_t t;
    int16_t cnt;
    int16_t y;
    int16_t i;
    int16_t ha = 0;
    int16_t hb = 0;
    int16_t mask;
    int16_t step;
    int16_t need;

    g_land_count = 0;
    port_fill(25, g_plane0_port);
    port_fill(0, g_plane1_port);
    g_x_lo = 3;
    g_x_hi = (int16_t)(g_map_size.w - 6);
    g_y_lo = 0;
    g_y_hi = g_map_size.h;
    ice = rand_range(0, 1);
    if (ice != 0)
        g_y_lo = 5;
    else
        g_y_hi = (int16_t)(g_map_size.h - 6);
    do {
        elevate(0);
    } while (per_area((int16_t)((((g_custom_choice[0] + g_custom_choice[1]) + 1) << 3) * 0x28))
             > g_land_count);
    map_find_continents();
    cnt = 0;
    for (i = 0; i < 16; i++)
        if (g_region_size[i] != 0)
            cnt++;
    need = 16 - (cnt + 1);
    if (need > 0) {
        if (g_custom_choice[1] > 0)
            need = need - rand_range(0, need);
        for (i = 0; i < need; i++)
            elevate(1);
    }
    for (y = 1; (int16_t)(g_map_size.h - 1) > y; y++) {
        for (x = 1; (int16_t)(g_map_size.w - 1) > x; x++) {
            mask = 0;
            if (buffer_get(x, y, g_plane1_port) != 0)
                mask |= 1;
            if (buffer_get(x + 1, y, g_plane1_port) != 0)
                mask |= 2;
            if (buffer_get(x, y + 1, g_plane1_port) != 0)
                mask |= 4;
            if (buffer_get(x + 1, y + 1, g_plane1_port) != 0)
                mask |= 8;
            if (mask == 6 || mask == 9) {
                buffer_put(x + 1, y, 1, g_plane1_port);
                buffer_put(x, y + 1, 1, g_plane1_port);
                buffer_put(x + 1, y + 1, 1, g_plane1_port);
                if (x != 0)
                    x--;
                if (y != 0)
                    y--;
            }
        }
    }
    build_check();
    for (y = 0; g_map_size.h > y; y++) {
        for (x = 0; g_map_size.w > x; x++) {
            t = buffer_get(x, y, g_plane1_port);
            mask = 0x19;
            equator = ABS((int16_t)(((g_map_size.h >> 1) + 8) - (rand_range(1, 16) + y)));
            equator += (int16_t)((1 - g_custom_choice[2]) * 2);
            equator = max(equator, 0);
            equator = (int16_t)((int32_t)equator * 72 / g_map_size.h); /* bands of 4 rows in 72 */
            equator = equator >> 2;
            switch (equator) {
            case 0:
                mask = 5;
                break;
            case 1:
                mask = 4;
                break;
            case 2:
                mask = 1;
                break;
            case 3:
                mask = 3;
                break;
            case 4:
            case 5:
                mask = 2;
                break;
            default:
                mask = 0;
                break;
            }
            if (t == 0)
                mask = 0x19;
            if (t >= 2)
                mask |= 0x20;
            if (t >= 3)
                mask |= 0x80;
            buffer_put(x, y, mask, g_plane0_port);
        }
        build_check();
    }
    for (y = 0; g_map_size.h > y; y++) {
        equator = ABS((int16_t)((g_map_size.h >> 1) - y));
        fert = rand_range(0, ABS((int16_t)((g_map_size.h >> 2) - equator)) + (g_custom_choice[3] << 2));
        for (x = 0; g_map_size.w > x; x++) {
            t = buffer_get(x, y, g_plane0_port);
            type = t & 0x1f;
            if (t == 25) {
                if ((int16_t)(ABS((int16_t)((g_map_size.h >> 2) - equator)) + (g_custom_choice[3] << 2))
                    > fert)
                    fert++;
            } else {
                if ((t & 0x80) != 0)
                    fert -= 3;
                else if ((t & 0x20) != 0)
                    t = t & 0xff5f;
                else if (fert < 0) {
                    switch (type) {
                    case TERRAIN_GRASSLAND:
                        type = TERRAIN_PRAIRIE;
                        break;
                    case TERRAIN_PRAIRIE:
                        if (rand_range(0, ABS(fert)) != 0)
                            type = TERRAIN_DESERT;
                        else {
                            type = TERRAIN_PLAINS;
                            fert--;
                        }
                        break;
                    case TERRAIN_PLAINS:
                        type = TERRAIN_TUNDRA;
                        break;
                    case TERRAIN_TUNDRA:
                        buffer_put(x, y, 2, g_plane1_port);
                        break;
                    }
                } else if (fert > 0) {
                    switch (type) {
                    case TERRAIN_SAVANNAH:
                        fert -= 2;
                        if (rand_range(0, 3) == 0)
                            type = TERRAIN_SWAMP;
                        break;
                    case TERRAIN_GRASSLAND:
                        fert -= 2;
                        if (rand_range(0, 3) == 0)
                            type = TERRAIN_MARSH;
                        break;
                    case TERRAIN_PRAIRIE:
                        type = TERRAIN_GRASSLAND;
                        break;
                    case TERRAIN_PLAINS:
                        type = TERRAIN_PRAIRIE;
                        break;
                    case TERRAIN_TUNDRA:
                        type = TERRAIN_PLAINS;
                        break;
                    }
                }
                if (fert > 0)
                    fert -= rand_range(1, 7 - g_custom_choice[3] * 2);
                else if (fert < 0)
                    fert++;
            }
            t = (t & 0xe0) | type;
            buffer_put(x, y, t, g_plane0_port);
        }
        fert = 0;
        for (x = g_map_size.w - 1; x >= 0; x--) {
            t = buffer_get(x, y, g_plane0_port);
            type = t & 0x1f;
            if (type == TERRAIN_OCEAN) {
                if ((int16_t)((equator >> 1) + g_custom_choice[3]) > fert)
                    fert++;
            } else {
                if ((t & 0x80) != 0)
                    fert -= 3;
                else if ((t & 0x20) != 0)
                    t = t & 0xff5f;
                else if (fert < 0) {
                } else if (fert > 0) {
                    switch (type) {
                    case TERRAIN_SAVANNAH:
                        fert -= 2;
                        type = TERRAIN_SWAMP;
                        break;
                    case TERRAIN_GRASSLAND:
                        fert -= 2;
                        if (rand_range(0, 1) == 0)
                            type = TERRAIN_MARSH;
                        break;
                    case TERRAIN_PRAIRIE:
                        type = TERRAIN_GRASSLAND;
                        break;
                    case TERRAIN_PLAINS:
                        type = TERRAIN_PRAIRIE;
                        break;
                    case TERRAIN_DESERT:
                        type = TERRAIN_PRAIRIE;
                        break;
                    case TERRAIN_TUNDRA:
                        type = TERRAIN_PLAINS;
                        break;
                    }
                }
                if (fert > 0)
                    fert -= rand_range(1, 7 - g_custom_choice[3] * 2);
                else if (fert < 0)
                    fert++;
            }
            t = (t & 0xe0) | type;
            buffer_put(x, y, t, g_plane0_port);
        }
        build_check();
    }
    for (i = 0; per_area((int16_t)((g_custom_choice[4] * 800) + 800)) > i; i++) {
        if ((i & 1) != 0) {
            step = rand_range(0, 8);
            x += g_dir_dx[step];
            y += g_dir_dy[step];
        } else {
            x = rand_range(1, g_map_size.w - 2);
            y = rand_range(1, g_map_size.h - 2);
        }
        t = buffer_get(x, y, g_plane0_port);
        type = t & 0x1f;
        if ((t & 0x80) != 0) {
            if (ocean(x, y) != 0)
                t = t & 0xff5f;
        } else if ((t & 0x20) != 0) {
            t |= 0x80;
            buffer_put(x, y, 1, g_plane1_port);
        } else {
            ha = 0;
            hb = 0;
            switch (type) {
            case TERRAIN_TUNDRA:
                ha = 1;
                hb = 0;
                if (rand_range(0, 1) == 0)
                    type = TERRAIN_PLAINS;
                break;
            case TERRAIN_DESERT:
                ha = 1;
                hb = 1;
                if (rand_range(0, 1) == 0)
                    type = TERRAIN_PRAIRIE;
                break;
            case TERRAIN_PLAINS:
            case TERRAIN_PRAIRIE:
                if (type == TERRAIN_PRAIRIE && rand_range(0, 2) == 0)
                    type = TERRAIN_PLAINS;
                ha = hb = 2;
                if (rand_range(0, 1) == 0)
                    buffer_put(x, y, 2, g_plane1_port);
                break;
            case TERRAIN_GRASSLAND:
                ha = 3;
                hb = 1;
                if (rand_range(0, 1) == 0)
                    type = TERRAIN_MARSH;
                if (rand_range(0, 1) == 0)
                    buffer_put(x, y, 1, g_plane1_port);
                break;
            case TERRAIN_SAVANNAH:
                ha = 3;
                hb = 2;
                if (rand_range(0, 1) == 0)
                    type = TERRAIN_SWAMP;
                if (rand_range(0, 1) == 0)
                    buffer_put(x, y, 1, g_plane1_port);
                break;
            case TERRAIN_MARSH:
                ha = 5;
                hb = 3;
                if (rand_range(0, 1) == 0)
                    type = TERRAIN_GRASSLAND;
                if (rand_range(0, 1) == 0)
                    buffer_put(x, y, 2, g_plane1_port);
                break;
            case TERRAIN_SWAMP:
                ha = 5;
                hb = 3;
                if (rand_range(0, 1) != 0)
                    type = TERRAIN_SAVANNAH;
                if (rand_range(0, 1) != 0)
                    buffer_put(x, y, 2, g_plane1_port);
                break;
            }
        }
        if (ha != 0 && rand_range(0, ha) == 0) {
            t |= 0x20;
            if (hb != 0 && rand_range(0, hb) == 0)
                t |= 0x80;
        }
        t = (t & 0xe0) | type;
        buffer_put(x, y, t, g_plane0_port);
    }
    build_check();
    for (y = 0; g_map_size.h > y; y++) {
        build_check();
        for (x = 0; g_map_size.w > x; x++) {
            t = buffer_get(x, y, g_plane0_port);
            if (t != 25) {
                if (buffer_get(x, y, g_plane1_port) == 1) {
                    if (rand_range(0, 8) == 0)
                        t += 8;
                    else
                        t += 16;
                    buffer_put(x, y, t, g_plane0_port);
                } else {
                    if (water_access(x, y) != 0) {
                        if (rand_range(0, 1) == 0)
                            t += 8;
                        else if (rand_range(0, 4) != 0)
                            t += 16;
                    }
                    buffer_put(x, y, t, g_plane0_port);
                }
            }
        }
    }
    do_rivers();
    if (ice != 0)
        fill_rect(0, 0, g_map_size.w, g_plane0_port, 4, 25);
    else
        fill_rect(0, g_map_size.h - 4, g_map_size.w, g_plane0_port, 4, 25);
    frame_rect(2, 0, g_map_size.w - 3, g_plane0_port, g_map_size.h - 1, 25);
    for (i = 0; i < per_width(40); i++) {
        buffer_put(rand_range(1, g_map_size.w) - 1, 1, 24, g_plane0_port);
        buffer_put(rand_range(1, g_map_size.w) - 1, g_map_size.h - 2, 24, g_plane0_port);
    }
    for (y = 1; (int16_t)(g_map_size.h - 1) > y; y++) {
        fflag = 1;
        for (x = g_map_size.w - 1; fflag != 0 && (g_map_size.w >> 1) <= x; x--) {
            if (terrain_is_ocean(x, y) != 0) {
                t = buffer_get(x, y, g_plane0_port);
                buffer_put(x, y, (t & 0xe0) + 0x1a, g_plane0_port);
            } else
                fflag = 0;
        }
        build_check();
    }
    for (y = 1; (int16_t)(g_map_size.h - 1) > y; y++) {
        fflag = -1;
        for (x = g_map_size.w - 1; fflag < 0 && x >= 1; x--)
            if (terrain_is_ocean(x, y) == 0)
                fflag = x;
        if (fflag >= 0) {
            x = min((int16_t)(fflag + 3), (int16_t)(g_map_size.w - 2));
            for (hy = y - 3; (int16_t)(y + 3) >= hy; hy++) {
                if (on_map(x, hy) != 0) {
                    while (terrain_is_ocean(x, hy) == 0 && (int16_t)(g_map_size.w - 2) > x)
                        x++;
                    if (terrain_is_ocean(x, hy) != 0) {
                        t = buffer_get(x, hy, g_plane0_port);
                        buffer_put(x, hy, (t & 0xe0) | 0x19, g_plane0_port);
                    }
                }
            }
        }
        build_check();
    }
    for (y = 1; (int16_t)(g_map_size.h - 1) > y; y++) {
        fflag = 1;
        for (x = g_map_size.w - 1; x >= 1; x--) {
            if (fflag != 0) {
                if ((buffer_get(x, y, g_plane0_port) & 0x1f) != 0x1a)
                    fflag = 0;
            } else if (terrain_is_ocean(x, y) != 0) {
                t = buffer_get(x, y, g_plane0_port);
                buffer_put(x, y, (t & 0xe0) | 0x19, g_plane0_port);
            }
        }
        build_check();
    }
    for (i = 0; i < 2; i++) {
        for (x = 0; g_map_size.w > x; x++) {
            y = (i != 0) ? 1 : (int16_t)(g_map_size.h - 2);
            if (terrain_is_ocean(x, y) == 0)
                buffer_put(x, y, 24, g_plane0_port);
            y = (i != 0) ? 2 : (int16_t)(g_map_size.h - 3);
            if (terrain_is_ocean(x, y) == 0) {
                t = terrain_at(x, y);
                t = ((rand_range(0, 1) != 0) ? 24 : 0) | (t & 0xe0);
                buffer_put(x, y, t, g_plane0_port);
            }
            y = (i != 0) ? 3 : (int16_t)(g_map_size.h - 4);
            if (rand_range(0, 1) != 0 && terrain_is_ocean(x, y) == 0) {
                t = terrain_at(x, y);
                t = t & 0xe0;
                buffer_put(x, y, t, g_plane0_port);
            }
        }
    }
    build_check();
}

void build_map(int16_t loaded)
{
    int16_t hx;
    int16_t fflag;
    DOS_LOCAL(char, seat_of, [4]);
    int16_t hy;
    int16_t slot;
    int16_t t2;
    int16_t t;
    DOS_LOCAL(int16_t, idx, );
    DOS_LOCAL(int16_t, x, );
    int16_t y;
    int16_t i;
    int16_t pl;

    g_scenery_seed__i32 = (uint16_t)rand_range(1, 32767);
    if (loaded == 0) {        /* a new map; a loaded one only gets its borders and features */
        mapgen_new_world(&x); /* opencol: the original's, or the generator chosen (mapgen.h) */
    }
    frame_rect(0, 0, g_map_size.w - 1, g_plane0_port, g_map_size.h - 1, 26);
    frame_rect(1, 0, g_map_size.w - 2, g_plane0_port, g_map_size.h - 1, 26);
    fill_rect(0, 0, g_map_size.w, g_plane0_port, 1, 24);
    fill_rect(0, g_map_size.h - 1, g_map_size.w, g_plane0_port, 1, 24);
    for (x = 0; g_map_size.w > x; x++) {
        for (y = 0; g_map_size.h > y; y++) {
            t2 = buffer_get(x, y, g_plane0_port);
            t = (uint8_t)(t2 & 0x1f);
            if (t >= 24)
                continue;
            if ((t2 & 0x20) != 0) {
                t = t & 7;
                t2 = t2 & 0xe0;
                buffer_put(x, y, t | t2, g_plane0_port);
            } else {
                if (t < 16 || t >= 24)
                    continue;
                t = buffer_get(x, y, g_plane0_port);
                t -= 16;
                t += 8;
                buffer_put(x, y, t, g_plane0_port);
            }
        }
        build_check();
    }
    map_find_continents();
    port_fill(0, g_plane1_port);
    port_fill(0, g_plane3_port);
    for (y = 1; (int16_t)(g_map_size.h - 1) > y; y++) {
        for (x = 1; ((loaded != 0) ? (int16_t)(g_map_size.w - 16) : g_map_size.w >> 1) > x; x++) {
            if (terrain_is_ocean(x, y) == 0)
                break;
            feature_set(x, y, 32, 1);
        }
        build_check();
    }
    for (y = 0; g_map_size.h > y; y++) {
        for (x = 0; g_map_size.w > x; x++) {
            if (terrain_is_ocean(x, y) == 0)
                continue;
            if (resource_at(x, y) == -1)
                continue;
            fflag = 0;
            for (idx = 0; fflag == 0 && idx < 20; idx++) {
                hx = g_ring_dx[idx] + x;
                hy = g_ring_dy[idx] + y;
                if (on_map(hx, hy) == 0)
                    continue;
                if (terrain_is_ocean(hx, hy) == 0)
                    fflag = 1;
            }
            if (fflag == 0)
                feature_set(x, y, 4, 1);
        }
        build_check();
    }
    if (loaded != 0 && g_custom_map == 0) {
        *map_loc(21, 1) |= 0xa0;
        *map_loc(43, 68) |= 0xa0;
    }
    memset(seat_of, -1, 4);
    for (i = 0; i < 4; i++) {
        pl = ((int16_t)(g_game.player_nation + i)) % 4;
        fflag = 0;
        while (fflag == 0) {
            slot = (i != 0 || loaded != 0) ? rand_range(0, 3) : rand_range(1, 2);
            fflag = ((int16_t)seat_of[slot] < 0);
        }
        seat_of[slot] = (char)pl;
        build_check();
    }
    for (i = 0; i < 4; i++) {
        pl = (int16_t)seat_of[i];
        y = (g_map_size.h / 5) * (i + 1);
        x = g_map_size.w - 2;
        while (x > 2 && terrain_at(x, y) == TERRAIN_SEA_LANE)
            x--;
        x++;
        g_nations[pl].start_x = (char)x;
        g_nations[pl].start_y = (char)y;
    }
    for (pl = NATION_ENGLAND; pl < NATION_EUROPEAN_COUNT; pl++) /* opencol: the map's (map_layers.h) */
        if (map_layer_start(pl, &x, &y)) {
            g_nations[pl].start_x = (char)x;
            g_nations[pl].start_y = (char)y;
        }
}

/* opencol, for the tests (tests/rules/test_mapgen.py): build_map(0)'s block alone, by the generator
 * chosen, on build_map's DOS_LOCALs declared in the same order, so that the block finds the stack
 * as build_map leaves it. What the block leaves in the memory can be compared where it ends,
 * before build_map's rest writes over it. */
void build_map_block(void)
{
    DOS_LOCAL(char, seat_of, [4]);
    DOS_LOCAL(int16_t, idx, );
    DOS_LOCAL(int16_t, x, );

    (void)seat_of;
    (void)idx;
    mapgen_new_world(&x);
}

/* opencol: the map editor's Generate random map (src/mapedit/run.cpp). The New World a new game
 * makes (start_new_game: map_startup, a seed from the clock, build_map), with the four choices of
 * the CUSTOMIZE New World screen (Land Mass, Land Form, Temperature, Climate: 0-2) and the fifth
 * at 1, as customize() leaves it. Copies the terrain and continent planes out (w x h: the New
 * World's 58 x 72, or any map the player's program plays, MAP_SIDE_ROOM a side, as a raised new
 * world's; the editor offers the sizes its tests prove, src/mapedit/include/shape.h). Called from
 * the main menu, where nothing holds the planes: a new game makes its own again; the planes
 * already allocated are used again when they hold the map. 0, or 1 when the size is past what the
 * game opens or the planes cannot be had. */
int16_t map_generate_for_editor(const int16_t *choice, uint8_t *terrain, uint8_t *continent, int16_t w,
                                int16_t h)
{
    int16_t i;
    int16_t x;
    int16_t y;

    if (w < MAP_SIDE_MIN || h < MAP_SIDE_MIN || w > MAP_SIDE_ROOM || h > MAP_SIDE_ROOM
        || (int32_t)w * h > g_limits.map_cells)
        return 1;
    for (i = 0; i < 4; i++)
        g_custom_choice[i] = choice[i];
    g_custom_choice[4] = 1;
    g_no_map_file = 1;
    g_map_size.w = w;
    g_map_size.h = h;
    g_map_cells = (int32_t)w * h;
    if (g_plane0 != 0 && g_map_bytes__i32 >= g_map_cells)
        set_plane_ports();
    else if (map_startup(0))
        return 1;
    build_quiet(1);
    random_activate(g_random_seed);
    build_map(0);
    build_quiet(0);
    for (y = 0; y < h; y++)
        for (x = 0; x < w; x++) {
            terrain[y * w + x] = (uint8_t)buffer_get(x, y, g_plane0_port);
            continent[y * w + x] = (uint8_t)buffer_get(x, y, g_plane2_port);
        }
    return 0;
}
