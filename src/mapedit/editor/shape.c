/* shape.c -- opencol: a map's size, chosen for a new map and changed for the map being edited
 * (shape.h). */
#include <stdlib.h>
#include <string.h>

#include "msc.h"
#pragma pack(2) /* records packed on 2-byte boundaries, as the editor's other modules */
#include "editstate.h"
#include "font.h"
#include "layers.h"
#include "map.h"
#include "mapview.h"
#include "popup.h"
#include "shape.h"
#include "../../port/i18n.h"

/* the game's generator at these sizes: tests/editor (a world made, played on) */
const i16 shape_preset[SHAPE_PRESETS][2] = {{58, 72}, {80, 100}, {120, 150}, {160, 200}, {228, 228}};

i16 shape_valid(i16 w, i16 h)
{
    return w >= MAP_SIDE_MIN && h >= MAP_SIDE_MIN && w <= MAP_SIDE_ROOM && h <= MAP_SIDE_ROOM
           && (i32)w * h <= MAP_CELLS_ROOM;
}

static void say_range(void)
{
    static char line[80];
    static char *text[] = {line, "", 0};

    trf(line, sizeof line, "editor.size.range", MAP_SIDE_MIN, MAP_SIDE_ROOM);
    popup_lines(190, text, 0, 0);
}

/* one side asked with MAPEDIT.TXT's section key, *v offered: 0 with the number in *v, 1 cancelled */
static i16 ask_side(char *key, i16 *v)
{
    char dflt[8];

    msc_sprintf(dflt, "%d", *v);
    if (popup_ask("MAPEDIT", key, dflt, 3) != 0)
        return 1;
    *v = (i16)msc_atoi(popup_text_buffer);
    return 0;
}

i16 shape_ask_size(i16 *w, i16 *h)
{
    i16 nw = *w, nh = *h;

    for (;;) {
        if (ask_side("XS", &nw) || ask_side("YS", &nh))
            return 1;
        if (shape_valid(nw, nh))
            break;
        say_range();
    }
    *w = nw;
    *h = nh;
    return 0;
}

/* each of the old planes' rows that lands in the new map, copied into it */
static void move_plane(u8 *to, const u8 *from, i16 ow, i16 oh, i16 dx, i16 dy)
{
    i16 y, x0, x1, w = map_file.w, h = map_file.h;

    x0 = dx < 0 ? (i16)-dx : 0;          /* the old columns that land: x0 .. x1 - 1 */
    x1 = ow + dx > w ? (i16)(w - dx) : ow;
    if (x1 <= x0)
        return;
    for (y = 0; y < oh; y++)
        if (y + dy >= 0 && y + dy < h)
            memcpy(to + (i32)(y + dy) * w + x0 + dx, from + (i32)y * ow + x0, (size_t)(x1 - x0));
}

i16 shape_resize(i16 w, i16 h, i16 dx, i16 dy)
{
    i16 ow = map_file.w, oh = map_file.h;
    u32 n = (u32)ow * oh;
    u8 *old;

    if (!shape_valid(w, h))
        return 1;
    old = malloc(3 * (size_t)n);
    if (old == 0)
        return 1;
    memcpy(old, map, n);
    memcpy(old + n, feature, n);
    memcpy(old + 2 * n, continent, n);
    map_file.w = w;
    map_file.h = h;
    map_size = (i32)w * h;
    memset(map, 0x19, (size_t)map_size); /* ocean, as a new map's */
    memset(feature, 0, (size_t)map_size);
    memset(continent, 0, (size_t)map_size);
    memset(site, 0, (size_t)map_size);
    move_plane(map, old, ow, oh, dx, dy);
    move_plane(feature, old + n, ow, oh, dx, dy);
    move_plane(continent, old + 2 * n, ow, oh, dx, dy);
    set_plane_ports();
    mxl_resize(ow, oh, dx, dy);
    free(old);
    map_changes = 1;
    return 0;
}

void shape_changed(void)
{
    if (cursor_x >= map_file.w || cursor_y >= map_file.h) {
        cursor_x = map_file.w >> 1;
        cursor_y = map_file.h >> 1;
    }
    map_center_x = cursor_x;
    map_center_y = cursor_y;
    new_mini();
    main_screen_refresh();
}

/* where the old map's top left lands along one side: kept at the start (0), centred (1), kept
 * at the end (2) */
static i16 offset(i16 anchor, i16 old_side, i16 new_side)
{
    return anchor == 0 ? 0 : anchor == 1 ? (i16)((new_side - old_side) / 2) : (i16)(new_side - old_side);
}

/* a side typed in the port's own prompt: 0 with it in *v, 1 cancelled */
static i16 ask_number(const char *key, i16 *v)
{
    static char line[80];
    static char *text[] = {line, "", 0};
    char dflt[8];

    trf(line, sizeof line, "editor.size.range", MAP_SIDE_MIN, MAP_SIDE_ROOM);
    msc_sprintf(dflt, "%d", *v);
    if (popup_ask_lines(190, text, (char *)tr(key), dflt, 3) != 0)
        return 1;
    *v = (i16)msc_atoi(popup_text_buffer);
    return 0;
}

void shape_resize_command(void)
{
    static i16 across = 1, down = 1;
    static char title[64], now[80], note[120];
    static char *text[] = {title, now, note, "", 0};
    static char items[4][64];
    static char *list[] = {items[0], items[1], items[2], items[3], "", 0, 0, 0};
    static const char *edge[2][3] = {{"editor.resize.west", "editor.resize.centred", "editor.resize.east"},
                                     {"editor.resize.top", "editor.resize.centred", "editor.resize.bottom"}};
    i16 w = map_file.w, h = map_file.h, sel = 6, r, dx, dy;

    list[5] = (char *)tr("editor.resize.go");
    list[6] = (char *)tr("editor.cancel");
    msc_sprintf(title, "^^{%s}", tr("editor.resize.title"));
    trf(now, sizeof now, "editor.resize.now", map_file.w, map_file.h);
    msc_sprintf(note, "^%s", tr("editor.resize.note"));
    for (;;) {
        msc_sprintf(items[0], "%s:|%d", tr("editor.resize.width"), w);
        msc_sprintf(items[1], "%s:|%d", tr("editor.resize.height"), h);
        msc_sprintf(items[2], "%s:|%s", tr("editor.resize.across"), tr(edge[0][across]));
        msc_sprintf(items[3], "%s:|%s", tr("editor.resize.down"), tr(edge[1][down]));
        sel = popup_lines(230, text, list, sel);
        if (sel == 1 || sel == 2) {
            i16 v = sel == 1 ? w : h;
            if (ask_number(sel == 1 ? "editor.size.width" : "editor.size.height", &v) == 0) {
                if (shape_valid(sel == 1 ? v : w, sel == 1 ? h : v))
                    *(sel == 1 ? &w : &h) = v;
                else
                    say_range();
            }
        } else if (sel == 3)
            across = (i16)((across + 1) % 3);
        else if (sel == 4)
            down = (i16)((down + 1) % 3);
        else if (sel == 6)
            break;
        else
            return;
    }
    if (w == map_file.w && h == map_file.h)
        return;
    make_undo();
    dx = offset(across, map_file.w, w);
    dy = offset(down, map_file.h, h);
    r = shape_resize(w, h, dx, dy);
    if (r == 0) {
        cursor_x += dx; /* on the square it was on, if that is still on the map */
        cursor_y += dy;
        if (cursor_x < 0 || cursor_y < 0)
            cursor_x = map_file.w; /* (shape_changed centres it) */
        shape_changed();
    }
}
