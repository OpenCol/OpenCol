/* scenario.c -- opencol: the Place menu's scenario layers, Roads and Units (scenario.h). */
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
#include "menu.h"
#include "pointer.h"
#include "popup.h"
#include "scenario.h"
#include "screen.h"
#include "sprite.h"
#include "terrain.h"
#include "text.h"
#include "theme.h"
#include "../../include/game/jobs.h"
#include "../../include/game/units.h"
#include "../../port/mpx.h"
#include "../../port/map_api.h"
#include "../../port/i18n.h"

enum { UNITS_MAX = 300, AS_CREATED = 0xff, ROAD_BITS = MAP1_ROAD | MAP1_PLOWED };

typedef struct {
    u8 nation, type, spec, pad;
    i16 x, y;
} Placed;

i16 sc_road = 0;
i16 sc_unit_type = UNIT_SOLDIERS;
i16 sc_unit_spec = AS_CREATED;

static Placed unit[UNITS_MAX];
static i16 units;
static i16 has_units;
static u8 instead[4];
typedef struct {
    u8 set, tax;
    i32 gold;
    u32 fathers;
} Start;
static i16 year;           /* 0: the game's */
static Start nation[4];

/* the panel's rows a click chooses: the list's first and its height; the unit's and the start's */
static i16 list_y = -1, list_h, unit_y = -1, start_y = -1;

static i16 is_water(i16 t)
{
    return t == 0x19 || t == 0x1a;
}

static i16 is_ship(i16 type)
{
    return type >= UNIT_SHIP_FIRST && type <= UNIT_SHIP_LAST;
}

void sc_reset(void)
{
    units = 0;
    has_units = 0;
    memset(instead, 0, sizeof instead);
    year = 0;
    memset(nation, 0, sizeof nation);
}

void sc_load(const void *layers)
{
    const MpxLayers *l = (const MpxLayers *)layers;
    u32 i, cells = (u32)map_file.w * map_file.h;

    sc_reset();
    if (!l)
        return;
    if (l->improvements) /* (the feature plane has them already when the editor saved it) */
        for (i = 0; i < cells; i++)
            feature[i] |= l->improvements[i] & ROAD_BITS;
    if (l->has_units) {
        has_units = 1;
        memcpy(instead, l->unit_instead, 4);
        for (i = 0; i < l->n_units && i < UNITS_MAX; i++) {
            unit[i].nation = l->units[i].nation;
            unit[i].type = l->units[i].type;
            unit[i].spec = l->units[i].spec;
            unit[i].x = l->units[i].x;
            unit[i].y = l->units[i].y;
        }
        units = (i16)i;
    }
    if (l->has_scenario) {
        year = (i16)l->year;
        for (i = 0; i < 4; i++) {
            nation[i].set = l->nations[i].set;
            nation[i].tax = l->nations[i].tax;
            nation[i].gold = l->nations[i].gold;
            nation[i].fathers = l->nations[i].fathers;
        }
    }
}

void sc_for_save(void *layers)
{
    static u8 improvements[MAP_CELLS_ROOM];
    static MpxUnit out[UNITS_MAX];
    MpxLayers *l = (MpxLayers *)layers;
    u32 i, cells = (u32)map_file.w * map_file.h, any = 0;
    i16 k;

    for (i = 0; i < cells; i++)
        any |= improvements[i] = feature[i] & ROAD_BITS;
    l->improvements = any ? improvements : 0;
    l->has_units = has_units && (units || instead[0] || instead[1] || instead[2] || instead[3]);
    memcpy(l->unit_instead, instead, 4);
    for (k = 0; k < units; k++) {
        out[k].nation = unit[k].nation;
        out[k].type = unit[k].type;
        out[k].spec = unit[k].spec;
        out[k].x = unit[k].x;
        out[k].y = unit[k].y;
    }
    l->n_units = (uint16_t)units;
    l->units = out;
    l->has_scenario = year != 0;
    l->year = (uint16_t)year;
    for (k = 0; k < 4; k++) {
        l->has_scenario |= nation[k].set != 0;
        l->nations[k].set = nation[k].set;
        l->nations[k].tax = nation[k].tax;
        l->nations[k].gold = nation[k].gold;
        l->nations[k].fathers = nation[k].fathers;
    }
}

i16 sc_units(void)
{
    return units;
}

i16 sc_units_at(i16 x, i16 y)
{
    i16 k, n = 0;
    for (k = 0; k < units; k++)
        n += unit[k].x == x && unit[k].y == y;
    return n;
}

/* the room aboard the nation's ships at (x, y): their holds less the land units there */
static i16 room_aboard(i16 nation, i16 x, i16 y)
{
    i16 k, room = 0;
    for (k = 0; k < units; k++)
        if (unit[k].x == x && unit[k].y == y && unit[k].nation == nation)
            room += is_ship(unit[k].type) ? map_api_unit_holds(unit[k].type) : -1;
    return room;
}

static i16 refuse(const char *key)
{
    snprintf(mxl_refusal, sizeof mxl_refusal, "%s", tr(key));
    return -1;
}

static void changed(i16 x, i16 y)
{
    map_changes = 1;
    draw_map_region_2(x, y, 1, 1);
}

static i16 place_road(i16 x, i16 y, i16 remove)
{
    i16 t = terrain_type(map_get(x, y));
    u8 bit = sc_road ? MAP1_PLOWED : MAP1_ROAD, *f = feature + (i32)y * map_file.w + x;

    if (!remove) {
        if (is_water(t))
            return refuse(sc_road ? "editor.refuse.plow_sea" : "editor.refuse.road_sea");
        if (sc_road && t == 0x18)
            return refuse("editor.refuse.plow_arctic");
        if (sc_road && t >= 8 && t < 0x18) /* (the game clears a forest instead of plowing it) */
            return refuse("editor.refuse.plow_forest");
        if (sc_road && t > 0x1a)
            return refuse("editor.refuse.plow_hills");
    }
    if (!(*f & bit) == !!remove)
        return 0;
    *f = remove ? (u8)(*f & ~bit) : (u8)(*f | bit);
    changed(x, y);
    return 1;
}

static i16 place_unit(i16 x, i16 y, i16 remove)
{
    i16 t = terrain_type(map_get(x, y)), k;

    if (remove) {
        for (k = units - 1; k >= 0; k--)
            if (unit[k].x == x && unit[k].y == y) {
                memmove(unit + k, unit + k + 1, (size_t)(units - k - 1) * sizeof *unit);
                units--;
                changed(x, y);
                return 1;
            }
        return 0;
    }
    if (!on_map(x, y))
        return refuse("editor.refuse.unit_edge");
    if (mxl_village_here(x, y))
        return refuse("editor.refuse.unit_village");
    for (k = 0; k < units; k++)
        if (unit[k].x == x && unit[k].y == y && unit[k].nation != mxl_nation)
            return refuse("editor.refuse.unit_other");
    if (is_ship(sc_unit_type) && !is_water(t))
        return refuse("editor.refuse.ship_land");
    if (!is_ship(sc_unit_type) && is_water(t) && room_aboard(mxl_nation, x, y) <= 0)
        return refuse("editor.refuse.unit_sea");
    if (units >= UNITS_MAX || units >= map_api_units_room()) {
        trf(mxl_refusal, sizeof mxl_refusal, "editor.refuse.units", (int)min(UNITS_MAX, map_api_units_room()));
        return -1;
    }
    unit[units].nation = (u8)mxl_nation;
    unit[units].type = (u8)sc_unit_type;
    unit[units].spec = (u8)sc_unit_spec;
    unit[units].pad = 0;
    unit[units].x = x;
    unit[units].y = y;
    units++;
    has_units = 1;
    changed(x, y);
    return 1;
}

i16 sc_place(i16 layer, i16 x, i16 y, i16 remove)
{
    mxl_refusal[0] = 0;
    return layer == MXL_ROADS ? place_road(x, y, remove) : place_unit(x, y, remove);
}

/* the expert job a unit type can have besides the one it is made with, and the words for it (its
 * JOB resource entry); -1 for none. Colonists choose from every job (choose_job). */
static i16 expert_of(i16 type, i16 *words)
{
    switch (type) {
    case UNIT_PIONEERS:
        return *words = JOB_PIONEER;
    case UNIT_SOLDIERS:
        *words = JOB_SOLDIER;
        return JOB_SOLDIER;
    case UNIT_DRAGOONS: /* (a veteran dragoon is a veteran soldier: unit_icon) */
        *words = JOB_DRAGOON;
        return JOB_SOLDIER;
    case UNIT_SCOUTS:
        return *words = JOB_SCOUT;
    case UNIT_MISSIONARIES:
        return *words = JOB_MISSIONARY;
    }
    return -1;
}

/* a choice from n words, at most 12 a page with (More) between pages: its index, or -1 */
static i16 choose(const char *title, const char **word, i16 n, i16 sel)
{
    static char head[80];
    static char *text[] = {head, "", 0};
    char *items[16];
    i16 page = sel > 0 ? sel / 12 : 0, first, k, m, r;

    msc_sprintf(head, "^^{%s}", title);
    for (;;) {
        first = page * 12;
        for (m = 0, k = first; k < n && k < first + 12; k++)
            items[m++] = (char *)word[k];
        if (n > 12)
            items[m++] = (char *)tr("editor.more");
        items[m++] = (char *)tr("editor.cancel");
        items[m] = 0;
        r = popup_lines(200, text, items, sel >= first && sel < first + 12 ? sel - first + 1 : 1);
        if (r >= 1 && r <= m - (n > 12 ? 2 : 1))
            return (i16)(first + r - 1);
        if (n > 12 && r == m - 1) {
            page = (i16)((page + 1) % ((n + 11) / 12));
            continue;
        }
        return -1;
    }
}

static const char *job_words(i16 spec)
{
    return map_api_job_name(spec == AS_CREATED ? JOB_COLONIST : spec);
}

/* the unit's words for the panel: its type, and its job when it has one */
static const char *spec_words(void)
{
    i16 words;
    if (sc_unit_type == UNIT_COLONISTS)
        return job_words(sc_unit_spec);
    if (sc_unit_spec == AS_CREATED || expert_of(sc_unit_type, &words) < 0)
        return "";
    return map_api_job_name(words);
}

static void choose_unit(void)
{
    static const char *word[32];
    static i16 job[32];
    i16 k, n, t, e, words;

    for (k = 0; k <= UNIT_SHIP_LAST; k++)
        word[k] = map_api_unit_name(k);
    t = choose(tr("editor.units.choose"), word, UNIT_SHIP_LAST + 1, sc_unit_type);
    if (t < 0)
        return;
    sc_unit_type = t;
    sc_unit_spec = AS_CREATED;
    n = 0;
    if (t == UNIT_COLONISTS) { /* a free colonist, then every expert, servant, criminal, convert */
        job[n] = AS_CREATED, word[n++] = job_words(AS_CREATED);
        for (k = 0; k < JOB_COUNT; k++)
            if (k != JOB_COLONIST)
                job[n] = k, word[n++] = map_api_job_name(k);
    } else if ((e = expert_of(t, &words)) >= 0) {
        job[n] = AS_CREATED, word[n++] = map_api_unit_name(t);
        job[n] = e, word[n++] = map_api_job_name(words);
    }
    if (n) {
        k = choose(map_api_unit_name(t), word, n, 0);
        if (k >= 0)
            sc_unit_spec = job[k];
    }
}

void sc_info(i16 layer, i16 x, i16 *y)
{
    char tmp[0x50];
    i16 k, n, i, line = menu_font->height + 1;
    u8 f;

    list_y = unit_y = start_y = -1;
    if (layer == MXL_ROADS) {
        list_y = *y;
        list_h = line;
        for (k = 0; k < 2; k++) {
            if (k == sc_road) /* the chosen one framed (the font has no '>') */
                buffer_draw_box(x + 5, *y, SCREEN_RIGHT(0x13e), scr_work, *y + line, 15);
            write_string((char *)tr(k ? "editor.panel.plowed" : "editor.panel.road"), x + 7, *y);
            *y += line;
        }
        *y += 3;
        f = feature[(i32)cursor_y * map_file.w + cursor_x];
        write_string((char *)tr((f & ROAD_BITS) == ROAD_BITS ? "editor.panel.here_road_plowed"
                                : f & MAP1_ROAD             ? "editor.panel.here_road"
                                : f & MAP1_PLOWED           ? "editor.panel.here_plowed"
                                                            : "editor.panel.here_none"),
                     x, *y);
        *y += line + 3;
        write_string((char *)pointer_words(tr("editor.panel.place_one")), x, *y);
        *y += line;
        write_string((char *)pointer_words(tr("editor.panel.take_away")), x, *y);
        *y += line + 3;
        write_string((char *)tr("editor.panel.step_road"), x, *y);
        *y += line;
        return;
    }
    write_string((char *)tr("editor.panel.nation"), x, *y);
    *y += line;
    list_y = *y;
    list_h = line;
    for (k = 0; k < 4; k++) {
        for (n = 0, i = 0; i < units; i++)
            n += unit[i].nation == k;
        buffer_rect_fill(x, *y + 1, 4, scr_work, line - 2, map_api_nation_colour(k));
        if (k == mxl_nation)
            buffer_draw_box(x + 5, *y, SCREEN_RIGHT(0x13e), scr_work, *y + line, 15);
        msc_sprintf(tmp, "%s (%d)", mxl_nation_name(k), n);
        write_string(tmp, x + 7, *y);
        *y += line;
    }
    *y += 3;
    unit_y = *y;
    msc_sprintf(tmp, "%s", map_api_unit_name(sc_unit_type));
    write_string(tmp, x, *y);
    *y += line;
    msc_sprintf(tmp, " %s", spec_words());
    write_string(tmp, x, *y);
    *y += line;
    start_y = *y;
    write_string((char *)tr(instead[mxl_nation] ? "editor.panel.start_replaced" : "editor.panel.start_kept"), x,
                 *y);
    *y += line + 3;
    write_string((char *)pointer_words(tr("editor.panel.place_unit")), x, *y);
    *y += line;
    write_string((char *)pointer_words(tr("editor.panel.take_last")), x, *y);
    *y += line + 3;
    write_string((char *)tr("editor.panel.step_nation"), x, *y);
    *y += line;
}

i16 sc_click_panel(i16 layer, i16 y)
{
    i16 rows = layer == MXL_ROADS ? 2 : 4, row;

    if (layer == MXL_UNITS && unit_y >= 0 && y >= unit_y && y < unit_y + 2 * list_h) {
        choose_unit();
        main_screen_refresh();
        return 1;
    }
    if (layer == MXL_UNITS && start_y >= 0 && y >= start_y && y < start_y + list_h) {
        instead[mxl_nation] = !instead[mxl_nation];
        has_units = 1;
        map_changes = 1;
        info_window_draw();
        return 1;
    }
    if (list_y < 0 || y < list_y || (row = (i16)((y - list_y) / list_h)) >= rows)
        return 0;
    if (layer == MXL_ROADS)
        sc_road = row;
    else
        mxl_nation = row;
    info_window_draw();
    return 1;
}

void sc_step(i16 layer, i16 step)
{
    if (layer == MXL_ROADS)
        sc_road = !sc_road;
    else
        mxl_nation = (i16)((mxl_nation + step + 4) % 4);
    info_window_draw();
}

void sc_clear(i16 layer)
{
    u32 i, cells = (u32)map_file.w * map_file.h;

    if (layer == MXL_ROADS)
        for (i = 0; i < cells; i++)
            feature[i] &= (u8)~ROAD_BITS;
    else
        sc_reset();
}

typedef struct {
    Placed unit[UNITS_MAX];
    i16 units, has_units;
    u8 instead[4];
    i16 year;
    Start nation[4];
} Snapshot;

u32 sc_snapshot_size(void)
{
    return sizeof(Snapshot);
}

void sc_snapshot(u8 *buf)
{
    Snapshot *s = (Snapshot *)buf;
    memset(s, 0, sizeof *s);
    memcpy(s->unit, unit, (size_t)units * sizeof *unit);
    s->units = units;
    s->has_units = has_units;
    memcpy(s->instead, instead, 4);
    s->year = year;
    memcpy(s->nation, nation, sizeof nation);
}

void sc_restore(const u8 *buf)
{
    const Snapshot *s = (const Snapshot *)buf;
    memcpy(unit, s->unit, sizeof unit);
    units = s->units;
    has_units = s->has_units;
    memcpy(instead, s->instead, 4);
    year = s->year;
    memcpy(nation, s->nation, sizeof nation);
}

void sc_resize(i16 ow, i16 oh, i16 dx, i16 dy)
{
    i16 k, n, x, y;

    (void)ow;
    (void)oh;
    for (k = n = 0; k < units; k++) {
        x = unit[k].x + dx;
        y = unit[k].y + dy;
        if (x < 0 || y < 0 || x >= map_file.w || y >= map_file.h)
            continue;
        unit[n] = unit[k];
        unit[n].x = x;
        unit[n].y = y;
        n++;
    }
    units = n;
}

i16 sc_checks(char lines[][64], i16 max)
{
    i16 n = 0, k, t;
    const char *why;

    for (k = 0; k < units && n < max; k++) {
        t = terrain_type(map_get(unit[k].x, unit[k].y));
        why = is_ship(unit[k].type) && !is_water(t)                                      ? "editor.check.ship_land"
              : !is_ship(unit[k].type) && is_water(t) && room_aboard(unit[k].nation, unit[k].x, unit[k].y) < 0
                  ? "editor.check.unit_sea"
              : mxl_village_here(unit[k].x, unit[k].y) ? "editor.check.unit_village"
                                                       : 0;
        if (why)
            trf(lines[n++], 64, why, mxl_nation_name(unit[k].nation), map_api_unit_name(unit[k].type),
                (int)unit[k].x, (int)unit[k].y);
    }
    return n;
}

/* the unit the map shows on a square: its ship if it has one, else the last placed */
static i16 shown_unit(i16 x, i16 y)
{
    i16 k, top = -1;
    for (k = 0; k < units; k++)
        if (unit[k].x == x && unit[k].y == y && (top < 0 || is_ship(unit[k].type) || !is_ship(unit[top].type)))
            top = k;
    return top;
}

i16 sc_has_mark(i16 x, i16 y)
{
    return shown_unit(x, y) >= 0;
}

void sc_mark(i16 x, i16 y, DosPort *sq)
{
    i16 k = shown_unit(x, y), size = sq->w;
    u8 colour;

    if (k < 0)
        return;
    colour = map_api_nation_colour(unit[k].nation);
    if (map_scale == 0) {
        sprite_draw(map_api_unit_icon(unit[k].type, unit[k].spec == AS_CREATED ? JOB_COLONIST_ALT : unit[k].spec),
                    icons, sq, 0, 0);
        buffer_rect_fill(0, 0, 4, *sq, 5, 0); /* a flag in the nation's colour, as the game's units have */
        buffer_rect_fill(1, 1, 2, *sq, 3, colour);
    } else
        buffer_rect_fill(size / 4, size / 4, size / 2, *sq, size / 2, colour);
}

i16 sc_year(void)
{
    return year;
}

i16 sc_nation(i16 n, i16 *tax, i32 *gold, u32 *fathers)
{
    *tax = nation[n].tax;
    *gold = nation[n].gold;
    *fathers = nation[n].fathers;
    return nation[n].set;
}

/* a number typed in the port's own prompt, between lo and hi: 0 with it in *v, 1 cancelled or
 * not a number there */
static i16 ask_number(const char *title, const char *label, i32 lo, i32 hi, i32 *v)
{
    static char head[80], range[80];
    static char *text[] = {head, range, "", 0};
    char dflt[12];
    i32 n;

    msc_sprintf(head, "^^{%s}", title);
    range[0] = '^';
    trf(range + 1, sizeof range - 1, "editor.scenario.range", (long)lo, (long)hi);
    msc_sprintf(dflt, "%ld", (long)*v);
    if (popup_ask_lines(200, text, (char *)label, dflt, 7) != 0)
        return 1;
    n = atol(popup_text_buffer);
    if (n < lo || n > hi)
        return 1;
    *v = n;
    return 0;
}

void sc_year_command(void)
{
    i32 v = year ? year : 1492;

    if (ask_number(tr("editor.scenario.year_title"), tr("editor.scenario.year"), 1492, 1800, &v))
        return;
    make_undo();
    year = (i16)(v == 1492 ? 0 : v); /* (1492: the game's own) */
    map_changes = 1;
}

/* the fathers chosen, one at a time: each pick switches one, until Done */
static void choose_fathers(i16 n)
{
    static char word[25][40];
    static const char *list[25];
    i16 f, sel = 0;

    for (;;) {
        for (f = 0; f < 25; f++) {
            msc_sprintf(word[f], "%s%s", (nation[n].fathers >> f) & 1 ? "+ " : "  ", map_api_father_name(f));
            list[f] = word[f];
        }
        f = choose(tr("editor.scenario.fathers_title"), list, 25, sel);
        if (f < 0)
            return;
        nation[n].fathers ^= (u32)1 << f;
        nation[n].set |= MPX_SET_FATHERS;
        sel = f;
    }
}

void sc_nations_command(void)
{
    static char head[80];
    static char *text[] = {head, "", 0};
    static char items[4][64];
    static char *list[] = {items[0], items[1], items[2], "", items[3], 0, 0};
    static const char *names[4];
    i16 n, k, r, sel = 1, joined;
    i32 v;

    for (k = 0; k < 4; k++)
        names[k] = mxl_nation_name(k);
    n = choose(tr("editor.scenario.nations_title"), names, 4, mxl_nation);
    if (n < 0)
        return;
    make_undo();
    for (;;) {
        Start *nt = &nation[n];
        for (joined = 0, k = 0; k < 25; k++)
            joined += (nt->fathers >> k) & 1;
        msc_sprintf(head, "^^{%s}", mxl_nation_name(n));
        if (nt->set & MPX_SET_GOLD)
            msc_sprintf(items[0], "%s:|%ld", tr("editor.scenario.gold"), (long)nt->gold);
        else
            msc_sprintf(items[0], "%s:|%s", tr("editor.scenario.gold"), tr("editor.scenario.as_the_game"));
        if (nt->set & MPX_SET_TAX)
            msc_sprintf(items[1], "%s:|%d%%", tr("editor.scenario.tax"), nt->tax);
        else
            msc_sprintf(items[1], "%s:|%s", tr("editor.scenario.tax"), tr("editor.scenario.as_the_game"));
        msc_sprintf(items[2], "%s:|%d", tr("editor.scenario.fathers"), joined);
        msc_sprintf(items[3], "%s", tr("editor.scenario.as_the_game_all"));
        list[5] = (char *)tr("menu.done");
        r = popup_lines(220, text, list, sel);
        if (r == 1) {
            v = nt->set & MPX_SET_GOLD ? nt->gold : 0;
            if (!ask_number(tr("editor.scenario.gold_title"), tr("editor.scenario.gold_label"), 0, 999999, &v))
                nt->gold = v, nt->set |= MPX_SET_GOLD;
        } else if (r == 2) {
            v = nt->set & MPX_SET_TAX ? nt->tax : 0;
            if (!ask_number(tr("editor.scenario.tax_title"), tr("editor.scenario.tax_label"), 0, 70, &v))
                nt->tax = (u8)v, nt->set |= MPX_SET_TAX;
        } else if (r == 3)
            choose_fathers(n);
        else if (r == 5)
            memset(nt, 0, sizeof *nt);
        else
            break;
        sel = r > 0 ? r : 1;
        map_changes = 1;
    }
    info_window_draw();
}
