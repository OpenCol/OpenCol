/* layers.c -- opencol: what a map places beyond its terrain, and the Place menu (layers.h).
 *
 * Resources and rumours are a byte a square (0 or 1), as the .MPX's RSRC and RUMR hold them; a
 * resource is the square's terrain's bonus (the game's, map_api_resource_kind). The game draws a
 * map's own instead of the ones its seed would place (src/port/map_layers.h); the map view is the
 * game's renderer, lent the layers shown (mxl_plane_shown). From a Seed asks the game where its
 * seed places them (map_api_seeded).
 * Villages are drawn as the game draws them (view/pieces.cpp, VillageDraw: the icon for the
 * tribe's level, the dots in its colour), the tribes' names, levels and colours from NAMES.TXT;
 * a start square as the nation's caravel with its letter in the nation's colour. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "msc.h"
#pragma pack(2) /* records packed on 2-byte boundaries, as the editor's other modules */
#include "assets.h"
#include "buffer.h"
#include "editstate.h"
#include "font.h"
#include "infopanel.h"
#include "layers.h"
#include "map.h"
#include "mapview.h"
#include "popup.h"
#include "screen.h"
#include "sprite.h"
#include "terrain.h"
#include "text.h"
#include "theme.h"
#include "timer.h"
#include "../../port/mpx.h"
#include "../../port/map_api.h" /* opencol: the game's placement rules */
#include "../../port/i18n.h"
#include "pointer.h"
#include "scenario.h"

enum { CELLS = MAP_CELLS_ROOM, VILLAGES_MAX = 255 };

i16 mxl_layer = MXL_TERRAIN;
i16 mxl_show_all = 1; /* every layer's marks at first (Daniel, 2026-10-19); View > Show All Layers turns them off */
i16 mxl_tribe = 0;
i16 mxl_nation = 0;
char mxl_refusal[64];

static u8 plane[2][CELLS]; /* resources, rumours */
static i16 has_plane[2];
static i16 seed_used;      /* the seed From a Seed last filled them from, for the panel; 0 none */
static i16 start[4][2];
static i16 has_starts;
typedef struct {
    u8 tribe, capital;
    i16 x, y;
} Village;
static Village village[VILLAGES_MAX];
static i16 villages;
static i16 has_villages;    /* the map's villages: exact (VILL 2), or the .MPP's until edited */
static i16 villages_exact;  /* placed exactly: saved as VILL 2, not as the .MPP's text */
static char *mpp_text;      /* the .MPP's text the map came with, kept while not edited */
static u32 mpp_len;

/* the tribes, as NAMES.TXT's TRIBES lists them: name, adjective, level, banner colour */
static char tribe_name[8][24], tribe_adj[8][24];
static u8 tribe_level[8], tribe_colour[8] = {97, 149, 54, 87, 67, 111, 118, 71};
static i16 tribes_read;
/* the European nations, as NAMES.TXT's COUNTRY lists them; their colours are the game's
 * (map_api_nation_colour) */
static char nation_name[4][24];
static const char nation_letter[4] = {'E', 'F', 'S', 'D'};
static const char *layer_key[MXL_LAYERS] = {"editor.layer.terrain", "editor.layer.resources", "editor.layer.rumours",
                                            "editor.layer.villages", "editor.layer.starts", "editor.layer.roads",
                                            "editor.layer.units"};

static const char *layer_name(i16 layer)
{
    return tr(layer_key[layer]);
}

/* the square refuses: why, for the panel */
static i16 refuse(const char *key)
{
    snprintf(mxl_refusal, sizeof mxl_refusal, "%s", tr(key));
    return -1;
}

static void trim(char *s)
{
    char *p = s;
    size_t n;
    while (*p == ' ' || *p == '\t')
        p++;
    memmove(s, p, strlen(p) + 1);
    n = strlen(s);
    while (n && (s[n - 1] == ' ' || s[n - 1] == '\r' || s[n - 1] == '\n'))
        s[--n] = 0;
}

static void read_tribes(void)
{
    i16 t;
    static const char *names[8] = {"Inca", "Aztec", "Arawak", "Iroquois", "Cherokee", "Apache", "Sioux", "Tupi"};
    static const char *nations[4] = {"England", "France", "Spain", "Netherlands"};
    static const u8 levels[8] = {3, 2, 1, 1, 1, 0, 0, 0};

    if (tribes_read)
        return;
    tribes_read = 1;
    for (t = 0; t < 8; t++) {
        msc_strcpy(tribe_name[t], (char *)names[t]);
        msc_strcpy(tribe_adj[t], (char *)names[t]);
        tribe_level[t] = levels[t];
    }
    for (t = 0; t < 4; t++)
        msc_strcpy(nation_name[t], (char *)nations[t]);
    if (text_open("names", "country") == 0) /* opencol: the player's words for the nations, as for the tribes */
        for (t = 0; t < 4; t++) {
            char *line = text_get(), *q;
            if (line == 0 || *line == 0 || *line == '@')
                break;
            q = strchr(line, ',');
            snprintf(nation_name[t], sizeof nation_name[t], "%.*s", q ? (int)(q - line) : (int)strlen(line), line);
            trim(nation_name[t]);
        }
    if (text_open("names", "tribes"))
        return;
    for (t = 0; t < 8; t++) {
        char *line = text_get(), item[5][24];
        i16 k = 0;
        char *p = line, *q;
        if (line == 0 || *line == 0 || *line == '@')
            break;
        while (k < 5 && p) {
            q = strchr(p, ',');
            snprintf(item[k], sizeof item[k], "%.*s", q ? (int)(q - p) : (int)strlen(p), p);
            trim(item[k]);
            k++;
            p = q ? q + 1 : 0;
        }
        if (k < 5)
            continue;
        snprintf(tribe_name[t], sizeof tribe_name[t], "%s", item[0]);
        snprintf(tribe_adj[t], sizeof tribe_adj[t], "%s", item[1]);
        tribe_level[t] = (u8)atoi(item[3]);
        tribe_colour[t] = (u8)atoi(item[4]);
    }
}

void mxl_reset(void)
{
    memset(has_plane, 0, sizeof has_plane);
    seed_used = 0;
    memset(start, 0xff, sizeof start);
    has_starts = 0;
    villages = 0;
    has_villages = villages_exact = 0;
    free(mpp_text);
    mpp_text = 0;
    mpp_len = 0;
    sc_reset();
}

/* the .MPP's villages, shown where it lists them: a section per tribe adjective, "x, y" lines,
 * the first the capital, x <= 0 ending the section */
static void parse_mpp(const char *s, u32 n)
{
    i16 t = -1, first = 0;
    u32 at = 0;
    char line[64];

    read_tribes();
    while (at < n) {
        u32 end = at;
        while (end < n && s[end] != '\n')
            end++;
        snprintf(line, sizeof line, "%.*s", (int)(end - at), s + at);
        trim(line);
        at = end + 1;
        if (line[0] == '@') {
            i16 k;
            t = -1;
            for (k = 0; k < 8; k++)
                if (msc_strnicmp(line + 1, tribe_adj[k], 24) == 0)
                    t = k;
            first = 1;
        } else if (t >= 0 && line[0]) {
            i16 x = (i16)atoi(line), y;
            char *comma = strchr(line, ',');
            y = comma ? (i16)atoi(comma + 1) : 0;
            if (x <= 0) {
                t = -1;
                continue;
            }
            if (villages < VILLAGES_MAX) {
                village[villages].tribe = (u8)t;
                village[villages].capital = (u8)first;
                village[villages].x = x;
                village[villages].y = y;
                villages++;
            }
            first = 0;
        }
    }
}

void mxl_load(const void *layers, const char *mpp, u32 len)
{
    const MpxLayers *l = (const MpxLayers *)layers;
    i16 k;
    u32 cells = (u32)map_file.w * map_file.h;

    mxl_reset();
    if (l) {
        const u8 *p[2] = {l->resources, l->rumours};
        for (k = 0; k < 2; k++)
            if (p[k] && cells <= CELLS) {
                memcpy(plane[k], p[k], cells);
                has_plane[k] = 1;
            }
        if (l->has_starts) {
            memcpy(start, l->starts, sizeof start);
            has_starts = 1;
        }
        if (l->has_villages) {
            for (k = 0; k < (i16)l->n_villages && k < VILLAGES_MAX; k++) {
                village[k].tribe = l->villages[k].tribe;
                village[k].capital = l->villages[k].capital;
                village[k].x = l->villages[k].x;
                village[k].y = l->villages[k].y;
            }
            villages = k;
            has_villages = villages_exact = 1;
        }
    }
    sc_load(l); /* the scenario's layers (scenario.h) */
    if (mpp && len && !villages_exact) {
        mpp_text = malloc(len);
        if (mpp_text) {
            memcpy(mpp_text, mpp, len);
            mpp_len = len;
            parse_mpp(mpp, len);
            has_villages = 1;
        }
    }
}

void mxl_for_save(void *layers, char **text, u32 *len)
{
    static MpxVillage out[VILLAGES_MAX];
    MpxLayers *l = (MpxLayers *)layers;
    i16 k;

    memset(l, 0, sizeof *l);
    l->resources = has_plane[0] ? plane[0] : 0;
    l->rumours = has_plane[1] ? plane[1] : 0;
    l->has_starts = has_starts;
    memcpy(l->starts, start, sizeof start);
    *text = 0;
    *len = 0;
    if (villages_exact && villages > 0) {
        for (k = 0; k < villages; k++) {
            out[k].tribe = village[k].tribe;
            out[k].capital = village[k].capital;
            out[k].x = village[k].x;
            out[k].y = village[k].y;
        }
        l->has_villages = 1;
        l->n_villages = (uint16_t)villages;
        l->villages = out;
    } else if (mpp_text) {
        *text = mpp_text;
        *len = mpp_len;
    }
    sc_for_save(l);
}

static i16 shown(i16 layer)
{
    return mxl_show_all || mxl_layer == layer;
}

i16 mxl_shown(i16 layer, i16 x, i16 y)
{
    i16 k = layer == MXL_RESOURCES ? 0 : 1;
    if (!has_plane[k] || !shown(layer) || x < 0 || y < 0 || x >= map_file.w || y >= map_file.h)
        return -1;
    return plane[k][y * map_file.w + x] ? 1 : 0;
}

const u8 *mxl_plane_shown(i16 layer)
{
    i16 k = layer == MXL_RESOURCES ? 0 : 1;
    return has_plane[k] && shown(layer) ? plane[k] : 0;
}

static i16 village_at(i16 x, i16 y)
{
    i16 k;
    for (k = 0; k < villages; k++)
        if (village[k].x == x && village[k].y == y)
            return k;
    return -1;
}

static i16 start_at(i16 x, i16 y)
{
    i16 n;
    for (n = 0; n < 4; n++)
        if (has_starts && start[n][0] == x && start[n][1] == y)
            return n;
    return -1;
}

i16 mxl_village_here(i16 x, i16 y)
{
    return has_villages && village_at(x, y) >= 0;
}

const char *mxl_nation_name(i16 nation)
{
    read_tribes();
    return nation >= 0 && nation < 4 ? nation_name[nation] : "";
}

/* the marks, into the square's own pixels (sq, at 0, 0): the icons are wider than a square */
static void marks(i16 x, i16 y, DosPort *sq)
{
    i16 k, n, left = 0, top = 0, size = sq->w;

    if (has_villages && shown(MXL_VILLAGES) && (k = village_at(x, y)) >= 0) {
        i16 t = village[k].tribe;
        u8 fg;
        read_tribes();
        fg = tribe_colour[t];
        if (map_scale == 0) {
            sprite_draw(min(tribe_level[t], 3) + 11, icons, sq, left, top);
            if (tribe_level[t] == 0) {
                buffer_rect_fill(left + 3, top + 4, 1, *sq, 1, fg);
                buffer_rect_fill(left + 12, top + 4, 1, *sq, 1, fg);
                buffer_rect_fill(left + 9, top + 6, 1, *sq, 1, fg);
            } else if (tribe_level[t] == 1) {
                buffer_rect_fill(left + 4, top + 9, 2, *sq, 1, fg);
                buffer_rect_fill(left + 9, top + 11, 3, *sq, 1, fg);
            }
            if (village[k].capital) { /* the capital: a small flag in the tribe's colour */
                buffer_rect_fill(left + 12, top + 0, 1, *sq, 5, 0);
                buffer_rect_fill(left + 13, top + 0, 3, *sq, 2, fg);
            }
        } else
            buffer_rect_fill(left, top, size, *sq, size, fg);
    }
    if (shown(MXL_STARTS) && (n = start_at(x, y)) >= 0) {
        if (map_scale == 0) {
            char letter[2] = {nation_letter[n], 0};
            sprite_draw(6, icons, sq, left, top);
            buffer_rect_fill(left + 10, top + 1, 6, *sq, 8, 0);
            buffer_rect_fill(left + 11, top + 2, 4, *sq, 6, map_api_nation_colour(n));
            (void)letter;
        } else
            buffer_rect_fill(left, top, size, *sq, size, map_api_nation_colour(n));
    }
    if (shown(MXL_UNITS)) /* the scenario's units (scenario.h) */
        sc_mark(x, y, sq);
}

void mxl_draw_square(i16 x, i16 y, i16 cx, i16 by)
{
    char px[16 * 16];
    DosPort sq;
    i16 size = map_tile_size_x, left = cx - (size >> 1), top = by - size + 1;

    if (!(has_villages && shown(MXL_VILLAGES) && village_at(x, y) >= 0) && !(shown(MXL_STARTS) && start_at(x, y) >= 0)
        && !(shown(MXL_UNITS) && sc_has_mark(x, y)))
        return;
    sq.w = sq.h = size;
    sq.bits = px;
    buffer_rect_copy_2(left, top, 0, scr_orig, sq, 0, size, size);
    marks(x, y, &sq);
    buffer_rect_copy_2(0, 0, left, sq, scr_orig, top, size, size);
}

i16 mxl_strokes(void)
{
    return mxl_layer == MXL_RESOURCES || mxl_layer == MXL_RUMOURS || mxl_layer == MXL_ROADS;
}

static void changed(i16 x, i16 y)
{
    map_changes = 1;
    draw_map_region_2(x, y, 1, 1);
}

i16 mxl_place(i16 x, i16 y, i16 remove)
{
    i16 t = terrain_type(map_get(x, y)), k, n;
    u32 cells = (u32)map_file.w * map_file.h;

    mxl_refusal[0] = 0;
    switch (mxl_layer) {
    case MXL_ROADS:
    case MXL_UNITS:
        return sc_place(mxl_layer, x, y, remove);
    case MXL_RESOURCES:
    case MXL_RUMOURS:
        k = mxl_layer == MXL_RESOURCES ? 0 : 1;
        if (!remove && t >= TERRAIN_COUNT)
            return 0;
        if (!remove && k == 0 && map_api_resource_kind(t) < 0)
            return refuse("editor.refuse.resource");
        if (!remove && k == 1 && !on_map(x, y)) /* (the game's lost_city_at: none off the map) */
            return refuse("editor.refuse.rumour_edge");
        if (!remove && k == 1 && (t == 0x18 || t == 0x19 || t == 0x1a))
            return refuse(t == 0x18 ? "editor.refuse.rumour_arctic" : "editor.refuse.rumour_sea");
        if (!has_plane[k]) { /* the map's first: from now on the map has its own */
            if (cells > CELLS)
                return 0;
            memset(plane[k], 0, cells);
            has_plane[k] = 1;
        }
        if (plane[k][y * map_file.w + x] == (u8)!remove)
            return 0;
        plane[k][y * map_file.w + x] = (u8)!remove;
        changed(x, y);
        return 1;
    case MXL_VILLAGES:
        if (has_villages && !villages_exact) { /* the .MPP's villages become exact ones, once */
            static char line[200];
            static char *told[] = {line, 0};
            msc_sprintf(line, "^%s", tr("editor.villages.exact"));
            popup_lines(200, told, 0, 0);
            villages_exact = 1;
            free(mpp_text);
            mpp_text = 0;
            mpp_len = 0;
        }
        k = village_at(x, y);
        if (remove) {
            if (k < 0)
                return 0;
            memmove(village + k, village + k + 1, (size_t)(villages - k - 1) * sizeof *village);
            villages--;
            changed(x, y);
            return 1;
        }
        if (k >= 0) { /* a village there: it becomes its tribe's capital */
            i16 tribe = village[k].tribe;
            if (village[k].capital)
                return 0;
            for (n = 0; n < villages; n++)
                if (village[n].tribe == tribe && village[n].capital) {
                    village[n].capital = 0;
                    changed(village[n].x, village[n].y);
                }
            village[k].capital = 1;
            changed(x, y);
            return 1;
        }
        if (t >= 0x18) /* as the game places them: on open land, below the arctic */
            return refuse(t == 0x18 ? "editor.refuse.village_arctic"
                          : t == 0x19 || t == 0x1a ? "editor.refuse.village_sea"
                                                   : "editor.refuse.village_hills");
        /* opencol: where and how many as the game places them (map_api.h, docs/editor-plan.md):
         * on the map, the square free; at most the game's villages */
        map_api_planes(map, feature, continent, site, map_file.w, map_file.h);
        if (!map_api_village_square(x, y))
            return refuse(on_map(x, y) ? "editor.refuse.village_there" : "editor.refuse.village_edge");
        if (villages >= map_api_villages_room() || villages == VILLAGES_MAX) {
            trf(mxl_refusal, sizeof mxl_refusal, "editor.refuse.villages", (int)map_api_villages_room());
            return -1;
        }
        village[villages].tribe = (u8)mxl_tribe;
        village[villages].capital = 1; /* the tribe's first is its capital */
        for (n = 0; n < villages; n++)
            if (village[n].tribe == mxl_tribe)
                village[villages].capital = 0;
        village[villages].x = x;
        village[villages].y = y;
        villages++;
        villages_exact = has_villages = 1; /* from now on the map places its villages itself */
        changed(x, y);
        return 1;
    case MXL_STARTS:
        n = start_at(x, y);
        if (remove) {
            if (n < 0)
                return 0;
            start[n][0] = start[n][1] = -1;
            changed(x, y);
            return 1;
        }
        /* any water on the map: the game lands the first ships there exactly (opencol: its own
         * test, map_api.h) */
        map_api_planes(map, feature, continent, site, map_file.w, map_file.h);
        if (!map_api_start_square(x, y))
            return refuse(on_map(x, y) ? "editor.refuse.start_sea" : "editor.refuse.start_edge");
        if (n == mxl_nation)
            return 0;
        k = start[mxl_nation][0];
        n = start[mxl_nation][1];
        start[mxl_nation][0] = x;
        start[mxl_nation][1] = y;
        has_starts = 1;
        if (k >= 0)
            changed(k, n);
        changed(x, y);
        return 1;
    }
    return 0;
}

void mxl_choose(i16 layer)
{
    if (layer < 0 || layer >= MXL_LAYERS)
        return;
    mxl_layer = layer;
    mxl_refusal[0] = 0;
    main_screen_refresh();
}

void mxl_toggle_all(void)
{
    mxl_show_all = !mxl_show_all;
    main_screen_refresh();
}

void mxl_step(i16 step)
{
    if (mxl_layer == MXL_VILLAGES)
        mxl_tribe = (i16)((mxl_tribe + step + 8) % 8);
    else if (mxl_layer == MXL_STARTS)
        mxl_nation = (i16)((mxl_nation + step + 4) % 4);
    else if (mxl_layer == MXL_ROADS || mxl_layer == MXL_UNITS) {
        sc_step(mxl_layer, step);
        return;
    } else
        return;
    info_window_draw();
}

/* the list's first row in the info window, and a row's height (mxl_info draws it there) */
static i16 list_y = -1;
static i16 list_h = 0;

i16 mxl_click_panel(i16 y)
{
    i16 row, count = mxl_layer == MXL_VILLAGES ? 8 : mxl_layer == MXL_STARTS ? 4 : 0;
    if (mxl_layer == MXL_ROADS || mxl_layer == MXL_UNITS)
        return sc_click_panel(mxl_layer, y);
    if (count == 0 || list_y < 0 || y < list_y)
        return 0;
    row = (y - list_y) / list_h;
    if (row >= count)
        return 0;
    if (mxl_layer == MXL_VILLAGES)
        mxl_tribe = row;
    else
        mxl_nation = row;
    info_window_draw();
    return 1;
}

static i32 count_plane(i16 k)
{
    u32 i, cells = (u32)map_file.w * map_file.h;
    i32 n = 0; /* (a big map's, past 32,767) */
    if (!has_plane[k])
        return -1;
    for (i = 0; i < cells; i++)
        n += plane[k][i] != 0;
    return n;
}

void mxl_info(i16 x, i16 *y)
{
    char tmp[0x50];
    i16 k, n, line = menu_font->height + 1;
    i32 placed;

    read_tribes();
    list_y = -1;
    write_string((char *)layer_name(mxl_layer), x, *y);
    *y += line + 3;
    switch (mxl_layer) {
    case MXL_ROADS:
    case MXL_UNITS:
        sc_info(mxl_layer, x, y);
        break;
    case MXL_RESOURCES:
    case MXL_RUMOURS:
        k = mxl_layer == MXL_RESOURCES ? 0 : 1;
        placed = count_plane(k);
        if (placed < 0)
            msc_strcpy(tmp, (char *)tr("editor.panel.none_placed"));
        else
            trf(tmp, sizeof tmp, "editor.panel.placed", (int)placed);
        write_string(tmp, x, *y);
        *y += line;
        if (placed < 0)
            msc_sprintf(tmp, " %s", tr("editor.panel.each_game")), write_string(tmp, x, *y);
        else if (seed_used)
            trf(tmp, sizeof tmp, "editor.panel.seed", (int)seed_used), write_string(tmp, x, *y);
        *y += line + 3;
        if (k == 0) {
            i16 t = terrain_type(map_get(cursor_x, cursor_y));
            write_string((char *)tr(mxl_shown(MXL_RESOURCES, cursor_x, cursor_y) == 1 ? "editor.panel.here_resource"
                                    : map_api_resource_kind(t) >= 0                    ? "editor.panel.here_none"
                                                                                       : "editor.panel.here_none_can"),
                         x, *y);
        } else
            write_string((char *)tr(mxl_shown(MXL_RUMOURS, cursor_x, cursor_y) == 1 ? "editor.panel.here_rumour"
                                                                                  : "editor.panel.here_none"),
                         x, *y);
        *y += line + 6;
        write_string((char *)pointer_words(tr(k == 0 ? "editor.panel.place_resource" : "editor.panel.place_rumour")), x, *y);
        *y += line;
        write_string((char *)pointer_words(tr("editor.panel.take_none")), x, *y);
        *y += line;
        break;
    case MXL_VILLAGES:
        write_string((char *)tr("editor.panel.tribe"), x, *y);
        *y += line;
        list_y = *y;
        list_h = line;
        for (k = 0; k < 8; k++) {
            i16 placed = 0;
            for (n = 0; n < villages; n++)
                placed += village[n].tribe == k;
            buffer_rect_fill(x, *y + 1, 4, scr_work, line - 2, tribe_colour[k]);
            if (k == mxl_tribe) /* the chosen one framed (the font has no '>') */
                buffer_draw_box(x + 5, *y, SCREEN_RIGHT(0x13e), scr_work, *y + line, 15);
            msc_sprintf(tmp, "%s (%d)", tribe_name[k], placed);
            write_string(tmp, x + 7, *y);
            *y += line;
        }
        *y += 3;
        write_string((char *)pointer_words(tr("editor.panel.place_village")), x, *y);
        *y += line;
        msc_sprintf(tmp, " %s", tr("editor.panel.or_capital"));
        write_string(tmp, x, *y);
        *y += line;
        write_string((char *)pointer_words(tr("editor.panel.remove")), x, *y);
        *y += line;
        break;
    case MXL_STARTS:
        write_string((char *)tr("editor.panel.nation"), x, *y);
        *y += line;
        list_y = *y;
        list_h = line;
        for (k = 0; k < 4; k++) {
            buffer_rect_fill(x, *y + 1, 4, scr_work, line - 2, map_api_nation_colour(k));
            if (k == mxl_nation)
                buffer_draw_box(x + 5, *y, SCREEN_RIGHT(0x13e), scr_work, *y + line, 15);
            msc_sprintf(tmp, start[k][0] < 0 ? "%s (%s)" : "%s", nation_name[k], tr("editor.panel.auto"));
            write_string(tmp, x + 7, *y);
            *y += line;
        }
        *y += 3;
        write_string((char *)pointer_words(tr("editor.panel.place_start")), x, *y);
        *y += line;
        write_string((char *)pointer_words(tr("editor.panel.take_auto")), x, *y);
        *y += line;
        break;
    }
    if (mxl_refusal[0]) {
        *y += 3;
        write_string(mxl_refusal, x, *y);
        *y += line;
    }
    *y += 3;
    if (mxl_layer == MXL_VILLAGES || mxl_layer == MXL_STARTS) {
        write_string((char *)tr(mxl_layer == MXL_VILLAGES ? "editor.panel.step_tribe" : "editor.panel.step_nation"), x, *y);
        *y += line;
    }
    write_string((char *)tr(mxl_show_all ? "editor.panel.tab_all" : "editor.panel.tab_next"), x, *y);
    *y += line;
}

void mxl_from_seed(void)
{
    static char title[80], text0[120];
    static char *text[] = {title, text0, "", 0};
    static char *items[] = {0, 0, 0, 0, 0};
    static char line[64];
    static char *ask[] = {line, "", 0};
    i16 seed = seed_used ? seed_used : (i16)(timer_read() % 32767 + 1), r;
    char typed[8];

    msc_sprintf(title, "^^{%s}", tr("editor.seed.title"));
    items[0] = (char *)tr("editor.seed.use");
    items[1] = (char *)tr("editor.seed.another");
    items[2] = (char *)tr("editor.seed.type");
    items[3] = (char *)tr("editor.cancel");
    for (;;) {
        text0[0] = '^';
        trf(text0 + 1, sizeof text0 - 1, "editor.seed.now", (int)seed);
        r = popup_lines(210, text, items, 1);
        if (r == 2) {
            seed = (i16)((seed * 1103 + timer_read() + 12345) % 32767 + 1);
            continue;
        }
        if (r == 3) { /* opencol: a seed typed, to come back to a layout */
            i32 v;
            trf(line, sizeof line, "editor.seed.range", 1, 32767);
            msc_sprintf(typed, "%d", seed);
            if (popup_ask_lines(190, ask, (char *)tr("editor.seed.label"), typed, 5) == 0) {
                v = atol(popup_text_buffer);
                if (v >= 1 && v <= 32767)
                    seed = (i16)v;
            }
            continue;
        }
        if (r != 1)
            return;
        break;
    }
    mxl_seed(seed);
    map_changes = 1;
    main_screen_refresh();
}

void mxl_seed(i16 seed)
{
    map_api_planes(map, feature, continent, site, map_file.w, map_file.h);
    map_api_seeded(seed, plane[0], plane[1]); /* the game's resource_at and lost_city_at */
    has_plane[0] = has_plane[1] = 1;
    seed_used = seed;
}

void mxl_clear(void)
{
    static char text0[96];
    static char *text[] = {text0, "", 0};
    static char *items[] = {0, 0, 0};

    if (mxl_layer == MXL_TERRAIN)
        return;
    items[0] = (char *)tr("editor.clear.go");
    items[1] = (char *)tr("editor.cancel");
    trf(text0, sizeof text0, "editor.clear.ask", layer_name(mxl_layer));
    if (popup_lines(180, text, items, 2) != 1)
        return;
    switch (mxl_layer) {
    case MXL_RESOURCES:
    case MXL_RUMOURS:
        has_plane[mxl_layer == MXL_RESOURCES ? 0 : 1] = 0; /* none: each game its own again */
        seed_used = 0;
        break;
    case MXL_VILLAGES:
        villages = 0;
        has_villages = villages_exact = 0;
        free(mpp_text);
        mpp_text = 0;
        mpp_len = 0;
        break;
    case MXL_STARTS:
        memset(start, 0xff, sizeof start);
        has_starts = 0;
        break;
    case MXL_ROADS:
    case MXL_UNITS:
        sc_clear(mxl_layer);
        break;
    }
    map_changes = 1;
    main_screen_refresh();
}

void mxl_resize(i16 ow, i16 oh, i16 dx, i16 dy)
{
    static u8 old[CELLS];
    i16 k, n, x, y, w = map_file.w, h = map_file.h;

    for (k = 0; k < 2; k++)
        if (has_plane[k]) {
            memcpy(old, plane[k], (size_t)ow * oh);
            memset(plane[k], 0, sizeof plane[k]);
            for (y = 0; y < oh; y++)
                for (x = 0; x < ow; x++)
                    if (x + dx >= 0 && x + dx < w && y + dy >= 0 && y + dy < h)
                        plane[k][(i32)(y + dy) * w + x + dx] = old[(i32)y * ow + x];
        }
    for (k = n = 0; k < villages; k++) {
        x = village[k].x + dx;
        y = village[k].y + dy;
        if (x < 0 || y < 0 || x >= w || y >= h)
            continue;
        village[n] = village[k];
        village[n].x = x;
        village[n].y = y;
        n++;
    }
    if (has_villages && !villages_exact && (dx || dy || n < villages)) {
        villages_exact = 1; /* the .MPP's squares no longer name them: placed exactly from now on */
        free(mpp_text);
        mpp_text = 0;
        mpp_len = 0;
    }
    villages = n;
    sc_resize(ow, oh, dx, dy);
    for (k = 0; k < 4; k++)
        if (has_starts && start[k][0] >= 0) {
            x = start[k][0] + dx;
            y = start[k][1] + dy;
            start[k][0] = x >= 0 && x < w && y >= 0 && y < h ? x : -1;
            start[k][1] = start[k][0] >= 0 ? y : -1;
        }
}

/* the snapshot: the two planes, which are there, the starts, the villages */
typedef struct {
    u8 plane[2][CELLS];
    i16 has_plane[2], seed_used, start[4][2], has_starts;
    Village village[VILLAGES_MAX];
    i16 villages, has_villages, villages_exact;
} Snapshot;

u32 mxl_snapshot_size(void)
{
    return sizeof(Snapshot) + sc_snapshot_size(); /* and the scenario's layers' (scenario.h) */
}

void mxl_snapshot(u8 *buf)
{
    Snapshot *s = (Snapshot *)buf;
    memset(s, 0, sizeof *s); /* (its padding too, which mxl_same compares) */
    memcpy(s->plane, plane, sizeof plane);
    memcpy(s->has_plane, has_plane, sizeof has_plane);
    s->seed_used = seed_used;
    memcpy(s->start, start, sizeof start);
    s->has_starts = has_starts;
    memcpy(s->village, village, sizeof village);
    s->villages = villages;
    s->has_villages = has_villages;
    s->villages_exact = villages_exact;
    sc_snapshot(buf + sizeof(Snapshot));
}

void mxl_restore(const u8 *buf)
{
    const Snapshot *s = (const Snapshot *)buf;
    memcpy(plane, s->plane, sizeof plane);
    memcpy(has_plane, s->has_plane, sizeof has_plane);
    seed_used = s->seed_used;
    memcpy(start, s->start, sizeof start);
    has_starts = s->has_starts;
    memcpy(village, s->village, sizeof village);
    villages = s->villages;
    has_villages = s->has_villages;
    villages_exact = s->villages_exact;
    sc_restore(buf + sizeof(Snapshot));
}

i16 mxl_same(const u8 *buf)
{
    static u8 *now;
    if (!now && !(now = malloc(mxl_snapshot_size())))
        return 0;
    mxl_snapshot(now);
    return memcmp(now, buf, mxl_snapshot_size()) == 0;
}

i16 mxl_checks(char lines[][64], i16 max)
{
    i16 n = 0, k, j, t, capital[8] = {0}, has[8] = {0};

    read_tribes();
    for (k = 0; k < villages && n < max; k++) {
        Village *v = &village[k];
        t = terrain_type(map_get(v->x, v->y));
        has[v->tribe] = 1;
        capital[v->tribe] |= v->capital;
        if (t >= 0x18)
            trf(lines[n++], 64, "editor.check.village_water", tribe_name[v->tribe], (int)v->x, (int)v->y);
        for (j = 0; j < k && n < max; j++)
            if (abs(village[j].x - v->x) <= 1 && abs(village[j].y - v->y) <= 1)
                trf(lines[n++], 64, "editor.check.villages_touch", (int)village[j].x, (int)village[j].y, (int)v->x,
                    (int)v->y);
    }
    for (t = 0; t < 8 && n < max; t++)
        if (has[t] && !capital[t])
            trf(lines[n++], 64, "editor.check.no_capital", tribe_name[t]);
    for (k = 0; k < 4 && n < max; k++)
        if (has_starts && start[k][0] >= 0) {
            t = terrain_type(map_get(start[k][0], start[k][1]));
            if (t != 0x19 && t != 0x1a) /* (the terrain painted over it since) */
                trf(lines[n++], 64, "editor.check.start_land", nation_name[k]);
        }
    return n + sc_checks(lines + n, max - n);
}
