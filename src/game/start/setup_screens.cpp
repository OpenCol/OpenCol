/* start/setup_screens.cpp -- choosing the difficulty and the nation; customizing the New World.
 *
 * From decomp/src/ovl25_6fdf0. */
#include "port.h"
#include "start/start.h"
#include "data/data.h"
#include "gfx/gfx.h"
#include "ui/ui.h"

void custom_cell_xy(int16_t row, int16_t col, int16_t *x, int16_t *y)
{
    *x = (row * 76) + 10;
    *y = (col > 1 ? -1 : 0) + (col * 60) + 16;
}

void custom_draw_cell(int16_t row, int16_t col)
{
    DOS_LOCAL(char, txt, [0x50]);
    int16_t ly;
    DOS_LOCAL(int16_t, x, );
    DOS_LOCAL(int16_t, y, );
    uint8_t color;

    custom_cell_xy(row, col, &x, &y);
    port_blit(x, y, 72, g_europe_port, g_screen_port, 48);
    color = 10;
    if (row == g_menu_sel)
        color = 14;
    if (g_custom_choice[row] == col) {
        frame_rect(x, y, x + 71, g_screen_port, y + 47, color);
        ly = (y - g_font->height) + 23;
        txt[0] = 0;
        say_string(txt, g_custom_row_word[row]);
        strcat(txt, LIT(":"));
        draw_centered(txt, x + 1, 72, ly, 0);
        draw_centered(txt, x, 72, ly, color);
        ly = y + 25;
        txt[0] = 0;
        say_string(txt, g_custom_choice_word[row][col]);
        draw_centered(txt, x + 1, 72, ly, 0);
        draw_centered(txt, x, 72, ly, color);
    }
    screen_update(x, y, x, y, 72, 48);
}

void custom_draw_screen(void)
{
    DOS_LOCAL(char, txt, [0x50]);
    int16_t i;
    int16_t j;

    txt[0] = 0;
    say_string(txt, g_custom_title_word);
    big_text(txt, 0, 320, 4, 254, 253);
    screen_update(0, 0, 0, 0, 320, 16);
    txt[0] = 0;
    open_string(txt);
    say_string(txt, g_done_hint_word);
    close_string(txt);
    draw_centered(txt, 0, 320, 190, 254);
    screen_update(0, 183, 0, 183, 320, 16);
    for (i = 0; i < 4; i++)
        for (j = 0; j < 3; j++)
            custom_draw_cell(i, j);
}

int16_t customize(void)
{
    int16_t old_sel;
    int16_t run;
    int16_t rc;
    int16_t oldrow;
    DOS_LOCAL(int16_t, x, );
    DOS_LOCAL(int16_t, y, );
    int16_t i;
    int16_t j;
    DOS_LOCAL(char, pal, [0x300]);
    int16_t kc;

    rc = 1;
    g_menu_sel = 0;
    if (pic_load_181f_044e(LIT("CUSTOMIZ"), g_europe_port, 0, (void *)pal)) {
        clear_screen();
        set_palette((uint8_t *)((void *)mem_far(0xa000fc00)));
        return rc;
    }
    clear_screen();
    set_palette((uint8_t *)((void *)pal));
    port_blit(0, 0, 320, g_europe_port, g_screen_port, 200);
    screen_update(0, 0, 0, 0, 320, 200);
    custom_draw_screen();
    input_reset();
    run = 1;
    do {
        poll_input(0);
        old_sel = g_menu_sel;
        if (key_ready()) {
            switch (kc = key_get()) {
            case 0xd:
                run = 0;
                break;
            case 0x1b:
                clear_screen();
                set_palette((uint8_t *)((void *)mem_far(0xa000fc00)));
                return rc;
            case 8:
            case 0x14b:
                g_menu_sel = ((int16_t)(g_menu_sel + 3)) % 4;
                custom_draw_cell(old_sel, g_custom_choice[old_sel]);
                custom_draw_cell(g_menu_sel, g_custom_choice[g_menu_sel]);
                break;
            case 9:
            case 0x14d:
                g_menu_sel = ((int16_t)(g_menu_sel + 1)) % 4;
                custom_draw_cell(old_sel, g_custom_choice[old_sel]);
                custom_draw_cell(g_menu_sel, g_custom_choice[g_menu_sel]);
                break;
            case 0x148:
                old_sel = g_custom_choice[g_menu_sel];
                g_custom_choice[g_menu_sel] = ((int16_t)(old_sel + 2)) % 3;
                custom_draw_cell(g_menu_sel, old_sel);
                custom_draw_cell(g_menu_sel, g_custom_choice[g_menu_sel]);
                break;
            case 0x20:
            case 0x150:
                old_sel = g_custom_choice[g_menu_sel];
                g_custom_choice[g_menu_sel] = ((int16_t)(old_sel + 1)) % 3;
                custom_draw_cell(g_menu_sel, old_sel);
                custom_draw_cell(g_menu_sel, g_custom_choice[g_menu_sel]);
                break;
            }
        }
        if (g_mouse_in_bar && g_mouse_held) {
            for (i = 0; i < 4; i++)
                for (j = 0; j < 3; j++) {
                    custom_cell_xy(i, j, &x, &y);
                    if (mouse_in_rect(x, y, 72, 48) && g_custom_choice[i] != j) {
                        old_sel = g_custom_choice[i];
                        oldrow = g_menu_sel;
                        g_menu_sel = i;
                        g_custom_choice[i] = j;
                        custom_draw_cell(g_menu_sel, old_sel);
                        custom_draw_cell(oldrow, g_custom_choice[oldrow]);
                        custom_draw_cell(i, j);
                    }
                }
            if (g_mouse_clicked && g_mouse_y >= 185)
                run = 0;
        }
        sync_frame(0, run);
    } while (run);
    rc = 0;
    clear_screen();
    set_palette((uint8_t *)((void *)mem_far(0xa000fc00)));
    return rc;
}

void difficulty_cell_xy(int16_t n, int16_t *x, int16_t *y)
{
    int16_t row;
    int16_t col;

    col = ((int16_t)(n + 1)) % 3;
    row = ((int16_t)(n + 1)) / 3;
    *x = (col * 105) + 23;
    *y = (row > 1 ? -1 : 0) + (row * 96) + 7;
}

void difficulty_draw_cell(int16_t n)
{
    DOS_LOCAL(char, txt, [0x50]);
    int16_t ly;
    DOS_LOCAL(int16_t, x, );
    DOS_LOCAL(int16_t, y, );
    uint8_t color;

    difficulty_cell_xy(n, &x, &y);
    port_blit(x, y, 68, g_europe_port, g_screen_port, 90);
    switch (n) {
    case DIFFICULTY_DISCOVERER:
        color = 10;
        break;
    case DIFFICULTY_EXPLORER:
        color = 9;
        break;
    case DIFFICULTY_CONQUISTADOR:
        color = 14;
        break;
    case DIFFICULTY_GOVERNOR:
        color = 13;
        break;
    default:
        color = 12;
        break;
    }
    if (g_game.difficulty == n) {
        frame_rect(x, y, x + 67, g_screen_port, y + 89, color);
        ly = (y - g_font->height) + 44;
        txt[0] = 0;
        say_string(txt, g_difficulty_words[n]);
        strupr(txt);
        strcat(txt, LIT(":"));
        draw_centered(txt, x + 1, 68, ly, 0);
        draw_centered(txt, x, 68, ly, color);
        ly = y + 46;
        txt[0] = 0;
        say_string(txt, g_difficulty_desc_word[n]);
        draw_centered(txt, x + 1, 68, ly, 0);
        draw_centered(txt, x, 68, ly, color);
    }
    screen_update(x, y, x, y, 68, 90);
}

void difficulty_draw_screen(void)
{
    uint8_t color;
    int16_t y1;
    int16_t y0;
    int16_t x;
    int16_t cell;
    DOS_LOCAL(char, txt, [0x50]);
    int16_t width;

    width = 68;
    x = 23;
    y0 = 20 - g_popup_font->height / 2;
    y1 = (y0 + g_popup_font->height) + 4;
    color = 254;
    big_text(strings(g_difficulty_title_word), x, width, y0, color, 253);
    big_text(strings(g_difficulty_sub_word), x, width, y1, color, 253);
    txt[0] = 0;
    open_string(txt);
    say_string(txt, g_done_hint_word);
    close_string(txt);
    draw_centered(txt, x, width, 81, color);
    screen_update(0, 0, 0, 0, 128, 103);
    for (cell = 0; cell < 5; cell++)
        difficulty_draw_cell(cell);
}

int16_t set_difficulty(void)
{
    int16_t input;
    int16_t old_sel;
    int16_t run;
    int16_t rc;
    DOS_LOCAL(int16_t, x, );
    DOS_LOCAL(int16_t, y, );
    int16_t i;
    DOS_LOCAL(char, pal, [0x300]);
    int16_t kc;

    rc = 1;
    g_menu_sel = 0;
    if (pic_load_181f_044e(LIT("DIFFICUL"), g_europe_port, 0, (void *)pal)) {
        input = ask_text_resource(g_popup_game_txt, LIT("DIFFICULTY"), 0);
        if (input <= 0) {
            clear_screen();
            set_palette((uint8_t *)((void *)mem_far(0xa000fc00)));
            return rc;
        }
        g_game.difficulty = input - 1;
    } else {
        clear_screen();
        set_palette((uint8_t *)((void *)pal));
        port_blit(0, 0, 320, g_europe_port, g_screen_port, 200);
        screen_update(0, 0, 0, 0, 320, 200);
        difficulty_draw_screen();
        input_reset();
        run = 1;
        do {
            poll_input(0);
            old_sel = g_menu_sel;
            if (key_ready()) {
                switch (kc = key_get()) {
                case 0xd:
                    run = 0;
                    break;
                case 0x1b:
                    clear_screen();
                    set_palette((uint8_t *)((void *)mem_far(0xa000fc00)));
                    return rc;
                case 8:
                case 0x148:
                case 0x14b:
                    old_sel = g_game.difficulty;
                    g_game.difficulty = ((int16_t)(old_sel + 4)) % 5;
                    difficulty_draw_cell(old_sel);
                    difficulty_draw_cell(g_game.difficulty);
                    break;
                case 9:
                case 0x20:
                case 0x14d:
                case 0x150:
                    old_sel = g_game.difficulty;
                    g_game.difficulty = ((int16_t)(old_sel + 1)) % 5;
                    difficulty_draw_cell(old_sel);
                    difficulty_draw_cell(g_game.difficulty);
                    break;
                }
            }
            if (g_mouse_in_bar && g_mouse_held) {
                for (i = 0; i < 5; i++) {
                    difficulty_cell_xy(i, &x, &y);
                    if (mouse_in_rect(x, y, 68, 90)) {
                        old_sel = g_game.difficulty;
                        g_game.difficulty = i;
                        difficulty_draw_cell(old_sel);
                        difficulty_draw_cell(g_game.difficulty);
                    }
                }
                if (g_mouse_clicked && g_mouse_y < 103 && g_mouse_x < 128)
                    run = 0;
            }
            sync_frame(0, run);
        } while (run);
    }
    rc = 0;
    clear_screen();
    set_palette((uint8_t *)((void *)mem_far(0xa000fc00)));
    return rc;
}

void nation_cell_xy(int16_t n, int16_t *x, int16_t *y)
{
    int16_t row;
    int16_t col;

    col = n % 2;
    row = n / 2;
    *x = (col * 99) + 112;
    *y = (row * 91) + 13;
}

void nation_draw_cell(int16_t n)
{
    DOS_LOCAL(char, txt, [0x50]);
    int16_t ly;
    DOS_LOCAL(int16_t, x, );
    DOS_LOCAL(int16_t, y, );
    uint8_t color;

    if (n < 0 || n > 3)
        return;
    nation_cell_xy(n, &x, &y);
    port_blit(x, y, 88, g_europe_port, g_screen_port, 82);
    color = g_nation_colour[n];
    if (g_game.player_nation == n) {
        frame_rect(x, y, x + 87, g_screen_port, y + 81, color);
        ly = y + 2;
        txt[0] = 0;
        say_string(txt, g_nation_name[n]);
        strupr(txt);
        strcat(txt, LIT(":"));
        draw_centered(txt, x + 1, 88, ly, 0);
        draw_centered(txt, x, 88, ly, color);
        ly = (y - g_font->height) + 80;
        txt[0] = 0;
        say_string(txt, g_nation_desc_word[n]);
        draw_centered(txt, x + 1, 88, ly, 0);
        draw_centered(txt, x, 88, ly, color);
    }
    screen_update(x, y, x, y, 88, 82);
}

void nation_draw_screen(void)
{
    uint8_t color;
    int16_t y1;
    int16_t y0;
    int16_t x;
    int16_t cell;
    DOS_LOCAL(char, txt, [0x50]);
    int16_t width;

    width = 112;
    x = 0;
    y0 = 40 - g_popup_font->height / 2;
    y1 = (y0 + g_popup_font->height) + 4;
    color = 254;
    big_text(strings(g_nation_title_word), x, width, y0, color, 253);
    big_text(strings(g_nation_sub_word), x, width, y1, color, 253);
    txt[0] = 0;
    open_string(txt);
    say_string(txt, g_done_hint_word);
    close_string(txt);
    draw_centered(txt, x, width, 182, color);
    screen_update(0, 0, 0, 0, 112, 200);
    for (cell = 0; cell < 4; cell++)
        nation_draw_cell(cell);
}

int16_t set_nation(void)
{
    int16_t cell;
    int16_t input;
    int16_t old_sel;
    int16_t run;
    int16_t rc;
    int16_t dd;
    DOS_LOCAL(int16_t, x, );
    DOS_LOCAL(int16_t, y, );
    DOS_LOCAL(char, pal, [0x300]);
    int16_t kc;

    rc = 1;
    g_menu_sel = 0;
    if (pic_load_181f_044e(LIT("NATIONS"), g_europe_port, 0, (void *)pal)) {
        g_popup_tribe = TRIBE_CHEROKEE;
        input = ask_text_resource(g_popup_game_txt, LIT("PICKNATION"), 0);
        if (input <= 0) {
            clear_screen();
            set_palette((uint8_t *)((void *)mem_far(0xa000fc00)));
            return rc;
        }
        g_game.player_nation = (uint8_t)(input - 1);
    } else {
        clear_screen();
        set_palette((uint8_t *)((void *)pal));
        port_blit(0, 0, 320, g_europe_port, g_screen_port, 200);
        screen_update(0, 0, 0, 0, 320, 200);
        nation_draw_screen();
        input_reset();
        run = 1;
        do {
            poll_input(0);
            old_sel = g_menu_sel;
            if (key_ready()) {
                switch (kc = key_get()) {
                case 0xd:
                    run = 0;
                    break;
                case 0x1b:
                    clear_screen();
                    set_palette((uint8_t *)((void *)mem_far(0xa000fc00)));
                    return rc;
                case 8:
                case 0x148:
                case 0x14b:
                    old_sel = g_game.player_nation;
                    dd = kc == 0x148 ? 2 : 3;
                    g_game.player_nation = (uint8_t)(((int16_t)(dd + old_sel)) % 4);
                    nation_draw_cell(old_sel);
                    nation_draw_cell(g_game.player_nation);
                    break;
                case 9:
                case 0x20:
                case 0x14d:
                case 0x150:
                    old_sel = g_game.player_nation;
                    dd = kc == 0x150 ? 2 : 1;
                    g_game.player_nation = (uint8_t)(((int16_t)(dd + old_sel)) % 4);
                    nation_draw_cell(old_sel);
                    nation_draw_cell(g_game.player_nation);
                    break;
                }
            }
            if (g_mouse_in_bar && g_mouse_held) {
                for (cell = 0; cell < (g_multi ? 5 : 4); cell++) {
                    nation_cell_xy(cell, &x, &y);
                    if (mouse_in_rect(x, y, 88, 82)) {
                        old_sel = g_game.player_nation;
                        g_game.player_nation = (uint8_t)cell;
                        nation_draw_cell(old_sel);
                        nation_draw_cell(g_game.player_nation);
                    }
                }
                if (g_mouse_clicked && g_mouse_x < 112)
                    run = 0;
            }
            sync_frame(0, run);
        } while (run);
    }
    rc = 0;
    clear_screen();
    set_palette((uint8_t *)((void *)mem_far(0xa000fc00)));
    return rc;
}
