/* view/draw_units.cpp -- colonies, villages and units on the map.
 *
 * From decomp/src/ovl21_67082. */
#include "port.h"
#include "view/view.h"
#include "colony/colony.h"
#include "map/map.h"
#include "politics/politics.h"
#include "units/units.h"

void DrawVillagesRegion(int16_t x0, int16_t y0, int16_t w, int16_t h)
{
    int16_t i;
    DOS_LOCAL(int16_t, sx, );
    DOS_LOCAL(int16_t, sy, );
    DOS_LOCAL(int16_t, x1, );
    DOS_LOCAL(int16_t, y1, );
    DOS_LOCAL(uint8_t, bit, );

    bit = (uint8_t)((1 << ((uint8_t)g_game.view_nation)) << 4);
    x1 = (x0 + w) - 1;
    y1 = (y0 + h) - 1;
    ConformToView(&x0, &y0, &x1, &y1);
    for (i = 0; g_game.settlement_count > i; i++) {
        sx = g_settlements[i].x;
        sy = g_settlements[i].y;
        if (sx >= x0 && sx <= x1 && sy >= y0 && sy <= y1) {
            if ((site_get(sx, sy) & bit) || g_game.reveal_all != 0)
                TeepeeDraw(i, (sx - g_view_x0 + g_map_scr_x) * g_tile_w,
                           (sy - g_view_y0 + g_map_scr_y) * g_tile_h, g_europe_port, g_map_scale);
        }
    }
}

void DrawVillages(void)
{
    DrawVillagesRegion(g_view_x0, g_view_y0, g_view_cols, g_view_rows);
}

void DrawColoniesRegion(int16_t x0, int16_t y0, int16_t w, int16_t h)
{
    int16_t i;
    DOS_LOCAL(int16_t, cx, );
    DOS_LOCAL(int16_t, cy, );
    int16_t px;
    int16_t py;
    DOS_LOCAL(int16_t, x1, );
    DOS_LOCAL(int16_t, y1, );
    DOS_LOCAL(uint8_t, bit, );

    bit = (uint8_t)((1 << ((uint8_t)g_game.view_nation)) << 4);
    x1 = (x0 + w) - 1;
    y1 = (y0 + h) - 1;
    ConformToView(&x0, &y0, &x1, &y1);
    for (i = 0; g_game.colony_count > i; i++) {
        cx = g_colonies[i].x;
        cy = g_colonies[i].y;
        if (cx >= x0 && cx <= x1 && cy >= y0 && cy <= y1) {
            if (can_see(i, g_game.view_nation) != 0) {
                if ((site_get(cx, cy) & bit) || g_game.reveal_all != 0) {
                    px = (cx - g_view_x0 + g_map_scr_x) * g_tile_w;
                    py = (cy - g_view_y0 + g_map_scr_y) * g_tile_h;
                    FortDraw(i, px, py, g_europe_port, g_map_scale,
                             g_zoom == 0 && g_colony_window_open == 0 ? 1 : 0,
                             g_zoom == 0 && g_colony_window_open == 0 ? 1 : 0);
                }
            }
        }
    }
}

void DrawColonies(void)
{
    DrawColoniesRegion(g_view_x0, g_view_y0, g_view_cols, g_view_rows);
}

int16_t unit_stack_icon(int16_t u, int16_t ships, int16_t both, int16_t *more)
{
    int16_t top;
    int16_t best;
    int16_t r;
    int16_t v;

    r = best = -1;
    if (ships == 0 || both == 0) {
        if (find_colony(g_units[u].x, g_units[u].y) >= 0)
            return r;
    }
    top = top_unit(u);
    *more = next_unit(top) >= 0 ? 1 : 0;
    if (ships == 0)
        u = top;
    else if (both != 0) {
        r = unit_type_of(u).icon;
        return r;
    }
    for (v = top; v >= 0; v = next_unit(v))
        if (g_units[v].type >= UNIT_SHIP_FIRST && g_units[v].type <= UNIT_FRIGATE)
            best = v;
    if (ships != 0) {
        if (g_units[u].type >= UNIT_SHIP_FIRST && g_units[u].type <= UNIT_FRIGATE)
            return r;
        if (best < 0)
            return r;
    }
    /* Two if/else copies of the lookup, as Windows has them: MSC merges their common tail
     * from `mov bl,[bx+type]` on, and the `both` arm above merges into the u copy whole. */
    if (best >= 0)
        r = unit_type_of(best).icon;
    else
        r = unit_type_of(u).icon;
    return r;
}

void GenerateUnitStack(int16_t u, int16_t active, int16_t blink)
{
    CanvasLayer layer(TAG_MAP); /* opencol: the map's own pixels (canvas.h) */
    int16_t px;
    int16_t py;
    int16_t flags;

    if (active != 0 && blink == 0)
        return;
    if (active == 0 || blink == 0) {
        if (find_colony(g_units[u].x, g_units[u].y) >= 0)
            return;
    }
    flags = (active != 0) ? 128 : 192;
    px = (g_units[u].x - g_view_x0 + g_map_scr_x) * g_tile_w;
    py = (g_units[u].y - g_view_y0 + g_map_scr_y) * g_tile_h + 8;
    if (unit_nation(u) != ((uint8_t)g_game.view_nation))
        flags |= 0x20;
    piece_draw(u, flags, px, py, g_tile_w, g_map_scale);
}

void GenerateActiveUnit(int16_t flag)
{
    if (g_unit_blinking != 0) {
        GenerateUnitStack(g_game.selected_unit, 1, 0);
        if (flag != 0)
            GenerateUnitStack(g_game.selected_unit, 1, 1);
    } else {
        GenerateUnitStack(g_game.selected_unit, 0, 0);
    }
}

void GenerateUnit(int16_t u)
{
    if (g_game.view_mode == VIEWMODE_UNIT && g_autoplay == 0 && g_debug_mode == 0
        && unit_nation(g_game.selected_unit) < 4 && nation_is_human(unit_nation(g_game.selected_unit))
        && unit_is_active(g_game.selected_unit) != 0 && g_units[u].x == g_units[g_game.selected_unit].x
        && g_units[u].y == g_units[g_game.selected_unit].y)
        GenerateActiveUnit(1);
    else
        GenerateUnitStack(u, 0, 0);
}

void GenerateUnitsRegion(int16_t x0, int16_t y0, int16_t w, int16_t h)
{
    int16_t i;
    DOS_LOCAL(int16_t, ux, );
    DOS_LOCAL(int16_t, uy, );
    DOS_LOCAL(int16_t, y0c, );
    DOS_LOCAL(int16_t, x0c, );
    DOS_LOCAL(int16_t, x1, );
    DOS_LOCAL(int16_t, y1, );
    int16_t vis;
    DOS_LOCAL(uint8_t, bit, );

    x0c = x0;
    x1 = (x0 + w) - 1;
    y0c = y0;
    y1 = (y0 + h) - 1;
    ConformToView(&x0c, &y0c, &x1, &y1);
    bit = (uint8_t)((1 << ((uint8_t)g_game.view_nation)) << 4);
    for (i = 0; g_game.unit_count > i; i++) {
        if (g_units[i].link < 0) {
            ux = g_units[i].x;
            uy = g_units[i].y;
            if (ux >= x0c && ux <= x1 && uy >= y0c && uy <= y1) {
                if (unit_nation(i) == ((uint8_t)g_game.view_nation))
                    vis = site_get(ux, uy) & bit;
                else
                    vis = g_units[i].flags & UNIT_SEEN_BY(((uint8_t)g_game.view_nation));
                if (vis != 0 || g_game.reveal_all != 0)
                    GenerateUnit(i);
            }
        }
    }
}

void GenerateUnits(void)
{
    GenerateUnitsRegion(g_view_x0, g_view_y0, g_view_cols, g_view_rows);
}
