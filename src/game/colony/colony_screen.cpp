/* colony/colony_screen.cpp -- the colony screen.
 *
 * From decomp/src/ovl02_25900. */
#include "port.h"
#include "colony/colony.h"
#include "data/data.h"
#include "gfx/gfx.h"
#include "lib/lib.h"
#include "map/map.h"
#include "natives/natives.h"
#include "politics/politics.h"
#include "screens/screens.h"
#include "sound/sound.h"
#include "start/start.h"
#include "ui/ui.h"
#include "units/units.h"
#include "view/view.h"

int16_t siege_check(int16_t *best_out, int16_t *own_out, int16_t *total_out)
{
    int16_t vj;
    int16_t own;
    int16_t dirv;
    int16_t x;
    int16_t diff;
    int16_t best;
    int16_t y;
    int16_t ue;
    int16_t nation2;
    int16_t totalx;
    int16_t bestvi;

    ue = top_unit_in_square(g_cur_colony_rec->x, g_cur_colony_rec->y);
    if (ue >= 0)
        own = stack_check(ue, 10);
    else
        own = 0;
    best = -1;
    totalx = 0;
    bestvi = 0;
    for (dirv = 0; dirv < 8; dirv++) {
        x = g_cur_colony_rec->x + g_dir_dx[dirv];
        y = g_cur_colony_rec->y + g_dir_dy[dirv];
        ue = top_unit_in_square(x, y);
        if (ue >= 0) {
            nation2 = unit_nation(ue);
            if (nation2 >= NATION_EUROPEAN_COUNT)
                continue;
            vj = stack_check(ue, 10);
            if (g_cur_colony_rec->nation == nation2) {
                own += vj;
            } else {
                if (get_treaty(g_cur_colony_rec->nation, nation2) & TREATY_PEACE)
                    continue;
                totalx += vj;
                if (vj >= bestvi) {
                    bestvi = vj;
                    best = nation2;
                }
            }
        }
    }
    diff = max((int16_t)(totalx - own), 0);
    if (best_out != 0)
        *best_out = best;
    if (own_out != 0)
        *own_out = own;
    if (total_out != 0)
        *total_out = totalx;
    return diff;
}

int16_t job_change_legal(int16_t colonist, int16_t job)
{
    int16_t jv;
    int16_t spec;
    int16_t code;
    int16_t kind;
    int16_t ni;
    int16_t i;
    int16_t cur;
    DOS_LOCAL(int16_t, counts, [25]);

    code = 0;
    cur = get_job(colonist);
    spec = get_specialty(colonist);
    if (job == cur)
        return code;
    kind = job_transfer_type(colonist, job);
    if (kind == 2) {
        /* opencol: the rule option lets a colonist leave a walled colony as any other (issue
         * #18), and the last one reaches ABANDON below. The original's rule keeps 3 behind a
         * stockade, fort or fortress, so a fortified colony is never abandoned */
        if (!rule(RULE_COLONISTS_MAY_LEAVE_STOCKADES) && has_building(BUILDING_STOCKADE) != 0
            && g_cur_colony_rec->pop <= 3) {
            code = 21;
            return code;
        }
        if (job != JOB_SOLDIER && job != JOB_DRAGOON && siege_check(0, 0, 0) != 0) {
            code = 20;
            return code;
        }
        if (g_cur_colony_rec->pop == 1) {
            code = 3;
            return code;
        }
    }
    if (kind == 3 && g_cur_colony_rec->pop >= 32) {
        code = 4;
        return code;
    }
    if (job == JOB_FISHERMAN && has_building(BUILDING_DOCKS) == 0) {
        code = 13;
        return code;
    }
    if (job == JOB_TEACHER) {
        ni = job_count(JOB_TEACHER);
        if (has_building(BUILDING_UNIVERSITY) != 0) {
            if (ni >= 3) {
                code = 7;
                return code;
            }
        } else if (has_building(BUILDING_COLLEGE) != 0) {
            if (ni >= 2) {
                code = 8;
                return code;
            }
        } else if (has_building(BUILDING_SCHOOLHOUSE) != 0) {
            if (ni >= 1) {
                code = 9;
                return code;
            }
        }
        if (spec == JOB_COLONIST_ALT)
            spec = JOB_INDENTURED_SERVANT;
        if (g_spec_recs[spec].school > 3) {
            code = 16;
            return code;
        }
        if (g_spec_recs[spec].school == 3 && has_building(BUILDING_UNIVERSITY) == 0) {
            code = 18;
            return code;
        }
        if (g_spec_recs[spec].school == 2 && has_building(BUILDING_COLLEGE) == 0) {
            code = 17;
            return code;
        }
    }
    memset(counts, 0, 50);
    for (i = 0; g_cur_colony_rec->pop > i; i++) {
        if (i == colonist)
            continue;
        jv = get_job(i);
        counts[jv]++;
    }
    if (counts[job] >= 3 && job > 9) {
        code = 22;
        return code;
    }
    return code;
}

void sort_colonists_by_profession(void)
{
    char slot;
    DOS_LOCAL(uint8_t, nib, [0x20]);
    DOS_LOCAL(uint8_t, orderx, [0x20]);
    int16_t i;
    DOS_LOCAL(uint8_t, keys, [0x20]);
    DOS_LOCAL(uint8_t, spec, [0x20]);
    DOS_LOCAL(uint8_t, idx, [0x20]);

    if (g_cur_colony_rec->pop < 2)
        return;
    for (i = 0; i < g_cur_colony_rec->pop; i++) {
        idx[i] = i;
        spec[i] = g_cur_colony_rec->spec[i];
        nib[i] = get_progress(i);
        keys[i] = g_cur_colony_rec->jobs[i];
    }
    sort_pairs_by_key(g_cur_colony_rec->pop, (char *)(idx), keys);
    for (i = 0; i < g_cur_colony_rec->pop; i++)
        orderx[idx[i]] = i;
    for (i = 0; i < g_cur_colony_rec->pop; i++) {
        g_cur_colony_rec->spec[orderx[i]] = spec[i];
        g_cur_colony_rec->jobs[i] = keys[i];
        set_progress(orderx[i], nib[i]);
    }
    g_selected_colonist = orderx[g_selected_colonist];
    for (i = 0; i < 20; i++) {
        slot = g_cur_colony_rec->slots[i];
        if (slot >= 0)
            g_cur_colony_rec->slots[i] = orderx[slot];
    }
}

void make_building_table(void)
{
    int16_t jv;
    int16_t countw;
    DOS_LOCAL(int16_t, used, [5]);
    int16_t t;
    int16_t i;
    int16_t kindd;
    int16_t ri;
    int16_t base;
    DOS_LOCAL(int16_t, cls_sloti, [15]);
    int16_t cls;

    reset_building_sequence();
    for (i = 0; i < 15; i++) {
        g_site_slot[i] = -1;
        g_site_building[i] = -1;
        cls_sloti[i] = -1;
    }
    for (i = 0; i < 5; i++)
        used[i] = 0;
    for (i = 0; i < 5; i++)
        for (jv = 0; g_kind_count[i] > jv; jv++)
            g_site_kind[g_kind_base[i] + jv] = i;
    for (i = 0; i < 15; i++) {
        t = g_site_kind[i];
        base = g_kind_base[t];
        countw = g_kind_count[t];
        do {
            ri = rand_range(0, countw - 1) + base;
        } while (g_site_slot[ri] >= 0);
        g_site_slot[ri] = i;
    }
    for (i = 0; i < 42; i++) {
        cls = g_buildings[i].family;
        if (cls_sloti[cls] < 0) {
            kindd = g_buildings[i].kind;
            t = used[kindd]++;
            t += g_kind_base[kindd];
            cls_sloti[cls] = t;
        }
    }
    for (i = 0; i < 42; i++) {
        if (has_building(i) != 0 || i == BUILDING_STOCKADE) {
            cls = g_buildings[i].family;
            t = cls_sloti[cls];
            g_site_building[g_site_slot[t]] = i;
        }
    }
}

void compute_colony_screen(void)
{
    make_building_table();
}

void colony_load_backdrop(void)
{
    if (load_picture(LIT("COLONY"), g_europe_port, 1))
        fatal_error(-83, 2, 44, 0L, 0L);
}

void label_building(int16_t building, int16_t x, int16_t y, int16_t kind)
{
    DOS_LOCAL(char, bufs, [0x50]);
    int16_t lx;
    int16_t ly;
    int16_t wid;
    int16_t hgtd;
    int16_t boxwx;
    int16_t boxhx;
    int16_t tw;

    wid = g_label_w[kind];
    hgtd = g_label_h[kind];
    bufs[0] = 0;
    if (building >= 0) {
        if (has_building(building))
            say_string(bufs, g_buildings[building].name);
        if (kind == 3) {
            space_string(bufs);
            say_string(bufs, g_misc_words[MISC_OUTSIDE_COLONY]);
        }
    } else
        say_string(bufs, g_misc_words[MISC_TREES]);
    tw = text_width(0, g_font, bufs) - 1;
    boxwx = tw + 2;
    boxhx = 7;
    lx = ((wid >> 1) - (boxwx >> 1)) + x;
    ly = y;
    if (kind == 2 || kind == 4 || building < 0)
        ly += (hgtd >> 1) - (boxhx >> 1);
    lx = minimax(lx, 0, 199 - boxwx);
    fill_rect(lx, ly, boxwx, g_screen_port, boxhx, 0);
    text_colors(-1, 15, 15, 15);
    draw_text(&g_screen_port, lx + 1, ly + 1, (uint8_t *)(g_font), bufs, 0);
}

void label_cargo(int16_t goods)
{
    DOS_LOCAL(char, bufs, [0x50]);
    int16_t lx;
    int16_t ly;
    int16_t cx;
    int16_t boxwx;
    int16_t boxhx;
    int16_t tw;

    bufs[0] = 0;
    say_string(bufs, g_goods_name_word[goods]);
    space_string(bufs);
    open_string(bufs);
    say_number(bufs, g_cur_colony_rec->stock[goods]);
    space_string(bufs);
    say_string(bufs, g_misc_words[MISC_TONS]);
    close_string(bufs);
    cx = (goods * 19) + 10;
    tw = text_width(0, g_font, bufs) - 1;
    boxwx = tw + 2;
    lx = minimax(cx - (boxwx >> 1), 0, 305 - boxwx);
    ly = 193;
    boxhx = 7;
    fill_rect(lx, ly, boxwx, g_screen_port, boxhx, 0);
    text_colors(-1, 15, 15, 15);
    draw_text(&g_screen_port, lx + 1, ly + 1, (uint8_t *)(g_font), bufs, 0);
}

void label_map(int16_t cell)
{
    DOS_LOCAL(char, bufs, [0x50]);
    int16_t cols;
    int16_t cx;
    int16_t row;
    int16_t cyx;
    int16_t tx;
    DOS_LOCAL(int16_t, ty, );
    int16_t x;
    int16_t kinds;
    int16_t y;
    int16_t wv;
    int16_t hv;
    int16_t ext;

    if (cell < 0)
        return;
    cols = cell & 7;
    row = cell >> 3;
    if (g_grid_marks[cols][row] & 0x10)
        return;
    tx = g_cur_colony_rec->x + cols - 2;
    ty = g_cur_colony_rec->y + row - 2;
    kinds = terrain_at(tx, ty);
    bufs[0] = 0;
    if (kinds == TERRAIN_OCEAN && continent_at(tx, ty) != 1)
        say_string(bufs, g_misc_words[MISC_LAKE]);
    else
        say_terrain(bufs, kinds);
    if (map_get(tx, ty) & MAP0_RIVER) {
        strcat(bufs, LIT("/"));
        if (map_get(tx, ty) & MAP0_MAJOR_RIVER)
            say_string(bufs, g_feature_words[FEATURE_MAJOR_RIVER]);
        else
            say_string(bufs, g_feature_words[FEATURE_MINOR_RIVER]);
    }
    if (road_at(tx, ty) || (tx == 2 && ty == 2)) {
        strcat(bufs, LIT("/"));
        say_string(bufs, g_misc_words[MISC_ROAD]);
    }
    if (feature_get(tx, ty) & MAP1_PLOWED) {
        strcat(bufs, LIT("/"));
        say_string(bufs, g_misc_words[MISC_PLOWED]);
    }
    cx = (cols * 24) + 212;
    cyx = (row * 24) + 8;
    ext = text_width(0, g_font, bufs) - 1;
    wv = ext + 2;
    x = cx - (wv >> 1);
    y = cyx;
    x = minimax(x, 200, 320 - wv);
    hv = 7;
    fill_rect(x, y, wv, g_screen_port, hv, 0);
    text_colors(-1, 15, 15, 15);
    draw_text(&g_screen_port, x + 1, y + 1, (uint8_t *)(g_font), bufs, 0);
}

void colony_restore(int16_t x, int16_t y, int16_t w, int16_t h)
{
    port_blit(x, y, w, g_europe_port, g_screen_port, h);
}

void generate_colony_base_map(void)
{
    int16_t iw;
    int16_t countx;
    int16_t r;
    int16_t xk;
    int16_t yk;
    int16_t u2;

    g_map_center_x = g_cur_colony_rec->x;
    g_map_center_y = g_cur_colony_rec->y;
    redraw_map_in_mode(g_cur_colony_rec->nation, colony_map_status());
    DrawColonies();
    DrawVillages();
    shade_blit(g_europe_port, g_europe_port, 0, 0, 200, 8, 80, 80);
    countx = g_ring_tile_count[colony_map_status() - 1];
    for (iw = 0; iw < countx; iw++) {
        xk = g_cur_colony_rec->x + g_ring_dx[iw];
        yk = g_cur_colony_rec->y + g_ring_dy[iw];
        if (on_map(xk, yk)) {
            if (g_cur_colony_rec->nation >= 4
                || (site_get(xk, yk) & ((int16_t)(0x10 << g_cur_colony_rec->nation)))) {
                r = resource_at(xk, yk);
                if (r != -1) {
                    u2 = g_ring_dy[iw] * 24 + 60;
                    draw_icon(r + 90, (IconSheet__v2 *)(g_map_icons), &g_europe_port,
                              g_ring_dx[iw] * 24 + 252, u2);
                }
            }
        }
    }
}

void draw_colony_map(int16_t redraw)
{
    int16_t marke;
    int16_t iconw;
    int16_t xi;
    int16_t tx;
    int16_t tye;
    int16_t yj;
    int16_t amount;
    DOS_LOCAL(int16_t, goods, );
    DOS_LOCAL(int16_t, colx, );
    int16_t iwx;
    DOS_LOCAL(int16_t, row, );
    int16_t job;
    int16_t unit;
    int16_t colonist;

    g_draw_labels = g_show_icon_counts;
    colx = 200;
    fill_rect_wood(g_screen_port, colx, 8, 120, 120, g_map_frame_colour);
    colony_restore(224, 32, 72, 72);
    frame_rect(199, 7, 320, g_screen_port, 128, 0);
    frame_rect(223, 31, 296, g_screen_port, 104, 0);
    for (row = 0; row < 5; row++) {
        for (colx = 0; colx < 5; colx++) {
            xi = (colx * 24) + 200;
            yj = (row * 24) + 8;
            if (colx == 0 || row == 0 || colx == 4 || row == 4)
                continue;
            marke = (uint8_t)g_grid_marks[colx][row];
            if (marke & 0x40)
                frame_rect(xi, yj, xi + 23, g_screen_port, yj + 23, 12);
            if (marke == 0 && g_tile_tribe[colx][row] >= 0)
                draw_icon(109, (IconSheet__v2 *)(g_icons), &g_screen_port, xi + 8, yj + 4);
            if (marke & 0x80) {
                tx = g_cur_colony_rec->x + colx - 2;
                tye = g_cur_colony_rec->y + row - 2;
                unit = top_unit_in_square(tx, tye);
                while (unit >= 0 && unit_type_of(unit).attack <= 1)
                    unit = next_unit(unit);
                if (unit >= 0)
                    piece_draw(unit, 224, xi + 4, yj + 4, 16, 100);
            }
            if (marke & 8) {
                draw_icon_row(23, g_center_food, g_center_food, xi, yj, 24, 16, 0, 0);
                if (g_center_kind >= 0)
                    draw_icon_row(g_center_kind + 23, g_center_amount, g_center_amount, xi, yj + 13, 24, 16,
                                  0, 0);
            }
            amount = compute_yield(colx, row, &goods, 1);
            iconw = goods + 23;
            colonist = get_field(colx, row);
            job = get_job(colonist);
            if (job == JOB_FISHERMAN)
                iconw = 58;
            if (amount > 0)
                draw_icon_row(iconw, amount, amount, xi, yj, 24, amount > 2 ? 16 : 24, 0, 0);
            else if (goods >= 0) {
                iwx = g_icons->icon[goods + 23].w;
                draw_icon(iconw, (IconSheet__v2 *)(g_icons), &g_screen_port,
                          xi + (((int16_t)(0x10 - iwx)) >> 1), yj + 1);
                draw_icon(65, (IconSheet__v2 *)(g_icons), &g_screen_port, xi, yj);
            }
            if (goods >= 0)
                piece_icon_draw(get_icon(colonist), xi + 12, yj + 6, 3);
            if (g_scout_visit != 0)
                continue;
            colonist = get_field(colx, row);
            if (g_selected_colonist == colonist && (g_dragging == 0 || g_colony_drag_mode != CAREA_COLONISTS))
                frame_rect(xi, yj, xi + 23, g_screen_port, yj + 23, 10);
            if ((((g_panel_toggle != 0 || g_dragging != 0) && g_panel_mode == CPANEL_MAP)
                 || (g_dragging != 0 && g_colony_drag_mode == CAREA_COLONISTS
                     && get_field(g_cell_col, g_cell_row) == (char)g_row_colonist))
                && colx == g_cell_col && row == g_cell_row)
                frame_rect(xi, yj, xi + 23, g_screen_port, yj + 23, 15);
        }
    }
    g_draw_labels = 0;
    if (redraw != 0)
        screen_update(200, 8, 200, 8, 120, 120);
}

void colony_draw_title(int16_t refresh)
{
    DOS_LOCAL(char, bufs, [0x50]);
    int16_t region;
    int16_t i;

    if ((g_cur_colony_rec->nation >= NATION_EUROPEAN_COUNT || !nation_is_human(g_cur_colony_rec->nation))
        && g_scout_visit == 0 && g_debug_mode == 0) {
        bufs[0] = 0;
        say_binary(bufs, g_cur_colony_rec->ai_flags);
        space_string(bufs);
        for (i = 0; i < 4; i++) {
            if (i == 1)
                say_string(bufs, g_goods_name_word[g_cur_colony_rec->wanted_goods]);
            else
                say_number(bufs, (&g_cur_colony_rec->ai_idle_turns)[i]);
            space_string(bufs);
        }
        say_string(bufs, g_misc_words[MISC_LOCATION]);
        space_string(bufs);
        region = land_region_at(g_cur_colony_rec->x, g_cur_colony_rec->y);
        say_number(bufs, region);
        colon_string(bufs);
        say_number(bufs, g_region_state[g_cur_colony_rec->nation][region]);
    } else {
        strcpy(bufs, g_cur_colony_rec->name);
        period_string(bufs);
        space_string(bufs);
        say_string(bufs, g_season_word[g_game.season]);
        comma_string(bufs);
        say_number(bufs, g_game.year);
        period_string(bufs);
    }
    _fstrcat(bufs, strings(g_ctitle_word[CTITLE_GOLD]));
    space_string(bufs);
    say_my_bucks(g_cur_colony_rec->nation, bufs);
    DrawAnyMessage(refresh, bufs);
}

void draw_fort(int16_t x, int16_t y, int16_t count)
{
    int16_t n2;
    int16_t sel;
    DOS_LOCAL(int16_t, ad, );
    int16_t pic;
    int16_t colonist;
    int16_t slotx;
    DOS_LOCAL(int16_t, bi, );
    int16_t step;
    int16_t ux;

    n2 = 0;
    slotx = 3;
    step = compute_icon_row(103, count, count, &x, y, g_slot_span[slotx], g_slot_span[slotx], &ad, &bi, 2);
    for (ux = top_unit_in_square(g_cur_colony_rec->x, g_cur_colony_rec->y); ux >= 0; ux = next_unit(ux)) {
        if (is_colonist(ux) != 0) {
            n2++;
            if (g_tile_colonists < n2)
                continue;
            job_of_unit(ux);
            colonist = guy_number_of_unit(ux);
            pic = get_icon(colonist);
            piece_icon_draw(pic, x, y, 7);
            if (g_dragging != 0 && g_colony_drag_mode == CAREA_COLONISTS)
                sel = g_row_colonist;
            else
                sel = g_selected_colonist;
            if (sel == colonist)
                frame_rect(x - 1, y + 1, (x + g_icons->icon[pic].w) + 2, g_screen_port,
                           y + g_icons->icon[pic].h, 10);
            x += step;
        }
    }
}

void draw_individual(int16_t job, int16_t x, int16_t y, int16_t slot)
{
    int16_t sel;
    DOS_LOCAL(int16_t, ad, );
    int16_t nx;
    int16_t pick;
    int16_t i;
    DOS_LOCAL(int16_t, shift, );
    int16_t steps;

    nx = job_count(job);
    steps = compute_icon_row(job + 82, nx, nx, &x, y, g_slot_span[slot], g_slot_span[slot], &ad, &shift, 2);
    for (i = 0; i < g_cur_colony_rec->pop; i++) {
        if (get_job(i) == job) {
            pick = get_icon(i);
            piece_icon_draw(pick, x, y + 1, 7);
            if (g_dragging != 0 && g_colony_drag_mode == CAREA_COLONISTS)
                sel = g_row_colonist;
            else
                sel = g_selected_colonist;
            if (i == sel)
                frame_rect(x - 1, y + 2, (x + g_icons->icon[pick].w) + 2, g_screen_port,
                           (y + g_icons->icon[pick].h) + 1, 10);
            x += steps;
        }
    }
}

int16_t output_of_building(int16_t building, int16_t *kind_out, int16_t *pic_out, int16_t *extra_out)
{
    int16_t amount;
    int16_t pic;
    int16_t kind;
    int16_t u2;
    int16_t extra;
    int16_t job;

    amount = 0;
    kind = -1;
    pic = 0;
    extra = 0;
    if (building == BUILDING_PRINTING_PRESS || building == BUILDING_NEWSPAPER) {
        amount = g_bells_extra;
        pic = 63;
    } else if (building == BUILDING_STABLES) {
        amount = g_prod[GOODS_HORSES];
        pic = 31;
    } else {
        job = job_of_building(building);
        u2 = job >= 0 ? guys_at_building(building) : -1;
        if (u2 >= 0) {
            switch (job) {
            case JOB_DISTILLER:
            case JOB_TOBACCONIST:
            case JOB_WEAVER:
            case JOB_FUR_TRADER:
            case JOB_BLACKSMITH:
            case JOB_GUNSMITH:
                kind = job;
                pic = job + 23;
                break;
            case JOB_CARPENTER:
                kind = 16;
                pic = 55;
                break;
            case JOB_PREACHER:
                kind = 17;
                pic = 57;
                break;
            case JOB_STATESMAN:
                kind = 18;
                pic = 63;
                break;
            }
            if (kind > 0)
                amount = g_prod[kind];
            if (job == JOB_STATESMAN)
                amount -= g_bells_extra;
        }
    }
    if (kind_out != 0)
        *kind_out = kind;
    if (pic_out != 0)
        *pic_out = pic;
    if (extra_out != 0)
        *extra_out = extra;
    return amount;
}

void draw_a_building(int16_t building, int16_t x, int16_t y, int16_t kind)
{
    int16_t amount;
    DOS_LOCAL(int16_t, marked, );
    DOS_LOCAL(char, bufx, [0x50]);
    int16_t yoff;
    int16_t workers;
    int16_t pic_id;
    int16_t count;
    DOS_LOCAL(int16_t, pic, );
    int16_t job;
    DOS_LOCAL(int16_t, out_kind, );

    yoff = 0;
    g_draw_labels = g_show_icon_counts;
    pic_id = building + 1;
    if (building == BUILDING_STOCKADE && has_building(BUILDING_STOCKADE) == 0)
        pic_id = 17;
    if (building == BUILDING_WAREHOUSE || building == BUILDING_STABLES) {
        if (has_building(BUILDING_WAREHOUSE) != 0) {
            if (has_building(BUILDING_STABLES) != 0)
                pic_id = 48;
        } else
            pic_id = 47;
    }
    draw_icon(pic_id, (IconSheet__v2 *)(g_building_icons), &g_screen_port, x, y);
    job = job_of_building(building);
    if (building == BUILDING_WAREHOUSE && has_building(BUILDING_STABLES) != 0)
        building = BUILDING_STABLES;
    if (job >= 0 || building == BUILDING_PRINTING_PRESS || building == BUILDING_NEWSPAPER
        || building == BUILDING_STABLES) {
        workers = guys_at_building(building);
        amount = output_of_building(building, &out_kind, &pic, &marked);
        if (building == BUILDING_STABLES)
            yoff = 9;
        if (amount != 0)
            draw_icon_row(pic, amount, amount, g_kind_out_x[kind] + x, g_kind_out_y[kind] + yoff + y,
                          g_kind_out_w[kind], g_kind_out_w[kind], marked, 0);
        if (workers != 0) {
            if (workers > 0) {
                if (base_building(building) == BUILDING_SCHOOLHOUSE)
                    draw_individual(job, g_kind_row_x[kind] + x, g_kind_row_y[kind] + y, kind);
                else
                    draw_individual(job, g_kind_row_x[kind] + x, g_kind_row_y[kind] + y, kind);
            } else if (base_building(building) == BUILDING_STOCKADE)
                draw_fort(g_kind_row_x[kind] + x, g_kind_row_y[kind] + y, 0 - workers);
        }
    }
    if (building == BUILDING_STABLES && has_building(BUILDING_WAREHOUSE) != 0)
        building = BUILDING_WAREHOUSE;
    count = 0;
    if (building == BUILDING_WAREHOUSE)
        count = g_cur_colony_rec->warehouses;
    if (building == BUILDING_CAPITOL)
        count = g_cur_colony_rec->capitols;
    if (count > 1) {
        itoa(count, bufx, 10);
        draw_string(bufx, (g_label_w[kind] >> 1) + x - 1, (g_label_h[kind] >> 1) + y - 3, 15);
    }
    g_draw_labels = 0;
}

void draw_a_tree(int16_t x, int16_t y, int16_t kind)
{
    int16_t id;

    id = g_site_ground[kind];
    if (id != 0)
        draw_icon(id, (IconSheet__v2 *)(g_building_icons), &g_screen_port, x, y);
}

void draw_buildings(int16_t redraw)
{
    int16_t building;
    int16_t x;
    int16_t i;
    int16_t y;
    int16_t kind;

    frame_rect(-1, 7, 199, g_screen_port, 128, 0);
    fill_rect_parch(g_screen_port, 0, 8, 199, 120, 7);
    for (i = 0; i < 15; i++) {
        building = g_site_building[i];
        x = g_site_pos[i].x;
        y = g_site_pos[i].y + 8;
        kind = g_site_kind[i];
        if (building >= 0)
            draw_a_building(building, x, y, kind);
        else
            draw_a_tree(x, y, kind);
    }
    if (redraw != 0)
        screen_update(0, 8, 0, 8, 199, 120);
}

void draw_colonists(int16_t redraw)
{
    int16_t fish_eatenj;
    DOS_LOCAL(char, buf, [0x50]);
    int16_t extras;
    int16_t tories;
    int16_t limit;
    int16_t total;
    int16_t colour;
    int16_t x;
    int16_t tx;
    int16_t fish_surplus;
    int16_t popk;
    int16_t y;
    int16_t count;
    int16_t pic;
    int16_t tory_pcti;
    DOS_LOCAL(int16_t, budget, );
    int16_t sol;
    int16_t rebels;
    int16_t is;
    int16_t fcolour;
    int16_t step;

    colony_restore(0, 130, 120, 48);
    popk = g_cur_colony_rec->pop + g_tile_colonists;
    x = 1;
    y = 143;
    total = 0;
    for (is = 0; is < popk; is++) {
        get_job(is);
        pic = get_icon(is);
        total += g_icons->icon[pic].w;
    }
    g_portrait_gap = 2;
    extras = 4;
    if (g_tile_colonists == 0)
        extras = 0;
    while ((int16_t)((g_portrait_gap * (popk - 1)) + (total + extras)) >= 96)
        g_portrait_gap--;
    x++;
    y--;
    budget = 0;
    for (is = 0; is < popk; is++) {
        get_job(is);
        pic = get_icon(is);
        draw_icon(pic, (IconSheet__v2 *)(g_icons), &g_screen_port, x, y);
        if (g_scout_visit == 0) {
            if (g_selected_colonist == is) {
                if (g_panel_mode == CPANEL_COLONISTS && g_dragging == 0)
                    fcolour = 15;
                else
                    fcolour = 10;
                if ((g_panel_mode != CPANEL_COLONISTS || g_panel_toggle != 0 || g_mouse_held != 0)
                    && (g_dragging == 0 || g_colony_drag_mode != CAREA_COLONISTS))
                    frame_rect(x - 1, y + 1, x + g_icons->icon[pic].w, g_screen_port,
                               y + g_icons->icon[pic].h, fcolour);
            }
            if (g_row_colonist == is && g_dragging != 0 && g_panel_mode == CPANEL_COLONISTS
                && g_colony_drag_mode == CAREA_COLONISTS)
                frame_rect(x - 1, y + 1, x + g_icons->icon[pic].w, g_screen_port, y + g_icons->icon[pic].h,
                           15);
        }
        step = g_icons->icon[pic].w + g_portrait_gap;
        if (step < 1)
            budget += (int16_t)(1 - step);
        step = max(step, 1);
        while (step > 1 && budget > 0) {
            step--;
            budget--;
        }
        x += step;
        if (g_cur_colony_rec->pop - 1 == is)
            x += 4;
    }
    g_draw_labels = g_show_icon_counts;
    y = 163;
    reset_multi_icon();
    if (g_deficit[GOODS_FOOD] == 0) {
        fish_eatenj = min(g_fish_food, g_consumption[GOODS_FOOD]);
        fish_surplus = max((int16_t)(g_fish_food - fish_eatenj), 0);
        add_multi_icon(16407, g_consumption[GOODS_FOOD], g_consumption[GOODS_FOOD] - fish_eatenj);
        count = g_prod[GOODS_FOOD] - g_consumption[GOODS_FOOD];
        add_multi_icon(16407, count, count - fish_surplus);
    } else {
        add_multi_icon(16407, g_prod[GOODS_FOOD], g_prod[GOODS_FOOD] - g_fish_food);
        if (g_deficit[GOODS_FOOD] != 0)
            add_multi_icon(0x8017, g_deficit[GOODS_FOOD], 0);
    }
    if (g_prod[PROD_CROSSES] != 0)
        add_multi_icon(57, g_prod[PROD_CROSSES], 0);
    if (g_prod[PROD_BELLS] != 0)
        add_multi_icon(63, g_prod[PROD_BELLS], 0);
    draw_multi_icon_row(2, y, 118, 4);
    sol = colony_rebel();
    tory_pcti = 100 - sol;
    tories = ((int16_t)((g_cur_colony_rec->pop * (100 - sol)) + 50)) / 100;
    rebels = g_cur_colony_rec->pop - tories;
    y = 132;
    limit = 10 - g_game.difficulty;
    if (g_cur_colony_rec->nation >= NATION_EUROPEAN_COUNT || !nation_is_human(g_cur_colony_rec->nation))
        limit = 50;
    colour = 15;
    if (tories >= limit)
        colour = 4;
    if ((int16_t)(limit * 2) <= tories)
        colour = 12;
    if (sol != 0) {
        draw_icon(ICON_SOL_FLAG, (IconSheet__v2 *)(g_icons), &g_screen_port, 2, y);
        x = g_icons->icon[ICON_SOL_FLAG].w + 2;
        itoa(sol, buf, 10);
        percent_string(buf);
        space_string(buf);
        open_string(buf);
        say_number(buf, rebels);
        close_string(buf);
        draw_string(buf, x, y + 1, colour);
    }
    if (tory_pcti != 0) {
        itoa(tory_pcti, buf, 10);
        percent_string(buf);
        space_string(buf);
        open_string(buf);
        say_number(buf, tories);
        close_string(buf);
        x = 0x75 - g_icons->icon[ICON_TORY_FLAG].w;
        tx = x - text_width(0, g_font, buf);
        draw_string(buf, tx, y + 1, colour);
        draw_icon(ICON_TORY_FLAG, (IconSheet__v2 *)(g_icons), &g_screen_port, x, y);
    }
    g_draw_labels = 0;
    if (redraw)
        screen_update(0, 130, 0, 130, 120, 48);
}

void draw_make_list(void)
{
    int16_t shortfall;
    int16_t i;
    int16_t y;
    DOS_LOCAL(int16_t, goods, );

    g_draw_labels = g_show_icon_counts;
    y = 134;
    reset_multi_icon();
    for (i = 0; i <= 7; i++) {
        goods = i;
        if (g_prod[i] != 0 && goods != GOODS_LUMBER && goods != GOODS_FOOD)
            add_multi_icon(goods + 23, g_prod[i] + g_deficit[i], g_deficit[i]);
    }
    draw_multi_icon_row(213, y, 89, 2);
    y += 14;
    reset_multi_icon();
    for (i = 8; i <= 15; i++) {
        shortfall = 0;
        if (g_goods_input[i] >= 0)
            shortfall = g_shortfall[g_goods_input[i]];
        if (g_prod[i] != 0 || shortfall != 0)
            add_multi_icon(i + 23, max((int16_t)g_prod[i], shortfall), shortfall);
    }
    draw_multi_icon_row(213, y, 89, 2);
    y += 14;
    reset_multi_icon();
    if ((uint16_t)(g_prod[GOODS_LUMBER]) > (uint16_t)(g_consumption[GOODS_LUMBER])) {
        if (g_consumption[GOODS_LUMBER] != 0)
            add_multi_icon(28, g_consumption[GOODS_LUMBER], 0);
        add_multi_icon(28, g_prod[GOODS_LUMBER] - g_consumption[GOODS_LUMBER], 0);
    } else {
        if (g_prod[GOODS_LUMBER] != 0)
            add_multi_icon(28, g_prod[GOODS_LUMBER], 0);
        if (g_deficit[GOODS_LUMBER] != 0)
            add_multi_icon(0x801c, g_deficit[GOODS_LUMBER], 0);
    }
    if ((uint16_t)(g_prod[PROD_HAMMERS]) != (uint16_t)(g_shortfall[GOODS_LUMBER]))
        add_multi_icon(55, g_prod[PROD_HAMMERS] - g_shortfall[GOODS_LUMBER], 0);
    if (g_shortfall[GOODS_LUMBER] != 0)
        add_multi_icon(0x8037, g_shortfall[GOODS_LUMBER], 0);
    draw_multi_icon_row(213, y, 89, 4);
    g_draw_labels = 0;
}

void draw_colony_units(void)
{
    int16_t dy;
    DOS_LOCAL(int16_t, tools, );
    char *name;
    int16_t bwi;
    int16_t first;
    int16_t bhj;
    int16_t colw;
    DOS_LOCAL(char, buf, [0x50]);
    int16_t x0;
    int16_t nk;
    int16_t y;
    int16_t row;
    int16_t xd;
    int16_t dx;
    int16_t ux;
    int16_t ty;
    int16_t per_row;
    int16_t colour;

    if (g_scout_visit != 0) {
        buf[0] = 0;
        get_production_cost(g_cur_colony_rec->item, &tools);
        name = get_production_name(g_cur_colony_rec->item);
        if (name != 0)
            _fstrcat(buf, name);
        draw_centered(buf, 211, 91, 132, 57);
    } else
        draw_centered(strings(g_cmisc_word[1]), 211, 91, 132, 57);
    y = 158;
    xd = x0 = 213;
    dx = 18;
    per_row = 5;
    bhj = bwi = 16;
    dy = nk = row = colw = 0;
    first = top_unit_in_square(g_cur_colony_rec->x, g_cur_colony_rec->y);
    for (ux = first; ux >= 0; ux = next_unit(ux)) {
        if (unit_type_of(ux).holds != 0)
            continue;
        ty = y;
        if (row == 0)
            piece_draw(ux, 0, xd, ty, 16, 100);
        else
            draw_icon_scaled(unit_icon(ux), (IconSheet__v2 *)(g_icons), &g_screen_port, xd + (bwi >> 1),
                             (ty + bhj) - 1, 35);
        if (g_tile_sel == nk) {
            colour = 10;
            if (g_dragging != 0 && g_colony_drag_mode == CAREA_MISC)
                colour = 15;
            if (g_panel_mode == CPANEL_UNITS && g_panel_toggle != 0)
                colour = 15;
            if (colour != 0 && g_scout_visit == 0)
                frame_rect(xd - 1, (y - dy) - 1, xd + bwi, g_screen_port, y + bhj, colour);
        }
        xd += dx;
        colw++;
        if (colw >= per_row) {
            colw = 0;
            row++;
            if (row >= 3)
                break;
            if (row == 1)
                y = 152;
            else
                y = 144;
            xd = 213;
            per_row = 17;
            bwi = 3;
            bhj = dx = 5;
            dy = 1;
        }
        nk++;
    }
}

void colony_button_size(int16_t word, int16_t *w, int16_t *h)
{
    int16_t tw;
    int16_t th;

    tw = text_width_far(strings(word));
    th = g_font->height - 1;
    *w = tw + 6;
    *h = th + 4;
}

void colony_draw_button(int16_t word, int16_t x, int16_t y, int16_t flags)
{
    char lightx;
    uint8_t ink;
    int16_t faced;
    DOS_LOCAL(int16_t, w, );
    DOS_LOCAL(int16_t, h, );
    char dark;
    int16_t sx;
    int16_t sy;

    switch (flags & 1) {
    case 0:
        ink = 15;
        faced = -1;
        dark = 57;
        lightx = 48;
        break;
    default:
        ink = 0;
        faced = 15;
        dark = 48;
        lightx = 57;
        break;
    }
    colony_button_size(word, &w, &h);
    sx = x + 3;
    sy = y + 2;
    hline(x, (x + w) - 1, (y + h) - 1, g_screen_port, lightx);
    vline((x + w) - 1, y, (y + h) - 1, g_screen_port, lightx);
    hline(x, (x + w) - 1, y, g_screen_port, dark);
    vline(x, y, (y + h) - 1, g_screen_port, dark);
    if (faced >= 0)
        fill_rect(x + 1, y + 1, w - 2, g_screen_port, h - 2, faced);
    draw_string(strings(word), sx, sy, ink);
}

void colony_draw_buttons(void)
{
    int16_t down;

    down = -1;
    if (g_dragging != 0 && g_colony_drag_mode == CAREA_MISC)
        down = g_pressed_button;
    colony_restore(216, 138, 30, 9);
    colony_restore(270, 138, 30, 9);
    if (g_cur_colony_rec->item >= 0)
        colony_draw_button(g_ctitle_word[2], 216, 138, (down == 0) & 1);
    colony_draw_button(g_ctitle_word[3], 270, 138, (down == 1) & 1);
}

void colony_draw_exit_button(void)
{
    if (g_dragging == 0 || g_colony_drag_mode != CAREA_MISC) {
        colony_restore(270, 138, 30, 9);
        colony_draw_button(g_ctitle_word[3], 270, 138, ((g_panel_toggle == 0) & 1) | 2);
        screen_update(270, 138, 270, 138, 30, 9);
    }
}

void draw_production(void)
{
    DOS_LOCAL(int16_t, tools, );
    char *name;
    DOS_LOCAL(char, buf, [0x50]);
    int16_t per;
    int16_t x;
    int16_t cost;
    int16_t have;
    int16_t y;
    int16_t row;
    int16_t filled;
    int16_t maxrowsj;
    int16_t rows;
    int16_t sw2;
    int16_t sh2;
    int16_t percoli;
    int16_t colour;

    buf[0] = 0;
    cost = get_production_cost(g_cur_colony_rec->item, &tools);
    name = get_production_name(g_cur_colony_rec->item);
    if (name != 0)
        _fstrcat(buf, name);
    draw_centered(buf, 211, 91, 132, 57);
    colony_draw_buttons();
    sw2 = g_icons->icon[55].w;
    per = 90 / ((int16_t)(sw2 + 1));
    maxrowsj = 4;
    sh2 = g_icons->icon[55].h >> 1;
    percoli = per;
    rows = ((int16_t)(cost - 1)) / per + 1;
    if (rows > maxrowsj) {
        rows = maxrowsj;
        percoli = ((int16_t)(cost - 1)) / rows + 1;
    }
    have = g_cur_colony_rec->hammers;
    x = 212;
    y = 146;
    for (row = 0; row < rows; row++) {
        filled = min(have, percoli);
        draw_icon_row(55, percoli, filled, x, y, 89, 0, 0, 1);
        have -= filled;
        y += sh2;
    }
    if (tools != 0) {
        buf[0] = 0;
        open_string(buf);
        say_string(buf, g_misc_words[MISC_REQUIRES]);
        space_string(buf);
        say_number(buf, tools);
        space_string(buf);
        say_string(buf, g_goods_name_word[GOODS_TOOLS]);
        close_string(buf);
        colour = g_cur_colony_rec->stock[GOODS_TOOLS] < tools ? 15 : 7;
        draw_centered(buf, 211, 91, 170, colour);
    }
}

void compute_colony_cargo_box(int16_t n, int16_t *px, int16_t *py, int16_t *pw, int16_t *ph)
{
    *px = (n * 12) + 127;
    *py = 165;
    *pw = 10;
    *ph = 22;
}

void draw_colony_ships(int16_t redraw)
{
    DOS_LOCAL(char, bufs, [0x50]);
    int16_t wj;
    int16_t amount;
    int16_t hk;
    int16_t nv;
    DOS_LOCAL(int16_t, cx, );
    DOS_LOCAL(int16_t, cy, );
    DOS_LOCAL(int16_t, rowiv, );
    int16_t iwx;
    int16_t i;
    int16_t base;
    DOS_LOCAL(int16_t, m1, );
    int16_t per_row;
    char colour;
    int16_t uj;
    int16_t py;
    int16_t px;
    int16_t goodss;
    DOS_LOCAL(int16_t, m2, );

    colony_restore(121, 130, 84, 48);
    if (g_carrier_count == 0) {
        draw_centered(strings(g_misc_words[MISC_NO_SHIPS_IN_PORT]), 121, 84, 132, 57);
        for (i = 0; i < 6; i++) {
            compute_colony_cargo_box(i, &cx, &cy, &m1, &m2);
            draw_icon(123, (IconSheet__v2 *)(g_icons), &g_screen_port, cx, cy);
        }
    } else {
        bufs[0] = 0;
        say_string(bufs, g_misc_words[MISC_LOADING]);
        colon_string(bufs);
        uj = nth_cargo_vessel(g_selected_carrier);
        _fstrcat(bufs, strings(unit_type_of(uj).name));
        draw_centered(bufs, 121, 84, 132, 57);
        cy = 147;
        px = cx = 130;
        per_row = 4;
        hk = wj = 16;
        for (i = rowiv = nv = 0; g_carrier_count > i; i++) {
            uj = nth_cargo_vessel(i);
            py = cy;
            if (unit_is_ship(uj) && rowiv == 0) {
                py--;
                if (i != 0)
                    py--;
            }
            if (rowiv == 0)
                piece_draw(uj, 0, px, py, 16, 100);
            else
                draw_icon_scaled(unit_type_of(uj).icon, (IconSheet__v2 *)(g_icons), &g_screen_port,
                                 px + (wj >> 1), (py + hk) - 1, 25);
            if (g_selected_carrier == i || g_carrier_highlight == i) {
                colour = 0;
                if (g_selected_carrier == i)
                    colour = 10;
                if (g_dragging != 0 && g_colony_drag_mode == CAREA_SHIPS && g_cargo_drag_flag == 0)
                    colour = 15;
                if (g_panel_mode == CPANEL_SHIPS && g_panel_toggle != 0 && g_carrier_highlight == i)
                    colour = 15;
                if (colour != 0 && g_scout_visit == 0)
                    frame_rect(px - 1, py - 1, px + wj, g_screen_port, py + hk, colour);
            }
            px += rowiv == 0 ? 18 : 5;
            nv++;
            if (nv >= per_row) {
                nv = 0;
                rowiv++;
                if (rowiv > 1)
                    break;
                px = 124;
                cy = 139;
                per_row = 16;
                wj = 3;
                hk = 4;
            }
        }
        uj = nth_cargo_vessel(g_selected_carrier);
        for (i = 0; i < 6; i++) {
            compute_colony_cargo_box(i, &cx, &cy, &m1, &m2);
            if (unit_type_of(uj).holds > i) {
                goodss = get_cargo(uj, i);
                amount = get_cargo_amount(uj, i);
                if (goodss >= 0) {
                    base = amount >= 100 ? 23 : 39;
                    iwx = g_icons->icon[base + goodss].w;
                    draw_icon(base + goodss, (IconSheet__v2 *)(g_icons), &g_screen_port,
                              (((((int16_t)(m1 - 1)) >> 1) - (iwx >> 1)) + cx) + 1, cy);
                }
            } else
                draw_icon(123, (IconSheet__v2 *)(g_icons), &g_screen_port, cx, cy);
        }
    }
    if (redraw != 0)
        screen_update(121, 130, 121, 130, 84, 48);
}

void draw_miscellaneous(int16_t redraw)
{
    colony_restore(211, 130, 91, 48);
    switch (g_colony_mode) {
    case CMODE_GOODS:
        draw_make_list();
        break;
    case CMODE_UNITS:
        draw_colony_units();
        break;
    case CMODE_BUILDING:
        draw_production();
        break;
    }
    if (redraw != 0)
        screen_update(211, 130, 211, 130, 91, 48);
}

void market_frame(int16_t goods, int16_t colour)
{
    int16_t x;

    x = (goods * 19) + 1;
    if (g_scout_visit == 0)
        frame_rect(x - 1, 179, x + 18, g_screen_port, 199, colour);
}

void draw_market(int16_t redraw)
{
    int16_t c1n;
    int16_t twx;
    DOS_LOCAL(char, num, [0x14]);
    DOS_LOCAL(char, buf, [0x50]);
    int16_t c3n;
    int16_t colx;
    int16_t hundredsj;
    int16_t iy;
    int16_t remv;
    int16_t tx;
    int16_t ty;
    int16_t ie;
    int16_t xw;

    colony_restore(0, 179, 320, 21);
    colx = 1;
    iy = 181;
    for (ie = 0; ie < GOODS_COUNT; ie++) {
        xw = colx - (g_icons->icon[ie + 23].w >> 1) + 9;
        draw_icon(ie + 23, (IconSheet__v2 *)(g_icons), &g_screen_port, xw, iy);
        buf[0] = 0;
        itoa(g_cur_colony_rec->stock[ie], num, 10);
        strcat(buf, num);
        ty = 194;
        twx = text_width(0, g_font, buf) + 1;
        tx = (colx - (twx >> 1)) + 9;
        hundredsj = g_cur_colony_rec->stock[ie] / 100;
        remv = g_cur_colony_rec->stock[ie] % 100;
        c1n = 148;
        c3n = 61;
        if (has_building(BUILDING_CUSTOM_HOUSE) != 0 && custom_sell(ie) != 0
            && !(rule(RULE_CUSTOM_HOUSE_OBEYS_BOYCOTTS) && custom_held(ie))) /* opencol: held, not sold */
            c3n = 10;
        if (ie != GOODS_FOOD && get_warehouse() < g_cur_colony_rec->stock[ie]) {
            c1n = 12;
            c3n = 4;
        }
        if (hundredsj > 0) {
            itoa(hundredsj, buf, 10);
            tx = draw_string(buf, tx + 1, ty, c1n);
            buf[0] = 0;
            append_number_padded(buf, remv, 2);
            tx = draw_string(buf, tx, ty, c3n);
        } else {
            itoa(remv, buf, 10);
            tx = draw_string(buf, tx + 1, ty, c3n);
        }
        colx += 19;
    }
    for (ie = 0; ie < GOODS_COUNT; ie++) {
        if (g_colony_market_goods == ie) {
            market_frame(ie, 10);
            if (g_dragging != 0 && g_colony_drag_mode == CAREA_MARKET)
                market_frame(ie, 14);
            if (g_panel_mode == CPANEL_MARKET && g_panel_toggle != 0 && g_colony_market_locked == 0)
                market_frame(ie, 14);
        }
    }
    draw_string(strings(g_misc_words[MISC_EXIT_2]), 306, 179, 15);
    if (redraw != 0)
        screen_update(0, 179, 0, 179, 320, 21);
}

void icon_box_size(int16_t n, int16_t icon, int16_t *w, int16_t *h, int16_t *total)
{
    *w = g_icons->icon[icon].w;
    *h = g_icons->icon[icon].h;
    *total = ((*h + 2) * n) - 2;
}

void draw_mode_buttons(int16_t sel, int16_t n, int16_t icon)
{
    DOS_LOCAL(int16_t, total, );
    int16_t x;
    int16_t i;
    DOS_LOCAL(int16_t, h2, );
    DOS_LOCAL(int16_t, w, );
    int16_t y;

    icon_box_size(n, icon, &w, &h2, &total);
    for (i = 0; i < n; i++) {
        x = 303;
        y = ((h2 + 2) * i) + 132;
        if (sel == i) {
            frame_rect(x, y, (x + w) - 1, g_screen_port, (y + h2) - 1, 63);
            draw_icon(icon + i, (IconSheet__v2 *)(g_icons), &g_screen_port, x + 1, y + 1);
        } else {
            frame_rect(x + 1, y + 1, x + w, g_screen_port, y + h2, 63);
            draw_icon(icon + i, (IconSheet__v2 *)(g_icons), &g_screen_port, x, y);
        }
    }
}

void draw_mode_panel(int16_t redraw, int16_t hover)
{
    colony_restore(303, 132, 17, 45);
    if (g_scout_visit == 0)
        draw_mode_buttons(hover != 0 ? g_hover_mode : g_colony_mode, 3, 68);
    if (redraw != 0)
        screen_update(303, 132, 303, 132, 17, 45);
}

void colony_panels_reset(int16_t redraw)
{
    DRAW_SURVEY("colony_panels_reset");
    compute_colony_parameters(); /* updates: the colony's yields, its colonists' order (draw_check.h) */
    sort_colonists_by_profession();
    generate_colony_base_map();
    colony_restore(0, 0, 320, 200);
    colony_draw_title(0);
    draw_colony_map(0);
    draw_colonists(0);
    draw_market(0);
    draw_mode_panel(0, 0);
    draw_colony_ships(0);
    draw_miscellaneous(0);
    draw_buildings(0);
    if (redraw != 0)
        screen_update(0, 0, 0, 0, 320, 200);
}

/* the colony screen's panels as colony_panels_reset draws them, changing nothing (draw_check.h) */
void colony_screen_draw(void)
{
    PURE_DRAW("colony_screen_draw");
    colony_panels_reset(1);
}

void colony_reload_screen(void)
{
    PageScope page; /* opencol: the wide view: a page (canvas.h), as europe_reload_screen */
    DRAW_SURVEY("colony_reload_screen");
    colony_load_backdrop();
    colony_panels_reset(1);
}

void colony_cursor_update(void)
{
    g_panel_toggle = !g_panel_toggle;
    switch (g_panel_mode) {
    case CPANEL_COLONISTS:
        draw_colonists(1);
        break;
    case CPANEL_MAP:
        if (g_map_locked == 0)
            draw_colony_map(1);
        break;
    case CPANEL_MARKET:
        if (g_colony_market_locked == 0)
            draw_market(1);
        break;
    case CPANEL_UNITS:
        draw_miscellaneous(1);
        break;
    case CPANEL_SHIPS:
        draw_colony_ships(1);
        break;
    }
    if (g_colony_mode == CMODE_BUILDING && (g_cur_colony_rec->status & 0x80) != 0)
        colony_draw_exit_button();
}

void colony_change_selected(void)
{
    DRAW_SURVEY("colony_change_selected");
    g_panel_toggle = 1;
    compute_colony_dynamic(); /* an update (draw_check.h) */
    draw_colonists(1);
    draw_buildings(1);
    draw_colony_map(1);
    draw_miscellaneous(1);
    draw_colony_ships(1);
    draw_market(1);
    colony_draw_title(1);
    if (draw_may_ask() && (g_game.game_flags & GAMEFLAG_TUTORIAL) && !(g_game.tutorial_flags & 0x10)
        && (g_deficit[GOODS_FOOD] != 0 || g_shortfall[GOODS_FOOD] != 0)) {
        show_text_dialog(LIT("TUTORIAL16"));
        g_game.tutorial_flags |= 0x10;
    }
    g_colony_blink_time = get_ticks() + 20;
    g_colony_hint_time = get_ticks() + 8;
}

void colony_refresh_panels(void)
{
    DRAW_SURVEY("colony_refresh_panels");
    g_panel_toggle = 1;
    compute_colony_dynamic(); /* an update (draw_check.h) */
    draw_colonists(1);
    draw_buildings(1);
    draw_colony_map(1);
    draw_mode_panel(1, 0);
    draw_miscellaneous(1);
    draw_colony_ships(1);
    draw_market(1);
    colony_draw_title(1);
    g_colony_blink_time = get_ticks() + 20;
}

void viceroy_activate_message_2(int16_t kind, int32_t ms)
{
    ActivateMessage(kind, ms);
    DrawAnyMessage(1, 0L);
}

void AddCMessageToMessage(int16_t idx)
{
    AddToMessage(g_colony_message_words[idx]);
}

void colony_error(int16_t idx, int32_t ms)
{
    CancelMessage(1);
    AddCMessageToMessage(idx);
    viceroy_activate_message_2(3, ms);
}

void map_goods_flag_message(int16_t goods, int16_t unused, int16_t flag)
{
    CancelMessage(1);
    if (flag != 0)
        AddCMessageToMessage(15);
    else
        AddCMessageToMessage(16);
    AddToMessage(g_goods_name_word[goods]);
    viceroy_activate_message_2(1, 0L);
}

void arm_indians(int16_t col, int16_t row)
{
    g_pending_flag = 1;
    g_pending_col = col;
    g_pending_row = row;
}

int16_t try_to_set_job(int16_t colonist, int16_t job)
{
    int16_t skill;
    int16_t land;
    int16_t shown;
    DOS_LOCAL(char, name, [0x50]);
    int16_t r;
    int16_t ans;
    int16_t worth;
    DosPopup__v1 *popup;
    int16_t x;
    int16_t oldjob;
    int16_t fault;
    int16_t cy;
    int16_t newc;

    r = 1;
    oldjob = get_job(colonist);
    skill = get_specialty(colonist);
    shown = job;
    if (shown == JOB_DRAGOON)
        shown = JOB_SOLDIER;
    fault = job_change_legal(colonist, job);
    switch (fault) {
    case JCHG_KEEP_STOCKADE:
        popm(LIT("KEEPSTOCKADE"), DUDE_COLONY);
        break;
    case JCHG_BUILDING_FULL:
        popm(LIT("MORETHANTHREE"), DUDE_COLONY);
        break;
    case 2:
        show_text_dialog(LIT("ONE_ENTER"));
        break;
    case 1:
        show_text_dialog(LIT("ONE_LEAVE"));
        break;
    case JCHG_FULL:
        set_name_slot(0, g_cur_colony_rec->name);
        popm(LIT("FULL"), DUDE_COLONY);
        break;
    case JCHG_ABANDON:
        _fstrcpy(g_name_slots[0], g_cur_colony_rec->name);
        strcpy(name, LIT("ABANDON"));
        if (g_nation_colony_count[g_cur_colony_rec->nation] < 2 && g_game.year > 1575)
            strcat(name, LIT("2"));
        if (DECIDE(Ask(Q_ABANDON_COLONY).nation(g_cur_colony_rec->nation).colony(g_cur_colony_idx),
                   popm(name, DUDE_COLONY))
            == 1)
            fault = JCHG_OK;
        break;
    case 5:
        skill = get_specialty(colonist);
        if (skill == JOB_COLONIST_ALT)
            _fstrcpy(name, strings(g_misc_words[MISC_NONE]));
        else
            _fstrcpy(name, strings(g_spec_recs[skill].name));
        strupr(name);
        _fstrcpy(g_name_slots[0], name);
        _fstrcpy(name, strings(g_spec_recs[shown].name));
        strupr(name);
        _fstrcpy(g_name_slots[1], name);
        if (popm(LIT("GRADUATE"), DUDE_COLONY) == 1)
            fault = JCHG_OK;
        break;
    case 6:
    case 14:
    case 15:
        _fstrcpy(name, strings(g_spec_recs[shown].name));
        strupr(name);
        _fstrcpy(g_name_slots[0], name);
        strcpy(name, LIT("DROPOUT"));
        if (fault == 14)
            strcpy(name, LIT("NOMATCH"));
        if (fault == 15)
            strcpy(name, LIT("NOSCHOOL"));
        if (popm(name, DUDE_COLONY) == 1)
            fault = JCHG_OK;
        break;
    case JCHG_UNIVERSITY_FULL:
        popm(LIT("UNIV3"), DUDE_COLONY);
        break;
    case JCHG_COLLEGE_FULL:
        popm(LIT("COLLEGE2"), DUDE_COLONY);
        break;
    case JCHG_SCHOOL_FULL:
        popm(LIT("SCHOOL1"), DUDE_COLONY);
        break;
    case JCHG_NOT_EXPERT:
        popm(LIT("NOTEACHER"), DUDE_COLONY);
        break;
    case JCHG_NEED_COLLEGE:
        skill = get_specialty(colonist);
        popup_say(0, g_spec_recs[skill].name);
        popm(LIT("NEEDCOLLEGE"), DUDE_COLONY);
        break;
    case JCHG_NEED_UNIVERSITY:
        skill = get_specialty(colonist);
        popup_say(0, g_spec_recs[skill].name);
        popm(LIT("NEEDUNIVERSITY"), DUDE_COLONY);
        break;
    case 12:
        popm(LIT("ASSEMBLY"), DUDE_COLONY);
        break;
    case 11:
        popm(LIT("TOWNHALL"), DUDE_COLONY);
        break;
    case 10:
        popm(LIT("MEETINGHALL"), DUDE_COLONY);
        break;
    case JCHG_NO_DOCKS:
        popm(LIT("NODOCKS"), DUDE_NAVAL);
        break;
    case JCHG_SIEGE:
        popm(LIT("SIEGE"), DUDE_MILITARY);
        break;
    }
    if (fault != JCHG_OK) {
        g_pending_flag = 0;
        return r;
    }
    if (g_pending_flag != 0) {
        land = g_tile_tribe[g_pending_col][g_pending_row];
        if (land >= 0 && (get_treaty(land, g_cur_colony_rec->nation) & TREATY_PEACE)) {
            popup_say(0, get_adjective(land));
            x = g_cur_colony_rec->x + g_pending_col - 2;
            cy = g_cur_colony_rec->y + g_pending_row - 2;
            find_close_village(x, cy, -1, -1);
            set_tribe(land - 4);
            worth = village_bribe(g_cur_settlement, g_cur_colony_rec->nation, x, cy);
            set_text_arg_l(1, (int32_t)worth);
            g_popup_tribe = g_cur_tribe;
            popup = (DosPopup__v1 *)(text_dialog_plain(g_popup_game_txt, LIT("INDIANLAND"), 0));
            if (popup != 0) {
                if (check_gold(g_cur_colony_rec->nation) < (int32_t)worth)
                    Popup_grey((DosPopup *)(popup), 2, 1);
                ans = DECIDE(Ask(Q_WORK_CLAIMED_LAND)
                                 .nation(g_cur_colony_rec->nation)
                                 .colony(g_cur_colony_idx)
                                 .party(land)
                                 .amount(worth),
                             Popup_exec((DosPopup *)(popup)));
                Popup_dtor(popup);
                if (ans == 1) {
                    g_pending_flag = 0;
                    return r;
                }
                if (ans == 2) {
                    subtract_gold(g_cur_colony_rec->nation, (int32_t)worth);
                    g_cur_tribe_rec->count++;
                    g_tile_tribe[g_pending_col][g_pending_row] = -1;
                    set_indian(g_pending_col, g_pending_row, 1);
                    popi(LIT_AT("INDIANBRIBE", 0x0c8d), g_cur_tribe);
                }
            }
        }
    }
    if (job >= 9 && g_cur_colony_rec->pop > colonist)
        pick_up_colonist(colonist);
    newc = set_job(colonist, job);
    if ((job == JOB_MISSIONARY || job == JOB_PREACHER) && job == skill)
        sound_play(SOUND_AMEN);
    if ((g_game.game_flags & GAMEFLAG_TUTORIAL) && !(g_game.hint_flags & TUT_SHOWN_7)
        && (int16_t)g_cur_colony_rec->pop >= 3 && has_building(BUILDING_STOCKADE) == 0) {
        set_name_slot(0, g_cur_colony_rec->name);
        popm(LIT("TUTORIAL7"), DUDE_MILITARY);
        g_game.hint_flags |= TUT_SHOWN_7;
    }
    if (oldjob >= JOB_COLONIST)
        g_colony_c24 = newc;
    else if (job >= 19)
        g_colony_c24 = -1;
    g_row_colonist = g_selected_colonist = newc;
    if (g_cur_colony_rec->pop == 0)
        g_open_flag = 0;
    r = 0;
    g_pending_flag = 0;
    return r;
}

void colony_select_profession(int16_t unit_roles_only)
{
    DOS_LOCAL(int16_t, job, );
    DOS_LOCAL(int16_t, pages, );
    int16_t verdict;
    int16_t available;
    DOS_LOCAL(int16_t, job_good, [25]);
    DOS_LOCAL(int16_t, stock_deltav, [0x10]);
    DOS_LOCAL(uint8_t, input_amount, [0x10]);
    DosPopup__v1 *popup_;
    int16_t pagess;
    DOS_LOCAL(int16_t, choicex, );
    DOS_LOCAL(char, text, [0x50]);
    DOS_LOCAL(int16_t, final_job, );
    int16_t amount;
    int16_t has_specn;
    int16_t per_page;
    DOS_LOCAL(int16_t, cell_kind, );
    int16_t specialtyx;
    DOS_LOCAL(int16_t, cell_x, );
    int16_t c24flagd;
    int16_t skip;
    int16_t on_fieldw;
    DOS_LOCAL(int16_t, cell_amountd, [9]);
    DosFont *font;
    DOS_LOCAL(int16_t, old_job, );
    int16_t range_start;
    int16_t units_flag;
    DOS_LOCAL(int16_t, job_amountn, [25]);
    int16_t promotex;
    int16_t range_counti;
    int16_t input_counte;
    DOS_LOCAL(int16_t, selected_specialtyw, );
    int16_t remainings;
    DOS_LOCAL(int16_t, id, );
    DOS_LOCAL(int16_t, cell_y, );
    DOS_LOCAL(int16_t, cursor, );
    int16_t unit;
    DOS_LOCAL(int16_t, inputsk, [3]);
    int16_t jt;

    c24flagd = on_fieldw = units_flag = 0;
    for (;;) { /* again after the Colonopedia */
        if (g_cur_colony_rec->pop <= g_selected_colonist && g_cur_colony_rec->pop >= 32)
            units_flag = unit_roles_only = 1;
        has_specn = 1;
        if (any_spec(get_specialty(g_selected_colonist)) == 0)
            has_specn = 0;
        g_panel_toggle = 0;
        colony_cursor_update();
        if (unit_roles_only != 0) {
            range_start = 19;
            range_counti = 6;
        } else {
            range_start = 0;
            range_counti = 25;
        }
        job = get_job(g_selected_colonist);
        memset(stock_deltav, 0, 32);
        input_counte = job_cargo(inputsk, job);
        for (id = 0; id < input_counte; id++) {
            if (inputsk[id] == 14) {
                unit = nth_unit_with_job(g_selected_colonist - g_cur_colony_rec->pop);
                stock_deltav[14] += (uint8_t)g_units[unit].hold.w.tools;
            } else if (inputsk[id] == 0) {
            } else
                stock_deltav[inputsk[id]] += 50;
        }
        for (id = 0; id < 16; id++)
            g_cur_colony_rec->stock[id] += stock_deltav[id];
        memset(input_amount, 0, 16);
        amount = g_cur_colony_rec->stock[GOODS_TOOLS] / 20;
        input_amount[14] = minimax(amount * 20, 20, 100);
        input_amount[15] = input_amount[8] = 50;
        if (unit_roles_only != 0 && job < range_start)
            available++;
        available = 0;
        for (id = range_start; id < (int16_t)(range_start + range_counti); id++) {
            if (job_available(id) != 0 || id == job)
                available++;
        }
        promotex = 0;
        if (g_cur_colony_rec->pop <= g_selected_colonist && (job == JOB_SOLDIER || job == JOB_DRAGOON)) {
            unit = nth_unit_with_job(g_selected_colonist - g_cur_colony_rec->pop);
            if (g_units[unit].type == UNIT_CONTINENTAL_ARMY || g_units[unit].type == UNIT_CONTINENTAL_CAVALRY)
                promotex = 1;
        }
        g_menu_active = 1;
        if (g_cur_colony_rec->pop <= g_selected_colonist) {
            unit = nth_unit_with_job(g_selected_colonist - g_cur_colony_rec->pop);
            place_in_stack(unit);
        }
        if (units_flag == 0) {
            if (colonist_find(g_selected_colonist, &cell_x, &cell_y) != 0) {
                on_fieldw = 1;
                for (id = 0; id <= 8; id++) {
                    g_selected_colonist = set_job(g_selected_colonist, id);
                    cell_amountd[id] = compute_yield(cell_x, cell_y, &cell_kind, 0);
                }
            }
            for (id = 0; id < 19; id++) {
                pick_up_colonist(g_selected_colonist);
                g_selected_colonist = set_job(g_selected_colonist, id);
                if (id < 9) {
                    job_good[id] = id < 8 ? id : 0;
                    if (preassign_colonist_to_field(g_selected_colonist, id) != 0)
                        job_amountn[id] = 0;
                    else
                        job_amountn[id] = g_best_job_amount;
                } else {
                    job_amountn[id] = compute_colonist_yield(g_selected_colonist, &job_good[id]);
                    if (id == JOB_STATESMAN) {
                        if (has_father(g_cur_colony_rec->nation, FATHER_THOMAS_JEFFERSON) != 0)
                            job_amountn[id] += job_amountn[id] >> 1;
                        if (has_father(g_cur_colony_rec->nation, FATHER_THOMAS_PAINE) != 0)
                            job_amountn[id] +=
                                (int16_t)(g_nations[g_cur_colony_rec->nation].tax * job_amountn[id]) / 100;
                        if (has_building(BUILDING_NEWSPAPER) != 0)
                            job_amountn[id] <<= 1;
                        else if (has_building(BUILDING_PRINTING_PRESS) != 0)
                            job_amountn[id] += job_amountn[id] >> 1;
                    }
                }
            }
        }
        if (on_fieldw != 0)
            set_field(cell_x, cell_y, g_selected_colonist);
        if (job == JOB_PIONEER) {
            g_cur_colony_rec->stock[GOODS_TOOLS] -= stock_deltav[14];
            stock_deltav[14] = 0;
        }
        g_selected_colonist = set_job(g_selected_colonist, job);
        pages = 0;
        pagess = 1;
        per_page = 25;
        font = g_font;
        if (available > 13) {
            if (available > 16) {
                pagess = 2;
                per_page = 16;
            }
        }
        do {
            popup_ = (DosPopup__v1 *)(popup_create(2048, font));
            if (popup_ == 0) {
                g_menu_active = 0;
                return;
            }
            popup_->flags |= 1;
            popup_->list_rows = 8;
            Popup_set_width((DosPopup *)(popup_), 190);
            text[0] = 0;
            say_string(text, g_ctitle_word[CTITLE_SELECT_A_PROFESSION_FOR]);
            specialtyx = get_specialty(g_selected_colonist);
            space_string(text);
            if (specialtyx == JOB_COLONIST_ALT)
                specialtyx = JOB_COLONIST;
            say_string(text, g_spec_recs[specialtyx].expert);
            old_job = get_job(g_selected_colonist);
            if (old_job != specialtyx && old_job != JOB_COLONIST) {
                open_string(text);
                say_string(text, g_spec_recs[old_job].name);
                close_string(text);
            }
            colon_string(text);
            Popup_string((DosPopup *)(popup_), text);
            skip = pages * per_page;
            cursor = range_start;
            while (skip > 0) {
                while (job_available(cursor) == 0 && cursor != job)
                    cursor++;
                cursor++;
                skip--;
            }
            while (job_available(cursor) == 0 && cursor != job)
                cursor++;
            id = cursor;
            remainings = per_page;
            if (pagess > 1 && pages > 0)
                Popup_item((DosPopup *)(popup_), strings(g_ctitle_word[CTITLE_MORE]), 98);
            if (has_specn != 0 && pages == 0 && unit_roles_only == 0)
                Popup_item((DosPopup *)(popup_), strings(g_misc_words[MISC_CLEAR_SPECIALTY]), 97);
            if (unit_roles_only != 0 && pages == 0 && job < range_start) {
                text[0] = 0;
                say_string(text, g_spec_recs[job].name);
                Popup_item((DosPopup *)(popup_), text, job + 1);
                if (selected_specialtyw == job)
                    Popup_hilite((DosPopup *)(popup_), job + 1, 1);
                Popup_set_active((DosPopup *)(popup_), job + 1);
            }
            do {
                verdict = job_available(id);
                if (id == job)
                    verdict = -2;
                if (verdict != 0) {
                    text[0] = 0;
                    say_string(text, g_spec_recs[id].name);
                    strcat(text, LIT("|   "));
                    if (id < 19 && id != 18) {
                        strcat(text, LIT(" = "));
                        if (on_fieldw != 0 && id <= 8) {
                            say_number(text, cell_amountd[id]);
                            strcat(text, LIT_AT("/", 0x0cac));
                        }
                        say_number(text, job_amountn[id]);
                        space_string(text);
                        say_string(text, g_goods_name_word[job_good[id]]);
                    }
                    input_counte = job_cargo(inputsk, id);
                    if (input_counte >= 0 && id != job) {
                        for (jt = 0; jt < input_counte; jt++) {
                            space_string(text);
                            open_string(text);
                            amount = input_amount[inputsk[jt]];
                            say_number(text, amount);
                            space_string(text);
                            _fstrcat(text, strings(g_goods_name_word[inputsk[jt]]));
                            close_string(text);
                        }
                    }
                    Popup_item((DosPopup *)(popup_), text, id + 1);
                    selected_specialtyw = get_specialty(g_selected_colonist);
                    if (verdict == -1)
                        Popup_grey((DosPopup *)(popup_), id + 1, 1);
                    else if (id == selected_specialtyw || (id == 23 && selected_specialtyw == JOB_SOLDIER))
                        Popup_hilite((DosPopup *)(popup_), id + 1, 1);
                    if (id == job)
                        Popup_set_active((DosPopup *)(popup_), id + 1);
                    remainings--;
                }
                id++;
            } while (remainings > 0 && id < 25);
            if (pagess > 1 && pages == 0)
                Popup_item((DosPopup *)(popup_), strings(g_ctitle_word[CTITLE_MORE]), 98);
            g_popup_help = 1;
            choicex = Popup_exec((DosPopup *)(popup_));
            Popup_dtor(popup_);
            popup_ = 0;
            if (choicex == 98)
                pages = 1 - pages;
            if (g_dialog_help_used != 0 && choicex == 97)
                choicex = 98;
        } while (choicex == 98);
        if (g_dialog_help_used != 0) {
            g_dialog_help_used = 0;
            if (choicex > 0) {
                id = 0;
                do {
                    g_cur_colony_rec->stock[id] -= stock_deltav[id];
                } while (++id < 16);
                pedia_show(choicex - 1);
                colony_reload_screen();
                continue;
            }
        }
        break;
    }
    for (id = 0; id < 16; id++)
        g_cur_colony_rec->stock[id] -= stock_deltav[id];
    g_menu_active = 0;
    if (choicex == 97) {
        popup_say(0, g_spec_recs[selected_specialtyw].expert);
        if (DECIDE(Ask(Q_EXPERT_LOSES_SKILL).nation(g_cur_colony_rec->nation).colony(g_cur_colony_idx),
                   popm(LIT("LOBOTOMIZE"), DUDE_COLONY))
            == 1)
            set_specialty(g_selected_colonist, JOB_COLONIST_ALT);
        final_job = job;
    } else if (choicex > 0) {
        final_job = choicex - 1;
        if (try_to_set_job(g_selected_colonist, final_job) == 0 && job >= JOB_INDOOR_FIRST
            && final_job < JOB_INDOOR_FIRST)
            preassign_colonist_to_field(g_selected_colonist, final_job);
    } else {
        final_job = job;
        g_selected_colonist = set_job(g_selected_colonist, job);
    }
    if (promotex != 0 && (final_job == JOB_SOLDIER || final_job == JOB_DRAGOON)) {
        unit = nth_unit_with_job(g_selected_colonist - g_cur_colony_rec->pop);
        if (final_job == JOB_SOLDIER)
            g_units[unit].type = UNIT_CONTINENTAL_ARMY;
        else
            g_units[unit].type = UNIT_CONTINENTAL_CAVALRY;
    }
    colony_change_selected();
    if (c24flagd != 0)
        g_colony_c24 = g_selected_colonist;
    else if (final_job >= JOB_COLONIST)
        g_colony_c24 = -1;
    g_menu_active = 0;
    if (popup_ != 0)
        Popup_dtor(popup_);
}

void colony_map_click(void)
{
    int16_t tx;
    int16_t ty;
    int16_t job;
    int16_t ok;

    if (g_grid_marks[g_cell_col][g_cell_row] == 0) {
        if (get_field(g_cell_col, g_cell_row) == -1) {
            arm_indians(g_cell_col, g_cell_row);
            job = get_job(g_selected_colonist);
            if (job >= JOB_INDOOR_FIRST || job == JOB_FARMER || job == JOB_FISHERMAN) {
                tx = g_cur_colony_rec->x + g_cell_col - 2;
                ty = g_cur_colony_rec->y + g_cell_row - 2;
                if (terrain_is_ocean(tx, ty) != 0)
                    ok = !try_to_set_job(g_selected_colonist, JOB_FISHERMAN);
                else
                    ok = !try_to_set_job(g_selected_colonist, JOB_FARMER);
            } else {
                ok = !try_to_set_job(g_selected_colonist, job);
            }
            if (ok != 0) {
                pick_up_colonist(g_selected_colonist);
                set_field(g_cell_col, g_cell_row, g_selected_colonist);
            }
        } else {
            if (get_field(g_cell_col, g_cell_row) != (char)g_selected_colonist)
                g_selected_colonist = get_field(g_cell_col, g_cell_row);
            else
                colony_select_profession(0);
        }
    }
    colony_change_selected();
}

int16_t colony_mouse_area(void)
{
    int16_t area;

    area = 20;
    if (mouse_in_rect(200, 8, 120, 120)) {
        area = 1;
        return area;
    }
    if (mouse_in_rect(305, 179, 15, 21)) {
        area = 9;
        return area;
    }
    if (mouse_in_rect(0, 130, 120, 48)) {
        area = 0;
        return area;
    }
    if (mouse_in_rect(0, 8, 199, 120)) {
        area = 2;
        return area;
    }
    if (mouse_in_rect(303, 132, 17, 45)) {
        area = 3;
        return area;
    }
    if (mouse_in_rect(0, 179, 305, 21)) {
        area = 5;
        return area;
    }
    if (mouse_in_rect(211, 130, 91, 48)) {
        area = 4;
        return area;
    }
    if (mouse_in_rect(121, 130, 84, 48)) {
        area = 8;
        return area;
    }
    if (mouse_in_rect(0, 0, 320, 7))
        area = 10;
    return area;
}

int16_t which_colonist(void)
{
    int16_t found;
    DOS_LOCAL(int16_t, carry, );
    int16_t xj;
    int16_t pic;
    int16_t total;
    int16_t w;
    DOS_LOCAL(int16_t, i, );
    int16_t done;

    total = g_cur_colony_rec->pop + g_tile_colonists;
    found = total - 1;
    xj = 2;
    i = carry = done = 0;
    for (; done == 0 && i < total; i++) {
        pic = get_icon(i);
        w = g_icons->icon[pic].w + g_portrait_gap;
        if (w < 1)
            carry += (int16_t)(1 - w);
        w = max(w, 1);
        while (w > 1 && carry > 0) {
            w--;
            carry--;
        }
        xj += w;
        if (g_cur_colony_rec->pop - 1 == i)
            xj += 4;
        if (g_mouse_x < xj) {
            found = i;
            done = 1;
        }
    }
    return found;
}

void drag_colonist(int16_t colonist)
{
    drag_start(get_icon(colonist), 1, (IconSheet__v1 *)(g_icons));
    g_drag_active = 1;
    g_colony_drag_mode = CDRAG_COLONIST;
    g_row_colonist = g_selected_colonist = colonist;
    colony_change_selected();
}

void drag_goods(int16_t goods, int16_t amount)
{
    int16_t base;

    base = amount >= 100 ? 23 : 39;
    drag_start(base + goods, 0, (IconSheet__v1 *)(g_icons));
    g_drag_active = 1;
    g_colony_drag_mode = CDRAG_GOODS;
}

void drag_end(void)
{
    if (g_drag_active != 0) {
        drag_stop(1, g_cursor_sprite);
        g_drag_active = 0;
    }
}

void colony_mouse_colonists(void)
{
    DOS_LOCAL(int16_t, col2, );
    DOS_LOCAL(int16_t, row, );
    int16_t spec;
    int16_t ci;

    ci = which_colonist();
    if (g_colony_drag_mode == CDRAG_COLONIST) {
        if (g_mouse_clicked != 0 && g_drag_moved != 0)
            colony_select_profession(0);
        return;
    }
    if (g_row_colonist != ci || g_panel_mode != CPANEL_COLONISTS) {
        g_panel_mode = CPANEL_COLONISTS;
        g_row_colonist = ci;
        if (colonist_find(ci, &col2, &row) != 0) {
            g_cell_col = col2;
            g_cell_row = row;
        }
        colony_change_selected();
        if (g_mouse_pressed == 0)
            g_drag_armed = 0;
    }
    if (g_dragging != 0 && g_mouse_right == 0 && g_drag_armed != 0 && get_ticks() >= g_colony_hint_time)
        drag_colonist(g_row_colonist);
    if (g_mouse_clicked != 0 && colony_mouse_area() == CAREA_COLONISTS) {
        /* (&g_selected_colonist)[1] is g_row_colonist (DS:0x8d7e): the pair is one array here,
         * so this read is not merged with the store's reload. */
        if ((&g_selected_colonist)[1] != g_selected_colonist)
            g_selected_colonist = g_row_colonist;
        else if (g_mouse_right == 0)
            colony_select_profession(0);
        colony_change_selected();
        if (g_mouse_right != 0) {
            spec = get_specialty(g_selected_colonist);
            if (spec == JOB_COLONIST_ALT)
                spec = JOB_COLONIST;
            pedia_show(spec);
            colony_reload_screen();
        }
    }
}

void custom_house(void)
{
    DosPopup__v1 *popup;
    int16_t i;

    popup = (DosPopup__v1 *)(text_dialog_plain(g_popup_game_txt, LIT("CUSTOM"), 0));
    if (popup != 0) {
        for (i = 0; i < GOODS_COUNT; i++) {
            if (rule(RULE_CUSTOM_HOUSE_OBEYS_BOYCOTTS) && custom_held(i)) {
                /* opencol: a good the rule option keeps in store, "Muskets (Boycott)" as the Europe
                 * screen says it */
                char label[0x50];
                label[0] = 0;
                say_string(label, g_goods_name_word[i]);
                space_string(label);
                open_string(label);
                say_string(label, g_misc_words[MISC_BOYCOTT]);
                close_string(label);
                Popup_item((DosPopup *)(popup), label, i + 1);
            } else
                Popup_item((DosPopup *)(popup), strings(g_goods_name_word[i]), i + 1);
            set_flag_bit(i + 1, custom_sell(i));
        }
        Popup_exec((DosPopup *)(popup));
        for (i = 0; i < GOODS_COUNT; i++)
            custom_set(i, test_check_mask(i + 1));
    }
    colony_refresh_panels();
    if (popup != 0)
        Popup_dtor(popup);
}

void colony_mouse_buildings(void)
{
    DOS_LOCAL(int16_t, building, );
    int16_t bx0;
    int16_t colonist = 0;
    int16_t by0;
    DOS_LOCAL(int16_t, slot, );
    int16_t id;
    int16_t workers;
    DOS_LOCAL(int16_t, jobs, );
    int16_t kind;

    slot = building = -1;
    if (colony_mouse_area() != CAREA_BUILDINGS)
        return;
    for (id = 0; id < 15 && building < 0; id++) {
        bx0 = g_site_pos[id].x;
        by0 = g_site_pos[id].y + 8;
        kind = g_site_kind[id];
        if (mouse_in_rect(bx0, by0, g_label_w[kind], g_label_h[kind])) {
            building = g_site_building[id];
            if (g_mouse_held == 0) {
                g_label_shown = 1;
                if ((uint8_t)building != g_labelled_building) {
                    g_labelled_building = building;
                    draw_buildings(0);
                    label_building(building, bx0, by0, kind);
                    screen_update(0, 8, 0, 8, 199, 120);
                    return;
                }
                return;
            }
            if (building >= 0) {
                jobs = job_of_building(building);
                if (jobs >= 0) {
                    workers = guys_at_building(building) > 0 ? guys_at_building(building)
                                                             : (int16_t)(~guys_at_building(building) + 1);
                    slot = in_icon_row(jobs + 82, workers, workers, g_kind_row_x[kind] + bx0,
                                       g_kind_row_y[kind] + by0, g_slot_span[kind], g_slot_span[kind], 2);
                    if (base_building(building) == BUILDING_STOCKADE) {
                        if (slot >= 0)
                            colonist = g_cur_colony_rec->pop + slot;
                    } else if (slot >= 0)
                        colonist = nth_guy_in_job(jobs, slot);
                }
            }
        }
    }
    if (building < 0)
        return;
    if (g_colony_drag_mode == CDRAG_COLONIST) {
        if (g_mouse_clicked != 0 && jobs >= 0) {
            if (jobs == JOB_SOLDIER) {
                if (get_job(g_selected_colonist) < 19)
                    colony_select_profession(1);
            } else {
                try_to_set_job(g_selected_colonist, jobs);
                colony_change_selected();
            }
        }
        return;
    }
    if (g_dragging != 0 && slot >= 0) {
        if (g_row_colonist != colonist) {
            g_panel_mode = CPANEL_COLONISTS;
            g_row_colonist = colonist;
            if (g_mouse_pressed == 0)
                g_drag_armed = 0;
            colony_change_selected();
        } else if (g_drag_armed != 0 && g_mouse_right == 0 && get_ticks() >= g_colony_hint_time)
            drag_colonist(colonist);
    }
    if (g_mouse_clicked == 0)
        return;
    if (slot >= 0) {
        if (g_selected_colonist != colonist) {
            g_row_colonist = g_selected_colonist = colonist;
            colony_change_selected();
        } else if (g_mouse_right == 0)
            colony_select_profession(0);
        if (g_mouse_right != 0) {
            jobs = get_specialty(g_selected_colonist);
            if (jobs == JOB_COLONIST_ALT)
                jobs = 19;
            pedia_show(jobs);
            colony_reload_screen();
        }
    } else if (g_mouse_right != 0) {
        pedia_building(building);
        colony_reload_screen();
    } else if (jobs >= 0) {
        if (jobs == JOB_SOLDIER)
            colony_select_profession(1);
        else {
            try_to_set_job(g_selected_colonist, jobs);
            colony_change_selected();
        }
    } else if (base_building(building) == BUILDING_CUSTOM_HOUSE)
        custom_house();
}

void colony_mouse_map(void)
{
    int16_t cell;
    int16_t ok;
    int16_t rx;
    int16_t ry;
    int16_t coln;
    int16_t job;
    char who;
    int16_t row;

    rx = min((int16_t)(g_mouse_x - 200), 119);
    ry = min((int16_t)(g_mouse_y - 8), 119);
    coln = rx / 24;
    row = ry / 24;
    if (coln == 0 || row == 0 || coln == 4 || row == 4)
        return;
    if (g_colony_drag_mode == CDRAG_COLONIST) {
        if (g_mouse_clicked == 0)
            return;
        if (get_field(coln, row) >= 0)
            return;
        if (g_grid_marks[coln][row] == 0) {
            g_cell_col = coln;
            g_cell_row = row;
            arm_indians(coln, row);
            job = get_job(g_selected_colonist);
            if (job >= JOB_INDOOR_FIRST || job == JOB_FISHERMAN || job == JOB_FARMER) {
                coln = g_cur_colony_rec->x + g_cell_col - 2;
                row = g_cur_colony_rec->y + g_cell_row - 2;
                if (terrain_is_ocean(coln, row) != 0)
                    ok = !try_to_set_job(g_selected_colonist, JOB_FISHERMAN);
                else
                    ok = !try_to_set_job(g_selected_colonist, JOB_FARMER);
            } else
                ok = !try_to_set_job(g_selected_colonist, job);
            if (ok != 0) {
                pick_up_colonist(g_selected_colonist);
                set_field(g_cell_col, g_cell_row, g_selected_colonist);
            }
            colony_change_selected();
            return;
        }
        return;
    }
    if (g_mouse_held == 0) {
        g_map_locked = 1;
        cell = (row << 3) + coln;
        if ((uint8_t)cell != g_labelled_cell) {
            g_labelled_cell = cell;
            draw_colony_map(0);
            label_map(cell);
            screen_update(200, 8, 200, 8, 120, 120);
            return;
        }
        return;
    }
    if (g_cell_col != coln || g_cell_row != row || g_panel_mode != CPANEL_MAP) {
        g_panel_mode = CPANEL_MAP;
        g_cell_col = coln;
        g_cell_row = row;
        if (g_mouse_pressed == 0)
            g_drag_armed = 0;
        colony_change_selected();
    }
    if (g_dragging != 0 && g_mouse_right == 0 && g_drag_armed != 0 && get_ticks() >= g_colony_hint_time
        && (who = get_field(coln, row)) >= 0)
        drag_colonist(who);
    if (g_mouse_clicked == 0)
        return;
    if (colony_mouse_area() != CAREA_MAP)
        return;
    if (g_mouse_right == 0) {
        colony_map_click();
        return;
    }
    if (g_grid_marks[coln][row] == 16)
        return;
    row += g_cur_colony_rec->y - 2;
    coln += g_cur_colony_rec->x - 2;
    pedia_terrain(terrain_at(coln, row));
    colony_reload_screen();
}

void colony_mouse_buttons(void)
{
    uint8_t *hover;
    DOS_LOCAL(int16_t, wn, );
    int16_t nx;
    int16_t group;
    uint8_t *modes;
    int16_t x;
    int16_t y;
    DOS_LOCAL(int16_t, hit, );
    DOS_LOCAL(int16_t, hs, );
    int16_t icons;
    DOS_LOCAL(int16_t, total, );
    DOS_LOCAL(int16_t, ie, );

    hit = group = -1;
    hover = &g_hover_mode;
    modes = &g_colony_mode;
    icons = 68;
    nx = 3;
    icon_box_size(nx, icons, &wn, &hs, &total);
    if (mouse_in_rect(303, 132, 17, 45)) {
        for (ie = group = 0; hit < 0 && ie < nx; ie++) {
            x = 303;
            y = ((hs + 2) * ie) + 132;
            if (mouse_in_rect(x, y, wn, hs))
                hit = ie;
        }
    }
    if (g_mouse_pressed != 0 || g_button_group < 0) {
        g_button_group = group;
        if (hover != 0)
            *hover = *modes;
    }
    if (g_mouse_held != 0 && g_button_group == group && hit >= 0 && *hover != (uint8_t)hit) {
        *hover = hit;
        draw_mode_panel(1, 1);
    }
    if (g_mouse_clicked != 0) {
        if (g_button_group == group && hit >= 0) {
            if (*hover != *modes) {
                if (group == 0)
                    g_prev_colony_mode = *modes;
                *modes = *hover;
            } else
                *modes = g_prev_colony_mode;
        }
        if (g_open_flag != 0) {
            if (g_panel_mode == CPANEL_UNITS && g_colony_mode != CMODE_UNITS)
                g_panel_mode = CPANEL_COLONISTS;
            colony_refresh_panels();
        }
    }
}

int16_t attempt_cargo_to_ship(int16_t u, int16_t goods, int16_t enabled, int16_t ask)
{
    DOS_LOCAL(int16_t, n2, );
    int16_t requested;
    int16_t r;

    r = 1;
    if (g_cur_colony_rec->stock[goods] < 1) {
        CancelMessage(1);
        AddCMessageToMessage(6);
        AddToMessage(g_goods_name_word[goods]);
        AddCMessageToMessage(7);
        viceroy_activate_message_2(3, (int32_t)(g_dragging ? 0 : 120));
        g_colony_drag_mode = CAREA_NOWHERE;
        return r;
    }
    if (g_colony_window_open != 0 && g_carrier_count == 0) {
        CancelMessage(1);
        AddCMessageToMessage(5);
        AddToMessage(g_goods_name_word[goods]);
        BackspaceMessage();
        AddStringToMessage(LIT_AT("!", 0x0cc2));
        viceroy_activate_message_2(3, (int32_t)(g_dragging ? 0 : 120));
        g_colony_drag_mode = CAREA_NOWHERE;
        return r;
    }
    if (enabled == 0) {
        r = 0;
        return r;
    }
    if (cargo_holds_free(u, goods, &n2) == 0) {
        CancelMessage(1);
        AddCMessageToMessage(4);
        AddToMessage(g_goods_name_word[goods]);
        BackspaceMessage();
        AddStringToMessage(LIT_AT("!", 0x0cc2));
        viceroy_activate_message_2(3, 120L);
        return r;
    }
    n2 = min(n2, 100);
    n2 = min(g_cur_colony_rec->stock[goods], n2);
    if (ask != 0) {
        popup_say(0, g_goods_name_word[goods]);
        popup_say(1, unit_type_of(u).name);
        set_text_arg_l(0, (int32_t)n2);
        if (popup_ask_number(g_popup_game_txt, LIT("HOWMUCH1"), n2) != 0)
            return r;
        requested = minimax(g_popup_number, 0, n2);
        n2 = min(requested, n2);
        if (n2 <= 0)
            return r;
    }
    cargo_to_ship(u, goods, n2);
    CancelMessage(1);
    AddNumberToMessage(g_cargo_amount);
    AddToMessage(g_goods_name_word[goods]);
    AddCMessageToMessage(2);
    AddToMessage(unit_type_of(u).name);
    viceroy_activate_message_2(1, 120L);
    if (g_colony_window_open != 0)
        colony_refresh_panels();
    r = 0;
    return r;
}

int16_t attempt_cargo_to_colony(int16_t unit, int16_t goods, int16_t ask)
{
    int16_t cap;
    int16_t rd;
    int16_t amounts;
    int16_t rest;
    int16_t slot;
    int16_t chosen;

    rd = 1;
    rest = 0;
    slot = find_cargo(unit, goods);
    if (slot < 0) {
        if (g_colony_window_open != 0) {
            CancelMessage(1);
            AddCMessageToMessage(9);
            AddToMessage(g_goods_name_word[goods]);
            AddCMessageToMessage(10);
            viceroy_activate_message_2(3, 120L);
        }
        return rd;
    }
    if (ask != 0) {
        popup_say(0, g_goods_name_word[goods]);
        popup_say(1, unit_type_of(unit).name);
        set_name_slot(2, g_cur_colony_rec->name);
        set_text_arg_l(0, (int32_t)g_cargo_amount);
        if (popup_ask_number(g_popup_game_txt, LIT("HOWMUCH2"), g_cargo_amount) != 0)
            return rd;
        chosen = minimax(g_popup_number, 0, g_cargo_amount);
        rest = g_cargo_amount - chosen;
        g_cargo_amount = min(chosen, g_cargo_amount);
        if (chosen <= 0)
            return rd;
    }
    cap = get_warehouse();
    /* opencol: traderoute-unload-cap. With the colony window closed the caller is a trade route
     * (perform_orders_route): it unloads only what fits and the rest goes back aboard (rest,
     * stow_cargo below). Nothing fits: all of it stays, answered non-zero. The original deposits
     * everything, and what is past the warehouse spoils at the end of the turn */
    if (rule(RULE_TRADEROUTE_UNLOAD_CAP) && g_colony_window_open == 0 && goods != GOODS_FOOD
        && (int16_t)(g_cur_colony_rec->stock[goods] + g_cargo_amount) > cap) {
        int16_t room = cap - g_cur_colony_rec->stock[goods];
        if (room <= 0)
            return rd;
        rest += g_cargo_amount - room;
        g_cargo_amount = room;
    }
    if ((int16_t)(g_cur_colony_rec->stock[goods] + g_cargo_amount) > cap && goods != GOODS_FOOD
        && g_colony_window_open != 0) {
        set_name_slot(0, g_cur_colony_rec->name);
        popup_say(1, g_goods_name_word[goods]);
        set_text_arg_l(0, (int32_t)g_cur_colony_rec->stock[goods]);
        set_text_arg_l(1, (int32_t)cap);
        set_text_arg_l(2, (int32_t)g_cargo_amount);
        if (DECIDE(Ask(Q_UNLOAD_PAST_WAREHOUSE)
                       .nation(g_cur_colony_rec->nation)
                       .colony(g_cur_colony_idx)
                       .unit(unit)
                       .goods(goods)
                       .amount(g_cargo_amount),
                   popm(LIT("WAREHOUSEFULL"), DUDE_COLONY))
            != 2)
            return rd;
    }
    amounts = g_cargo_amount;
    unload_cargo(unit, slot);
    g_cur_colony_rec->stock[goods] += amounts;
    stow_cargo(unit, goods, rest);
    g_cargo_amount = amounts;
    CancelMessage(1);
    AddNumberToMessage(g_cargo_amount);
    AddToMessage(g_goods_name_word[goods]);
    AddCMessageToMessage(2);
    AddStringToMessage(g_cur_colony_rec->name);
    viceroy_activate_message_2(1, 120L);
    if (g_colony_window_open != 0)
        colony_refresh_panels();
    rd = 0;
    return rd;
}

int16_t unit_transfer_cargo(int16_t from, int16_t to, int16_t slot, int16_t ask)
{
    DOS_LOCAL(int16_t, n2, );
    int16_t r;
    int16_t cap;
    int16_t goods;

    r = 1;
    goods = get_cargo(from, slot);
    if (cargo_holds_free(to, goods, &n2) == 0) {
        colony_error(4, 120L);
        return r;
    }
    n2 = min(n2, 100);
    n2 = min(get_cargo_amount(from, slot), n2);
    if (ask != 0) {
        goods = get_cargo(from, slot);
        popup_say(0, g_goods_name_word[goods]);
        popup_say(1, unit_type_of(from).name);
        popup_say(2, unit_type_of(to).name);
        set_text_arg_l(0, (int32_t)n2);
        if (popup_ask_number(g_popup_game_txt, LIT("HOWMUCH3"), n2) != 0)
            return r;
        cap = minimax(g_popup_number, 0, n2);
        n2 = min(cap, n2);
        if (n2 <= 0)
            return r;
    }
    goods = unload_cargo(from, slot);
    if (goods < 0) {
        colony_error(11, 120L);
        return r;
    }
    if (g_cargo_amount > n2) {
        stow_cargo(from, goods, g_cargo_amount - n2);
        g_cargo_amount = n2;
    }
    stow_cargo(to, goods, g_cargo_amount);
    if (g_units[to].orders != ORDERS_TRADE_ROUTE)
        g_units[to].orders = ORDERS_NONE;
    CancelMessage(1);
    AddNumberToMessage(g_cargo_amount);
    AddToMessage(g_goods_name_word[goods]);
    AddCMessageToMessage(2);
    AddToMessage(unit_type_of(to).name);
    viceroy_activate_message_2(1, 120L);
    colony_refresh_panels();
    r = 0;
    return r;
}

void colony_click_ship(void)
{
    DOS_LOCAL(char, bufs, [0x50]);
    int16_t type;
    int16_t evx;
    DosPopup__v1 *popup;
    int16_t show;
    char *line;
    int16_t i;
    int16_t ue;
    int32_t treasure;

    popup = 0;
    ue = nth_cargo_vessel(g_selected_carrier);
    if (ue < 0)
        return;
    if (unit_is_active(ue))
        g_game.selected_unit = ue;
    popup_say(0, unit_type_of(ue).name);
    bufs[0] = 0;
    if (g_units[ue].type == UNIT_TREASURE_TRAIN) {
        treasure = (uint8_t)g_units[ue].spec * 100L;
        space_string(bufs);
        open_string(bufs);
        say_bucks(bufs, treasure);
        close_string(bufs);
    }
    set_name_slot(1, bufs);
    popup = (DosPopup__v1 *)(text_dialog_plain(g_popup_game_txt, LIT("COLONYUNIT"), 0));
    if (popup == 0)
        return;
    popup->flags |= 3;
    if (text_open(g_popup_game_txt, LIT("SHIPOPTIONS")) != 0) {
        Popup_dtor(popup);
        return;
    }
    Popup_sprite((DosPopup *)(popup), g_icons, ue, 0, 0);
    for (i = 1; i <= 6; i++) {
        line = text_get();
        expand_text_template(line, bufs);
        switch (i) {
        case 1:
            show = g_selected_carrier > 0;
            break;
        case 2:
            show = g_units[ue].orders != ORDERS_NONE;
            break;
        case 3:
            show = g_units[ue].orders != ORDERS_SENTRY;
            break;
        case 4:
            show = !(g_units[ue].orders == ORDERS_FORTIFY || g_units[ue].orders == ORDERS_FORTIFIED
                     || g_units[ue].type == UNIT_WAGON_TRAIN);
            break;
        case 5:
            show = g_units[ue].cargo_count;
            break;
        case 6:
            show = 1;
            break;
        }
        if (show != 0)
            Popup_item((DosPopup *)(popup), bufs, i);
    }
    evx = Popup_exec((DosPopup *)(popup));
    Popup_dtor(popup);
    popup = 0;
    switch (evx) { /* 1 to 5; anything else does nothing */
    case 1:
        move_to_top(ue);
        g_tile_first_unit = ue;
        g_selected_carrier = g_carrier_highlight = 0;
        break;
    case 2:
        g_units[ue].orders = ORDERS_NONE;
        break;
    case 3:
        g_units[ue].orders = ORDERS_SENTRY;
        break;
    case 4:
        g_units[ue].orders = ORDERS_FORTIFY;
        break;
    case 5:
        while (g_units[ue].cargo_count != 0) {
            type = get_cargo(ue, 0);
            if (attempt_cargo_to_colony(ue, type, 0) != 0)
                break;
        }
        break;
    }
}

void colony_mouse_ships(void)
{
    int16_t from;
    int16_t to;
    int16_t top_row;
    int16_t n;

    if (g_mouse_y < 147)
        top_row = 1;
    else
        top_row = 0;
    if (top_row == 0)
        n = minimax(g_mouse_x - 130, 0, 71) / 18;
    else
        n = ((int16_t)(minimax(g_mouse_x - 124, 0, 78) + 1)) / 5 + 4;
    n = min((int16_t)(g_carrier_count - 1), n);
    if (g_colony_drag_mode == CDRAG_GOODS) {
        if (g_mouse_clicked == 0)
            return;
        if (g_drag_source != 0) {
            from = nth_cargo_vessel(n);
            attempt_cargo_to_ship(from, g_colony_drag_goods, 1, shift_key());
        } else {
            from = nth_cargo_vessel(g_selected_carrier);
            to = nth_cargo_vessel(n);
            unit_transfer_cargo(from, to, g_drag_slot, shift_key());
        }
        return;
    }
    if (g_mouse_pressed != 0)
        g_carrier_last = g_selected_carrier;
    if (g_mouse_held != 0) {
        g_panel_mode = CPANEL_SHIPS;
        g_selected_carrier = g_carrier_highlight = n;
        colony_refresh_panels();
    }
    if (g_mouse_clicked == 0)
        return;
    if (g_mouse_right == 0) {
        if (g_carrier_last == g_selected_carrier)
            colony_click_ship();
        return;
    }
    if (g_carrier_count != 0) {
        pedia_unit(g_units[nth_cargo_vessel(g_selected_carrier)].type);
        colony_reload_screen();
    }
}

void colony_mouse_cargo(void)
{
    int16_t spare;
    int16_t slot;
    DOS_LOCAL(int16_t, goods, );
    int16_t u;

    if (g_carrier_count == 0)
        return;
    slot = spare = minimax(g_mouse_x - 127, 0, 71) / 12;
    u = nth_cargo_vessel(g_selected_carrier);
    goods = get_cargo(u, spare);
    if (g_colony_drag_mode == CDRAG_GOODS) {
        if (g_mouse_clicked == 0)
            return;
        if (g_drag_source != 1)
            return;
        attempt_cargo_to_ship(u, g_colony_drag_goods, 1, shift_key());
        return;
    }
    if (g_mouse_pressed != 0 && goods >= 0 && g_mouse_right == 0) {
        map_goods_flag_message(goods, 0, 0);
        g_drag_source = 0;
        g_colony_drag_goods = goods;
        g_drag_slot = slot;
        g_drag_amount = get_cargo_amount(u, slot);
        drag_goods(goods, g_drag_amount);
    }
    if (g_mouse_clicked != 0 && goods >= 0 && g_mouse_right != 0) {
        pedia_goods(goods);
        colony_reload_screen();
    }
}

void colony_mouse_ships_area(void)
{
    char in_cargo;

    if (g_mouse_held != 0 && g_panel_mode != CPANEL_SHIPS) {
        g_panel_mode = CPANEL_SHIPS;
        colony_refresh_panels();
    }
    if (mouse_in_rect(127, 165, 72, 22))
        in_cargo = 1;
    else
        in_cargo = 0;
    if (g_mouse_pressed != 0 || g_colony_drag_mode == CDRAG_GOODS)
        g_cargo_drag_flag = in_cargo;
    switch (g_cargo_drag_flag) {
    case 0:
        colony_mouse_ships();
        break;
    case 1:
        if (g_cargo_drag_flag == (uint8_t)in_cargo)
            colony_mouse_cargo();
        break;
    }
}

void colony_click_units(void)
{
    DOS_LOCAL(char, bufs, [0x50]);
    int16_t r;
    DosPopup__v1 *popup;
    int16_t okn;
    char *line;
    int16_t i;
    int16_t spec;
    int16_t uw;

    popup = 0;
    uw = nth_noncarrier_in_chain(g_tile_first_unit, g_tile_sel);
    if (uw < 0)
        return;
    if (unit_is_active(uw))
        g_game.selected_unit = uw;
    popup_say(0, unit_type_of(uw).name);
    bufs[0] = 0;
    if (is_colonist(uw) != 0) {
        spec = g_units[uw].spec;
        if (spec != JOB_COLONIST_ALT) {
            space_string(bufs);
            open_string(bufs);
            say_string(bufs, g_spec_recs[g_units[uw].spec].expert);
            close_string(bufs);
        }
    }
    set_name_slot(1, bufs);
    popup = (DosPopup__v1 *)(text_dialog_plain(g_popup_game_txt, LIT("COLONYUNIT"), 0));
    if (popup == 0)
        return;
    popup->flags |= 3;
    if (text_open(g_popup_game_txt, LIT("UNITOPTIONS")) != 0) {
        Popup_dtor(popup);
        return;
    }
    Popup_sprite((DosPopup *)(popup), g_icons, uw, 0, 0);
    for (i = 1; i <= 5; i++) {
        line = text_get();
        expand_text_template(line, bufs);
        switch (i) {
        case 1:
            okn = g_tile_first_unit != uw;
            break;
        case 2:
            okn = g_units[uw].orders != ORDERS_NONE;
            break;
        case 3:
            okn = g_units[uw].orders != ORDERS_SENTRY;
            break;
        case 4:
            okn = g_units[uw].orders != ORDERS_FORTIFY && g_units[uw].orders != ORDERS_FORTIFIED;
            break;
        case 5:
            okn = 1;
            break;
        }
        if (okn != 0)
            Popup_item((DosPopup *)(popup), bufs, i);
    }
    r = Popup_exec((DosPopup *)(popup));
    Popup_dtor(popup);
    popup = 0;
    switch (r) { /* 1 to 4; anything else does nothing */
    case 1:
        move_to_top(uw);
        g_tile_first_unit = uw;
        g_tile_sel = 0;
        break;
    case 2:
        g_units[uw].orders = ORDERS_NONE;
        break;
    case 3:
        g_units[uw].orders = ORDERS_SENTRY;
        break;
    case 4:
        g_units[uw].orders = ORDERS_FORTIFY;
        sound_play(SOUND_COCKGUN);
        break;
    }
}

void colony_mouse_units(void)
{
    int16_t row;
    int16_t n;

    if (g_mouse_y >= 158) {
        row = 0;
        n = minimax(g_mouse_x - 213, row, 89) / 18;
    } else {
        if (g_mouse_y >= 152)
            row = 1;
        else
            row = 2;
        n = (((int16_t)(minimax(g_mouse_x - 213, 0, 83) + 1)) / 5 + (row * 17)) - 12;
    }
    n = min((int16_t)(g_tile_noncarriers - 1), n);
    if (g_mouse_held != 0) {
        g_panel_mode = CPANEL_UNITS;
        g_tile_sel = n;
        if (g_mouse_clicked != 0) {
            if (g_mouse_right == 0)
                colony_click_units();
            else if (g_tile_colonists != 0) {
                pedia_unit(g_units[nth_noncarrier_in_chain(g_tile_first_unit, g_tile_sel)].type);
                colony_reload_screen();
            }
        }
        colony_change_selected();
    }
}

void build_list_add(DosPopup__v1 *p, int16_t item)
{
    DOS_LOCAL(int16_t, tools, );
    int16_t left;
    DOS_LOCAL(char, buf, [0x50]);
    int16_t kind;
    int16_t cost;
    int16_t id;

    id = item + 2;
    if (item == -1) {
        Popup_item((DosPopup *)(p), strings(g_ctitle_word[CTITLE_NO_PRODUCTION]), id);
    } else {
        kind = get_production_class(item, 0);
        cost = get_production_cost(item, &tools);
        _fstrcpy(buf, get_production_name(item));
        strupr(buf);
        space_string(buf);
        strcat(buf, LIT("|   "));
        open_string(buf);
        left = max((int16_t)(cost - g_cur_colony_rec->hammers), 0);
        if (kind == 1 && has_building(item) != 0) {
            say_string(buf, g_misc_words[MISC_COMPLETE]);
            tools = 0;
        } else {
            say_number(buf, left);
            space_string(buf);
            say_string(buf, g_goods_name_word[PROD_HAMMERS]);
        }
        close_string(buf);
        if (tools != 0) {
            open_string(buf);
            say_number(buf, tools);
            space_string(buf);
            say_string(buf, g_goods_name_word[GOODS_TOOLS]);
            close_string(buf);
        }
        Popup_item((DosPopup *)(p), buf, id);
    }
}

void colony_hammer_change(void)
{
    DOS_LOCAL(int16_t, pgi, );
    int16_t choice;
    int16_t preselw;
    int16_t npagese;
    DosPopup__v1 *popup;
    int16_t kind;
    int16_t again;
    int16_t per_page;
    int16_t count;
    DosFont *fonts;
    int16_t base;
    int16_t k;
    DOS_LOCAL(int16_t, item, );

    again = npagese = 1;
    preselw = 0;
    popup = 0;
    per_page = count = count_eligible_builds();
    fonts = g_font;
    if (count > 14) {
        if (count > 22) {
            npagese = 2;
            per_page = 16;
        }
    }
    pgi = 0;
    for (;;) {
        popup = (DosPopup__v1 *)(popup_create(2048, fonts));
        if (popup == 0)
            break;
        popup->flags |= 1;
        Popup_string((DosPopup *)(popup), strings(g_ctitle_word[CTITLE_SELECT_AN_ITEM_TO_BUILD]));
        if (pgi > 0)
            Popup_item((DosPopup *)(popup), strings(g_ctitle_word[CTITLE_MORE]), 98);
        base = per_page * pgi;
        for (k = 0; k < per_page; k++) {
            item = nth_eligible_build(base + k);
            if (item >= -1) {
                build_list_add(popup, item);
                if (g_cur_colony_rec->item == item) {
                    Popup_set_active((DosPopup *)(popup), item + 2);
                    Popup_hilite((DosPopup *)(popup), item + 2, 1);
                    preselw = 1;
                }
            }
        }
        if ((int16_t)(npagese - 1) > pgi) {
            Popup_item((DosPopup *)(popup), strings(g_ctitle_word[CTITLE_MORE]), 99);
            if (preselw == 0) {
                Popup_set_active((DosPopup *)(popup), 101);
                Popup_hilite((DosPopup *)(popup), 101, 1);
                preselw = 1;
            }
        }
        if (preselw == 0 && pgi != 0) {
            Popup_set_active((DosPopup *)(popup), 100);
            Popup_hilite((DosPopup *)(popup), 100, 1);
        }
        g_popup_help = 1;
        choice = Popup_exec((DosPopup *)(popup));
        if (popup != 0)
            Popup_dtor(popup);
        popup = 0;
        switch (choice) {
        case 98:
            pgi--;
            break;
        case 99:
            pgi++;
            break;
        default:
            again = 0;
            if (choice > 0) {
                if (g_dialog_help_used != 0) {
                    kind = get_production_class(choice - 2, &item);
                    if (kind == 1)
                        pedia_building(item);
                    else if (kind == 2)
                        pedia_unit(item);
                    colony_reload_screen();
                    continue; /* the list again at once: again (0 now) is looked at only after the next choice */
                }
                g_cur_colony_rec->item = choice - 2;
                g_cur_colony_rec->status &= 0x7f;
            }
            break;
        }
        if (again == 0)
            break;
    }
    if (popup != 0)
        Popup_dtor(popup);
    colony_refresh_panels();
}

void colony_hammer_buy(void)
{
    DOS_LOCAL(int16_t, tools, );
    int16_t hshortj;
    int16_t r;
    int16_t price;
    int16_t hammers_bought;
    int16_t kind;
    int16_t cost;
    DOS_LOCAL(int16_t, tshortv, );
    DOS_LOCAL(int16_t, idx, );

    kind = get_production_class(g_cur_colony_rec->item, &idx);
    cost = get_production_cost(g_cur_colony_rec->item, &tools);
    tshortv = max((int16_t)(tools - g_cur_colony_rec->stock[GOODS_TOOLS]), 0);
    if (kind == 0)
        return;
    hshortj = max((int16_t)(cost - g_cur_colony_rec->hammers), 0);
    if (hshortj <= 0 && tshortv == 0)
        return;
    price = hshortj * 13;
    if (tshortv != 0)
        price += (int16_t)((g_nations[g_cur_colony_rec->nation].price[GOODS_TOOLS] + 4) * tshortv);
    if (g_cur_colony_rec->hammers == 0)
        price = price * 2;
    _fstrcpy(g_name_slots[0], get_production_name(g_cur_colony_rec->item));
    g_text_args[0] = (int32_t)price;
    g_text_args[1] = check_gold(g_cur_colony_rec->nation);
    if (check_gold(g_cur_colony_rec->nation) >= (int32_t)price)
        r = DECIDE(
            Ask(Q_BUY_PRODUCTION).nation(g_cur_colony_rec->nation).colony(g_cur_colony_idx).amount(price),
            popm(LIT("BUYME1"), DUDE_COLONY));
    else {
        popm(LIT("BUYME0"), DUDE_COLONY);
        r = 0;
    }
    if (r != 2)
        return;
    hammers_bought = cost - g_cur_colony_rec->hammers;
    if (hammers_bought > 0)
        g_cur_colony_rec->bonus_hammers += hammers_bought;
    g_cur_colony_rec->hammers = cost;
    subtract_gold(g_cur_colony_rec->nation, (int32_t)price);
    if (tools != 0)
        g_cur_colony_rec->stock[GOODS_TOOLS] += tshortv;
    colony_refresh_panels();
}

void colony_mouse_buy_change(void)
{
    int16_t xx;
    int16_t yx;
    DOS_LOCAL(int16_t, w, );
    DOS_LOCAL(int16_t, h, );
    int16_t prev;

    prev = g_pressed_button;
    g_pressed_button = -1;
    if (g_cur_colony_rec->item >= 0) {
        colony_button_size(g_ctitle_word[2], &w, &h);
        xx = 216;
        yx = 138;
        if (mouse_in_rect(xx, yx, w, h))
            g_pressed_button = 0;
    }
    colony_button_size(g_ctitle_word[3], &w, &h);
    xx = 270;
    yx = 138;
    if (mouse_in_rect(xx, yx, w, h))
        g_pressed_button = 1;
    if (g_pressed_button != prev || g_mouse_in_bar != 0) {
        colony_draw_buttons();
        screen_update(211, 130, 211, 130, 91, 48);
    }
    if (g_mouse_clicked != 0) {
        switch (g_pressed_button) {
        case 0:
            colony_hammer_buy();
            break;
        case 1:
            colony_hammer_change();
            break;
        }
    }
}

void toggle_icon_counts(void)
{
    if (g_mouse_clicked != 0) {
        g_show_icon_counts = !g_show_icon_counts;
        colony_change_selected();
    }
}

void colony_mouse_misc(void)
{
    switch (g_colony_mode) {
    case CMODE_BUILDING:
        colony_mouse_buy_change();
        break;
    case CMODE_UNITS:
        colony_mouse_units();
        break;
    case CMODE_GOODS:
        toggle_icon_counts();
        break;
    }
}

void colony_mouse_market(void)
{
    int16_t u;
    int16_t goods;

    if (g_colony_drag_mode == CDRAG_GOODS) {
        if (g_mouse_clicked == 0)
            return;
        if (g_drag_source != 0)
            return;
        u = nth_cargo_vessel(g_selected_carrier);
        attempt_cargo_to_colony(u, g_colony_drag_goods, shift_key());
        return;
    }
    goods = minimax(g_mouse_x, 0, 305) / 19;
    if (goods >= 16)
        return;
    if (g_mouse_held == 0) {
        g_colony_market_locked = 1;
        if ((uint8_t)goods != g_labelled_goods) {
            g_labelled_goods = goods;
            draw_market(0);
            label_cargo(goods);
            screen_update(0, 179, 0, 179, 305, 21);
            return;
        }
        return;
    }
    if (g_panel_mode != CPANEL_MARKET || (uint8_t)goods != g_colony_market_goods) {
        g_panel_mode = CPANEL_MARKET;
        g_colony_market_goods = goods;
        colony_refresh_panels();
    }
    if (g_mouse_right != 0) {
        if (g_mouse_clicked != 0) {
            pedia_goods(goods);
            colony_reload_screen();
        }
        return;
    }
    if (attempt_cargo_to_ship(nth_cargo_vessel(g_selected_carrier), goods, 0, 0) == 0) {
        map_goods_flag_message(goods, 0, 1);
        g_drag_source = 1;
        g_colony_drag_goods = goods;
        g_drag_amount = min(g_cur_colony_rec->stock[goods], 100);
        drag_goods(goods, g_drag_amount);
    }
}

void colony_rename(void)
{
    if (g_colony_drag_mode == CAREA_TITLE && g_mouse_clicked != 0) {
        popup_ask(g_popup_game_txt, LIT("RENAMECOLONY"), g_cur_colony_rec->name, 23);
        if (strlen(g_popup_input) != 0) {
            strcpy(g_cur_colony_rec->name, g_popup_input);
            colony_refresh_panels();
        }
    }
}

void colony_exit_click(void)
{
    if (g_colony_drag_mode == CAREA_EXIT && g_mouse_clicked != 0)
        g_open_flag = 0;
}

void colony_mouse(void)
{
    int16_t area;

    if (g_mouse_pressed != 0 || g_mouse_held == 0)
        g_drag_moved = g_colony_drag_mode = colony_mouse_area();
    area = g_colony_drag_mode;
    if (area == CDRAG_COLONIST || area == CDRAG_GOODS) {
        area = colony_mouse_area();
        switch (area) {
        case CAREA_COLONISTS:
        case CAREA_MAP:
        case CAREA_BUILDINGS:
            if (g_colony_drag_mode != CDRAG_COLONIST)
                area = CAREA_NOWHERE;
            break;
        case CAREA_MARKET:
        case CAREA_SHIPS:
            if (g_colony_drag_mode != CDRAG_GOODS)
                area = CAREA_NOWHERE;
            break;
        default:
            area = CAREA_NOWHERE;
            break;
        }
    }
    if (g_mouse_held == 0) {
        if (area == CAREA_BUILDINGS) {
            if (g_game.colony_options & COLOPT_NO_BUILDING_LABELS)
                return;
        } else if (area == CAREA_MARKET || area == CAREA_MAP) {
            if (g_game.colony_options & COLOPT_NO_TERRAIN_LABELS)
                return;
        } else
            return;
    }
    switch (area) {
    case CAREA_COLONISTS:
        colony_mouse_colonists();
        break;
    case CAREA_MAP:
        colony_mouse_map();
        break;
    case CAREA_BUILDINGS:
        colony_mouse_buildings();
        break;
    case CAREA_MODES:
        colony_mouse_buttons();
        break;
    case CAREA_MARKET:
        colony_mouse_market();
        break;
    case CAREA_MISC:
        colony_mouse_misc();
        return;
    case CAREA_SHIPS:
        colony_mouse_ships_area();
        return;
    case CAREA_TITLE:
        colony_rename();
        return;
    case CAREA_EXIT:
        colony_exit_click();
        return;
    }
}

void colony_key(int16_t key)
{
    int16_t a;
    int16_t tx;
    int16_t d;
    int16_t i;
    int16_t vd;
    int16_t spec;
    int16_t dx;
    int16_t n;
    int16_t dy;

    vd = 1;
    switch (key) {
    case 0x1b:
        vd = g_open_flag = 0;
        break;
    case 0x13b:
        switch (g_panel_mode) {
        case CPANEL_MAP:
            tx = g_cell_col;
            a = g_cell_row;
            if (g_grid_marks[tx][a] != 16) {
                tx = g_cur_colony_rec->x + tx - 2;
                a = g_cur_colony_rec->y + a - 2;
                pedia_terrain(terrain_at(tx, a));
            }
            break;
        case CPANEL_COLONISTS:
            spec = get_specialty(g_selected_colonist);
            if (spec == JOB_COLONIST_ALT)
                spec = JOB_COLONIST;
            pedia_show(spec);
            break;
        case CPANEL_SHIPS:
            if (g_carrier_count != 0) {
                n = nth_cargo_vessel(g_selected_carrier);
                pedia_unit(g_units[n].type);
            }
            break;
        case CPANEL_UNITS:
            if (g_tile_colonists != 0) {
                n = nth_noncarrier_in_chain(g_tile_first_unit, g_tile_sel);
                pedia_unit(g_units[n].type);
            }
            break;
        case CPANEL_MARKET:
            pedia_goods(g_colony_market_goods);
            break;
        }
        colony_reload_screen();
        vd = 0;
        break;
    case 0x13c:
    case 0x13d:
    case 0x13e:
    case 0x13f:
    case 0x140:
    case 0x141:
    case 0x142:
    case 0x143:
    case 0x144:
        n = g_cur_colony_idx;
        if (key == 0x13c)
            reports_religious(g_cur_colony_rec->nation);
        if (key == 0x13d)
            reports_continental(g_cur_colony_rec->nation);
        if (key == 0x13e)
            reports_labor(g_cur_colony_rec->nation);
        if (key == 0x13f)
            reports_econ(g_cur_colony_rec->nation);
        if (key == 0x140)
            colony_military_report(g_cur_colony_rec->nation);
        if (key == 0x141)
            reports_ship(g_cur_colony_rec->nation);
        if (key == 0x142)
            reports_foreign(g_cur_colony_rec->nation);
        if (key == 0x143)
            reports_indian(g_cur_colony_rec->nation);
        if (key == 0x144) {
            if (g_game.game_flags & GAMEFLAG_CHEAT_MENU)
                FinalScore();
            else
                score_report(1);
        }
        set_colony(n);
        colony_panels_reset(1);
        break;
    case 9:
        d = 5;
        g_panel_mode = wrap_index(g_panel_mode + 1, d);
        if (g_panel_mode == CPANEL_SHIPS && g_carrier_count == 0)
            g_panel_mode++;
        if (g_panel_mode == CPANEL_UNITS && (g_colony_mode != CMODE_UNITS || g_tile_noncarriers == 0))
            g_panel_mode++;
        colony_change_selected();
        break;
    case 'L':
    case 'l':
        if (g_carrier_count != 0) {
            perform_orders_load(nth_cargo_vessel(g_selected_carrier));
            colony_refresh_panels();
        }
        break;
    case 'M':
    case 'm':
        g_colony_mode = g_prev_colony_mode = (g_colony_mode + 1) % 3;
        if (g_panel_mode == CPANEL_UNITS && g_colony_mode != CMODE_UNITS)
            g_panel_mode = CPANEL_COLONISTS;
        colony_refresh_panels();
        break;
    case 'N':
    case 'n':
        g_show_icon_counts = !g_show_icon_counts;
        colony_change_selected();
        break;
    case 'U':
    case 'u':
        if (g_carrier_count != 0) {
            perform_orders_unload(nth_cargo_vessel(g_selected_carrier), 0);
            colony_refresh_panels();
        }
        break;
    case '-':
    case '_':
        if (g_carrier_count == 0)
            colony_error(5, 120L);
        else
            attempt_cargo_to_colony(nth_cargo_vessel(g_selected_carrier), g_colony_market_goods, key == '_');
        break;
    case '+':
    case '=':
        if (g_carrier_count == 0)
            colony_error(5, 120L);
        else
            attempt_cargo_to_ship(nth_cargo_vessel(g_selected_carrier), g_colony_market_goods, 1, key == '+');
        break;
    case '1':
    case '2':
    case '3':
        g_colony_mode = g_prev_colony_mode = key - '1';
        if (g_panel_mode == CPANEL_UNITS && g_colony_mode != CMODE_UNITS)
            g_panel_mode = CPANEL_COLONISTS;
        colony_refresh_panels();
        break;
    case 'B':
    case 'C':
    case 'b':
    case 'c':
        if (g_colony_mode != CMODE_BUILDING) {
            g_colony_mode = CMODE_BUILDING;
            if (g_panel_mode == CPANEL_UNITS)
                g_panel_mode = CPANEL_COLONISTS;
            colony_refresh_panels();
        }
        if (key == 'B' || key == 'b')
            colony_hammer_buy();
        else
            colony_hammer_change();
        break;
    default:
        vd = 0;
        break;
    }
    if (g_game.game_flags & GAMEFLAG_CHEAT_MENU) {
        switch (key) {
        case 't':
        case 'T':
            n = g_cur_colony_rec->pop;
            g_cur_colony_rec->pop++;
            set_job(n, JOB_FARMER);
            set_specialty(n, JOB_COLONIST_ALT);
            colony_panels_reset(1);
            break;
        case 'S':
        case 's':
            set_specialty(g_selected_colonist, get_job(g_selected_colonist));
            colony_panels_reset(1);
            break;
        case '$':
            g_nations[g_cur_colony_rec->nation].gold += 1000;
            colony_refresh_panels();
            break;
        case '%':
            g_cur_colony_rec->stock[g_colony_market_goods] += 100;
            colony_refresh_panels();
            break;
        case '^':
            g_cur_colony_rec->stock[g_colony_market_goods] =
                max((int16_t)(g_cur_colony_rec->stock[g_colony_market_goods] - 100), 0);
            colony_refresh_panels();
            break;
        case '!':
            for (i = 0; i < 6; i++)
                g_cur_colony_rec->flags[i] = -1;
            set_building(BUILDING_WAREHOUSE_EXPANSIONS, 0);
            set_building(BUILDING_CAPITOL_EXPANSION, 0);
            set_building(BUILDING_COLONIAL_ASSEMBLY, 0);
            set_building(BUILDING_TOWN_HALL_2, 0);
            set_building(BUILDING_CAPITOL, 0);
            g_cur_colony_rec->warehouses++;
            g_cur_colony_rec->capitols++;
            make_building_table();
            colony_panels_reset(1);
            break;
        case ' ':
            new_turn_colony(g_cur_colony_idx);
            colony_panels_reset(1);
            break;
        }
    }
    if (vd != 0)
        colony_refresh_panels();
    if (g_panel_mode == CPANEL_COLONISTS) {
        switch (key) {
        case 0x14b:
            g_selected_colonist =
                wrap_index(g_selected_colonist - 1, g_cur_colony_rec->pop + g_tile_colonists);
            colony_change_selected();
            return;
        case 0x14d:
            g_selected_colonist =
                wrap_index(g_selected_colonist + 1, g_cur_colony_rec->pop + g_tile_colonists);
            colony_change_selected();
            return;
        case 0xd:
            colony_select_profession(0);
            return;
        }
    } else if (g_panel_mode == CPANEL_MAP) {
        dx = dy = 0;
        switch (key) {
        case 0x14b:
            dx = -1;
            break;
        case 0x14d:
            dx = 1;
            break;
        case 0x149:
            dx = 1;
            dy = -1;
            break;
        case 0x148:
            dy = -1;
            break;
        case 0x151:
            dy = dx = 1;
            break;
        case 0x147:
            dy = dx = -1;
            break;
        case 0x14f:
            dx = -1;
            dy = 1;
            break;
        case 0x150:
            dy = 1;
            break;
        case 0xd:
            colony_map_click();
            break;
        }
        if (dx != 0 || dy != 0) {
            g_cell_col = wrap_index(dx + g_cell_col - 1, 3) + 1;
            g_cell_row = wrap_index(dy + g_cell_row - 1, 3) + 1;
            g_panel_toggle = 0;
            colony_cursor_update();
            return;
        }
    } else if (g_panel_mode == CPANEL_MARKET) {
        switch (key) {
        case 0x148:
        case 0x14b:
            g_colony_market_goods = wrap_index(g_colony_market_goods - 1, 16);
            colony_refresh_panels();
            return;
        case 0x14d:
        case 0x150:
            g_colony_market_goods = wrap_index(g_colony_market_goods + 1, 16);
            colony_refresh_panels();
            return;
        }
    } else if (g_panel_mode == CPANEL_SHIPS) {
        switch (key) {
        case 0x148:
            if (g_carrier_highlight < 4)
                g_carrier_highlight += 4;
            else if (g_carrier_highlight < 8)
                g_carrier_highlight -= 4;
            else
                g_carrier_highlight = 0;
            g_selected_carrier = g_carrier_highlight = wrap_index(g_carrier_highlight, g_carrier_count);
            break;
        case 0x150:
            if (g_carrier_highlight >= 8)
                g_carrier_highlight = 3;
            else if (g_carrier_highlight >= 4)
                g_carrier_highlight -= 4;
            else
                g_carrier_highlight += 4;
            g_selected_carrier = g_carrier_highlight = wrap_index(g_carrier_highlight, g_carrier_count);
            break;
        case 0x14b:
            g_selected_carrier = g_carrier_highlight = wrap_index(g_carrier_highlight - 1, g_carrier_count);
            break;
        case 0x14d:
            g_selected_carrier = g_carrier_highlight = wrap_index(g_carrier_highlight + 1, g_carrier_count);
            break;
        case 0xd:
        case ' ':
        case 'S':
        case 's':
            g_selected_carrier = g_carrier_highlight;
            colony_click_ship();
            break;
        }
        colony_refresh_panels();
        return;
    } else if (g_panel_mode == CPANEL_UNITS) {
        switch (g_colony_mode) {
        case CMODE_UNITS:
            switch (key) {
            case 0x148:
                if (g_tile_sel < 5)
                    g_tile_sel += 5;
                else if (g_tile_sel < 22)
                    g_tile_sel += 17;
                else
                    g_tile_sel = 4;
                g_tile_sel = wrap_index(g_tile_sel, g_tile_noncarriers);
                break;
            case 0x150:
                if (g_tile_sel >= 22)
                    g_tile_sel -= 17;
                else if (g_tile_sel >= 5)
                    g_tile_sel = 0;
                else
                    g_tile_sel = 22;
                g_tile_sel = wrap_index(g_tile_sel, g_tile_noncarriers);
                break;
            case 0x14b:
                g_tile_sel = wrap_index(g_tile_sel - 1, g_tile_noncarriers);
                break;
            case 0x14d:
                g_tile_sel = wrap_index(g_tile_sel + 1, g_tile_noncarriers);
                break;
            case 0xd:
                colony_click_units();
                break;
            }
            colony_refresh_panels();
            return;
        }
    }
}

void colony_mouse_poll(void)
{
    DOS_LOCAL(char, map, );
    DOS_LOCAL(char, prev, );
    DOS_LOCAL(char, market, );

    prev = g_label_shown;
    market = g_colony_market_locked;
    map = g_map_locked;
    g_map_locked = g_colony_market_locked = g_label_shown = 0;
    colony_mouse();
    if (g_label_shown == 0 && prev != 0)
        draw_buildings(1);
    if (g_colony_market_locked == 0 && market != 0)
        draw_market(1);
    if (g_map_locked == 0 && map != 0)
        draw_colony_map(1);
    if (g_label_shown == 0)
        g_labelled_building = 254;
    if (g_colony_market_locked == 0)
        g_labelled_goods = 254;
    if (g_map_locked == 0)
        g_labelled_cell = 254;
}

/* colony_show's last steps: the colony screen closes, the map's view as it was */
static void colony_close(void)
{
    g_colony_c24 = -1;
    g_draw_labels = 0;
    restore_map_view();
    g_colony_window_open = 0;
    main_screen_redraw();
}

void colony_show(int16_t colony)
{
    PageScope page; /* the wide view: this screen is a page (canvas.h) */
    int16_t j0;
    int16_t other;
    int32_t start;
    DOS_LOCAL(int16_t, in, );
    int16_t ships;
    DOS_LOCAL(int16_t, x, );
    int16_t te;
    DOS_LOCAL(int16_t, y, );
    int16_t goods;
    int32_t now;
    int16_t key;

    save_map_view();
    CancelMessage(0);
    set_message_area(0, 0, 320, 7);
    set_colony(colony);
    g_selected_colonist = 0;
    colony_indian_table();
    g_colony_window_open = 1;
    colony_load_backdrop();
    if (g_new_building >= 0)
        set_building(g_new_building, 0);
    compute_colony_screen();
    colony_panels_reset(1);
    if (g_new_building >= 0) {
        set_building(g_new_building, 1);
        compute_colony_screen();
        colony_panels_reset(0);
        sound_play(SOUND_HAMMERS);
        refresh_map(8);
    }
    if (g_scout_visit != 0) {
        wait_for_key();
        colony_close();
        return;
    }
    if ((g_game.game_flags & GAMEFLAG_TUTORIAL) && !(g_game.hint_flags & 0x80)) {
        j0 = get_job(0);
        if (j0 == JOB_CARPENTER) {
            goods = 16;
            other = 0;
        } else {
            goods = j0;
            colonist_find(other = 0, &x, &y);
            x += g_cur_colony_rec->x - 2;
            y += g_cur_colony_rec->y - 2;
            te = terrain_at(x, y);
            for (in = 0; in < 8; in++)
                if (g_terrain_rows[te].yield[in] != 0 && in != j0)
                    other = in;
        }
        popup_say(0, g_goods_name_word[goods]);
        popup_say(1, g_goods_name_word[other]);
        popm(LIT("TUTORIAL4"), DUDE_COLONY);
        g_game.hint_flags |= 0x80;
    }
    if ((g_game.game_flags & GAMEFLAG_TUTORIAL) && !(g_game.hint_flags & 0x8000)) {
        ships = 0;
        for (in = top_unit_in_square(g_cur_colony_rec->x, g_cur_colony_rec->y); in >= 0; in = next_unit(in))
            if (unit_is_ship(in))
                ships = 1;
        if (ships != 0) {
            set_name_slot(0, g_cur_colony_rec->name);
            popm(LIT("TUTORIAL12"), DUDE_COLONY);
            g_game.hint_flags |= 0x8000;
        }
    }
    g_open_flag = 1;
    g_colony_blink_time = get_ticks() + 20;
    input_reset();
    if (g_debug_mode != 0) {
        start = get_ticks();
        do {
            check_music();
            poll_input(0);
            if (g_mouse_clicked != 0 || key_ready() != 0) {
                flush_keys();
                demo_stop(5);
                g_game.game_in_progress = g_open_flag = 0;
            }
            sync_frame(0, g_open_flag);
            now = get_ticks();
            if (now - start >= 600)
                g_open_flag = 0;
        } while (g_open_flag != 0);
    } else {
        do {
            check_music();
            poll_input(0);
            now = get_ticks();
            if (g_mouse_pressed != 0) {
                g_colony_hint_time = now + 8;
                g_drag_armed = 1;
            }
            if (now >= g_colony_blink_time) {
                colony_cursor_update();
                g_colony_blink_time = now + 20;
            }
            if (key_ready() != 0) {
                key = key_get();
                if (g_panel_toggle != 0)
                    colony_cursor_update();
                colony_key(key);
            }
            if (g_drag_active != 0 && g_dragging == 0)
                drag_end();
            if (g_mouse_pressed != 0) {
                CancelMessage(0);
                colony_draw_title(1);
            }
            if (message_shown() != 0)
                colony_draw_title(1);
            colony_mouse_poll();
            sync_frame(0, g_open_flag);
        } while (g_open_flag != 0);
    }
    drag_end();
    CancelMessage(0);
    if (g_abandon_flag != 0)
        delete_colony(g_cur_colony_idx);
    colony_close();
}
