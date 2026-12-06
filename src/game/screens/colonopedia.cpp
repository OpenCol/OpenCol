/* screens/colonopedia.cpp -- the Colonopedia.
 *
 * From decomp/src/ovl22_68ee0. */
#include "port.h"
#include "screens/screens.h"
#include "colony/colony.h"
#include "data/data.h"
#include "gfx/gfx.h"
#include "lib/lib.h"
#include "ui/ui.h"
#include "units/units.h"
#include "view/view.h"

void pedia_list_free(void)
{
    if (g_pedia_list_idx != 0)
        Popup_dtor(g_pedia_list_idx);
    if (g_pedia_list_cat != 0)
        Popup_dtor(g_pedia_list_cat);
    if (g_pedia_list_word != 0)
        Popup_dtor(g_pedia_list_word);
    g_pedia_list_word = 0;
    g_pedia_list_cat = 0;
    g_pedia_list_idx = 0;
}

int16_t pedia_list_alloc(void)
{
    int16_t failed;

    failed = 1;
    g_pedia_list_word = far_alloc(432L);
    if (g_pedia_list_word != 0) {
        g_pedia_list_cat = far_alloc(216L);
        if (g_pedia_list_cat != 0) {
            g_pedia_list_idx = far_alloc(216L);
            if (g_pedia_list_idx != 0) {
                g_pedia_list_n = 0;
                failed = 0;
            }
        }
    }
    if (failed)
        pedia_list_free();
    return failed;
}

void pedia_list_add(int16_t word, int16_t cat, int16_t idx)
{
    if (g_pedia_list_n < 216) {
        g_pedia_list_word[g_pedia_list_n] = word;
        g_pedia_list_cat[g_pedia_list_n] = cat;
        g_pedia_list_idx[g_pedia_list_n] = idx;
        g_pedia_list_n++;
    }
}

void pedia_list_swap(int16_t a, int16_t b)
{
    int16_t swap_word;
    uint8_t swap_cat;
    uint8_t swap_idx;

    swap_word = g_pedia_list_word[a];
    swap_cat = g_pedia_list_cat[a];
    swap_idx = g_pedia_list_idx[a];
    g_pedia_list_word[a] = g_pedia_list_word[b];
    g_pedia_list_cat[a] = g_pedia_list_cat[b];
    g_pedia_list_idx[a] = g_pedia_list_idx[b];
    g_pedia_list_word[b] = swap_word;
    g_pedia_list_cat[b] = swap_cat;
    g_pedia_list_idx[b] = swap_idx;
}

void pedia_list_sort(void)
{
    uint8_t cat;
    int16_t swapped;
    int16_t start;
    DOS_LOCAL(int16_t, i, );
    int16_t word;
    uint8_t idx;

    start = 0;
    do {
        swapped = 0;
        for (i = start; swapped == 0 && i < (int16_t)(g_pedia_list_n - 1); i++) {
            if (_fstricmp(strings(g_pedia_list_word[i]), strings(g_pedia_list_word[i + 1])) > 0) {
                swapped = 1;
                start = max((int16_t)(i - 1), 0);
                word = g_pedia_list_word[i + 1];
                cat = g_pedia_list_cat[i + 1];
                idx = g_pedia_list_idx[i + 1];
                g_pedia_list_word[i + 1] = g_pedia_list_word[i];
                g_pedia_list_cat[i + 1] = g_pedia_list_cat[i];
                g_pedia_list_idx[i + 1] = g_pedia_list_idx[i];
                g_pedia_list_word[i] = word;
                g_pedia_list_cat[i] = cat;
                g_pedia_list_idx[i] = idx;
            }
        }
    } while (swapped);
}

void pedia_cell_pos(int16_t n, int16_t *x, int16_t *y)
{
    int16_t row;
    int16_t c;

    c = n % 24;
    row = n / 24 - g_pedia_top;
    if (row < 0 || row > 2) {
        *y = *x = -1;
    } else {
        *x = (row * 100) + 5;
        *y = (c * 7) + 0x19;
    }
}

int16_t pedia_cell_hit(void)
{
    DOS_LOCAL(int16_t, x, );
    DOS_LOCAL(int16_t, i, );
    DOS_LOCAL(int16_t, y, );
    int16_t found;

    found = -1;
    if (g_mouse_y <= 15) {
        if (g_mouse_x < 160)
            found = -2;
        else
            found = -3;
    }
    for (i = 0; found < 0 && i < g_pedia_list_n; i++) {
        pedia_cell_pos(i, &x, &y);
        if (x < 0)
            continue;
        if (mouse_in_rect(x, y, 100, 7))
            found = i;
    }
    return found;
}

void pedia_entry_name(int16_t n, char *buf)
{
    char *s;

    s = strings(g_pedia_list_word[n]);
    _fstrcpy(buf, s);
    if (g_pedia_list_cat[n] == 2 && g_pedia_list_idx[n] >= 8 && g_pedia_list_idx[n] < 16) {
        space_string(buf);
        say_string(buf, g_feature_words[FEATURE_FOREST]);
    }
}

void pedia_heading(char *buf, int16_t n)
{
    text_search(LIT("PEDIA"), LIT("PEDIA"), n);
    strcat(buf, g_text_buf);
}

void pedia_text(char *key)
{
    port_blit(0, 0, 320, g_screen_port, g_europe_port, 200);
    popup_next_bare();
    g_popup_flags |= 0x20;
    g_popup_cur_font = g_font;
    ask_text_resource(LIT("PEDIA"), key, 0);
    g_popup_cur_font = g_popup_font;
}

void pedia_backdrop(void)
{
    if (load_picture(LIT("WOODPANL"), g_screen_port, 0) != 0)
        port_fill(8, g_screen_port);
    port_blit(0, 0, 320, g_screen_port, g_europe_port, 200);
}

void pedia_cargo_line(int16_t goods, int16_t spec, int16_t y)
{
    int16_t x;
    int16_t sprite;
    int16_t name;
    int16_t i;
    DOS_LOCAL(char, text, [0x50]);

    x = 10;
    sprite = goods + 23;
    if (goods == 16)
        sprite = 55;
    name = g_goods_name_word[goods];
    if (goods < 0) {
        sprite = 58;
        spec = JOB_FISHERMAN;
        name = g_misc_words[MISC_FISH];
    }
    if (spec >= 0) {
        draw_icon(spec + 82, (IconSheet__v2 *)(g_icons), &g_screen_port, x, y - 2);
        x += 14;
    }
    draw_icon(sprite, (IconSheet__v2 *)(g_icons), &g_screen_port, x, y);
    x += 16;
    for (i = 0; i < 6; i++) {
        draw_icon(sprite, (IconSheet__v2 *)(g_icons), &g_screen_port, x, y);
        x += 4;
    }
    x += 12;
    text[0] = 0;
    say_string(text, name);
    if (spec >= 0) {
        space_string(text);
        open_string(text);
        say_string(text, g_misc_words[MISC_WITH]);
        space_string(text);
        say_string(text, g_spec_recs[spec].expert);
        close_string(text);
    }
    draw_string(text, x, y + 4, g_colour_table[0]);
}

void pedia_goods(int16_t goods)
{
    PageScope page; /* the wide view: this screen is a page (canvas.h) */
    int16_t i1;
    int16_t n2;
    DOS_LOCAL(char, buf, [0x50]);
    int16_t y;
    DOS_LOCAL(int16_t, row_spec9, [3]);
    DOS_LOCAL(int16_t, row_goods9, [3]);

    pedia_backdrop();
    draw_centered(strings(g_misc_words[MISC_ENCYCLOPEDIA_OF_COLONIZATI]), 0, 320, 5, g_colour_table[1]);
    y = g_font->height + 7;
    buf[0] = 0;
    open_string(buf);
    say_string(buf, g_goods_name_word[goods]);
    colon_string(buf);
    pedia_heading(buf, 0);
    close_string(buf);
    draw_centered(buf, 0, 320, y, g_colour_table[1]);
    y += g_font->height + 14;
    n2 = 0;
    if (goods == GOODS_FOOD) {
        row_spec9[0] = row_goods9[0] = goods;
        row_spec9[1] = row_goods9[1] = -1;
        n2 = 2;
    } else if (goods == GOODS_HORSES || goods == GOODS_TRADE_GOODS) {
        row_goods9[n2] = goods;
        row_spec9[n2] = -1;
        n2++;
    } else if (goods == GOODS_SILVER) {
        row_goods9[n2] = goods;
        row_spec9[n2] = goods;
        n2++;
    } else if (goods == GOODS_ORE || goods == GOODS_TOOLS || goods == GOODS_MUSKETS) {
        row_goods9[0] = row_spec9[0] = GOODS_ORE;
        row_goods9[1] = row_spec9[1] = GOODS_TOOLS;
        row_goods9[2] = row_spec9[2] = GOODS_MUSKETS;
        n2 = 3;
    } else if (goods == GOODS_LUMBER) {
        row_goods9[0] = row_spec9[0] = goods;
        row_goods9[1] = 16;
        row_spec9[1] = 13;
        n2 = 2;
    } else if (goods < 8) {
        row_goods9[0] = row_spec9[0] = goods;
        row_goods9[1] = row_spec9[1] = goods + 8;
        n2 = 2;
    } else {
        row_goods9[0] = row_spec9[0] = goods - 8;
        row_goods9[1] = row_spec9[1] = goods;
        n2 = 2;
    }
    for (i1 = 0; i1 < n2; i1++) {
        pedia_cargo_line(row_goods9[i1], row_spec9[i1], y);
        y += 20;
    }
    strcpy(buf, LIT("CARGO"));
    say_number(buf, goods);
    y += 10;
    g_popup_y = y;
    popup_say(0, g_goods_name_word[goods]);
    pedia_text(buf);
    screen_update(0, 0, 0, 0, 320, 200);
    wait_for_key();
}

void pedia_unit(int16_t type)
{
    PageScope page; /* the wide view: this screen is a page (canvas.h) */
    int16_t col2;
    DOS_LOCAL(char, buf, [0x50]);
    int16_t x0;
    int16_t y;
    int16_t job;
    int16_t tcls6 = 0;
    int16_t x_v;
    int16_t u9;

    u9 = make_fake_unit_2(0, -6, -6, g_game.player_nation);
    if (u9 < 0)
        return;
    g_units[u9].orders = 0;
    g_units[u9].type = type;
    g_units[u9].spec = JOB_COLONIST;
    pedia_backdrop();
    draw_centered(strings(g_misc_words[MISC_ENCYCLOPEDIA_OF_COLONIZATI]), 0, 320, 5, g_colour_table[1]);
    y = g_font->height + 7;
    buf[0] = 0;
    open_string(buf);
    say_string(buf, unit_type_of(u9).name);
    colon_string(buf);
    pedia_heading(buf, 1);
    close_string(buf);
    draw_centered(buf, 0, 320, y, g_colour_table[1]);
    y += g_font->height + 14;
    x_v = x0 = 8;
    if (g_units[u9].type == UNIT_COLONISTS) {
        g_units[u9].spec = JOB_COLONIST_ALT;
        piece_draw(u9, 0, x_v, y, 0, 100);
        x_v += 18;
        col2 = 1;
        for (job = 25; job <= 27; job++) {
            g_units[u9].spec = job;
            piece_draw(u9, 0, x_v, y, 0, 100);
            x_v += 18;
            col2++;
        }
        for (job = 0; job <= 22; job++) {
            if (job == JOB_COLONIST)
                continue;
            if (job == JOB_TEACHER)
                continue;
            g_units[u9].spec = job;
            piece_draw(u9, 0, x_v, y, 0, 100);
            x_v += 18;
            col2++;
            if (col2 >= 17) {
                col2 = 0;
                x_v = x0;
                y += 20;
            }
        }
    } else if (g_units[u9].type == UNIT_SOLDIERS || g_units[u9].type == UNIT_DRAGOONS
               || g_units[u9].type == UNIT_PIONEERS || g_units[u9].type == UNIT_SCOUTS
               || g_units[u9].type == UNIT_MISSIONARIES) {
        tcls6 = job_of_unit(u9);
        g_units[u9].spec = JOB_COLONIST;
        piece_draw(u9, 0, x_v, y, 0, 100);
        x_v += 18;
        g_units[u9].spec = tcls6;
        if (tcls6 == 23)
            g_units[u9].spec = JOB_SOLDIER;
        piece_draw(u9, 0, x_v, y, 0, 100);
        x_v += 18;
    } else {
        piece_draw(u9, 0, x_v, y, 0, 100);
        x_v += 18;
        if (g_units[u9].type == UNIT_ARTILLERY) {
            g_units[u9].flags2 |= 0x80;
            piece_draw(u9, 0, x_v, y, 0, 100);
            x_v += 18;
            g_units[u9].flags2 &= 0x7f;
        }
    }
    buf[0] = 0;
    say_string(buf, unit_type_of(u9).name);
    if (g_units[u9].type == UNIT_SOLDIERS || g_units[u9].type == UNIT_DRAGOONS
        || g_units[u9].type == UNIT_PIONEERS || g_units[u9].type == UNIT_SCOUTS
        || g_units[u9].type == UNIT_MISSIONARIES) {
        space_string(buf);
        open_string(buf);
        say_string(buf, g_misc_words[MISC_AND]);
        space_string(buf);
        say_string(buf, g_spec_recs[tcls6].expert);
        close_string(buf);
    }
    if (g_units[u9].type == UNIT_ARTILLERY) {
        space_string(buf);
        open_string(buf);
        say_string(buf, g_misc_words[MISC_AND]);
        space_string(buf);
        say_string(buf, g_misc_words[MISC_DAMAGED]);
        space_string(buf);
        say_string(buf, unit_type_of(u9).name);
    }
    x_v = draw_string(buf, x_v, y + 6, g_colour_table[0]);
    y += 24;
    x_v = x0;
    buf[0] = 0;
    say_string(buf, g_misc_words[MISC_COMBAT]);
    colon_string(buf);
    say_number(buf, unit_type_of(u9).defence);
    if (g_units[u9].type == UNIT_ARTILLERY) {
        spacer(buf, 3);
        open_string(buf);
        say_string(buf, g_misc_words[MISC_ATTACK]);
        colon_string(buf);
        plus_string(buf);
        say_number(buf, unit_type_of(u9).attack - unit_type_of(u9).defence);
        space_string(buf);
        say_string(buf, g_misc_words[MISC_DAMAGED]);
        colon_string(buf);
        minus_string(buf);
        say_number(buf, 2);
        close_string(buf);
    } else if (g_units[u9].type == UNIT_SOLDIERS || g_units[u9].type == UNIT_DRAGOONS) {
        spacer(buf, 3);
        open_string(buf);
        say_string(buf, g_misc_words[MISC_VETERAN]);
        colon_string(buf);
        say_number(buf, unit_type_of(u9).attack * 3 >> 1);
        close_string(buf);
    }
    spacer(buf, 3);
    say_string(buf, g_misc_words[MISC_MOVES]);
    colon_string(buf);
    say_number(buf, unit_type_of(u9).moves / 3);
    if (unit_type_of(u9).holds != 0) {
        spacer(buf, 3);
        open_string(buf);
        say_string(buf, g_misc_words[MISC_CARGO_HOLDS]);
        colon_string(buf);
        say_number(buf, unit_type_of(u9).holds);
        close_string(buf);
    }
    draw_string(buf, x_v, y, g_colour_table[0]);
    strcpy(buf, LIT("UNIT"));
    say_number(buf, type);
    y += 12;
    g_popup_y = y;
    popup_say(0, unit_type_of(u9).name);
    pedia_text(buf);
    screen_update(0, 0, 0, 0, 320, 200);
    wait_for_key();
    delete_unit(g_game.unit_count - 1);
}

static uint8_t g_pedia_forest_pat[3][3] = {{5, 7, 6}, {0xd, 0xf, 0xe}, {9, 0xb, 0xa}};

void pedia_terrain(int16_t terr)
{
    PageScope page; /* the wide view: this screen is a page (canvas.h) */
    int16_t my_sx;
    int16_t nhilly;
    DOS_LOCAL(char, tbuf, [0x50]);
    DOS_LOCAL(char, name, [0x28]);
    DOS_LOCAL(int16_t, tforested2, );
    int16_t tsy2;
    int16_t cur_x2;
    int16_t cur_y2;
    DOS_LOCAL(int16_t, narctic, );
    int16_t amts;
    int16_t extra;
    DOS_LOCAL(int16_t, cur_col, );
    DOS_LOCAL(int16_t, bonus, );
    DOS_LOCAL(int16_t, row, );
    DOS_LOCAL(int16_t, my_water, );
    int16_t ny2;
    int16_t cur_x_ends;
    DOS_LOCAL(int16_t, tart, );
    int16_t job;
    int16_t nrys;
    int16_t ny_end;
    int16_t cxs;
    DOS_LOCAL(int16_t, cur_swapped2, );

    pedia_backdrop();
    draw_centered(strings(g_misc_words[MISC_ENCYCLOPEDIA_OF_COLONIZATI]), 0, 320, 5, g_colour_table[1]);
    cur_y2 = g_font->height + 7;
    tbuf[0] = 0;
    open_string(tbuf);
    name[0] = 0;
    say_string(name, g_terrain_rows[terr].name);
    if (terr >= 8 && terr < 16) {
        space_string(name);
        say_string(name, g_feature_words[FEATURE_FOREST]);
    }
    strcat(tbuf, name);
    colon_string(tbuf);
    pedia_heading(tbuf, 2);
    close_string(tbuf);
    draw_centered(tbuf, 0, 320, cur_y2, g_colour_table[1]);
    cur_y2 += g_font->height + 2;
    cur_x2 = 7;
    if (terr == TERRAIN_MOUNTAINS || terr == TERRAIN_HILLS)
        nhilly = 1;
    else
        nhilly = 0;
    if (terr == TERRAIN_OCEAN || terr == TERRAIN_SEA_LANE)
        my_water = 1;
    else
        my_water = 0;
    narctic = terr == TERRAIN_ARCTIC ? 1 : 0;
    if (nhilly != 0)
        tart = 3;
    else if (terr >= 24)
        tart = terr;
    else
        tart = terr & 7;
    cur_swapped2 = 0;
    if ((terr >= 8 && terr < 16) || (terr >= 16 && terr < 24))
        tforested2 = 1;
    else
        tforested2 = 0;
    if (tforested2 != 0 && tart == 1) {
        cur_swapped2 = 1;
        tart = 17;
    }
    bonus = g_terrain_bonus[terr];
    my_sx = cur_x2;
    cur_x_ends = cur_x2 + 51;
    tsy2 = cur_y2;
    ny_end = cur_y2 + 51;
    frame_rect(cur_x2, cur_y2, cur_x_ends, g_screen_port, ny_end, g_colour_table[9]);
    frame_rect(cur_x2 + 1, cur_y2 + 1, cur_x_ends - 1, g_screen_port, ny_end - 1, g_colour_table[7]);
    for (row = 0; row < 3; row++) {
        tsy2 = ((row * 16) + cur_y2) + 2;
        for (cur_col = 0; cur_col < 3; cur_col++) {
            my_sx = ((cur_col * 16) + cur_x2) + 2;
            tile_draw((char *)(g_terrain_tiles), tart, &g_screen_port, my_sx, tsy2);
            if (tforested2 != 0 && cur_swapped2 == 0)
                draw_icon(g_pedia_forest_pat[row][cur_col] + 65, (IconSheet__v2 *)(g_map_icons),
                          &g_screen_port, my_sx, tsy2);
            if (terr == TERRAIN_HILLS)
                draw_icon(g_pedia_forest_pat[row][cur_col] + 49, (IconSheet__v2 *)(g_map_icons),
                          &g_screen_port, my_sx, tsy2);
            if (terr == TERRAIN_MOUNTAINS)
                draw_icon(g_pedia_forest_pat[row][cur_col] + 33, (IconSheet__v2 *)(g_map_icons),
                          &g_screen_port, my_sx, tsy2);
            if (nhilly == 0 && my_water == 0 && tforested2 == 0 && narctic == 0) {
                if (cur_col != 1 && row != 1) {
                    if (terr == TERRAIN_DESERT)
                        tile_draw((char *)(g_terrain_tiles), 17, &g_screen_port, my_sx, tsy2);
                    else
                        draw_icon(65, (IconSheet__v2 *)(g_map_icons), &g_screen_port, my_sx, tsy2);
                }
                if (cur_col == 1 && row == 2)
                    draw_icon(150, (IconSheet__v2 *)(g_map_icons), &g_screen_port, my_sx, tsy2);
            }
            if (nhilly == 0 && my_water == 0 && narctic == 0 && cur_col == 0) {
                if (row == 1)
                    draw_icon(23, (IconSheet__v2 *)(g_map_icons), &g_screen_port, my_sx, tsy2);
                else if (row == 2)
                    draw_icon(27, (IconSheet__v2 *)(g_map_icons), &g_screen_port, my_sx, tsy2);
            }
            if (my_water == 0 && cur_col == 2) {
                if (row == 0) {
                    draw_icon(83, (IconSheet__v2 *)(g_map_icons), &g_screen_port, my_sx, tsy2);
                    draw_icon(86, (IconSheet__v2 *)(g_map_icons), &g_screen_port, my_sx, tsy2);
                } else if (row == 1) {
                    draw_icon(82, (IconSheet__v2 *)(g_map_icons), &g_screen_port, my_sx, tsy2);
                    draw_icon(85, (IconSheet__v2 *)(g_map_icons), &g_screen_port, my_sx, tsy2);
                }
            }
            if (cur_col == 1 && row == 1 && bonus != -1)
                draw_icon(bonus + 90, (IconSheet__v2 *)(g_map_icons), &g_screen_port, my_sx, tsy2);
        }
    }
    ny2 = cur_y2 + 64;
    cur_x2 += 56;
    nrys = cur_y2;
    for (job = 0; job < 9; job++) {
        if (g_terrain_rows[terr].yield[job] == 0)
            continue;
        draw_icon(job + 82, (IconSheet__v2 *)(g_icons), &g_screen_port, cur_x2, nrys);
        cxs = cur_x2 + 12;
        tbuf[0] = 0;
        say_string(tbuf, g_spec_recs[job].name);
        colon_string(tbuf);
        amts = g_terrain_rows[terr].yield[job];
        if (job == JOB_FARMER || job == JOB_FISHERMAN)
            amts++;
        if (job == JOB_LUMBERJACK)
            amts = amts * 2;
        say_number(tbuf, amts);
        cxs = draw_string(tbuf, cxs, nrys + 6, g_colour_table[1]);
        tbuf[0] = 0;
        spacer(tbuf, 4);
        if (job <= 3)
            say_string(tbuf, g_misc_words[MISC_PLOW]);
        else if (job < 8)
            say_string(tbuf, g_misc_words[MISC_ROAD]);
        else
            say_string(tbuf, g_misc_words[MISC_COAST]);
        strcat(tbuf, LIT_AT("/", 0x1eda));
        say_string(tbuf, g_misc_words[MISC_RIVER]);
        colon_string(tbuf);
        plus_string(tbuf);
        say_number(tbuf, ((job == JOB_LUMBERJACK) + (job == JOB_FUR_TRAPPER)) + 1);
        cxs = draw_string(tbuf, cxs, nrys + 6, g_colour_table[0]);
        extra = resource_bonus(bonus, job);
        if (extra != 0) {
            tbuf[0] = 0;
            spacer(tbuf, 1);
            cxs = draw_string(tbuf, cxs, nrys + 6, g_colour_table[0]);
            draw_icon(bonus + 90, (IconSheet__v2 *)(g_map_icons), &g_screen_port, cxs, nrys);
            cxs += 18;
            tbuf[0] = 0;
            if (bonus == RESOURCE_PRIME_TOBACCO)
                say_string(tbuf, g_misc_words[MISC_PRIME]);
            else
                say_string(tbuf, g_resource_name[bonus]);
            colon_string(tbuf);
            if (extra < 0) {
                times_string(tbuf);
                say_number(tbuf, 2);
            } else {
                if (job == JOB_LUMBERJACK)
                    extra = extra * 2;
                plus_string(tbuf);
                say_number(tbuf, extra);
                if (job == JOB_FISHERMAN || job == JOB_FARMER) {
                    strcat(tbuf, LIT_AT("/", 0x1eda));
                    say_number(tbuf, extra * 2);
                }
            }
            cxs = draw_string(tbuf, cxs, nrys + 6, g_colour_table[1]);
        }
        tbuf[0] = 0;
        spacer(tbuf, 4);
        say_string(tbuf, g_misc_words[MISC_EXPERT]);
        colon_string(tbuf);
        if (job == JOB_FARMER || job == JOB_FISHERMAN) {
            plus_string(tbuf);
            say_number(tbuf, 3);
        } else {
            times_string(tbuf);
            say_number(tbuf, 2);
        }
        cxs = draw_string(tbuf, cxs, nrys + 6, g_colour_table[0]);
        nrys += 16;
    }
    tbuf[0] = 0;
    say_string(tbuf, g_misc_words[MISC_MOVE_COST]);
    colon_string(tbuf);
    say_number(tbuf, g_terrain_rows[terr].movement);
    spacer(tbuf, 4);
    say_string(tbuf, g_misc_words[MISC_DEFENSE_OR_AMBUSH_BONUS]);
    colon_string(tbuf);
    plus_string(tbuf);
    say_number(tbuf, g_terrain_rows[terr].defence * 25);
    percent_string(tbuf);
    draw_string(tbuf, cur_x2, nrys + 6, g_colour_table[0]);
    nrys += 23;
    cur_y2 = max(nrys, ny2);
    strcpy(tbuf, LIT("TERRAIN"));
    say_number(tbuf, terr);
    g_popup_y = cur_y2;
    set_name_slot(0, name);
    pedia_text(tbuf);
    screen_update(0, 0, 0, 0, 320, 200);
    wait_for_key();
}

void pedia_show(int16_t job)
{
    PageScope page; /* the wide view: this screen is a page (canvas.h) */
    int16_t dy;
    int16_t slot;
    DOS_LOCAL(char, buf_n, [0x50]);
    int16_t rx;
    int16_t sx;
    int16_t nhas;
    int16_t y2;
    int16_t ta6;
    int16_t sy;
    int16_t pic;
    int16_t x_v;
    int16_t h_v;

    h_v = 0;
    pedia_backdrop();
    draw_centered(strings(g_misc_words[MISC_ENCYCLOPEDIA_OF_COLONIZATI]), 0, 320, 5, g_colour_table[1]);
    y2 = g_font->height + 7;
    buf_n[0] = 0;
    open_string(buf_n);
    say_string(buf_n, g_spec_recs[job].name);
    colon_string(buf_n);
    pedia_heading(buf_n, 3);
    close_string(buf_n);
    draw_centered(buf_n, 0, 320, y2, g_colour_table[1]);
    y2 += g_font->height + 2;
    y2++;
    ta6 = 10;
    slot = building_of_job(job);
    if (slot < 0)
        y2 += 11;
    x_v = ta6;
    dy = 0;
    nhas = 0;
    if (slot >= 0) {
        nhas = 1;
        h_v = g_building_icons->icon[slot + 1].h;
        dy = (h_v >> 1) - 7;
    }
    pic = job + 82;
    if (job == JOB_CONVERT)
        pic = 67;
    draw_icon(pic, (IconSheet__v2 *)(g_icons), &g_screen_port, x_v, dy + y2);
    buf_n[0] = 0;
    say_string(buf_n, g_spec_recs[job].expert);
    x_v += 14;
    x_v = draw_string(buf_n, x_v, (dy + y2) + 6, g_colour_table[1]);
    x_v += 24;
    sx = x_v;
    sy = y2;
    rx = sx;
    if (slot >= 0)
        rx = -1;
    while (slot >= 0) {
        h_v = g_building_icons->icon[slot + 1].h;
        dy = (h_v >> 1) - 7;
        draw_icon(slot + 1, (IconSheet__v2 *)(g_building_icons), &g_screen_port, sx, y2);
        x_v = g_building_icons->icon[slot + 1].w + sx + 3;
        buf_n[0] = 0;
        say_string(buf_n, g_buildings[slot].name);
        x_v = draw_string(buf_n, x_v, (dy + y2) + 6, g_colour_table[1]);
        if (rx < 0)
            rx = x_v + 24;
        y2 += (int16_t)(h_v + 4);
        slot = g_buildings[slot].next_level;
    }
    if (job < 19) {
        pic = job + 23;
        if (job == JOB_FISHERMAN)
            pic = 58;
        if (job == JOB_CARPENTER)
            pic = 55;
        if (job == JOB_PREACHER)
            pic = 57;
        if (job == JOB_STATESMAN)
            pic = 63;
        draw_icon(pic, (IconSheet__v2 *)(g_icons), &g_screen_port, rx, (dy + sy) + 2);
        rx += 16;
        buf_n[0] = 0;
        pic = job;
        if (job == JOB_CARPENTER)
            pic = 16;
        if (job == JOB_PREACHER)
            pic = 17;
        if (job == JOB_STATESMAN)
            pic = 18;
        pic = g_goods_name_word[pic];
        if (job == JOB_FISHERMAN)
            pic = g_misc_words[MISC_FISH];
        say_string(buf_n, pic);
        draw_string(buf_n, rx, (dy + sy) + 6, g_colour_table[1]);
    }
    if (nhas != 0)
        y2 += 4;
    else
        y2 += 20;
    strcpy(buf_n, LIT("JOB"));
    say_number(buf_n, job);
    g_popup_y = y2;
    popup_say(0, g_spec_recs[job].name);
    pedia_text(buf_n);
    screen_update(0, 0, 0, 0, 320, 200);
    wait_for_key();
}

void pedia_building(int16_t idx)
{
    PageScope page; /* the wide view: this screen is a page (canvas.h) */
    DOS_LOCAL(char, bufs, [0x50]);
    int16_t dys;
    int16_t sx_v;
    int16_t x0;
    int16_t njob;
    int16_t icon;
    int16_t pic_n;
    int16_t y;
    int16_t x2;
    int16_t tgoods2x;
    int16_t sw;
    int16_t sh;
    int16_t ty;

    pedia_backdrop();
    draw_centered(strings(g_misc_words[MISC_ENCYCLOPEDIA_OF_COLONIZATI]), 0, 320, 5, g_colour_table[1]);
    y = g_font->height + 7;
    bufs[0] = 0;
    open_string(bufs);
    say_string(bufs, g_buildings[idx].name);
    colon_string(bufs);
    pedia_heading(bufs, 4);
    close_string(bufs);
    draw_centered(bufs, 0, 320, y, g_colour_table[1]);
    y += g_font->height + 14;
    x0 = 10;
    if (idx == BUILDING_WAREHOUSE_EXPANSIONS || idx == BUILDING_CAPITOL_EXPANSION) {
        sh = 24;
        sw = 0;
        sx_v = 0;
    } else {
        pic_n = idx;
        if (idx == BUILDING_STABLES)
            pic_n = 46;
        sw = g_building_icons->icon[pic_n + 1].w;
        sh = g_building_icons->icon[pic_n + 1].h;
        draw_icon(pic_n + 1, (IconSheet__v2 *)(g_building_icons), &g_screen_port, x0, y);
        sx_v = sw + 3;
    }
    dys = max((sh >> 1) - 7, 0);
    ty = dys + y;
    bufs[0] = 0;
    say_string(bufs, g_buildings[idx].name);
    x2 = draw_string(bufs, x0 + sx_v, ty + 6, g_colour_table[1]);
    x2 += 24;
    njob = job_of_building(idx);
    if (njob == 18 || njob == 21)
        njob = -1;
    if (njob >= 0) {
        draw_icon(njob + 82, (IconSheet__v2 *)(g_icons), &g_screen_port, x2, ty);
        bufs[0] = 0;
        say_string(bufs, g_spec_recs[njob].expert);
        x2 += 14;
        x2 = draw_string(bufs, x2, ty + 6, g_colour_table[1]);
        x2 += 24;
        tgoods2x = njob;
        icon = tgoods2x + 23;
        if (njob == 13) {
            tgoods2x = 16;
            icon = 55;
        }
        if (njob == 16) {
            tgoods2x = 17;
            icon = 57;
        }
        if (njob == 17) {
            tgoods2x = 18;
            icon = 63;
        }
        draw_icon(icon, (IconSheet__v2 *)(g_icons), &g_screen_port, x2, ty + 2);
        bufs[0] = 0;
        say_string(bufs, g_goods_name_word[tgoods2x]);
        x2 += 14;
        x2 = draw_string(bufs, x2, ty + 6, g_colour_table[1]);
    }
    y += (int16_t)(sh + 12);
    if (g_buildings[idx].prev_level >= 0) {
        bufs[0] = 0;
        say_string(bufs, g_misc_words[MISC_PREREQUISITE]);
        colon_string(bufs);
        say_string(bufs, g_buildings[g_buildings[idx].prev_level].name);
        x2 = draw_string(bufs, x0, y, g_colour_table[0]);
        y += 20;
    }
    strcpy(bufs, LIT("BUILDING"));
    say_number(bufs, idx);
    g_popup_y = y;
    popup_say(0, g_buildings[idx].name);
    pedia_text(bufs);
    screen_update(0, 0, 0, 0, 320, 200);
    wait_for_key();
}

void pedia_father(int16_t n)
{
    PageScope page; /* the wide view: this screen is a page (canvas.h) */
    DOS_LOCAL(char, bufs, [0x50]);
    int16_t y;

    pedia_backdrop();
    draw_centered(strings(g_misc_words[MISC_ENCYCLOPEDIA_OF_COLONIZATI]), 0, 320, 5, g_colour_table[1]);
    y = g_font->height + 7;
    bufs[0] = 0;
    open_string(bufs);
    say_string(bufs, g_fathers[n].name);
    colon_string(bufs);
    pedia_heading(bufs, 5);
    close_string(bufs);
    draw_centered(bufs, 0, 320, y, g_colour_table[1]);
    y += g_font->height + 14;
    strcpy(bufs, LIT("FATHER"));
    say_number(bufs, n);
    g_popup_y = y;
    popup_say(0, g_fathers[n].name);
    pedia_text(bufs);
    screen_update(0, 0, 0, 0, 320, 200);
    wait_for_key();
}

void pedia_misc(int16_t n)
{
    PageScope page; /* the wide view: this screen is a page (canvas.h) */
    DOS_LOCAL(char, bufs, [0x50]);
    int16_t y;

    pedia_backdrop();
    draw_centered(strings(g_misc_words[MISC_ENCYCLOPEDIA_OF_COLONIZATI]), 0, 320, 5, g_colour_table[1]);
    y = g_font->height + 7;
    bufs[0] = 0;
    open_string(bufs);
    say_string(bufs, g_pedia_word[n]);
    colon_string(bufs);
    pedia_heading(bufs, 6);
    close_string(bufs);
    draw_centered(bufs, 0, 320, y, g_colour_table[1]);
    y += g_font->height + 14;
    strcpy(bufs, LIT("MISC"));
    say_number(bufs, n);
    g_popup_y = y;
    popup_say(0, g_pedia_word[n]);
    pedia_text(bufs);
    screen_update(0, 0, 0, 0, 320, 200);
    wait_for_key();
}

void pedia_list_draw(int16_t sel, int16_t update)
{
    DOS_LOCAL(char, bufs, [0x50]);
    int16_t ttxx;
    DOS_LOCAL(int16_t, x, );
    DOS_LOCAL(int16_t, i, );
    DOS_LOCAL(int16_t, y, );
    int16_t h_v;
    int16_t w6;
    int16_t ty;
    int16_t color;

    port_blit(0, 15, 320, g_europe_port, g_screen_port, 185);
    for (i = g_pedia_top * 24; i < g_pedia_list_n && i < (int16_t)((g_pedia_top + 3) * 24); i++) {
        pedia_cell_pos(i, &x, &y);
        if (x < 0)
            continue;
        pedia_entry_name(i, bufs);
        w6 = text_width(0, g_font, bufs) + 4;
        h_v = g_font->height + 1;
        port_blit(x, y, 100, g_europe_port, g_screen_port, h_v);
        if (sel == i)
            fill_rect(x, y, w6, g_screen_port, h_v, g_map_frame_colour);
        ttxx = x + 2;
        ty = y + 1;
        color = sel == i ? g_colour_table[1] : g_colour_table[0];
        text_colors(-1, color, color, color);
        draw_text(&g_screen_port, ttxx, ty, (uint8_t *)(g_font), bufs, 0);
    }
    if (g_pedia_list_n > 72)
        draw_string(strings(g_misc_words[MISC_MORE_2]), 5, 5,
                    sel == -2 ? g_colour_table[1] : g_colour_table[0]);
    draw_string_right(strings(g_misc_words[MISC_EXIT]), 315, 5,
                      sel == -3 ? g_colour_table[1] : g_colour_table[0]);
    if (update)
        screen_update(0, 0, 0, 0, 320, 200);
}

void pedia_list_fill(int16_t kind)
{
    DOS_LOCAL(int16_t, i, );

    switch (kind) {
    case PEDIA_CARGO:
        for (i = 0; i < 16; i++)
            pedia_list_add(g_goods_name_word[i], PEDIA_CARGO, i);
        break;
    case PEDIA_UNITS:
        for (i = 0; i < 23; i++)
            pedia_list_add(g_unit_types[i].name, PEDIA_UNITS, i);
        break;
    case PEDIA_TERRAIN:
        for (i = 0; i < 29; i++) {
            if (i >= 16 && i < 24)
                continue;
            pedia_list_add(g_terrain_rows[i].name, PEDIA_TERRAIN, i);
        }
        break;
    case PEDIA_SKILLS:
        for (i = 0; i < 28; i++) {
            if (i == 18)
                continue;
            pedia_list_add(g_spec_recs[i].name, PEDIA_SKILLS, i);
        }
        break;
    case PEDIA_BUILDINGS:
        for (i = 0; i < 42; i++) {
            if (i == 30)
                continue;
            if (i == 31)
                continue;
            if (i == 10)
                continue;
            if (i == 11)
                continue;
            pedia_list_add(g_buildings[i].name, PEDIA_BUILDINGS, i);
        }
        break;
    case PEDIA_FATHERS:
        for (i = 0; i < 25; i++)
            pedia_list_add(g_fathers[i].name, PEDIA_FATHERS, i);
        break;
    case PEDIA_MISC:
        for (i = 0; i < g_pedia_count; i++)
            pedia_list_add(g_pedia_word[i], PEDIA_MISC, i);
        break;
    }
}

void pedia_menu(int16_t kind)
{
    PageScope page; /* the wide view: this screen is a page (canvas.h) */
    int16_t chosen;
    int16_t sel;
    int16_t cur_dirty;
    int16_t my_running;
    int16_t hovers;
    int16_t k;
    DOS_LOCAL(int16_t, thits, );
    int16_t my_idxs;

    if (pedia_list_alloc() != 0) {
        pedia_list_free();
        return;
    }
    if (kind == PEDIA_COMPLETE) {
        for (k = 0; k < 7; k++)
            pedia_list_fill(k);
    } else {
        pedia_list_fill(kind);
    }
    if (g_pedia_list_n == 0) {
        pedia_list_free();
        return;
    }
    for (;;) {
        g_pedia_top = hovers = sel = 0;
        pedia_list_sort();
        pedia_backdrop();
        draw_centered(strings(g_misc_words[MISC_ENCYCLOPEDIA_OF_COLONIZATI]), 0, 320, 5, 15);
        my_running = 1;
        pedia_list_draw(0, my_running);
        input_reset();
        chosen = 1;
        do {
            cur_dirty = 0;
            poll_input(0);
            if (key_ready()) {
                switch (key_get()) {
                case 0x1b:
                    chosen = my_running = 0;
                    break;
                case 0x148:
                case 0x38:
                    if (--sel < 0)
                        sel = g_pedia_list_n - 1;
                    cur_dirty = 1;
                    break;
                case 0x150:
                case 0x32:
                    sel = ((int16_t)(sel + 1)) % g_pedia_list_n;
                    cur_dirty = 1;
                    break;
                case 0x14b:
                case 0x34:
                    if ((sel -= 24) < 0)
                        while ((int16_t)(sel + 24) < g_pedia_list_n)
                            sel += 24;
                    cur_dirty = 1;
                    break;
                case 0x14d:
                case 0x36:
                case 9:
                    if ((sel += 24) > g_pedia_list_n)
                        while ((int16_t)(sel - 24) >= 0)
                            sel -= 24;
                    cur_dirty = 1;
                    break;
                case 0xd:
                case 0x20:
                    my_running = 0;
                    break;
                }
            }
            while ((int16_t)(g_pedia_top * 24) > sel) {
                g_pedia_top--;
                cur_dirty = 1;
            }
            while ((int16_t)((g_pedia_top + 3) * 24) <= sel) {
                g_pedia_top++;
                cur_dirty = 1;
            }
            if (g_mouse_held) {
                thits = pedia_cell_hit();
                if (thits != -1 && thits != sel) {
                    hovers = thits;
                    cur_dirty = 1;
                }
                if (g_mouse_clicked) {
                    if (thits == -2) {
                        if (g_pedia_list_n > 72) {
                            if ((int16_t)((g_pedia_top + 3) * 24) < g_pedia_list_n)
                                g_pedia_top += 3;
                            else
                                g_pedia_top = 0;
                            sel = hovers = g_pedia_top * 24;
                            cur_dirty = 1;
                        }
                    } else {
                        my_running = 0;
                        if (thits < 0)
                            chosen = 0;
                    }
                }
                if (hovers >= 0)
                    sel = hovers;
            } else {
                hovers = sel;
            }
            if (cur_dirty)
                pedia_list_draw(hovers, 1);
            sync_frame(0, my_running);
        } while (my_running);
        if (chosen == 0)
            break;
        my_idxs = g_pedia_list_idx[sel];
        switch (g_pedia_list_cat[sel]) {
        case 0:
            pedia_goods(my_idxs);
            break;
        case 1:
            pedia_unit(my_idxs);
            break;
        case 2:
            pedia_terrain(my_idxs);
            break;
        case 3:
            pedia_show(my_idxs);
            break;
        case 4:
            pedia_building(my_idxs);
            break;
        case 5:
            pedia_father(my_idxs);
            break;
        case 6:
            pedia_misc(my_idxs);
            break;
        }
    }
    pedia_list_free();
}
