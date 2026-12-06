/* screens/score.cpp -- the score, Fame and the Hall of Fame.
 *
 * From decomp/src/ovl05_39e58. */
#include "port.h"
#include "screens/screens.h"
#include "colony/colony.h"
#include "data/data.h"
#include "europe/europe.h"
#include "gfx/gfx.h"
#include "map/map.h"
#include "politics/politics.h"
#include "sound/sound.h"
#include "ui/ui.h"
#include "units/units.h"
#include "view/view.h"

void wood_panel(void)
{
    if (load_picture(LIT("WOODPANL"), g_screen_port, 0))
        port_fill(8, g_screen_port);
}

void pop_guy(int16_t pic)
{
    g_layout_x += 8;
    if (g_layout_x >= 292) {
        g_layout_y += 8;
        g_layout_x = ((g_layout_x & 8) >> 1) + 0x10;
    }
    if (g_layout_y < 144)
        draw_icon(pic, (IconSheet__v2 *)(g_icons), &g_screen_port, g_layout_x, g_layout_y);
}

/* score_report's end when it draws: the screen shown until a key */
static void score_wait(void)
{
    screen_update(0, 0, 0, 0, 320, 200);
    flush_keys();
    wait_for_key();
}

int16_t score_report(int16_t draw)
{
    PageScope page; /* the wide view: this screen is a page (canvas.h) */
    DOS_LOCAL(char, buf_d, [0x50]);
    int16_t penalty_j;
    int16_t pct_k;
    int16_t fathers_f;
    int16_t rebels_f;
    int16_t jj_p;
    int16_t margin_f;
    int16_t bonus_n;
    int16_t pop_i;
    int16_t gold_k;
    int16_t ym_o;
    int16_t bit_g;
    DOS_LOCAL(int16_t, year_f, );
    DOS_LOCAL(int16_t, pic_k, );
    int16_t spec_n = 0;
    int16_t lib_m;
    int16_t xd_o;
    int16_t total_g;
    int16_t sol_g;
    int16_t fy_m;
    int16_t ci;
    int16_t ui_o;
    int16_t nation_e;

    year_f = g_game.year_lo + g_game.year_hi * 100;
    rebels_f = 0;
    pop_i = 0;
    gold_k = 0;
    lib_m = 0;
    pct_k = 0;
    sol_g = 0;
    penalty_j = 0;
    fathers_f = 0;
    bonus_n = 0;
    total_g = 0;
    for (nation_e = 0; nation_e < 4; nation_e++) {
        if (g_game.player_nation == nation_e)
            continue;
        if (g_nations[nation_e].flags & 4)
            rebels_f++;
    }
    nation_e = g_game.player_nation;
    if (draw != 0) {
        wood_panel();
        ym_o = 5;
        draw_centered(strings(g_misc_words[MISC_COLONIZATION_SCORE]), 0, 320, ym_o, g_colour_table[1]);
        if (g_game.game_flags & GAMEFLAG_SCORED) {
            ym_o = 97;
            draw_centered(strings(g_misc_words[MISC_SCORING_COMPLETE]), 0, 320, ym_o, g_colour_table[0]);
            score_wait();
            return total_g;
        }
        ym_o += g_font->height + 1;
        buf_d[0] = 0;
        say_string(buf_d, g_difficulty_words[g_game.difficulty]);
        space_string(buf_d);
        strcat(buf_d, g_nation_text[nation_e].leader);
        space_string(buf_d);
        say_string(buf_d, g_misc_words[MISC_OF_THE]);
        space_string(buf_d);
        say_string(buf_d, get_true_adjective(nation_e));
        colon_string(buf_d);
        say_string(buf_d, g_season_word[g_game.season]);
        space_string(buf_d);
        say_number(buf_d, g_game.year);
        draw_centered(buf_d, 0, 320, ym_o, g_colour_table[1]);
        ym_o += g_font->height + 1;
    }
    ym_o = 24;
    margin_f = 16;
    g_layout_x = margin_f;
    g_layout_y = ym_o + 8;
    for (ci = 0; ci < g_game.colony_count; ci++) {
        set_colony(ci);
        if (g_cur_colony_rec->nation != (uint8_t)nation_e
            && ((g_game.game_flags & GAMEFLAG_INDEPENDENCE) == 0
                || g_cur_colony_rec->nation != (uint8_t)g_game.mother_country_idx))
            continue;
        for (jj_p = 0; g_cur_colony_rec->pop > jj_p; jj_p++) {
            spec_n = get_specialty(jj_p);
            pic_k = ColonistIcon(spec_n);
            if (draw != 0)
                pop_guy(pic_k);
            if (spec_n == JOB_COLONIST_ALT)
                pop_i += 2;
            else if (spec_n == JOB_INDENTURED_SERVANT || spec_n == JOB_CRIMINAL || spec_n == JOB_CONVERT)
                pop_i++;
            else
                pop_i += 4;
        }
    }
    for (ui_o = 0; ui_o < g_game.unit_count; ui_o++) {
        if (unit_nation(ui_o) != (uint8_t)nation_e
            && ((g_game.game_flags & GAMEFLAG_INDEPENDENCE) == 0 || g_game.mother_country_idx != nation_e))
            continue;
        if (job_of_unit(ui_o) < 0)
            continue;
        pic_k = unit_icon(ui_o);
        if (pic_k >= 74 && pic_k <= 78) {
            spec_n = g_units[ui_o].spec;
            pic_k = ColonistIcon(spec_n);
        }
        if (draw != 0)
            pop_guy(pic_k);
        if (spec_n == JOB_COLONIST_ALT)
            pop_i += 2;
        else if (spec_n == JOB_INDENTURED_SERVANT || spec_n == JOB_CRIMINAL || spec_n == JOB_CONVERT)
            pop_i++;
        else
            pop_i += 4;
    }
    if (draw != 0) {
        buf_d[0] = 0;
        say_string(buf_d, get_true_adjective(nation_e));
        space_string(buf_d);
        say_string(buf_d, g_misc_words[MISC_CITIZENS]);
        colon_string(buf_d);
        space_string(buf_d);
        plus_string(buf_d);
        say_number(buf_d, pop_i);
        draw_string(buf_d, margin_f, ym_o, g_colour_table[0]);
    }
    xd_o = 16;
    ym_o = g_layout_y + 20;
    fy_m = (ym_o + g_font->height) + 1;
    for (bit_g = 0; bit_g < FATHER_COUNT; bit_g++) {
        if (has_father(nation_e, bit_g)) {
            fathers_f += 5;
            if (draw != 0) {
                buf_d[0] = 0;
                say_string(buf_d, g_fathers[bit_g].name);
                if (fy_m <= 144)
                    draw_string(buf_d, xd_o, fy_m, g_colour_table[0]);
                xd_o += 72;
                if (xd_o > 300) {
                    xd_o = 16;
                    fy_m += g_font->height + 1;
                }
            }
        }
    }
    buf_d[0] = 0;
    say_string(buf_d, get_true_adjective(nation_e));
    space_string(buf_d);
    say_string(buf_d, g_misc_words[MISC_CONTINENTAL_CONGRESS]);
    colon_string(buf_d);
    plus_string(buf_d);
    say_number(buf_d, fathers_f);
    draw_string(buf_d, margin_f, ym_o, g_colour_table[0]);
    if (ym_o <= 144)
        ym_o = 150;
    else
        ym_o += g_font->height + 1;
    margin_f = 16;
    xd_o = margin_f;
    set_europe(nation_e);
    if (g_cur_nation_rec->gold >= 1000L) {
        gold_k = (int16_t)(g_cur_nation_rec->gold / 1000L);
        if (draw != 0) {
            buf_d[0] = 0;
            say_string(buf_d, g_misc_words[MISC_GOLD]);
            colon_string(buf_d);
            open_string(buf_d);
            say_bucks(buf_d, g_cur_nation_rec->gold);
            close_string(buf_d);
            space_string(buf_d);
            plus_string(buf_d);
            say_number(buf_d, gold_k);
            xd_o = draw_string(buf_d, xd_o, ym_o, g_colour_table[0]);
            xd_o += 20;
        }
    }
    if (villages_burned(g_cur_nation_rec) != 0) {
        penalty_j = villages_burned(g_cur_nation_rec) * (g_game.difficulty + 1) * -1;
        if (draw != 0) {
            buf_d[0] = 0;
            say_number(buf_d, villages_burned(g_cur_nation_rec));
            space_string(buf_d);
            say_string(buf_d, g_misc_words[MISC_VILLAGES_BURNED]);
            colon_string(buf_d);
            space_string(buf_d);
            say_number(buf_d, penalty_j);
            xd_o = draw_string(buf_d, xd_o, ym_o, g_colour_table[0]);
            xd_o += 20;
        }
    }
    ym_o += g_font->height + 1;
    xd_o = margin_f;
    if (g_game.rebel_sentiment != 0) {
        lib_m = g_game.rebel_sentiment;
        if (draw != 0) {
            buf_d[0] = 0;
            say_string(buf_d, g_misc_words[MISC_REBEL]);
            space_string(buf_d);
            say_string(buf_d, g_misc_words[MISC_SENTIMENT]);
            colon_string(buf_d);
            space_string(buf_d);
            plus_string(buf_d);
            say_number(buf_d, lib_m);
            xd_o = draw_string(buf_d, xd_o, ym_o, g_colour_table[0]);
            xd_o += 20;
        }
    }
    if ((g_game.game_flags & GAMEFLAG_REVOLUTION_WON) && year_f < 1780) {
        bonus_n = (1780 - year_f) * 2;
        if (draw != 0) {
            buf_d[0] = 0;
            say_string(buf_d, g_misc_words[MISC_EARLY_REVOLUTION]);
            space_string(buf_d);
            open_string(buf_d);
            say_string(buf_d, g_season_word[g_game.season]);
            space_string(buf_d);
            say_number(buf_d, g_game.year);
            close_string(buf_d);
            colon_string(buf_d);
            space_string(buf_d);
            plus_string(buf_d);
            say_number(buf_d, bonus_n);
            xd_o = draw_string(buf_d, xd_o, ym_o, g_colour_table[0]);
            xd_o += 20;
        }
    }
    if (g_game.rebel_sentiment != 0 || ((g_game.game_flags & GAMEFLAG_REVOLUTION_WON) && year_f < 1780))
        ym_o += g_font->height + 1;
    xd_o = margin_f;
    if ((g_game.game_flags & GAMEFLAG_INTERVENTION) && g_cur_nation_rec->bells >= 100) {
        sol_g = min(g_cur_nation_rec->bells / 100, 100);
        buf_d[0] = 0;
        say_string(buf_d, g_goods_name_word[PROD_BELLS]);
        colon_string(buf_d);
        plus_string(buf_d);
        say_number(buf_d, sol_g);
        xd_o = draw_string(buf_d, xd_o, ym_o, g_colour_table[0]);
        xd_o += 20;
    }
    if (g_game.game_flags & GAMEFLAG_REVOLUTION_WON) {
        pct_k = 0x64 >> rebels_f;
        if (draw != 0) {
            buf_d[0] = 0;
            say_string(buf_d, g_misc_words[MISC_INDEPENDENCE]);
            space_string(buf_d);
            say_string(buf_d, g_misc_words[MISC_ACHIEVED]);
            if (rebels_f != 0) {
                space_string(buf_d);
                open_string(buf_d);
                say_number(buf_d, rebels_f);
                space_string(buf_d);
                say_string(buf_d, g_misc_words[MISC_PRIOR_NATIONS]);
                close_string(buf_d);
            }
            colon_string(buf_d);
            plus_string(buf_d);
            say_number(buf_d, pct_k);
            percent_string(buf_d);
            xd_o = draw_string(buf_d, xd_o, ym_o, g_colour_table[0]);
            xd_o += 20;
        }
    }
    if ((g_game.game_flags & GAMEFLAG_INTERVENTION) || (g_game.game_flags & GAMEFLAG_REVOLUTION_WON))
        ym_o += g_font->height + 1;
    total_g = (((((bonus_n + fathers_f) + penalty_j) + sol_g) + lib_m) + gold_k) + pop_i;
    if (pct_k != 0) {
        pct_k = 8 >> rebels_f;
        total_g = (int16_t)(((int32_t)total_g * ((int32_t)pct_k + 8)) >> 3);
    }
    xd_o = margin_f;
    if (draw != 0) {
        buf_d[0] = 0;
        say_string(buf_d, g_misc_words[MISC_TOTAL_SCORE]);
        colon_string(buf_d);
        say_number(buf_d, total_g);
        xd_o = draw_string(buf_d, xd_o, ym_o, g_colour_table[1]);
        fill_rect(35, 186, 250, g_screen_port, 7, g_colour_table[5]);
        fill_rect(35, 186, minimax(total_g >> 2, 0, 250), g_screen_port, 7, g_colour_table[0]);
    }
    if (draw != 0)
        score_wait();
    return total_g;
}

int16_t Fame(int16_t show, int16_t *rank_out)
{
    PageScope page; /* the wide view: this screen is a page (canvas.h) */
    int16_t pointsc;
    DOS_LOCAL(char, area, [12]);
    DOS_LOCAL(char, buf, [0x50]);
    int16_t mult;
    DOS_LOCAL(char, buf2e, [0x50]);
    int16_t ym;
    DosAnim *anim;
    int16_t rank;
    int16_t saved;
    int16_t i;
    int16_t score;
    char *surname;
    DOS_LOCAL(char, save, [12]);
    DOS_LOCAL(uint8_t, pal, [0x2f4]);
    int16_t colour;

    rank = -1;
    pointsc = 0;
    anim = 0;
    if (rank_out != 0)
        *rank_out = -1;
    saved = g_water_cycling;
    g_water_cycling = 0;
    score = score_report(show);
    if (score <= 0)
        return pointsc;
    mult = g_game.difficulty + 4;
    if (g_game.difficulty >= 3)
        mult++;
    if (g_game.difficulty >= 4)
        mult++;
    if (score != 0) {
        pointsc = (int16_t)(mult * score) / 100;
        for (i = 1; i <= 24; i++)
            if ((int16_t)(i * i) / 3 < pointsc)
                rank = i - 1;
    }
    pointsc >>= 1;
    rank = min(rank, 23);
    if (rank_out != 0)
        *rank_out = rank;
    if (rank < 0)
        return pointsc;
    if (show == 0)
        return pointsc;
    if (g_game.game_flags & GAMEFLAG_SCORED)
        return pointsc;
    pool_reset();
    strcpy(buf, LIT("SCORE"));
    if (rank < 9)
        strcat(buf, LIT_AT("0", 0x11d5));
    say_number(buf, rank + 1);
    clear_screen();
    if (pic_load_181f_044e(LIT("WOODPAN2"), g_screen_port, 0, pal))
        port_fill(0, g_screen_port);
    else
        set_palette((uint8_t *)((void *)pal));
    memcpy(area, save, 12);
    g_palette_dest = (char *)pal;
    anim = (DosAnim *)(pool_load(buf, 0));
    g_palette_dest = 0;
    memcpy(save, area, 12);
    set_palette((uint8_t *)((void *)pal));
    ym = 5;
    text_open(g_popup_game_txt, LIT("EXPLOITS"));
    set_name_slot(0, g_nation_text[g_game.player_nation].country);
    set_text_arg_l(0, (int32_t)pointsc);
    for (i = 0; i < 3; i++) {
        text_get();
        expand_text_template(g_text_buf, buf);
        draw_centered(buf, 0, 320, ym, 252);
        ym += g_font->height + 1;
    }
    text_open(0, LIT("SCORE"));
    for (i = 0; i <= rank; i++) {
        ym = ((-1 - g_font->height) * (i + 1)) + 195;
        colour = 254;
        if (i == rank)
            colour = 252;
        text_get();
        strcpy(buf, text_item_get());
        strcpy(buf2e, text_item_get());
        draw_centered(buf, 160, 160, ym, (uint8_t)colour);
    }
    text_close();
    surname = strrchr(g_nation_text[g_game.player_nation].leader, ' ');
    if (surname == 0)
        surname = g_nation_text[g_game.player_nation].leader;
    set_name_slot(0, surname);
    expand_text_template(buf2e, buf);
    ym = 142;
    draw_centered(buf, 34, 140, ym, 252);
    screen_update(0, 0, 0, 0, 320, 200);
    if (anim)
        draw_icon_scaled(1, (IconSheet__v2 *)((IconSheet *)anim), &g_screen_port, anim->x, anim->y, 100);
    if (rank >= 23)
        sound_play(SOUND_MUSIC_FIDDLERS_DANCE);
    else if (rank > 6)
        sound_play(SOUND_MUSIC_JINE_THE_CAVALRY);
    else
        sound_play(SOUND_MUSIC_SMOKY_TUNE);
    refresh_map(8);
    pool_setup();
    flush_keys();
    wait_for_key();
    clear_screen();
    set_palette((uint8_t *)((void *)mem_far(0xa000fc00)));
    g_water_cycling = saved;
    return pointsc;
}

void HallOfFame(FameEntry *entry)
{
    PageScope page; /* the wide view: this screen is a page (canvas.h) */
    int16_t loaded;
    DOS_LOCAL(FameEntry, rec, [6]);
    DOS_LOCAL(char, buf, [0x50]);
    int16_t xm;
    DOS_LOCAL(int16_t, found, );
    int16_t y;
    int16_t ia;
    int16_t idx;
    FILE *ff;
    int16_t jn;
    int16_t x2c;
    int16_t colour;

    loaded = 0;
    if ((ff = fopen(LIT_AT("HALLFAME.DAT", 0x1227), LIT("rb"))) != 0) {
        loaded = 1;
        if (fread(rec, 210, 1, ff) == 0)
            loaded = 0;
        fclose(ff);
        ff = 0;
    }
    for (ia = 0; ia < 6; ia++) {
        if (loaded == 0 || ia == 5) {
            rec[ia].name[0] = 0;
            rec[ia].nation = -1;
            rec[ia].raw_score = -1;
            rec[ia].rating = -1;
            rec[ia].difficulty = 0;
            rec[ia].year = 0;
            rec[ia].season = 0;
            rec[ia].indep = 0;
            rec[ia].granted = 0;
        }
    }
    found = -1;
    if (entry != 0) {
        for (ia = 0; ia < 6; ia++) {
            if (rec[ia].rating < entry->rating || ia == 5) {
                for (jn = 5; jn > ia; jn--)
                    rec[jn] = rec[jn - 1];
                rec[ia] = *entry;
                found = ia;
                entry = 0;
                break;
            }
        }
    }
    if (load_picture(LIT_AT("WOODPANL", 0x11ff), g_screen_port, 0))
        return; /* ff is 0 here: nothing to close */
    big_text(strings(g_misc_words[MISC_COLONIZATION_HALL_OF_FAME]), 0, 320, 3, g_colour_table[0],
             g_colour_table[3]);
    y = 16;
    xm = 10;
    for (ia = 0; ia < 5; ia++) {
        idx = ia;
        if (idx == 4 && found == 5)
            idx = 5;
        if (rec[ia].nation < 0)
            continue;
        colour = g_colour_table[0];
        if (idx == found)
            colour = g_colour_table[1];
        y += 4;
        buf[0] = 0;
        say_number(buf, idx + 1);
        period_string(buf);
        say_string(buf, g_difficulty_words[rec[ia].difficulty]);
        space_string(buf);
        strcat(buf, rec[ia].name);
        space_string(buf);
        say_string(buf, g_misc_words[MISC_OF_THE]);
        space_string(buf);
        if (rec[ia].indep != 0) {
            say_string(buf, g_misc_words[MISC_FREE]);
            space_string(buf);
        }
        say_string(buf, get_true_adjective(rec[ia].nation));
        big_text_color(buf, xm, y, colour, g_colour_table[3]);
        y += g_popup_font->height + 2;
        x2c = xm + 15;
        buf[0] = 0;
        if (rec[ia].granted != 0) {
            say_string(buf, g_misc_words[MISC_PRESIDENT]);
            comma_string(buf);
            text_search(LIT_AT("NAMES", 0x1214), LIT_AT("INDEPENDENT", 0x1208), rec[ia].nation);
            strcat(buf, g_text_buf);
        } else if (rec[ia].indep != 0)
            say_string(buf, g_misc_words[MISC_GENERAL_CONTINENTAL_ARMY]);
        else {
            say_string(buf, g_misc_words[MISC_LEADER]);
            comma_string(buf);
            say_string(buf, get_true_adjective(rec[ia].nation));
            space_string(buf);
            say_string(buf, g_misc_words[MISC_COLONIES]);
        }
        space_string(buf);
        say_string(buf, g_misc_words[MISC_TO]);
        space_string(buf);
        say_string(buf, g_misc_words[MISC_A_D]);
        space_string(buf);
        say_number(buf, rec[ia].year);
        period_string(buf);
        say_string(buf, g_misc_words[MISC_SCORE]);
        colon_string(buf);
        say_number(buf, rec[ia].raw_score);
        big_text_color(buf, x2c, y, colour, g_colour_table[3]);
        y += g_popup_font->height + 2;
        buf[0] = 0;
        strcat(buf, LIT("--- "));
        say_string(buf, g_misc_words[MISC_COLONIZATION_RATING]);
        colon_string(buf);
        say_number(buf, rec[ia].rating);
        percent_string(buf);
        strcat(buf, LIT(" ---"));
        big_text(buf, 0, 320, y, colour, g_colour_table[3]);
        y += g_popup_font->height + 1;
    }
    screen_update(0, 0, 0, 0, 320, 200);
    flush_keys();
    wait_for_key();
    if ((ff = fopen(LIT_AT("HALLFAME.DAT", 0x1227), LIT("wb"))) != 0)
        fwrite(rec, 210, 1, ff);
    if (ff != 0)
        fclose(ff);
}

void FinalScore(void)
{
    PageScope page; /* the wide view: this screen is a page (canvas.h) */
    DOS_LOCAL(int16_t, rank_out, );
    DOS_LOCAL(FameEntry, entry, );

    strcpy(entry.name, g_nation_text[g_game.player_nation].leader);
    entry.nation = g_game.player_nation;
    entry.indep = g_game.game_flags & GAMEFLAG_INDEPENDENCE;
    entry.granted = g_game.game_flags & GAMEFLAG_REVOLUTION_WON;
    entry.year = g_game.year;
    entry.season = g_game.season;
    entry.difficulty = g_game.difficulty;
    entry.raw_score = score_report(0);
    entry.rating = Fame(1, &rank_out);
    entry.rank = rank_out;
    HallOfFame(&entry);
}
