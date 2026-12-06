/* view/draw_map.cpp -- drawing the map.
 *
 * From decomp/src/ovl21_67644. */
#include "port.h"
#include "view/view.h"
#include "gfx/gfx.h"
#include "ui/ui.h"

void DrawMapRegion(int16_t x, int16_t y, int16_t w, int16_t h, int16_t flag)
{
    DRAW_SURVEY("DrawMapRegion");
    /* opencol: the view as GenerateTerrainMapRegion is about to compute it (from the map's centre),
     * before the region is clipped to it. A centre moved since the view was last computed (a unit
     * stepping at the view's edge) left the region clipped to the old view: a row above the new
     * one was blitted at a negative row, its offset wrapping in the segment as in 1994, and the
     * rows ran past the screen's 64000 bytes over the next DOS memory block ("the memory chain is
     * broken"). The view is the same either way; only the clip is right */
    ComputeViewParameters();
    ConformToViewSize(&x, &y, &w, &h);
    GenerateTerrainMapRegion(x, y, w, h, g_game.reveal_all != 0 ? -1 : g_game.view_nation);
    DrawVillages();
    DrawColonies();
    UpdateTerrainRegion(x, y, w, h);
    GenerateUnitsRegion(x, y, w, h);
    mini_update_region(x, y, w, h, flag, g_game.reveal_all != 0 ? -1 : g_game.view_nation, 0);
    if (flag != 0)
        ShowMapRegion(x, y, w, h);
}

void DrawMap(int16_t flag)
{
    DRAW_SURVEY("DrawMap");
    DOS_LOCAL(char, buf, [80]);

    frame_rect(-1, 7, g_view_pw, g_screen_port, g_view_ph + 8, 0);
    map_draw_view(g_game.reveal_all != 0 ? -1 : g_game.view_nation);
    DrawVillages();
    DrawColonies();
    UpdateTerrain();
    GenerateUnits();
    if (g_zoom == 3) {
        CanvasLayer layer(TAG_UI); /* opencol: a caption over the map, not of it (canvas.h) */
        buf[0] = 0;
        strcpy(buf, g_nation_text[g_game.view_nation].country);
        draw_centered(buf, 0, g_view_pw, (((int16_t)((g_map_scr_y * g_tile_h) + g_font->height)) >> 1) + 8,
                      15);
    }
    mini_redraw(flag, g_game.reveal_all != 0 ? -1 : g_game.view_nation);
    if (flag != 0)
        ShowMap();
}

void redraw_active_unit_tile(int16_t flag)
{
    DOS_LOCAL(int16_t, x, );
    DOS_LOCAL(int16_t, y, );
    DOS_LOCAL(int16_t, w, );
    DOS_LOCAL(int16_t, h, );

    x = g_units[g_game.selected_unit].x;
    y = g_units[g_game.selected_unit].y;
    w = h = 1;
    ConformToViewSize(&x, &y, &w, &h);
    UpdateTerrainRegion(x, y, w, h);
    GenerateActiveUnit(flag);
    ShowMapRegion(x, y, w, h);
}

void save_map_view(void)
{
    MapView *v;

    v = &g_nation_views[g_game.turn_nation];
    v->x = g_map_center_x;
    v->y = g_map_center_y;
    v->zoom = g_zoom;
}

void restore_map_view(void)
{
    MapView *v;

    v = &g_nation_views[g_game.turn_nation];
    g_map_center_x = v->x;
    g_map_center_y = v->y;
    g_zoom = v->zoom;
}
