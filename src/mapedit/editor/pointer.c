/* pointer.c -- opencol: the mouse past the 1994 editor's two buttons (pointer.h). The game's map
 * scrolling (src/port/map_pan.cpp) on the editor's view: the same timings, the same steps. */
#include <string.h>

#include "msc.h"
#pragma pack(2) /* records packed on 2-byte boundaries, as the editor's other modules */
#include "edit.h"
#include "editstate.h"
#include "font.h"
#include "host.h"
#include "infopanel.h"
#include "input.h"
#include "map.h"
#include "mapedit.h"
#include "mapview.h"
#include "mouse.h"
#include "options.h"
#include "pointer.h"

enum {
    EDGE_WAIT_MS = 300, /* resting at the edge this long before the first step */
    EDGE_STEP_MS = 90,  /* then a square this often */
    WHEEL_REST_MS = 200 /* after a zoom, the wheel's turns are let go this long */
};

static u32 wheel_rest;
static i16 edge_dx, edge_dy;
static u32 edge_next;
static i16 grab, grab_x, grab_y, grab_moved;

/* the square under the screen's (x, y) when it is on the map view: 1, else 0 */
static i16 square_at(i16 x, i16 y, i16 *sx, i16 *sy)
{
    i16 tile = 0x10 >> map_scale;

    if (x < 0 || y < 8 || x >= map_pixel_size_x || y >= map_pixel_size_y + 8)
        return 0;
    *sx = x / tile - map_tile_inset_x + map_corner_x;
    *sy = (y - 8) / tile - map_tile_inset_y + map_corner_y;
    return on_map(*sx, *sy) != 0;
}

/* the view moved by dx, dy squares, as far as it can: the centre that shows it, set as a minimap
 * click sets it (map_pan.cpp's step); 1 when it moved */
static i16 step(i16 dx, i16 dy)
{
    i16 cols = map_view_size_x, rows = map_view_size_y;
    i16 x0 = map_corner_x + dx, y0 = map_corner_y + dy;
    i16 x_max = map_file.w - cols - 1, y_max = map_file.h - rows - 1;
    i16 cx = map_center_x, cy = map_center_y;

    x0 = x0 > x_max ? x_max : x0; /* (ComputeViewParameters' bounds) */
    y0 = y0 > y_max ? y_max : y0;
    x0 = x0 < 1 ? 1 : x0;
    y0 = y0 < 1 ? 1 : y0;
    dx = map_file.w - 2 < cols ? 0 : (i16)(x0 - map_corner_x); /* (a map narrower than the view) */
    dy = map_file.h - 2 < rows ? 0 : (i16)(y0 - map_corner_y);
    if (dx)
        cx = (i16)(x0 + (cols >> 1));
    if (dy)
        cy = (i16)(y0 + (rows >> 1));
    if (!dx && !dy)
        return 0;
    set_center(cx, cy, 1);
    return 1;
}

void pointer_zoom(i16 n, i16 x, i16 y)
{
    i16 level = (i16)(map_scale - n), sx, sy, tile, cx, cy;

    level = level < 0 ? 0 : level > 3 ? 3 : level;
    if (level == map_scale)
        return;
    if (!square_at(x, y, &sx, &sy)) {
        set_zoom_level(level);
        return;
    }
    map_scale = level; /* the square under the pointer stays under it, as near as the view lets it */
    compute_view_parameters();
    tile = 0x10 >> map_scale;
    cx = (i16)(sx - (x / tile - map_tile_inset_x) + (map_view_size_x >> 1));
    cy = (i16)(sy - ((y - 8) / tile - map_tile_inset_y) + (map_view_size_y >> 1));
    cx = minimax(cx, 1, map_file.w - 2);
    cy = minimax(cy, 1, map_file.h - 2);
    set_center(cx, cy, 1);
    if (cursor_on)
        cursor_update();
    cursor_x = sx; /* the cursor on the square pointed at */
    cursor_y = sy;
    cursor_update();
    info_window_draw();
}

i16 pointer_point(void)
{
    u32 now = host_ms();
    i16 n, dx, dy, sx, sy;
    int edx, edy;

    if (mouse_status) { /* (a stroke of the editor's own buttons) */
        edge_dx = edge_dy = 0;
        return 0;
    }
    n = (i16)host_wheel();
    if (n && editor_options.wheel_zoom && now >= wheel_rest) {
        wheel_rest = now + WHEEL_REST_MS;
        pointer_zoom(n, mouse_x, mouse_y);
        return 1;
    }
    if (editor_options.middle_drag && host_middle()) {
        if (!grab) {
            grab = 1;
            grab_moved = 0;
            grab_x = mouse_x;
            grab_y = mouse_y;
        }
        dx = (i16)((grab_x - mouse_x) / (0x10 >> map_scale));
        dy = (i16)((grab_y - mouse_y) / (0x10 >> map_scale));
        edge_dx = edge_dy = 0;
        if (dx || dy) {
            grab_moved = 1;
            grab_x -= dx * (0x10 >> map_scale); /* (a step the view could not take is not owed later) */
            grab_y -= dy * (0x10 >> map_scale);
            return step(dx, dy);
        }
        return 0;
    }
    if (grab) { /* the middle button let go: a click without a drag centres the view there */
        grab = 0;
        if (!grab_moved && square_at(mouse_x, mouse_y, &sx, &sy)) {
            set_center(sx, sy, 1);
            return 1;
        }
    }
    if (!editor_options.edge_scroll || !host_pointer_edge(&edx, &edy)) {
        edge_dx = edge_dy = 0;
        return 0;
    }
    if (edx != edge_dx || edy != edge_dy) {
        edge_dx = (i16)edx;
        edge_dy = (i16)edy;
        edge_next = now + EDGE_WAIT_MS;
        return 0;
    }
    if (now < edge_next)
        return 0;
    edge_next = now + EDGE_STEP_MS;
    return step(edge_dx, edge_dy);
}

i16 pointer_paints(void)
{
    return editor_options.click_paint != 0;
}

void pointer_toggle_paint(void)
{
    editor_options.click_paint = !editor_options.click_paint;
    info_window_draw();
}

const char *pointer_words(const char *s)
{
    return editor_options.click_paint && strncmp(s, "Shift-", 6) == 0 ? s + 6 : s;
}
