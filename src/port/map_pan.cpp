/* map_pan.cpp -- opencol's map scrolling, which the original did not have (docs/settings-plan.md,
 * INPUT): the map scrolls while the pointer rests at the window's edge, and follows the middle button
 * held and dragged ("grab the map"); the wheel zooms it.
 *
 * Both move the map as the original does when the minimap is clicked: set_center, on a square the
 * view can still move to, so each step shows one more row or column. The centre is game data (the
 * saves hold it; in view mode set_center moves the cursor too), and every centre a step sets is one
 * a click on the minimap could set. Only opencol offers it (settings_offered); the tests' program
 * never calls settings_enable, so in its runs this returns at once.
 *
 * The wheel chooses the VIEW menu's Zoom In (a notch away from the player) or Zoom Out, as the
 * item's hotkey would (menu_hotkey): the menu's chosen command, which human_input's loop runs next
 * (menu_command) and menu_poll clears; an item the menu has switched off is not chosen. */
#define MSC_IMPL /* the native C library, not the game's */
#include "port.h"
#include "sidebar_units.h"
#include "view/view.h"
#include "world_view.h"

enum : uint64_t {
    EDGE_WAIT_US = 300000,  /* resting at the edge this long before the first step */
    EDGE_STEP_US = 90000,   /* then a square this often (at speed 5 of 10) */
    WHEEL_REST_US = 200000, /* after a zoom, the wheel's turns are let go this long */
};

static uint64_t s_wheel_rest;

/* the menu item id chosen, as its hotkey would choose it: true if the menu has it switched on */
static bool choose(int16_t id)
{
    Menu *m = (Menu *)(g_menu);
    for (MenuSub *s = m->subs; s != 0; s = s->next) {
        if (s->flags & 1)
            continue;
        for (MenuItem *it = s->items; it != 0; it = it->next)
            if (it->id == id) {
                if (it->flags & 3)
                    return false;
                m->chosen = id;
                return true;
            }
    }
    return false;
}

static int s_edge_dx, s_edge_dy;
static uint64_t s_edge_next;
static bool s_grab;
static int s_grab_x, s_grab_y; /* where the middle button took the map, in the screen's pixels */

/* the view moved by dx, dy squares (as far as it can): the centre that shows it, set as a minimap
 * click sets it; how far it moved in each, or 0 */
static void step(int *dx, int *dy)
{
    int16_t cx = g_map_center_x, cy = g_map_center_y;
    int half_c = g_view_cols >> 1, half_r = g_view_rows >> 1;
    int x0 = g_view_x0 + *dx, y0 = g_view_y0 + *dy;
    int x_max = g_map_size.w - g_view_cols - 1, y_max = g_map_size.h - g_view_rows - 1;
    x0 = x0 < 1 ? 1 : x0 > x_max ? x_max : x0; /* (ComputeViewParameters' bounds) */
    y0 = y0 < 1 ? 1 : y0 > y_max ? y_max : y0;
    *dx = g_map_size.w - 2 < g_view_cols ? 0 : x0 - g_view_x0; /* (a map narrower than the view) */
    *dy = g_map_size.h - 2 < g_view_rows ? 0 : y0 - g_view_y0;
    if (*dx)
        cx = (int16_t)(x0 + half_c);
    if (*dy)
        cy = (int16_t)(y0 + half_r);
    if (*dx || *dy)
        set_center(cx, cy, 1);
}

void map_pan_point(void)
{
    if (!settings_offered() || !backend_realtime() || g_redraw_mode)
        return;
    uint64_t now = backend_now_us();

    /* the wheel over the sidebar's units: their list scrolls (sidebar_units.cpp) */
    if (sidebar_units_point())
        return;

    /* the world view: the window's camera pans and zooms (world_view.h) */
    if (world_view_live())
        return;

    /* the wheel: a zoom, then a moment's rest */
    int notch = backend_wheel();
    if (notch && now >= s_wheel_rest && settings_wheel_zoom() && !g_mouse_buttons
        && choose(notch > 0 ? CMD_ZOOM_IN : CMD_ZOOM_OUT)) {
        s_wheel_rest = now + WHEEL_REST_US;
        return;
    }

    /* the middle button: the map follows the pointer, a square for each square it moves */
    if (backend_middle_button() && settings_middle_drag() && !g_mouse_buttons) {
        if (!s_grab) {
            s_grab = true;
            s_grab_x = g_mouse_x;
            s_grab_y = g_mouse_y;
        }
        int dx = (s_grab_x - g_mouse_x) / g_tile_w, dy = (s_grab_y - g_mouse_y) / g_tile_h;
        if (dx || dy) {
            int mx = dx, my = dy;
            step(&mx, &my);
            s_grab_x -= dx * g_tile_w; /* (a step the map could not take is not owed later) */
            s_grab_y -= dy * g_tile_h;
        }
        s_edge_dx = s_edge_dy = 0;
        return;
    }
    s_grab = false;

    /* the edge: after a moment there, a square at a time, while the pointer stays */
    int dx = 0, dy = 0;
    if (!settings_edge_scroll() || g_mouse_buttons || !backend_pointer_edge(&dx, &dy)) {
        s_edge_dx = s_edge_dy = 0;
        return;
    }
    if (dx != s_edge_dx || dy != s_edge_dy) {
        s_edge_dx = dx;
        s_edge_dy = dy;
        s_edge_next = now + EDGE_WAIT_US;
        return;
    }
    if (now < s_edge_next)
        return;
    s_edge_next = now + EDGE_STEP_US * 5 / settings_edge_scroll_speed();
    step(&dx, &dy);
}
