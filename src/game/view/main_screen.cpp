/* view/main_screen.cpp -- the main screen: the cursor, centring the map, the minimap.
 *
 * From decomp/src/root_02d6, decomp/src/root_0984. */
#include "port.h"
#include "view/view.h"
#include "gfx/gfx.h"
#include "map/map.h"
#include "ui/ui.h"
#include "units/units.h"

void refresh_map(int16_t n)
{
    mouse_hide();
    if (port_is_canvas(g_screen_port)) /* the wide view's screen (canvas.h) */
        canvas_to_front(g_screen_port, 0, 0, 0, 0, g_screen_port.w, g_screen_port.h);
    else
        timed_copy(g_screen_port.bits, (void *)mem_far(0xa0000000), n);
    if (g_mouse_on)
        mouse_show();
}

void minimap_cell(int16_t x, int16_t y, int16_t color)
{
    int16_t px;
    int16_t py;

    px = x << 2;
    py = y << 2;
    fill_rect(px, py, 4, g_minimap_port, 4, (char)color);
}

void minimap_pixel(int16_t x, int16_t y, int16_t color)
{
    fill_rect(x, y, 1, g_minimap_port, 1, (char)color);
}

void bottom_box_column(int16_t i, int16_t color)
{
    fill_rect(i + LAYOUT_R(315), LAYOUT_B(197), 1, g_screen_port, 3, (char)color);
    screen_update(LAYOUT_R(315), LAYOUT_B(197), LAYOUT_R(315), LAYOUT_B(197), 5, 3);
}

void bottom_box(int16_t color)
{
    fill_rect(LAYOUT_R(315), LAYOUT_B(197), 5, g_screen_port, 3, (char)color);
    screen_update(LAYOUT_R(315), LAYOUT_B(197), LAYOUT_R(315), LAYOUT_B(197), 5, 3);
}

void set_cursor_pos(int16_t x, int16_t y)
{
    if (on_map(x, y) != 0) {
        g_cursor_x = x;
        g_cursor_y = y;
    }
}

void cursor_toggle(void)
{
    DRAW_SURVEY("cursor_toggle");
    int16_t px;
    int16_t dy_m;
    int16_t py;
    int16_t dx_p;
    int16_t w5;
    int16_t ql;

    g_cursor_visible = !g_cursor_visible;
    if (g_game.view_mode == VIEWMODE_UNIT)
        set_cursor_pos(g_units[g_game.selected_unit].x, g_units[g_game.selected_unit].y);
    if (g_game.end_of_turn_pending)
        status_title(1);
    if (on_map(g_cursor_x, g_cursor_y))
        mini_update_region(g_cursor_x, g_cursor_y, 1, 1, 1, g_game.reveal_all ? -1 : g_game.view_nation,
                           g_cursor_visible);
    if (g_view_x0 <= (*(int16_t *)&g_cursor_x) && (int16_t)(g_view_cols + g_view_x0) > g_cursor_x
        && g_view_y0 <= (*(int16_t *)&g_cursor_y) && (int16_t)(g_view_y0 + g_view_rows) > g_cursor_y) {
        CanvasLayer layer(TAG_MAP); /* opencol: the map's own pixels (canvas.h) */
        dx_p = g_cursor_x - g_view_x0;
        dy_m = g_cursor_y - g_view_y0;
        px = (dx_p + g_map_scr_x) * g_tile_w;
        py = (dy_m + g_map_scr_y) * g_tile_h;
        port_blit_xy(px, py, px, g_europe_port, g_screen_port, py + 8, g_tile_w, g_tile_h);
        if (g_game.view_mode == VIEWMODE_UNIT)
            GenerateActiveUnit(!g_cursor_visible);
        else
            GenerateUnitsRegion(g_cursor_x, g_cursor_y, 1, 1);
        if (g_game.view_mode != VIEWMODE_UNIT && g_cursor_visible) {
            w5 = px;
            ql = py;
            draw_icon(g_zoom + 19, (IconSheet__v2 *)(g_icons__far_void), &g_screen_port, w5, ql + 8);
        }
        screen_update(px, py + 8, px, py + 8, g_tile_w, g_tile_h);
    }
}

void set_center(int16_t x, int16_t y, int16_t flag)
{
    if (on_map(x, y) != 0) {
        if (g_game.view_mode == VIEWMODE_VIEW) {
            if (flag != 0 && g_cursor_visible != 0)
                cursor_toggle();
            set_cursor_pos(x, y);
            if (flag != 0) {
                g_cursor_visible = 0;
                cursor_toggle();
            }
        }
        g_map_center_x = x;
        g_map_center_y = y;
        DrawMap(1);
    }
}

int16_t possibly_center(int16_t x1, int16_t y1, int16_t x2, int16_t y2, int16_t flag)
{
    int16_t vx0, vy0, vx1, vy1;
    int16_t r;
    int16_t xmin;
    int16_t ymin;
    int16_t xmax;
    int16_t ymax;

    r = 0;
    xmin = min(x2, x1);
    xmax = max(x2, x1);
    ymin = min(y2, y1);
    ymax = max(y2, y1);
    classic_view(&vx0, &vy0, &vx1, &vy1); /* the wide view recentres where the original did (canvas.h) */
    if ((int16_t)(vx0 + 2) > xmin && vx0 > 1)
        r = 1;
    if ((int16_t)(vy0 + 2) > ymin && vy0 > 1)
        r = 1;
    if ((int16_t)(vx1 - 2) < xmax && (int16_t)(g_map_size.w - 2) > vx1)
        r = 1;
    if ((int16_t)(vy1 - 2) < ymax && (int16_t)(g_map_size.h - 2) > vy1)
        r = 1;
    if (r)
        set_center(x1, y1, flag);
    return r;
}

int16_t force_map(int16_t x, int16_t y)
{
    return possibly_center(x, y, x, y, 0);
}

void move_cursor(int16_t dir)
{
    int16_t ok;
    int16_t cx;
    int16_t cy;
    int16_t nx7;
    int16_t ny7;

    ok = 1;
    cx = g_cursor_x;
    cy = g_cursor_y;
    nx7 = g_dir_dx[dir] + g_cursor_x;
    ny7 = cy + g_dir_dy[dir];
    if (!on_map(nx7, ny7))
        ok = 0;
    if (ok) {
        possibly_center(cx, cy, cx, cy, 1);
        set_cursor_pos(nx7, ny7);
        cursor_toggle();
    }
}

void viceroy_activate_message(int16_t kind, int32_t ms)
{
    ActivateMessage(kind, ms);
    DrawAnyMessage(1, 0L);
}

void viceroy_message(int16_t idx)
{
    AddToMessage(g_misc_words[idx]);
}

void viceroy_do_message(int16_t idx, int16_t kind)
{
    CancelMessage(1);
    viceroy_message(idx);
    viceroy_activate_message(kind, 120L);
}

void menu_bar_redraw(int16_t update)
{
    if (g_msg_active)
        DrawAnyMessage(0, 0L);
    else {
        frame_rect(-1, -1, SCREEN_W, g_screen_port, 7, 0);
        menu_draw_bar((Menu *)g_menu, 0, 0);
    }
    if (update)
        screen_update(0, 0, 0, 0, SCREEN_W, 7);
}

void main_screen_redraw(void)
{
    DRAW_SURVEY("main_screen_redraw");
    screen_mode_map(); /* the wide view: the map on its canvas (canvas.h) */
    set_message_area(0, 0, SCREEN_W, 7);
    menu_bar_redraw(0);
    DrawMap(0);
    status_redraw(0, 0);
    screen_update(0, 0, 0, 0, SCREEN_W, SCREEN_H);
}

/* the map screen as main_screen_redraw draws it, changing nothing (draw_check.h): a redraw the
 * game did not ask for, the wide view's */
void main_screen_draw(void)
{
    PURE_DRAW("main_screen_draw");
    main_screen_redraw();
}

void tell_unit_to_europe(int16_t u)
{
    CancelMessage(1);
    AddToMessage(g_nation_adjective[unit_nation(u)]);
    AddToMessage(unit_type_of(u).name);
    viceroy_message(5);
    AddToMessage(g_nation_name_word[g_game.turn_nation]);
    viceroy_activate_message(1, 120L);
    menu_bar_redraw(1);
}

void tell_unit_in_europe(int16_t u)
{
    CancelMessage(1);
    AddToMessage(g_nation_adjective[unit_nation(u)]);
    AddToMessage(unit_type_of(u).name);
    viceroy_message(7);
    AddToMessage(g_nation_name_word[g_game.turn_nation]);
    viceroy_activate_message(1, 120L);
    menu_bar_redraw(1);
}

void tell_unit_from_europe(int16_t u)
{
    CancelMessage(1);
    AddToMessage(g_nation_adjective[unit_nation(u)]);
    AddToMessage(unit_type_of(u).name);
    viceroy_message(6);
    AddToMessage(g_nation_name_word[g_game.turn_nation]);
    viceroy_activate_message(1, 120L);
    menu_bar_redraw(1);
}
