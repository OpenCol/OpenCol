/* screens/reports.cpp -- the advisors' reports.
 *
 * From decomp/src/ovl05_37340. */
#include <string>
#include <vector> /* (before port.h) */
#include "port.h"
#include "screens/screens.h"
#include "colony/colony.h"
#include "data/data.h"
#include "europe/europe.h"
#include "gfx/gfx.h"
#include "map/map.h"
#include "natives/natives.h"
#include "politics/politics.h"
#include "ui/ui.h"
#include "units/units.h"
#include "view/view.h"
#include "sound/sound.h"
#include "canvas.h"
#include "draw_check.h"
#include "scroll_list.h"

void report_load_picture(int16_t n)
{
    DOS_LOCAL(char, name, [80]);
    int16_t cycling;
    DOS_LOCAL(uint8_t, pal, [0x300]);

    strcpy(name, LIT("REPORT"));
    say_number(name, n);
    if (pic_load_181f_044e(name, g_screen_port, 0, pal)) {
        port_fill(34, g_screen_port);
        return;
    }
    cycling = g_water_cycling;
    g_water_cycling = 0;
    set_palette_range(152, 100, (char *)(pal));
    g_water_cycling = cycling;
}

void report_ok_button(int16_t x, int16_t y)
{
    if (y < 0)
        y = 184;
    if (x == -1)
        x = 145;
    if (x == -2)
        x = 286;
    frame_rect(x, y, x + 29, g_screen_port, y + 13, 119);
    y += 7 - (g_font->height >> 1);
    draw_centered(strings(g_misc_words[MISC_OK]), x, 30, y, 146);
}

/* opencol: a report's page drawn as a pure draw (reports_draw): the page asked for (-1: the
 * original's report, which waits for a key after each page), and the pages drawn so far */
static int s_page_wanted = -1, s_page;
struct ReportPageDrawn {
    bool found;
};

/* a page of a report drawn: its OK button, the screen updated, and the original's wait for a key
 * (its key returned). A pure draw stops at the page it asked for instead, or, without it, at the
 * report's last page (last: no page follows), and the report's other screens are never reached. */
static int16_t report_page_done(bool last)
{
    report_ok_button(-2, -1);
    screen_update(0, 0, 0, 0, 320, 200);
    if (s_page_wanted < 0)
        return wait_for_key();
    if (s_page++ == s_page_wanted || last)
        throw ReportPageDrawn{s_page - 1 == s_page_wanted};
    return 1; /* (a key: the next page) */
}

/* opencol: a report's list that scrolls (scroll_list.h) in place of its pages, run until Esc or OK:
 * the report's page already kept without its rows (scroll_list_keep), row(i, y, ctx) drawing a row,
 * each time as a pure draw. The wheel, the bar, Up/Down, PgUp/PgDn and Home/End move it. OK or
 * Enter goes on (a report of two parts, the colonies' garrisons then their liberty, to its next);
 * Esc leaves the whole report. Only in opencol (settings_offered), never for a pure draw of a page
 * (reports_draw): headless and every recording keep the original's pages. */
enum { KEY_ESC = 0x1b, KEY_RETURN = 0xd };

static bool report_scrolls(void)
{
    return settings_offered() && s_page_wanted < 0;
}

/* opencol: the key or click that ends a scrolled report's part: true for Esc (the report left),
 * false for OK or Enter (on to its next part); did: scroll_list_input's */
static int report_scroll_end(int16_t key, int did)
{
    if (key == KEY_ESC)
        return 1;
    if (key == KEY_RETURN || (g_mouse_clicked && !(did & SCROLL_MOUSE) && mouse_in_rect(286, 184, 30, 14)))
        return 0;
    return -1;
}

/* a report's page in opencol that does not scroll (the trade report's European trade, before its
 * colonies): its OK and the wait for Esc (true) or OK, Enter (false) */
static bool report_page_wait(void)
{
    report_ok_button(-2, -1);
    screen_update(0, 0, 0, 0, 320, 200);
    input_reset();
    int end;
    do {
        check_music();
        poll_input(0);
        int16_t key = key_ready() ? key_get() : 0;
        end = report_scroll_end(key, 0);
        sync_frame(0, 1);
    } while (end < 0);
    input_reset();
    flush_keys();
    return end == 1;
}

/* the scrolled list until Esc (true: the report left) or OK, Enter (false) */
static bool report_scroll(ScrollList *list, void (*row)(int i, int y, void *ctx), void *ctx)
{
    int end;
    bool redraw = true;
    input_reset();
    backend_wheel_amount(); /* a turn of the wheel before the report opened is not its */
    for (;;) {
        if (redraw) {
            PURE_DRAW("report_scroll");
            scroll_list_draw(list, row, ctx);
            screen_update(0, 0, 0, 0, 320, 200);
        }
        check_music();
        poll_input(0);
        int16_t key = key_ready() ? key_get() : 0;
        int did = scroll_list_input(list, key);
        redraw = (did & SCROLL_MOVED) != 0;
        if ((end = report_scroll_end(key, did)) >= 0)
            break;
        if (!scroll_list_moving(list))
            sync_frame(0, 1);
    }
    input_reset();
    flush_keys();
    return end == 1;
}

/* the nation's colonies, in the original's order, each made the current colony first as the
 * original's loop made it (the last of all colonies is current after) */
static std::vector<int16_t> report_colonies(int16_t nation)
{
    std::vector<int16_t> colonies;
    for (int16_t c = 0; g_game.colony_count > c; c++) {
        set_colony(c);
        if (g_cur_colony_rec->nation == (uint8_t)nation)
            colonies.push_back(c);
    }
    return colonies;
}

void reports_indian(int16_t nation)
{
    DRAW_SURVEY("reports_indian");
    PageScope page; /* the wide view: this screen is a page (canvas.h) */
    int16_t tnationc;
    DOS_LOCAL(char, buf, [0x50]);
    int16_t mood;
    int16_t missions;
    int16_t sa;
    int16_t x0m;
    int16_t y0m;
    int16_t villages;
    int16_t face;
    int16_t ia;
    int16_t xd;
    int16_t muskets_totaln;
    int16_t ye;
    uint8_t colour;

    report_load_picture(1);
    draw_centered(strings(g_misc_words[MISC_INDIAN_ADVISOR_REPORT]), 0, 320, 5, 144);
    x0m = 10;
    y0m = 25;
    for (ia = 0; ia < 8; ia++) {
        set_tribe(ia);
        tnationc = g_cur_tribe_nation;
        if (!(get_treaty(nation, tnationc) & TREATY_CONTACT) && !(g_cur_tribe_rec->flags & 0x80))
            continue;
        {
            xd = x0m;
            ye = y0m;
            mood = piss_factor(pissed(ia, nation));
            face = ((int16_t)(pissed(ia, nation) - (mood * 25))) / 5;
            if (mood > 0)
                face = 4 - face;
            face = minimax(face, 0, 4);
            if ((get_treaty(nation, tnationc) & TREATY_PEACE) == 0) {
            }
            if (g_cur_tribe_rec->flags & 0x80)
                mood = 3;
            draw_icon(mood + 114, (IconSheet__v2 *)(g_icons), &g_screen_port, xd, ye);
            xd += 20;
            ye += 3;
            colour = tnationc < 4 ? g_nation_colour[tnationc] : g_tribe_colour[tnationc - 4];
            if (tnationc == 10)
                colour = 12;
            buf[0] = 0;
            say_string(buf, get_name(tnationc));
            colon_string(buf);
            if (g_cur_tribe_rec->flags & 0x80) {
                say_string(buf, g_misc_words[MISC_EXTINCT]);
                draw_string(buf, xd, ye + 1, 0);
                draw_string(buf, xd + 1, ye, 0);
                draw_string(buf, xd + 1, ye + 1, 0);
                xd = draw_string(buf, xd, ye, colour);
            } else {
                draw_string(buf, xd + 1, ye, 0);
                draw_string(buf, xd, ye + 1, 0);
                draw_string(buf, xd + 1, ye + 1, 0);
                xd = draw_string(buf, xd, ye, colour);
            }
            if (!(g_cur_tribe_rec->flags & 0x80)) {
                buf[0] = 0;
                say_string(buf, g_level[g_cur_tribe_rec->level].name);
                xd = 310 - text_width_far(buf);
                draw_string(buf, xd + 1, ye, 0);
                draw_string(buf, xd, ye + 1, 0);
                draw_string(buf, xd + 1, ye + 1, 0);
                draw_string(buf, xd, ye, colour);
                xd = x0m + 30;
                ye += g_font->height + 2;
                villages = 0;
                missions = 0;
                for (sa = 0; sa < g_game.settlement_count; sa++) {
                    if (g_settlements[sa].owner == (uint8_t)tnationc) {
                        set_village(sa);
                        villages++;
                        if ((g_cur_settlement_rec->mission & 0xf) == (char)nation)
                            missions++;
                    }
                }
                muskets_totaln = g_cur_tribe_rec->muskets;
                for (sa = 0; sa < g_game.unit_count; sa++) {
                    if (unit_nation(sa) == (uint8_t)tnationc
                        && (g_units[sa].type == UNIT_ARMED_BRAVES
                            || g_units[sa].type == UNIT_MOUNTED_WARRIORS))
                        muskets_totaln++;
                }
                muskets_totaln *= 50;
                buf[0] = 0;
                say_number(buf, villages);
                space_string(buf);
                if (villages == 1)
                    say_string(buf, g_level[g_cur_tribe_rec->level].settlement);
                else
                    say_string(buf, g_level[g_cur_tribe_rec->level].settlements);
                draw_string(buf, xd, ye, 0);
                xd += 56;
                if (missions != 0) {
                    buf[0] = 0;
                    say_number(buf, missions);
                    space_string(buf);
                    if (missions == 1)
                        say_string(buf, g_misc_words[MISC_MISSION]);
                    else
                        say_string(buf, g_misc_words[MISC_MISSIONS]);
                    draw_string(buf, xd, ye, 0);
                }
                xd += 56;
                if (muskets_totaln != 0) {
                    buf[0] = 0;
                    say_number(buf, muskets_totaln);
                    space_string(buf);
                    say_string(buf, g_goods_name_word[GOODS_MUSKETS]);
                    draw_string(buf, xd, ye, 0);
                }
                xd += 56;
                if (g_cur_tribe_rec->horse_herds != 0) {
                    buf[0] = 0;
                    say_number(buf, g_cur_tribe_rec->horse_herds);
                    space_string(buf);
                    say_string(buf, g_misc_words[MISC_HORSE_HERDS]);
                    draw_string(buf, xd, ye, 0);
                }
            }
            y0m += 21;
        }
    }
    report_page_done(true);
}

void reports_religious(int16_t nation)
{
    DRAW_SURVEY("reports_religious");
    PageScope page; /* the wide view: this screen is a page (canvas.h) */
    DOS_LOCAL(char, text, [0x28]);
    int16_t x, y;

    set_europe(nation);
    report_load_picture(2);
    draw_centered(strings(g_misc_words[MISC_RELIGIOUS_ADVISOR_REPORT]), 0, 320, 5, 144);
    x = 10;
    y = 25;
    draw_icon_row(57, g_cur_nation_rec->need, g_cur_nation_rec->crosses, x, y, 300, 0, 0, 1);
    if (*((uint8_t *)&g_game.game_flags + 1) & GAMEFLAG_HI_CHEAT_MENU) {
        sprintf(text, LIT("(%d of %d)"), g_cur_nation_rec->crosses, g_cur_nation_rec->need);
        draw_string(text, x, y, 15);
    }
    report_page_done(true);
}

void reports_continental(int16_t nation)
{
    DRAW_SURVEY("reports_continental");
    PageScope page; /* the wide view: this screen is a page (canvas.h) */
    DOS_LOCAL(char, buf, [0x50]);
    int16_t ncol;
    int16_t target;
    int16_t xk;
    int16_t royal_totalj;
    int16_t yl;
    int16_t intervention_totaln;
    int16_t bit;
    int16_t rebels;
    int16_t have;
    int16_t cx;
    int16_t cy;
    int16_t tories;
    int16_t population;

    set_europe(nation);
    report_load_picture(3);
    draw_centered(strings(g_misc_words[MISC_CONTINENTAL_CONGRESS_ACTIV]), 0, 320, 5, 144);
    xk = 4;
    yl = 25;
    buf[0] = 0;
    if ((g_game.game_flags & GAMEFLAG_INDEPENDENCE) == 0) {
        say_string(buf, g_misc_words[MISC_NEXT_CONTINENTAL_CONGRESS]);
        colon_string(buf);
        if (g_cur_nation_rec->next_father >= 0) {
            open_string(buf);
            say_string(buf, g_fathers[g_cur_nation_rec->next_father].name);
            close_string(buf);
        }
    } else if ((g_game.game_flags & GAMEFLAG_INTERVENTION) == 0) {
        say_string(buf, get_adjective(g_game.intervention_nation));
        space_string(buf);
        say_string(buf, g_misc_words[MISC_INTERVENTION]);
        colon_string(buf);
    }
    target = freedom_level(nation);
    if (g_game.game_flags & GAMEFLAG_INTERVENTION)
        target = max(g_cur_nation_rec->bells, target);
    have = min(g_cur_nation_rec->bells, target);
    if (*((uint8_t *)&g_game.game_flags + 1) & GAMEFLAG_HI_CHEAT_MENU) {
        space_string(buf);
        open_string(buf);
        say_number(buf, target - have);
        space_string(buf);
        say_string(buf, g_misc_words[MISC_IN]);
        space_string(buf);
        say_number(buf, target);
        close_string(buf);
    }
    draw_string(buf, xk, yl, 146);
    yl += g_font->height + 2;
    draw_icon_row(63, target, have, xk, yl, 300, 0, 0, 1);
    yl = (yl + g_icons->icon[63].h) + 2;
    population = max(g_nation_population[nation], 1);
    rebels = (int16_t)((int32_t)population * g_game.rebel_sentiment / 100);
    tories = population - rebels;
    buf[0] = 0;
    say_string(buf, g_misc_words[MISC_REBEL]);
    space_string(buf);
    say_string(buf, g_misc_words[MISC_SENTIMENT]);
    colon_string(buf);
    say_number(buf, g_game.rebel_sentiment);
    percent_string(buf);
    space_string(buf);
    space_string(buf);
    space_string(buf);
    say_string(buf, g_misc_words[MISC_TORY]);
    space_string(buf);
    say_string(buf, g_misc_words[MISC_SENTIMENT]);
    colon_string(buf);
    say_number(buf, 100 - g_game.rebel_sentiment);
    percent_string(buf);
    yl += 12;
    draw_string(buf, xk, yl, 146);
    yl = (yl + g_font->height) + 2;
    reset_multi_icon();
    add_multi_icon(124, rebels, 0);
    add_multi_icon(125, tories, 0);
    draw_multi_icon_row(xk, yl, 300, 4);
    yl += (int16_t)(g_icons->icon[124].h + 14);
    royal_totalj = intervention_totaln = 0;
    for (bit = 0; bit < 4; bit++) {
        royal_totalj += g_game.royal_forces[bit];
        intervention_totaln += g_game.force[bit];
    }
    if (royal_totalj != 0) {
        buf[0] = 0;
        say_string(buf, get_true_adjective(nation));
        space_string(buf);
        say_string(buf, g_misc_words[MISC_EXPEDITIONARY_FORCE]);
        colon_string(buf);
        draw_string(buf, xk, yl, 146);
        yl += g_font->height + 2;
        reset_multi_icon();
        add_multi_icon(g_unit_types[UNIT_REGULARS].icon, g_game.royal_forces[ROYAL_REGULARS], 0);
        add_multi_icon(g_unit_types[UNIT_CAVALRY].icon, g_game.royal_forces[ROYAL_CAVALRY], 0);
        add_multi_icon(g_unit_types[UNIT_ARTILLERY].icon, g_game.royal_forces[ROYAL_ARTILLERY], 0);
        add_multi_icon(g_unit_types[UNIT_MAN_O_WAR].icon, g_game.royal_forces[ROYAL_MAN_O_WAR], 0);
        g_draw_labels = 1;
        draw_multi_icon_row(xk, yl, 300, 4);
        g_draw_labels = 0;
        yl += (int16_t)(g_icons->icon[124].h + 14);
    }
    if (intervention_totaln != 0) {
        buf[0] = 0;
        say_string(buf, get_adjective(g_game.intervention_nation));
        space_string(buf);
        say_string(buf, g_misc_words[MISC_INTERVENTION_FORCE]);
        colon_string(buf);
        draw_string(buf, xk, yl, 146);
        yl += g_font->height + 2;
        reset_multi_icon();
        add_multi_icon(g_unit_types[UNIT_CONTINENTAL_ARMY].icon, g_game.force[ROYAL_REGULARS], 0);
        add_multi_icon(g_unit_types[UNIT_CONTINENTAL_CAVALRY].icon, g_game.force[ROYAL_CAVALRY], 0);
        add_multi_icon(g_unit_types[UNIT_ARTILLERY].icon, g_game.force[ROYAL_ARTILLERY], 0);
        add_multi_icon(g_unit_types[UNIT_MAN_O_WAR].icon, g_game.force[ROYAL_MAN_O_WAR], 0);
        g_draw_labels = 1;
        draw_multi_icon_row(xk, yl, 300, 4);
        g_draw_labels = 0;
        yl += (int16_t)(g_icons->icon[124].h + 14);
    }
    buf[0] = 0;
    say_string(buf, g_misc_words[MISC_FOUNDING_FATHERS]);
    colon_string(buf);
    draw_string(buf, xk, yl, 146);
    cx = xk;
    yl += g_font->height + 2;
    cy = yl;
    ncol = 0;
    for (bit = 0; bit < 25; bit++) {
        if (has_father(nation, bit)) {
            buf[0] = 0;
            say_string(buf, g_fathers[bit].name);
            draw_string(buf, cx, cy, 97);
            cx += 78;
            ncol++;
            if (ncol >= 4) {
                ncol = 0;
                cy += g_font->height + 2;
                cx = xk;
            }
        }
    }
    report_page_done(true);
    if (g_open_flag == 0 && g_modal_active == 0)
        show_fathers(nation, -1);
}

/* the labor report's page for one specialty without its colonies' lines: the counts per colony
 * (counts, by colony) and at sea, outside a colony and in all, drawn; the colonies made current
 * one by one as the original's count made them */
static void labor_detail_page(int16_t nation, int16_t spec, int16_t count, int16_t *counts)
{
    int16_t atseab = 0;
    char buf[0x50];
    int16_t ji;
    int16_t spa;
    int16_t key;
    int16_t xn;
    int16_t outside = 0;
    int16_t yo;
    int16_t ia;
    int16_t ui;
    int16_t total = 0;
    int16_t x2b;
    int16_t y2b;
    int16_t colony;

    memset(counts, 0, sizeof(int16_t) * ColonyTable::MAX);
    key = spec;
    if (key == JOB_COLONIST)
        key = JOB_COLONIST_ALT;
    for (ia = 0; g_game.colony_count > ia; ia++) {
        set_colony(ia);
        if (g_cur_colony_rec->nation != (uint8_t)nation)
            continue;
        for (ji = 0; g_cur_colony_rec->pop > ji; ji++) {
            spa = get_specialty(ji);
            if (spa == key) {
                total++;
                counts[ia]++;
            }
        }
    }
    for (ui = 0; g_game.unit_count > ui; ui++) {
        if (unit_nation(ui) != (uint8_t)nation)
            continue;
        if (is_colonist(ui) == 0)
            continue;
        spa = g_units[ui].spec;
        if (spa != key)
            continue;
        if (on_map(g_units[ui].x, g_units[ui].y) == 0) {
            atseab++;
            continue;
        }
        colony = find_colony(g_units[ui].x, g_units[ui].y);
        if (colony >= 0) {
            total++;
            counts[colony]++;
        } else
            outside++;
    }
    report_load_picture(4);
    draw_centered(strings(g_misc_words[MISC_LABOR_ADVISOR_REPORT]), 0, 320, 5, 144);
    yo = g_font->height + 6;
    buf[0] = 0;
    open_string(buf);
    say_string(buf, g_spec_recs[spec].expert);
    close_string(buf);
    draw_centered(buf, 0, 320, yo, 145);
    piece_icon_draw(ColonistIcon(spec), 2, 24, 3);
    buf[0] = 0;
    say_string(buf, g_spec_recs[spec].expert);
    colon_string(buf);
    say_number(buf, count);
    draw_string(buf, 14, 30, 146);
    xn = 160;
    y2b = yo = 25;
    for (ia = 0; ia < 3; ia++) {
        buf[0] = 0;
        say_string(buf, g_misc_words[MISC_OFF_MAPBOARD_EUROPE + ia]);
        colon_string(buf);
        draw_string(buf, xn, y2b, 146);
        x2b = xn + 95;
        buf[0] = 0;
        switch (ia) {
        case 0:
            say_number(buf, atseab);
            break;
        case 1:
            say_number(buf, outside);
            break;
        case 2:
            say_number(buf, total);
            break;
        }
        draw_string(buf, x2b, y2b, 146);
        y2b += g_font->height + 1;
    }
}

/* the colonies' lines of the specialty's page: three colonies a line, the first line's top at y2b,
 * 10 lines at most; the colonies made current as they are looked at. draw false: only that */
static void labor_detail_lines(const int16_t *counts, int16_t y2b, bool draw)
{
    char buf[0x50];
    int16_t xn;
    int16_t x2b;
    int16_t ncol;
    int16_t nrowc;
    int16_t ia;

    x2b = xn = 2;
    nrowc = ncol = 0;
    for (ia = 0; g_game.colony_count > ia; ia++) {
        set_colony(ia);
        if (counts[ia] != 0) {
            if (draw) {
                strcpy(buf, g_cur_colony_rec->name);
                colon_string(buf);
                say_number(buf, counts[ia]);
                draw_string(buf, x2b, y2b, 97);
            }
            x2b += 105;
            ncol++;
            if (ncol >= 3) {
                ncol = 0;
                y2b += 9;
                x2b = xn;
                nrowc++;
                if (nrowc == 10)
                    break;
            }
        }
    }
}

enum { LABOR_ROWS = 10, LABOR_ROW_H = 9, LABOR_TOP = 65, LABOR_PER_ROW = 3 };

struct LaborRows {
    const std::vector<int16_t> *colonies;
    const int16_t *counts;
};

static void labor_detail_row_at(int i, int y, void *ctx)
{
    const LaborRows *r = (const LaborRows *)ctx;
    char buf[0x50];
    for (int k = 0; k < LABOR_PER_ROW; k++) {
        size_t n = (size_t)(i * LABOR_PER_ROW + k);
        if (n >= r->colonies->size())
            break;
        int16_t c = (*r->colonies)[n];
        set_colony(c);
        strcpy(buf, g_cur_colony_rec->name);
        colon_string(buf);
        say_number(buf, r->counts[c]);
        draw_string(buf, (int16_t)(2 + k * 105), (int16_t)y, 97);
    }
}

/* opencol: the specialty's colonies in a list that scrolls (report_scroll), every one of them, not
 * the first 30; the colonies made current first as the original's page made them */
static void extended_labor_scroll(int16_t nation, int16_t spec, int16_t count)
{
    int16_t counts[ColonyTable::MAX]; /* one per colony: the original's 48, or a raised limit's */
    std::vector<int16_t> colonies;
    ScrollList list;
    labor_detail_page(nation, spec, count, counts); /* drawn as the original draws it */
    labor_detail_lines(counts, LABOR_TOP, false);   /* (the colonies made current, as its lines) */
    report_ok_button(-2, -1);
    for (int16_t c = 0; g_game.colony_count > c; c++)
        if (counts[c] != 0)
            colonies.push_back(c);
    int lines = ((int)colonies.size() + LABOR_PER_ROW - 1) / LABOR_PER_ROW;
    scroll_list_init(&list, lines, LABOR_ROWS, 2, LABOR_TOP, 317, LABOR_ROW_H);
    list.cursor = false;
    scroll_list_keep(&list);
    LaborRows rows = {&colonies, counts};
    report_scroll(&list, labor_detail_row_at, &rows);
}

void extended_labor_report(int16_t nation, int16_t spec, int16_t count)
{
    if (report_scrolls()) { /* opencol: the colonies scroll */
        extended_labor_scroll(nation, spec, count);
        return;
    }
    DRAW_SURVEY("extended_labor_report");
    int16_t counts[ColonyTable::MAX]; /* one per colony: the original's 48, or a raised limit's */

    labor_detail_page(nation, spec, count, counts);
    labor_detail_lines(counts, LABOR_TOP, true);
    report_page_done(true);
}

/* the nation's colonists by specialty, in its colonies and on the map (29: the indentured and
 * the criminals' 28 counted with the free colonists' 19, as the report shows them) */
static void labor_counts(int16_t nation, int16_t *counts)
{
    int16_t io;
    int16_t uo;
    int16_t sph;
    int16_t sj;

    memset(counts, 0, 58);
    for (io = 0; g_game.colony_count > io; io++) {
        set_colony(io);
        if (g_cur_colony_rec->nation != (uint8_t)nation)
            continue;
        for (uo = 0; g_cur_colony_rec->pop > uo; uo++) {
            sph = get_specialty(uo);
            counts[sph]++;
        }
    }
    for (sj = 0; g_game.unit_count > sj; sj++) {
        if (unit_nation(sj) != (uint8_t)nation)
            continue;
        if (is_colonist(sj) != 0)
            counts[g_units[sj].spec]++;
    }
    counts[19] += counts[28];
}

void reports_labor(int16_t nation)
{
    DRAW_SURVEY("reports_labor");
    PageScope page; /* the wide view: this screen is a page (canvas.h) */
    DOS_LOCAL(char, buf, [0x50]);
    DOS_LOCAL(int16_t, cell_x, [0x1d]);
    DOS_LOCAL(int16_t, counts, [0x1d]);
    DOS_LOCAL(int16_t, cell_y, [0x1d]);
    int16_t key;
    int16_t nf;
    int16_t x0m;
    int16_t y0m;
    DOS_LOCAL(int16_t, coli, );
    int16_t io;
    int16_t tx;
    int16_t ty;
    int16_t colw;
    int16_t xd;
    int16_t rowh;
    int16_t sj;
    int16_t ye;

    for (;;) { /* again after a zoomed report */
        set_europe(nation);
        report_load_picture(4);
        draw_centered(strings(g_misc_words[MISC_LABOR_ADVISOR_REPORT]), 0, 320, 5, 144);
        draw_centered(strings(g_misc_words[MISC_CLICK_ON_ITEM_TO_ZOOM]), 0, 320, g_font->height + 6, 145);
        x0m = 2;
        y0m = 25;
        for (io = 0; io < 29; io++) {
            cell_x[io] = 320;
            cell_y[io] = 200;
        }
        labor_counts(nation, counts);
        ye = y0m;
        xd = x0m;
        colw = 105;
        rowh = 18;
        nf = 0;
        coli = 0;
        for (io = 0; io < 29; io++) {
            sj = io;
            if (sj == 19)
                continue;
            if (sj == 23)
                continue;
            if (sj == 18)
                continue;
            if (sj == 28)
                sj = 19;
            cell_x[sj] = xd;
            cell_y[sj] = ye;
            piece_icon_draw(ColonistIcon(sj), xd, ye - 1, 3);
            buf[0] = 0;
            say_string(buf, g_spec_recs[sj].expert);
            text_width(0, g_font, buf);
            ty = ye + 1;
            draw_string(buf, xd + 12, ty, 146);
            ty += g_font->height + 1;
            buf[0] = 0;
            say_number(buf, counts[sj]);
            tx = xd + 39;
            draw_string(buf, tx, ty, 97);
            ye += rowh;
            nf++;
            if (((coli != 0) + 8) <= nf && coli < 2) {
                nf = 0;
                coli++;
                ye = y0m;
                xd += colw;
            }
        }
        key = report_page_done(true);
        if (key == 0) {
            sj = -1;
            if (g_mouse_x < 286 || g_mouse_y < 184) {
                for (io = 0; io < 29; io++)
                    if (mouse_in_rect(cell_x[io], cell_y[io], colw, rowh))
                        sj = io;
            }
            if (sj >= 0) {
                extended_labor_report(nation, sj, counts[sj]);
                continue;
            }
        }
        break;
    }
}

/* the trade report's colonies' page: the picture, the titles, the goods' icons, the columns; the
 * lines between its rows too (rows: the original's page), or only the top's and the bottom's
 * (opencol's list, whose rows draw their own lines as they scroll) */
static void econ_report_heads(int16_t nation, bool rows)
{
    int16_t x;
    int16_t i;
    int16_t y;

    set_europe(nation);
    report_load_picture(5);
    draw_centered(strings(g_misc_words[MISC_ECONOMIC_ADVISOR_REPORT]), 0, 320, 5, 144);
    draw_centered(strings(g_misc_words[MISC_CARGO_IN_PORT]), 0, 320, g_font->height + 6, 145);
    x = 90;
    y = 25;
    vline(x - 3, 25, 178, g_screen_port, 119);
    for (i = 0; i < 16; i++) {
        draw_icon(i + 23, (IconSheet__v2 *)(g_icons), &g_screen_port, x, y + 2);
        x += 14;
        vline(x - 3, 25, 178, g_screen_port, 119);
    }
    if (rows)
        for (i = 0; i < 18; i++)
            hline(2, 311, (i * 8) + 42, g_screen_port, 119);
    else { /* the top's and the bottom's */
        hline(2, 311, 42, g_screen_port, 119);
        hline(2, 311, 178, g_screen_port, 119);
    }
}

void econ_report3(int16_t nation)
{
    DRAW_SURVEY("econ_report3");
    econ_report_heads(nation, true);
}

/* a row of the trade report's colonies: the current colony's name and its stock of each goods, its
 * line's top at yl */
static void econ_report_row(int16_t xl, int16_t yl, char *buf)
{
    int16_t amount;
    int16_t xsk;
    int16_t goods;
    int16_t xxl;
    int16_t color;

    draw_string((char *)g_cur_colony_rec->name, xl, yl + 2, 146);
    xxl = 85;
    for (goods = 0; goods < 16; goods++) {
        amount = g_cur_colony_rec->stock[goods];
        itoa(amount, buf, 10);
        color = 0;
        if (amount != 0)
            color = 97;
        if (amount >= 100)
            color = 146;
        xsk = xxl;
        if (amount < 1000)
            xsk += 4;
        if (amount < 100)
            xsk += 4;
        if (amount < 10)
            xsk += 4;
        if (amount >= 1000) {
            itoa(amount / 1000, buf, 10);
            space_string(buf);
            say_string(buf, g_misc_words[MISC_K]);
            color = 14;
            xsk += 4;
        }
        draw_string(buf, xsk, yl + 2, color);
        xxl += 14;
    }
}

enum { ECON_ROWS = 17, ECON_ROW_H = 8, ECON_TOP = 43 };

struct ReportRows {
    const std::vector<int16_t> *items;
    int16_t nation;
    char *buf;
};

static void econ_report_row_at(int i, int y, void *ctx)
{
    const ReportRows *r = (const ReportRows *)ctx;
    set_colony((*r->items)[(size_t)i]);
    hline(2, 311, (int16_t)(y - 1), g_screen_port, 119);
    econ_report_row(2, (int16_t)(y - 1), r->buf);
}

/* opencol: the trade report's colonies in one list that scrolls (report_scroll) */
static void econ_report2_scroll(int16_t nation)
{
    DOS_LOCAL(char, buf, [0x50]);
    set_europe(nation);
    std::vector<int16_t> colonies = report_colonies(nation);
    ScrollList list;
    scroll_list_init(&list, (int)colonies.size(), ECON_ROWS, 2, ECON_TOP, 318, ECON_ROW_H);
    list.cursor = false;
    list.clip_h = ECON_ROWS * ECON_ROW_H - 1; /* the grid's bottom line is the page's */
    {
        PURE_DRAW("econ_report2_scroll");
        econ_report_heads(nation, list.count < ECON_ROWS); /* (too few to scroll: the whole grid) */
        report_ok_button(-2, -1);
        scroll_list_keep(&list);
    }
    ReportRows rows = {&colonies, nation, buf};
    report_scroll(&list, econ_report_row_at, &rows);
}

void econ_report2(int16_t nation)
{
    if (report_scrolls()) { /* opencol: the list scrolls */
        econ_report2_scroll(nation);
        return;
    }
    DRAW_SURVEY("econ_report2");
    DOS_LOCAL(char, buf, [0x50]);
    int16_t more;
    int16_t xl;
    int16_t yl;
    int16_t colony;
    int16_t rows;

    econ_report3(nation);
    xl = 2;
    yl = 42;
    rows = more = 0;
    for (colony = 0; g_game.colony_count > colony; colony++) {
        set_colony(colony);
        if (g_cur_colony_rec->nation != (uint8_t)nation)
            continue;
        econ_report_row(xl, yl, buf);
        yl += 8;
        rows++;
        if (rows >= 17) {
            report_page_done(false);
            econ_report3(nation);
            xl = 2;
            yl = 42;
            rows = 0;
            more = 1;
        }
    }
    if (rows != 0 || more == 0)
        report_page_done(true);
}

void reports_econ(int16_t nation)
{
    DRAW_SURVEY("reports_econ");
    PageScope page; /* the wide view: this screen is a page (canvas.h) */
    int32_t amountl;
    DOS_LOCAL(char, buf, [0x50]);
    int16_t xl;
    int16_t yl;
    DOS_LOCAL(char, buf2h, [0x28]);
    int16_t io;
    int16_t cx;
    int16_t y0b;
    int16_t colour;
    int16_t wg;

    set_europe(nation);
    report_load_picture(5);
    draw_centered(strings(g_misc_words[MISC_ECONOMIC_ADVISOR_REPORT]), 0, 320, 5, 144);
    draw_centered(strings(g_misc_words[MISC_EUROPEAN_TRADE]), 0, 320, g_font->height + 6, 145);
    xl = 70;
    vline(xl - 3, 25, 161, g_screen_port, 119);
    buf[0] = 0;
    say_string(buf, g_misc_words[MISC_TONS]);
    yl = 25;
    y0b = yl;
    draw_string(buf, xl + 6, y0b, 146);
    buf[0] = 0;
    say_string(buf, g_misc_words[MISC_GOLD]);
    wg = text_width(0, g_font, buf) - 1;
    cx = (xl + 54) - wg;
    draw_string(buf, cx + 20, y0b, 146);
    xl += 100;
    cx = xl;
    buf[0] = 0;
    say_string(buf, g_misc_words[MISC_BID_PRICE]);
    draw_string(buf, cx, y0b, 146);
    cx += 50;
    buf[0] = 0;
    say_string(buf, g_misc_words[MISC_ASK_PRICE]);
    draw_string(buf, cx, y0b, 146);
    for (io = 0; io < 17; io++)
        hline(2, 312, (io * 8) + 33, g_screen_port, 119);
    xl = 2;
    yl = 33;
    for (io = 0; io < 16; io++) {
        buf[0] = 0;
        say_string(buf, g_goods_name_word[io]);
        draw_string(buf, xl, yl + 2, 146);
        cx = 70;
        amountl = g_nations[nation].trade_tons[io];
        if (amountl >= 0)
            colour = 2;
        else {
            amountl = 0 - amountl;
            colour = 4;
        }
        buf2h[0] = 0;
        if (amountl >= 10000) {
            amountl /= 1000;
            say_string(buf2h, g_misc_words[MISC_K]);
        }
        buf[0] = 0;
        say_long(buf, amountl);
        strcat(buf, buf2h);
        colour += 8;
        wg = text_width(0, g_font, buf) - 1;
        draw_string(buf, (cx + 21) - wg, yl + 2, colour);
        amountl = g_nations[nation].trade_gold[io];
        if (amountl >= 0)
            colour = 2;
        else {
            colour = 4;
            amountl = 0 - amountl;
        }
        buf2h[0] = 0;
        if (amountl >= 10000) {
            amountl /= 1000;
            say_string(buf2h, g_misc_words[MISC_K]);
        }
        buf[0] = 0;
        say_long(buf, amountl);
        strcat(buf, buf2h);
        strcat(buf, LIT("$"));
        colour += 8;
        wg = text_width(0, g_font, buf) - 1;
        draw_string(buf, (cx + 74) - wg, yl + 2, colour);
        buf[0] = 0;
        say_bucks(buf, (int32_t)europe_bid_price(io));
        colour = 97;
        wg = text_width(0, g_font, buf) - 1;
        cx += 100;
        draw_string(buf, (cx + 29) - wg, yl + 2, colour);
        buf[0] = 0;
        say_bucks(buf, (int32_t)europe_ask_price(io));
        wg = text_width(0, g_font, buf) - 1;
        cx += 50;
        draw_string(buf, (cx + 30) - wg, yl + 2, colour);
        yl += 8;
    }
    if (report_scrolls()) { /* opencol: Esc leaves, OK goes on to the colonies' list */
        if (report_page_wait())
            return;
    } else
        report_page_done(false);
    econ_report2(nation);
}

void colony_report_top(void)
{
    int16_t y;

    report_load_picture(6);
    draw_centered(strings(g_misc_words[MISC_COLONY_ADVISOR_REPORT]), 0, 320, 5, 144);
    y = g_font->height + 6;
    draw_centered(strings(g_misc_words[MISC_SONS_OF_LIBERTY]), 0, 320, y, 145);
}

/* the liberty report's updates for the current colony: its claims and yields (draw_check.h) */
static void colony_liberty_update(void)
{
    colony_indian_table();
    compute_colony_parameters();
    compute_colony_yield();
}

/* a row of the liberty report: the current colony's fort and name, its rebels, its press, its
 * bells and its statesmen, at yl (its updates first, as the original's loop) */
static void colony_liberty_row(int16_t margin, int16_t yl, char *buf)
{
    int16_t jh;
    int16_t portrait;
    int16_t job;
    int16_t xb;
    int16_t ty;

    colony_liberty_update(); /* updates: the colony's claims and yields (draw_check.h) */
    xb = margin;
    FortDraw(g_cur_colony_idx, xb + 2, yl, g_screen_port, 100, 1, 0);
    xb += 20;
    draw_string((char *)g_cur_colony_rec->name, xb + 3, yl + 7, 146);
    ty = yl + 7;
    xb = 110;
    draw_icon(124, (IconSheet__v2 *)(g_icons), &g_screen_port, xb, yl + 2);
    xb += (int16_t)(g_icons->icon[124].w + 2);
    buf[0] = 0;
    say_number(buf, colony_rebel());
    percent_string(buf);
    draw_string(buf, xb + 3, ty, 146);
    xb = 150;
    buf[0] = 0;
    if (has_building(BUILDING_NEWSPAPER))
        say_string(buf, g_buildings[BUILDING_NEWSPAPER].name);
    else if (has_building(BUILDING_PRINTING_PRESS))
        say_string(buf, g_misc_words[MISC_PRESS]);
    draw_string(buf, xb + 3, yl + 7, 146);
    xb = 210;
    draw_icon(63, (IconSheet__v2 *)(g_icons), &g_screen_port, xb, yl + 2);
    xb += (int16_t)(g_icons->icon[63].w + 2);
    buf[0] = 0;
    say_number(buf, g_prod__i16[PROD_BELLS]);
    draw_string(buf, xb + 3, yl + 7, 146);
    xb = 250;
    for (jh = 0; g_cur_colony_rec->pop > jh; jh++) {
        job = get_job(jh);
        if (job == JOB_STATESMAN) {
            portrait = get_icon(jh);
            piece_icon_draw(portrait, xb, yl + 1, 7);
            xb += 12;
        }
    }
}

enum { COLONY_ROWS = 9, COLONY_ROW_H = 17, COLONY_TOP = 20 };

static void colony_liberty_row_at(int i, int y, void *ctx)
{
    const ReportRows *r = (const ReportRows *)ctx;
    set_colony((*r->items)[(size_t)i]);
    colony_liberty_row(2, (int16_t)y, r->buf);
}

/* opencol: the liberty report in one list that scrolls (report_scroll): each colony's updates
 * made once, in the original's order, then the rows drawn as pure draws */
static void colony_liberty_scroll(int16_t nation)
{
    PageScope page; /* the wide view: this screen is a page (canvas.h) */
    DOS_LOCAL(char, buf, [0x50]);
    set_europe(nation);
    std::vector<int16_t> colonies;
    for (int16_t c = 0; g_game.colony_count > c; c++) {
        set_colony(c);
        if (g_cur_colony_rec->nation != (uint8_t)nation)
            continue;
        colony_liberty_update();
        colonies.push_back(c);
    }
    ScrollList list;
    scroll_list_init(&list, (int)colonies.size(), COLONY_ROWS, 2, COLONY_TOP, 317, COLONY_ROW_H);
    list.cursor = false;
    {
        PURE_DRAW("colony_liberty_scroll");
        colony_report_top();
        report_ok_button(-2, -1);
        scroll_list_keep(&list);
    }
    ReportRows rows = {&colonies, nation, buf};
    report_scroll(&list, colony_liberty_row_at, &rows);
}

void colony_liberty_report(int16_t nation)
{
    if (report_scrolls()) { /* opencol: the list scrolls */
        colony_liberty_scroll(nation);
        return;
    }
    DRAW_SURVEY("colony_liberty_report");
    PageScope page; /* the wide view: this screen is a page (canvas.h) */
    DOS_LOCAL(char, buf, [0x50]);
    int16_t more;
    int16_t margin;
    int16_t yl;
    int16_t io;
    int16_t rows;

    set_europe(nation);
    margin = 2;
    yl = 20;
    colony_report_top();
    rows = more = 0;
    for (io = 0; g_game.colony_count > io; io++) {
        set_colony(io);
        if (g_cur_colony_rec->nation != (uint8_t)nation)
            continue;
        colony_liberty_row(margin, yl, buf);
        yl += 17;
        rows++;
        if (rows >= 9) {
            report_page_done(false);
            colony_report_top();
            margin = 2;
            yl = 20;
            rows = 0;
            more = 1;
        }
    }
    if (rows != 0 || more == 0)
        report_page_done(true);
}

void colony_military_top(void)
{
    int16_t y;

    report_load_picture(6);
    draw_centered(strings(g_misc_words[MISC_COLONY_ADVISOR_REPORT]), 0, 320, 5, 144);
    y = g_font->height + 6;
    draw_centered(strings(g_misc_words[MISC_MILITARY_GARRISONS]), 0, 320, y, 145);
}

/* the military report's update for the current colony: the stack on its square checked and sorted
 * by class, the order the game keeps (draw_check.h); its top unit, and *count its units */
static int16_t colony_military_update(int16_t *count)
{
    int16_t top = top_unit_in_square(g_cur_colony_rec->x, g_cur_colony_rec->y);
    *count = stack_check(top, 10);
    sort_stack_by_class(top, 1); /* an update: the stack's order is the game's (draw_check.h) */
    return top;
}

/* a row of the military report: the current colony's fort and name and its soldiers, at yo (its
 * update first, as the original's loop) */
static void colony_military_row(int16_t x0n, int16_t yo)
{
    int16_t count;
    int16_t top;
    int16_t step;
    int16_t xc;
    int16_t ug;

    xc = x0n;
    FortDraw(g_cur_colony_idx, xc + 2, yo, g_screen_port, 100, 1, 0);
    xc += 20;
    draw_string((char *)g_cur_colony_rec->name, xc + 3, yo + 7, 146);
    xc = 110;
    top = colony_military_update(&count);
    top = top_unit(top);
    if (count <= 0)
        count++;
    step = minimax(210 / count, 1, 18);
    for (ug = top; ug >= 0; ug = next_unit(ug)) {
        if (unit_type_of(ug).attack < 1)
            continue;
        if (unit_is_ship(ug))
            continue;
        if (xc > 300)
            continue;
        piece_draw(ug, 0, xc, yo, -1, 100);
        xc += step;
    }
}

static void colony_military_row_at(int i, int y, void *ctx)
{
    const ReportRows *r = (const ReportRows *)ctx;
    set_colony((*r->items)[(size_t)i]);
    colony_military_row(2, (int16_t)y);
}

/* opencol: the garrisons in one list that scrolls (report_scroll), then (OK) the liberty report: each
 * colony's stack sorted once, in the original's order, then the rows drawn as pure draws */
static void colony_military_scroll(int16_t nation)
{
    {
        PageScope page; /* the wide view: this screen is a page (canvas.h) */
        set_europe(nation);
        std::vector<int16_t> colonies;
        for (int16_t c = 0; g_game.colony_count > c; c++) {
            set_colony(c);
            if (g_cur_colony_rec->nation != (uint8_t)nation)
                continue;
            int16_t count;
            colony_military_update(&count);
            colonies.push_back(c);
        }
        ScrollList list;
        scroll_list_init(&list, (int)colonies.size(), COLONY_ROWS, 2, COLONY_TOP, 317, COLONY_ROW_H);
        list.cursor = false;
        {
            PURE_DRAW("colony_military_scroll");
            colony_military_top();
            report_ok_button(-2, -1);
            scroll_list_keep(&list);
        }
        ReportRows rows = {&colonies, nation, nullptr};
        if (report_scroll(&list, colony_military_row_at, &rows))
            return; /* Esc: the whole report left */
    }
    colony_liberty_report(nation);
}

void colony_military_report(int16_t nation)
{
    if (report_scrolls()) { /* opencol: the list scrolls */
        colony_military_scroll(nation);
        return;
    }
    DRAW_SURVEY("colony_military_report");
    PageScope page; /* the wide view: this screen is a page (canvas.h) */
    DOS_LOCAL(char, buf, [0x50]);
    (void)buf; /* unused: its slot on the DOS stack places the ones after it */
    int16_t more;
    int16_t x0n;
    int16_t yo;
    int16_t i;
    int16_t rows;

    set_europe(nation);
    x0n = 2;
    yo = 20;
    colony_military_top();
    rows = more = 0;
    for (i = 0; g_game.colony_count > i; i++) {
        set_colony(i);
        if (g_cur_colony_rec->nation != (uint8_t)nation)
            continue;
        colony_military_row(x0n, yo);
        yo += 17;
        rows++;
        if (rows >= 9) {
            report_page_done(false);
            colony_military_top();
            x0n = 2;
            yo = 20;
            rows = 0;
            more = 1;
        }
    }
    if (rows != 0 || more == 0)
        report_page_done(false); /* the liberty report follows */
    colony_liberty_report(nation);
}

/* the naval report's picture, title, column heads and columns; the lines between its rows too
 * (rows: the original's page), or only the top's and the bottom's (opencol's list, whose rows
 * draw their own lines as they scroll) */
static void ship_report_heads(int16_t nation, bool rows)
{
    DOS_LOCAL(char, buf, [0x50]);
    int16_t xk;
    int16_t ym;
    int16_t i;
    int16_t y2a;

    set_europe(nation);
    report_load_picture(7);
    draw_centered(strings(g_misc_words[MISC_NAVAL_ADVISOR_REPORT]), 0, 320, 5, 144);
    xk = 2;
    ym = 25;
    y2a = ym + 2;
    buf[0] = 0;
    say_string(buf, g_misc_words[MISC_SHIP]);
    draw_centered(buf, xk, 80, y2a, 146);
    buf[0] = 0;
    say_string(buf, g_misc_words[MISC_CARGO]);
    draw_centered(buf, xk + 80, 80, y2a, 146);
    buf[0] = 0;
    say_string(buf, g_misc_words[MISC_LOCATION]);
    draw_centered(buf, xk + 160, 80, y2a, 146);
    buf[0] = 0;
    say_string(buf, g_misc_words[MISC_DESTINATION]);
    draw_centered(buf, xk + 240, 76, y2a, 146);
    for (i = 1; i <= 3; i++)
        vline(xk + (i * 80), 25, 180, g_screen_port, 119);
    if (rows)
        for (i = 0; i < 8; i++)
            hline(2, 314, (i + 2) * 20, g_screen_port, 119);
    else { /* the top's and the bottom's */
        hline(2, 314, 40, g_screen_port, 119);
        hline(2, 314, 180, g_screen_port, 119);
    }
}

void ship_report_top(int16_t nation)
{
    ship_report_heads(nation, true);
}

/* the naval report's rows: the nation's ships, and its units at sea (on board) */
static bool ship_report_lists(int16_t uh, int16_t nation)
{
    if (unit_nation(uh) != (uint8_t)nation)
        return false;
    return unit_is_ship(uh) || terrain_is_ocean(g_units[uh].x, g_units[uh].y) != 0;
}

/* a row of the naval report, its top at yk */
static void ship_report_row(int16_t uh, int16_t nation, int16_t x0k, int16_t yk, char *buf)
{
    int16_t amount;
    int16_t px;
    int16_t slot;
    int16_t py;
    int16_t base;
    int16_t ctype;
    int16_t cx;
    int16_t cy;

    if (unit_is_ship(uh))
        piece_draw(uh, 0, x0k, yk, 0, 100);
    else
        piece_draw(uh, 0, x0k + 86, yk, 0, 100);
    cy = yk + 3;
    cx = x0k + 86;
    px = cx;
    for (slot = 0; g_units[uh].cargo_count > slot; slot++) {
        ctype = get_cargo(uh, slot);
        amount = get_cargo_amount(uh, slot);
        base = amount < 100 ? 39 : 23;
        draw_icon(base + ctype, (IconSheet__v2 *)(g_icons), &g_screen_port, px, cy);
        px += 12;
    }
    cy = yk + 6;
    cx = x0k + 24;
    buf[0] = 0;
    say_string(buf, unit_type_of(uh).name);
    if (unit_is_ship(uh))
        draw_string(buf, cx, cy, 97);
    else
        draw_string(buf, cx + 86, cy, 97);
    px = g_units[uh].x;
    py = g_units[uh].y;
    buf[0] = 0;
    say_where(buf, px, py, unit_nation(uh), 0);
    draw_centered(buf, x0k + 160, 80, cy, 97);
    cx = x0k + 240;
    if (g_units[uh].orders == ORDERS_GOTO || g_units[uh].orders == ORDERS_MISSION
        || g_units[uh].orders == ORDERS_TRADE_ROUTE) {
        px = g_units[uh].dest_x;
        py = g_units[uh].dest_y;
        buf[0] = 0;
        say_where(buf, px, py, nation, 1);
        draw_centered(buf, cx, 76, cy, 97);
    } else if (on_map(px, py) == 0) {
        buf[0] = 0;
        if ((char)(nation - 24) == (char)px || (char)(nation - 28) == (char)px)
            strcpy(buf, g_nation_text[nation].country);
        else if ((char)(nation - 12) == (char)px || (char)(nation - 16) == (char)px)
            say_string(buf, g_nation_name_word[nation]);
        draw_centered(buf, cx, 76, cy, 97);
    }
}

/* opencol: the naval report in one list that scrolls (report_scroll), not pages of 7; each row
 * with the line above it */
enum { SHIP_ROWS = 7, SHIP_ROW_H = 20, SHIP_TOP = 41 };

static void ship_report_row_at(int i, int y, void *ctx)
{
    const ReportRows *r = (const ReportRows *)ctx;
    hline(2, 314, (int16_t)(y - 1), g_screen_port, 119);
    ship_report_row((*r->items)[(size_t)i], r->nation, 2, (int16_t)(y + 1), r->buf);
}

static void reports_ship_scroll(int16_t nation)
{
    PageScope page; /* the wide view: this screen is a page (canvas.h) */
    DOS_LOCAL(char, buf, [0x50]);
    set_europe(nation);
    std::vector<int16_t> units;
    for (int16_t uh = 0; g_game.unit_count > uh; uh++)
        if (ship_report_lists(uh, nation))
            units.push_back(uh);
    ScrollList list;
    scroll_list_init(&list, (int)units.size(), SHIP_ROWS, 2, SHIP_TOP, 313, SHIP_ROW_H);
    list.cursor = false;
    list.clip_h = SHIP_ROWS * SHIP_ROW_H - 1; /* the grid's bottom line is the page's */
    {
        PURE_DRAW("reports_ship_scroll");
        ship_report_heads(nation, list.count < SHIP_ROWS); /* (too few to scroll: the whole grid) */
        report_ok_button(-2, -1);
        scroll_list_keep(&list);
    }
    ReportRows rows = {&units, nation, buf};
    report_scroll(&list, ship_report_row_at, &rows);
}

void reports_ship(int16_t nation)
{
    if (report_scrolls()) { /* opencol: the list scrolls */
        reports_ship_scroll(nation);
        return;
    }
    DRAW_SURVEY("reports_ship");
    PageScope page; /* the wide view: this screen is a page (canvas.h) */
    DOS_LOCAL(char, buf, [0x50]);
    int16_t more;
    int16_t x0k;
    int16_t yk;
    int16_t rows;
    int16_t uh;

    ship_report_top(nation);
    x0k = 2;
    yk = 42;
    rows = more = 0;
    for (uh = 0; g_game.unit_count > uh; uh++) {
        if (!ship_report_lists(uh, nation))
            continue;
        ship_report_row(uh, nation, x0k, yk, buf);
        yk += 20;
        rows++;
        if (rows >= 7) {
            report_page_done(false);
            ship_report_top(nation);
            x0k = 2;
            yk = 42;
            rows = 0;
            more = 1;
        }
    }
    if (rows != 0 || more == 0)
        report_page_done(true);
}

void reports_foreign(int16_t nation)
{
    DRAW_SURVEY("reports_foreign");
    PageScope page; /* the wide view: this screen is a page (canvas.h) */
    int16_t naval;
    DOS_LOCAL(char, buf, [0x50]);
    int16_t y_rowb;
    int16_t margin;
    int16_t tories;
    int16_t ym;
    int16_t any;
    int16_t tx;
    int16_t i;
    int16_t jb;
    int16_t xb;
    int16_t rebels;
    int16_t at_peacel;

    if (g_game.game_flags & GAMEFLAG_INDEPENDENCE) {
        if (draw_may_ask()) /* (a pure draw: no page) */
            popm(LIT("FOREIGNNOTAVAIL"), DUDE_MILITARY);
        return;
    }
    set_europe(nation);
    report_load_picture(8);
    draw_centered(strings(g_misc_words[MISC_FOREIGN_AFFAIRS_REPORT]), 0, 320, 2, 144);
    margin = 2;
    ym = 13;
    for (i = 0; i < 4; i++) {
        y_rowb = ((i * 45) + ym) - 3;
        hline(0, 319, y_rowb, g_screen_port, 119);
    }
    for (i = 0; i < 4; i++) {
        buf[0] = 0;
        strcat(buf, g_nation_text[i].leader);
        say_string(buf, g_misc_words[MISC_S]);
        space_string(buf);
        y_rowb = ym;
        xb = draw_string(buf, margin, ym, 146);
        buf[0] = 0;
        if (g_nations[i].flags & 4) {
            say_string(buf, g_misc_words[MISC_FREE]);
            space_string(buf);
        }
        say_string(buf, get_adjective(i));
        colon_string(buf);
        draw_string(buf, xb, ym, 97);
        ym += g_font->height + 1;
        if (g_game.mother_country_idx == i) {
            buf[0] = 0;
            ym += g_font->height + 1;
            say_string(buf, g_misc_words[MISC_WITHDRAWN_FROM_NEW_WORLD]);
            draw_centered(buf, 0, 320, ym, 145);
        } else {
            if (has_father(nation, FATHER_JAN_DE_WITT) || g_game.reveal_all != 0) {
                xb = margin;
                buf[0] = 0;
                say_string(buf, g_misc_words[MISC_COLONIES]);
                colon_string(buf);
                say_number(buf, g_nation_colony_count[i]);
                draw_string(buf, xb, ym, 145);
                xb = 80;
                buf[0] = 0;
                say_string(buf, g_misc_words[MISC_AVERAGE_COLONY]);
                colon_string(buf);
                say_number(buf, g_avg_colony_size[i]);
                draw_string(buf, xb, ym, 145);
                xb = 160;
                buf[0] = 0;
                say_string(buf, g_misc_words[MISC_POPULATION]);
                colon_string(buf);
                say_number(buf, g_nation_population[i]);
                draw_string(buf, xb, ym, 145);
                ym += g_font->height + 1;
                xb = margin;
                buf[0] = 0;
                say_string(buf, g_misc_words[MISC_MILITARY_POWER]);
                colon_string(buf);
                say_number(buf, g_military_power[i] >> 3);
                draw_string(buf, xb, ym, 145);
                xb = 80;
                buf[0] = 0;
                say_string(buf, g_misc_words[MISC_NAVAL_POWER]);
                colon_string(buf);
                naval = (g_unit_tally[i][UNIT_PRIVATEER] + g_unit_tally[i][UNIT_FRIGATE]) << 3;
                say_number(buf, naval);
                draw_string(buf, xb, ym, 145);
                xb = 160;
                buf[0] = 0;
                say_string(buf, g_misc_words[MISC_MERCHANT_MARINE]);
                colon_string(buf);
                say_number(buf, g_nation_cargo_capacity[i]);
                draw_string(buf, xb, ym, 145);
            }
            ym += g_font->height + 1;
            xb = margin;
            any = 0;
            for (jb = 0; jb < 4; jb++) {
                if (jb == i)
                    continue;
                if (!(get_treaty(i, jb) & TREATY_CONTACT))
                    continue;
                if (g_game.mother_country_idx == jb)
                    continue;
                any = 1;
                buf[0] = 0;
                say_string(buf, g_nation_name[jb]);
                colon_string(buf);
                tx = draw_string(buf, xb, ym, 145);
                buf[0] = 0;
                at_peacel = get_treaty(i, jb) & TREATY_PEACE;
                say_string(buf, g_misc_words[at_peacel != 0 ? 102 : 101]);
                draw_string(buf, tx, ym, at_peacel != 0 ? 15 : 12);
                if (xb < 80)
                    xb = 80;
                else
                    xb += 80;
            }
            if (any != 0)
                ym += g_font->height + 1;
            xb = margin;
            if (!(g_nations[i].flags & 4)) {
                rebels = (int16_t)(g_nations[i].support * g_nation_population[i]) / 100;
                tories = g_nation_population[i] - rebels;
                buf[0] = 0;
                say_string(buf, g_misc_words[MISC_REBELS]);
                colon_string(buf);
                say_number(buf, rebels);
                draw_string(buf, xb, ym, 145);
                xb = 80;
                buf[0] = 0;
                say_string(buf, g_misc_words[MISC_TORIES]);
                colon_string(buf);
                say_number(buf, tories);
                draw_string(buf, xb, ym, 145);
            }
        }
        ym = y_rowb + 45;
    }
    report_page_done(true);
}

/* ---------------------------------------------------------------- opencol: the reports as pure draws */

/* the page a pure draw asks for, while it draws (report_page_done) */
struct PageWanted {
    explicit PageWanted(int16_t page)
    {
        s_page_wanted = page < 0 ? 0 : page;
        s_page = 0;
    }
    ~PageWanted() { s_page_wanted = -1; }
    PageWanted(const PageWanted &) = delete;
    PageWanted &operator=(const PageWanted &) = delete;
};

int16_t reports_draw(int16_t report, int16_t nation, int16_t page)
{
    PURE_DRAW("reports_draw");
    if (nation < 0 || nation >= 4)
        return 0;
    PageWanted wanted(page);
    try {
        switch (report) {
        case REPORT_INDIAN:
            reports_indian(nation);
            break;
        case REPORT_RELIGIOUS:
            reports_religious(nation);
            break;
        case REPORT_CONTINENTAL:
            reports_continental(nation);
            break;
        case REPORT_LABOR:
            reports_labor(nation);
            break;
        case REPORT_ECONOMIC:
            reports_econ(nation);
            break;
        case REPORT_COLONY:
            colony_military_report(nation);
            break;
        case REPORT_NAVAL:
            reports_ship(nation);
            break;
        case REPORT_FOREIGN:
            reports_foreign(nation);
            break;
        }
    } catch (const ReportPageDrawn &d) {
        return d.found;
    }
    return 0; /* no such report, or no page: the foreign affairs after the Declaration */
}

int16_t labor_detail_draw(int16_t nation, int16_t spec)
{
    PURE_DRAW("labor_detail_draw");
    PageScope page; /* the wide view: this screen is a page (canvas.h) */
    int16_t counts[29];

    if (spec < 0 || spec >= 29 || nation < 0 || nation >= 4)
        return 0;
    set_europe(nation);
    labor_counts(nation, counts);
    PageWanted wanted(0);
    try {
        extended_labor_report(nation, spec, counts[spec]);
    } catch (const ReportPageDrawn &d) {
        return d.found;
    }
    return 0;
}
