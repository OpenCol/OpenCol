/* units/pathing.cpp -- paths: moving toward a destination.
 *
 * From decomp/src/ovl19_61e10. */
#include "port.h"
#include "units/units.h"
#include "gfx/gfx.h"
#include "lib/lib.h"
#include "map/map.h"
#include "politics/politics.h"
#include "ui/ui.h"
#include "view/view.h"
#include "route_notice.h" /* opencol: why a unit leaves its trade route */

int16_t get_valid_square(int16_t corner_x, int16_t y0, int16_t *px, int16_t *py, int16_t want)
{
    DOS_LOCAL(int16_t, x, );
    DOS_LOCAL(int16_t, y, );
    int16_t found;

    found = 0;
    for (x = corner_x; !found && x <= (int16_t)(corner_x + 1); x++) {
        for (y = y0; !found && y <= (int16_t)(y0 + 1); y++) {
            if (terrain_is_ocean(x, y) == want) {
                if (want != 0 && continent_at(x, y) != 1)
                    continue;
                *px = x;
                *py = y;
                found = 1;
            }
        }
    }
    return found;
}

int16_t which_move(int16_t dx, int16_t dy)
{
    int16_t dir = 8;
    int16_t i;

    dx = dx > 0 ? 1 : (dx < 0 ? -1 : 0);
    dy = dy > 0 ? 1 : (dy < 0 ? -1 : 0);
    for (i = 0; i < 8; i++)
        if (g_dir_dx[i] == dx && g_dir_dy[i] == dy)
            dir = i;
    return dir;
}

#define close_fmt ((char *)(g_dgroup + 0x1dd8)) /* "(%d,%d)-(%d,%d) %d == %d" */

int16_t close_move(int16_t x, int16_t y, int16_t limit)
{
    DOS_LOCAL(int16_t, owner, );
    int16_t terrain;
    int16_t slow;
    int16_t key;
    int16_t dir;
    int16_t ox;
    DOS_LOCAL(int16_t, ny, );
    int16_t depth;
    DOS_LOCAL(int16_t, cost, );
    int16_t roads;
    int16_t nx;
    int16_t show_l;
    int16_t oy;
    int16_t here;
    DOS_LOCAL(int16_t, ncost5, );
    DOS_LOCAL(int16_t, cy, );
    int16_t ship;
    int16_t step;
    int16_t best;
    int16_t cx;
    int16_t river;
    int16_t old;
    int16_t best_dir;

    show_l = g_path_shown;
    if (show_l == 0 && (g_debug_flags & 0x10)
        && (g_game.reveal_all != 0 || g_game.view_nation == g_moving_nation))
        show_l = 1;
    ox = g_grid_x - 8;
    oy = g_grid_y - 8;
    ship = g_path_unit_type >= 13 && g_path_unit_type <= 18;
    slow = g_unit_types[g_path_unit_type].moves <= 3;
    g_path_result = 0;
    /* a new search, unless this grid was searched last time and reached x, y */
    if (!(g_grid_x == g_near_last_x && g_grid_y == g_near_last_y && g_near_depth[x - ox][y - oy] != 0)) {
        g_near_last_x = g_grid_x;
        g_near_last_y = g_grid_y;
        memset(g_near_depth, 0, 256);
        g_queue_tail = g_queue_head = 0;
        g_queue_x[g_queue_tail] = g_grid_x;
        g_queue_y[g_queue_tail] = g_grid_y;
        g_queue_tail++;
        g_near_depth[g_grid_x - ox][g_grid_y - oy] = 1;
        g_path_result = limit;
        do {
            cx = g_queue_x[g_queue_head];
            cy = g_queue_y[g_queue_head];
            g_queue_head++;
            depth = g_near_depth[cx - ox][cy - oy];
            if (depth > g_path_result)
                continue;
            if (cx == x && cy == y) {
                g_path_result = depth;
                continue;
            }
            roads = road_at(cx, cy);
            river = map_get(cx, cy) & MAP0_RIVER;
            for (dir = 0; dir < 8; dir++) {
                nx = g_dir_dx[dir] + cx;
                ny = g_dir_dy[dir] + cy;
                if (ABSDIFF(nx, g_grid_x) >= 8)
                    continue;
                if (ABSDIFF(ny, g_grid_y) >= 8)
                    continue;
                if (!on_map(nx, ny))
                    continue;
                terrain = terrain_at(nx, ny);
                if (!((((terrain == TERRAIN_OCEAN || terrain == TERRAIN_SEA_LANE) ? 1 : 0) == ship
                       && (ship == 0 || continent_at(nx, ny) == 1))
                      || (is_colony(nx, ny) >= 0
                          && ((nx == x && ny == y) || (g_near_last_x == nx && g_near_last_y == ny)))))
                    continue;
                if (g_path_unit_type >= 19 && lost_city_at(nx, ny))
                    continue;
                cost = depth;
                if (g_moving_nation >= 0) {
                    owner = is_anything(nx, ny);
                    if (owner >= 0 && owner != g_moving_nation)
                        continue;
                    if (is_hostile(nx, ny, g_moving_nation) >= 0) {
                        if (g_moving_nation < NATION_EUROPEAN_COUNT && nation_is_human(g_moving_nation))
                            cost += 8;
                        else
                            continue;
                    }
                }
                if (g_moving_nation >= 0 && g_moving_nation == owner
                    && (owner >= NATION_EUROPEAN_COUNT || !nation_is_human(owner)) && is_city(nx, ny) < 0)
                    top_unit_in_square(nx, ny);
                if ((roads != 0 && road_at(nx, ny)) || g_flat_step_cost != 0)
                    cost++;
                else if (river != 0 && (map_get(nx, ny) & MAP0_RIVER) && (cx == nx || cy == ny))
                    cost++;
                else if (slow != 0)
                    cost += 3;
                else
                    cost += g_terrain_rows[terrain].movement * 3;
                old = g_near_depth[nx - ox][ny - oy];
                if (old == 0 || old > cost) {
                    g_near_depth[nx - ox][ny - oy] = cost;
                    g_queue_x[g_queue_tail] = nx;
                    g_queue_y[g_queue_tail] = ny;
                    g_queue_tail = (g_queue_tail + 1) & 0xff;
                }
            }
        } while (g_queue_tail != g_queue_head && g_queue_head < 225);
    }
    best_dir = -1;
    if (g_path_result < limit) {
        best = 99;
        depth = 99;
        roads = road_at(x, y);
        river = map_get(x, y) & MAP0_RIVER;
        here = g_near_depth[x - ox][y - oy];
        for (dir = 0; dir < 8; dir++) {
            nx = g_dir_dx[dir] + x;
            ny = g_dir_dy[dir] + y;
            if (ABSDIFF(nx, g_grid_x) >= 8)
                continue;
            if (ABSDIFF(ny, g_grid_y) >= 8)
                continue;
            if (!on_map(nx, ny))
                continue;
            terrain = terrain_at(nx, ny);
            if (!((((terrain == TERRAIN_OCEAN || terrain == TERRAIN_SEA_LANE) ? 1 : 0) == ship
                   && (ship == 0 || continent_at(nx, ny) == 1))
                  || (is_colony(nx, ny) >= 0
                      && ((nx == x && ny == y) || (g_near_last_x == nx && g_near_last_y == ny)))))
                continue;
            if (g_path_unit_type >= 19 && lost_city_at(nx, ny))
                continue;
            ncost5 = g_near_depth[nx - ox][ny - oy];
            if (g_moving_nation >= 0) {
                owner = is_anything(nx, ny);
                if (owner >= 0 && owner != g_moving_nation)
                    continue;
                if (is_hostile(nx, ny, g_moving_nation) >= 0) {
                    if (g_moving_nation < NATION_EUROPEAN_COUNT && nation_is_human(g_moving_nation))
                        ncost5 += 8;
                    else
                        continue;
                }
            }
            if (ncost5 != 0 && ncost5 < here) {
                if (roads != 0 && road_at(nx, ny))
                    step = 1;
                else if (river != 0 && (map_get(nx, ny) & MAP0_RIVER) && (x == nx || y == ny))
                    step = 1;
                else if (slow != 0)
                    step = 3;
                else
                    step = g_terrain_rows[terrain_at(nx, ny)].movement * 3;
                ncost5 += step;
                if (ncost5 <= best) {
                    top_unit_in_square(nx, ny);
                    cost = map_dist(g_grid_x, g_grid_y, nx, ny);
                    if (ncost5 < best) {
                        best = ncost5;
                        best_dir = dir;
                        depth = cost;
                    } else if (cost < depth) { /* a tie: the original's best == best is always true */
                        best_dir = dir;
                        depth = cost;
                    }
                }
            }
        }
    }
    if (best_dir < 0) {
        g_grid_x = g_near_last_x;
        g_grid_y = g_near_last_y;
    }
    if (show_l) {
        int16_t py;
        int16_t px;
        char buf2[80];

        for (;;) { /* Z and X zoom and redraw */
            g_map_center_x = x;
            g_map_center_y = y;
            DrawMap(1);
            for (cx = 0; cx < 16; cx++) {
                px = cx + ox;
                for (cy = 0; cy < 16; cy++) {
                    py = cy + oy;
                    if (g_near_depth[cx][cy] != 0)
                        map_number(px, py, g_near_depth[cx][cy], 15);
                }
            }
            sprintf(buf2, close_fmt, g_grid_x, g_grid_y, x, y, limit, best_dir);
            text_colors(-1, 12, 12, 12);
            draw_text(&g_debug_port, 5, 190, (uint8_t *)(g_font), buf2, 0);
            key = key_get();
            key = toupper(key);
            switch (key) {
            case 'Z':
                g_zoom = max((int16_t)(g_zoom - 1), 0);
                continue;
            case 'X':
                g_zoom = min((int16_t)(g_zoom + 1), 3);
                continue;
            case 0x1b:
                g_far_shown = g_path_shown = 0;
                break;
            }
            break;
        }
        DrawMap(1);
    }
    return best_dir;
}

int16_t move_dist(int16_t tx, int16_t ty, int16_t x, int16_t y, int16_t want, int16_t limit)
{
    int16_t r;
    int16_t saved_n;

    r = -1;
    if (ABSDIFF(tx, x) == 0 && ABSDIFF(ty, y) == 0) {
        r = 0;
    } else {
        if (ABSDIFF(tx, x) >= 8 || ABSDIFF(ty, y) >= 8)
            return r;
        g_path_unit_type = want != 0 ? 13 : 1;
        g_grid_x = x;
        g_grid_y = y;
        saved_n = g_moving_nation;
        g_moving_nation = -1;
        r = close_move(tx, ty, limit);
        g_moving_nation = saved_n;
        if (r >= 0)
            r = g_path_result;
    }
    return r;
}

int16_t find_4(int16_t x, int16_t y, int16_t want)
{
    int16_t nx6;
    DOS_LOCAL(int16_t, tx, );
    int16_t dist;
    int16_t ny6;
    DOS_LOCAL(int16_t, ty, );
    int16_t best;
    int16_t gy_p;
    int16_t gx;
    int16_t best_dir;
    int16_t dir;

    best_dir = -1;
    gx = x >> 2;
    gy_p = y >> 2;
    if (want != 0) {
        if (g_coarse_grid_sea[gx][gy_p] != 0)
            best_dir = 8;
    } else {
        if (g_coarse_grid_land[gx][gy_p] != 0)
            best_dir = 8;
    }
    if (best_dir == 8) {
        if (get_valid_square((gx * 4) + 1, (gy_p * 4) + 1, &tx, &ty, want) == 0)
            best_dir = -1;
        else if (move_dist(tx, ty, x, y, want, 18) < 0)
            best_dir = -1;
    }
    if (best_dir < 0) {
        best = 99;
        for (dir = 0; dir < 8; dir++) {
            nx6 = g_dir_dx[dir] + gx;
            ny6 = g_dir_dy[dir] + gy_p;
            if (nx6 < 0 || nx6 >= blocks_w())
                continue;
            if (ny6 < 0 || ny6 >= blocks_h())
                continue;
            if ((want != 0 && g_coarse_grid_sea[nx6][ny6] != 0)
                || (want == 0 && g_coarse_grid_land[nx6][ny6] != 0)) {
                tx = (nx6 * 4) + 1;
                ty = (ny6 * 4) + 1;
                dist = xy_dist(x - tx, y - ty);
                if (dist < best) {
                    if (get_valid_square(tx, ty, &tx, &ty, want) != 0
                        && move_dist(tx, ty, x, y, want, 18) >= 0) {
                        best = dist;
                        best_dir = dir;
                    }
                }
            }
        }
    }
    if (best_dir >= 0) {
        g_grid_x = g_dir_dx[best_dir] + gx;
        g_grid_y = g_dir_dy[best_dir] + gy_p;
    }
    return best_dir >= 0;
}

int16_t far_move(int16_t sx, int16_t sy, int16_t tx, int16_t ty)
{
    DOS_LOCAL(char, buf, [80]);
    int16_t found_k;
    int16_t nx;
    int16_t depth = 0;
    int16_t ny;
    int16_t dir;
    DOS_LOCAL(int16_t, px, );
    int16_t have;
    DOS_LOCAL(int16_t, py, );
    int16_t dist;
    int16_t oy4 = 0;
    int16_t mask;
    int16_t ox5 = 0;
    int16_t show_l;
    int16_t nbr_depth6;
    int16_t ship;
    DOS_LOCAL(int16_t, cy, );
    int16_t cx;
    int16_t best_dir = 0;
    int16_t key;
    int16_t best;

    found_k = 0;
    show_l = g_far_shown;
    if (show_l == 0 && (g_debug_flags & 0x20)
        && (g_game.reveal_all != 0 || g_game.view_nation == g_moving_nation))
        show_l = 1;
    g_grid_x = tx;
    g_grid_y = ty;
    ship = g_path_unit_type >= 13 && g_path_unit_type <= 18;
    if (find_4(sx, sy, ship)) {
        sx = g_far_start_x = g_grid_x;
        sy = g_far_start_y = g_grid_y;
    } else {
        g_grid_x = tx;
        g_grid_y = ty;
        if (show_l)
            g_path_shown = 1;
        return found_k;
    }
    find_4(tx, ty, ship);
    memset(g_grid_depth.bytes(), 0, g_grid_depth.size());
    g_queue_tail = 0;
    g_queue_head = 0;
    block_queue_x(g_queue_tail) = g_grid_x; /* a bigger map's queue is the port's (dgroup.h) */
    block_queue_y(g_queue_tail) = g_grid_y;
    g_queue_tail++;
    g_grid_depth[g_grid_x][g_grid_y] = 1;
    do {
        cx = block_queue_x(g_queue_head);
        cy = block_queue_y(g_queue_head);
        g_queue_head = (g_queue_head + 1) & block_queue_mask();
        if (cx == sx && cy == sy) {
            found_k = 1;
            break;
        }
        depth = g_grid_depth[cx][cy];
        mask = ship ? g_coarse_grid_sea[cx][cy] : g_coarse_grid_land[cx][cy];
        for (dir = 0; dir < 8; dir++) {
            if (mask & ((int16_t)(1 << dir))) {
                nx = g_dir_dx[dir] + cx;
                ny = g_dir_dy[dir] + cy;
                if (g_grid_depth[nx][ny] == 0) {
                    g_grid_depth[nx][ny] = depth + 1;
                    block_queue_x(g_queue_tail) = nx;
                    block_queue_y(g_queue_tail) = ny;
                    g_queue_tail = (g_queue_tail + 1) & block_queue_mask();
                }
            }
        }
    } while (found_k == 0 && g_queue_tail != g_queue_head);
    have = 0;
    if (found_k) {
        best = 99;
        best_dir = -1;
        mask = ship ? g_coarse_grid_sea[sx][sy] : g_coarse_grid_land[sx][sy];
        for (dir = 0; dir < 8; dir++) {
            if ((mask & ((int16_t)(1 << dir))) == 0)
                continue;
            nx = g_dir_dx[dir] + sx;
            ny = g_dir_dy[dir] + sy;
            nbr_depth6 = g_grid_depth[nx][ny];
            if (nbr_depth6 != 0) {
                if (nbr_depth6 < best) {
                    best = nbr_depth6;
                    best_dir = dir;
                    depth = map_dist(tx, ty, (nx << 2) + 1, (ny << 2) + 1);
                } else if (nbr_depth6 == best) {
                    dist = map_dist(tx, ty, (nx << 2) + 1, (ny << 2) + 1);
                    if (dist < depth) {
                        best_dir = dir;
                        depth = dist;
                    }
                }
            }
        }
        if (best_dir >= 0) {
            px = ((g_dir_dx[best_dir] + sx) << 2) + 1;
            py = ((g_dir_dy[best_dir] + sy) << 2) + 1;
            ox5 = px;
            oy4 = py;
            have = 1;
            get_valid_square(px, py, &px, &py, ship);
        }
    }
    if (have) {
        g_grid_x = px;
        g_grid_y = py;
    } else {
        g_grid_x = tx;
        g_grid_y = ty;
    }
    if (show_l) {
        for (;;) { /* Z and X zoom and redraw */
            g_map_center_x = sx;
            g_map_center_y = sy;
            DrawMap(1);
            for (cy = 0; cy < blocks_h(); cy++)
                for (cx = 0; cx < blocks_w(); cx++)
                    if (g_grid_depth[cx][cy] != 0)
                        map_number((cx << 2) + 1, (cy << 2) + 1, g_grid_depth[cx][cy], 15);
            sprintf(buf, LIT("Far: %d(%d,%d) to (%d,%d) / (%d, %d) off (%d, %d)"), best_dir,
                    g_dir_dx[best_dir], g_dir_dy[best_dir], px, py, ox5, oy4, (int16_t)(sx << 2),
                    (int16_t)(sy << 2));
            text_colors(-1, 12, 12, 12);
            draw_text(&g_debug_port, 5, 190, (uint8_t *)(g_font), buf, 0);
            key = key_get();
            key = toupper(key);
            switch (key) {
            case 'Z':
                g_zoom = max((int16_t)(g_zoom - 1), 0);
                continue;
            case 'X':
                g_zoom = min((int16_t)(g_zoom + 1), 3);
                continue;
            case 0x1b:
                g_far_shown = g_path_shown = show_l = 0;
                break;
            }
            break;
        }
        DrawMap(1);
    }
    if (show_l)
        g_path_shown = 1;
    return found_k;
}

/* move_to's end on every path: the debug displays are off, and the unit keeps the direction it
 * takes (or -1). */
static int16_t move_to_done(int16_t u, int16_t dir_n)
{
    g_path_shown = 0;
    g_far_shown = 0;
    g_units[u].last_dir = dir_n;
    return dir_n;
}

int16_t move_to(int16_t u)
{
    int16_t river;
    int16_t adx;
    int16_t human;
    DOS_LOCAL(int16_t, nx5, );
    int16_t y5;
    int16_t dir_n;
    int16_t tx;
    int16_t retry;
    int16_t ndy;
    int16_t ship;
    int16_t best;
    int16_t owner;
    int16_t roads;
    int16_t score;
    int16_t cand_dir8;
    DOS_LOCAL(int16_t, dy, );
    int16_t dist08;
    int16_t nadx;
    DOS_LOCAL(int16_t, ny5, );
    DOS_LOCAL(int16_t, x6, );
    DOS_LOCAL(int16_t, tries, );
    DOS_LOCAL(int16_t, ndist_m, );
    int16_t dx;
    int16_t nady;
    int16_t show_n;
    int16_t nation;
    int16_t ndx;
    int16_t terrain;
    int16_t ady;
    DOS_LOCAL(int16_t, ty, );

    dir_n = -1;
    show_n = 0;
    if (g_debug_flags & 0x40) {
        if (g_game.reveal_all != 0 || unit_nation(u) == ((uint8_t)g_game.view_nation))
            show_n = 1;
    }
    tx = g_units[u].dest_x;
    ty = g_units[u].dest_y;
    x6 = g_units[u].x;
    y5 = g_units[u].y;
    g_path_unit_type = g_units[u].type;
    ship = unit_is_ship(u);
    if (!on_map(tx, ty)) {
        route_notice_reason(ROUTE_STOP_GONE); /* opencol: why a route ends (route_notice.h) */
        return move_to_done(u, dir_n);
    }
    if (tx == x6 && ty == y5) {
        route_notice_reason(ROUTE_STOP_GONE); /* opencol */
        return move_to_done(u, dir_n);
    }
    nation = unit_nation(u);
    human = nation_is_human(nation);
    dx = tx - x6;
    dy = ty - y5;
    if ((dx > 0 ? dx : (int16_t)(~dx + 1)) <= 1 && (dy > 0 ? dy : (int16_t)(~dy + 1)) <= 1) {
        dir_n = which_move(dx, dy);
        return move_to_done(u, dir_n);
    }
    retry = 0;
    if (((int16_t)(tx - x6) > 0 ? (int16_t)(tx - x6) : (int16_t)(~(tx - x6) + 1)) < 7
        && ((int16_t)(ty - y5) > 0 ? (int16_t)(ty - y5) : (int16_t)(~(ty - y5) + 1)) < 7) {
        g_grid_x = tx;
        g_grid_y = ty;
        dir_n = close_move(x6, y5, 999);
        if (dir_n >= 0) {
            if (show_n)
                bad_defense(LIT("Two"), dir_n, tx, ty);
            return move_to_done(u, dir_n);
        }
        retry = 1;
    }
    if (far_move(x6, y5, tx, ty) != 0 || retry == 0) {
        dir_n = close_move(x6, y5, 998);
        if (dir_n < 0) {
            g_grid_x = (g_far_start_x << 2) + 1;
            g_grid_y = (g_far_start_y << 2) + 1;
            get_valid_square(g_grid_x, g_grid_y, &g_grid_x, &g_grid_y, ship);
            dir_n = close_move(x6, y5, 998);
        }
        if (dir_n >= 0) {
            if (g_units[u].moves_used != 0 && g_units[u].orders == ORDERS_MISSION
                && (int16_t)g_units[u].mission != AIM_ROAM && (int16_t)g_units[u].last_dir >= 0
                && ((int16_t)g_units[u].last_dir ^ 4) == dir_n) {
                g_grid_x = tx;
                g_grid_y = ty;
                if (show_n)
                    bad_defense(LIT("Three"), dir_n, tx, ty);
            } else {
                if (show_n)
                    bad_defense(LIT("Four"), g_grid_x, g_grid_y, dir_n);
                return move_to_done(u, dir_n);
            }
        }
    }
    if (unit_nation(u) < 4) {
        dx = g_grid_x - x6;
        dy = g_grid_y - y5;
        adx = dx > 0 ? dx : (int16_t)(~dx + 1);
        ady = dy > 0 ? dy : (int16_t)(~dy + 1);
        dist08 = (adx > ady ? adx : ady) + (adx + ady);
        if (dx == 0 && dy == 0) {
            route_notice_reason(ROUTE_STOP_NO_WAY); /* opencol: why a route ends (route_notice.h) */
            g_units[u].orders = ORDERS_NONE;
            if (human == 0 && unit_is_ship(u)) {
                stack_ship(u);
                relocate_stacked_units(u, g_units[u].dest_x, g_units[u].dest_y);
            }
            end_unit_turn(u);
            if (show_n)
                bad_defense(LIT("Five"), g_grid_x, g_grid_y, dir_n);
            return move_to_done(u, dir_n);
        }
        best = 9999;
        dir_n = 8;
        roads = road_at(x6, y5);
        river = map_get(x6, y5) & MAP0_RIVER;
        zoc(x6, y5, nation);
        for (cand_dir8 = 0; cand_dir8 < 8; cand_dir8++) {
            nx5 = g_dir_dx[cand_dir8] + x6;
            ny5 = g_dir_dy[cand_dir8] + y5;
            ndx = dx - g_dir_dx[cand_dir8];
            ndy = dy - g_dir_dy[cand_dir8];
            nadx = ndx > 0 ? ndx : (int16_t)(~ndx + 1);
            nady = ndy > 0 ? ndy : (int16_t)(~ndy + 1);
            ndist_m = (nadx > nady ? nadx : nady) + (nadx + nady);
            if (human != 0 && ndist_m > dist08)
                continue;
            if (!on_map(nx5, ny5))
                continue;
            terrain = terrain_at(nx5, ny5);
            owner = is_anything(nx5, ny5);
            if (((owner < 0 || owner == nation)
                 && ((terrain == TERRAIN_OCEAN || terrain == TERRAIN_SEA_LANE) ? 1 : 0) == ship
                 && (ship == 0 || continent_at(nx5, ny5) == 1))
                || (is_colony(nx5, ny5) == nation && nx5 == tx && ny5 == ty)) {
                if (roads != 0 && road_at(nx5, ny5))
                    score = 1;
                else if ((river != 0 && (map_get(nx5, ny5) & MAP0_RIVER) && x6 == nx5) || y5 == ny5)
                    score = 1;
                else
                    score = move_rate(u) > 1 ? g_terrain_rows[terrain].movement * 3 : 3;
                score = (ndist_m << 2) + ((score + nadx) + nady);
                if (score < best) {
                    dir_n = cand_dir8;
                    best = score;
                }
            }
        }
        if ((int16_t)g_units[u].last_dir >= 0 && ((int16_t)g_units[u].last_dir ^ 4) == dir_n) {
            dir_n = -1;
            if (g_units[u].orders == ORDERS_MISSION && (int16_t)g_units[u].mission != AIM_ROAM) {
                for (tries = 0; dir_n < 0 && tries < 8; tries++) {
                    dir_n = rand_range(0, 7);
                    nx5 = g_dir_dx[dir_n] + x6;
                    ny5 = g_dir_dy[dir_n] + y5;
                    owner = is_anything(nx5, ny5);
                    if (!((owner < 0 || owner == nation) && terrain_is_ocean(nx5, ny5) == ship
                          && (ship == 0 || continent_at(nx5, ny5) == 1) && on_map(nx5, ny5)))
                        dir_n = -1;
                }
            }
            if (dir_n < 0) {
                route_notice_reason(ROUTE_STOP_NO_WAY); /* opencol: it would turn back */
                end_unit_turn(u);
            }
        }
        if (show_n)
            bad_defense(LIT("Six"), dir_n, g_units[u].last_dir, 0);
        if (dir_n == 8) {
            route_notice_reason(ROUTE_STOP_BLOCKED); /* opencol: no square beside it to enter */
            end_unit_turn(u);
            dir_n = -1;
            if (show_n)
                bad_defense(LIT("Seven"), 0, 0, 0);
        }
    }
    return move_to_done(u, dir_n);
}
