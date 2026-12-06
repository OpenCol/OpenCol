/* ui/input.cpp -- the keyboard and the mouse, as the game polls them.
 *
 * From decomp/src/root_0262, decomp/src/root_0acb, decomp/src/root_0ae7, decomp/src/root_0aea. */
#include "port.h"
#include "ui/ui.h"
#include "data/data.h"
#include "gfx/gfx.h"
#include "lib/lib.h"
#include "politics/politics.h"
#include "sound/sound.h"
#include "view/view.h"

int16_t shift_key(void)
{
    return *(uint8_t *)mem_far(0x00400017) & 3;
}

void clear_screen(void)
{
    port_fill(0, g_screen_port);
    screen_update(0, 0, 0, 0, SCREEN_W, SCREEN_H);
}

int16_t get_key(void)
{
    int16_t key;

    key = 0;
    do {
        check_music();
        if (key_ready())
            key = key_get();
    } while (!key);
    return key;
}

int16_t wait_for_key(void)
{
    int32_t start;
    int16_t waiting;
    int16_t key;

    waiting = 1;
    key = 0;
    start = get_ticks();
    input_reset();
    do {
        check_music();
        poll_input(0);
        if (key_ready()) {
            key = key_get();
            waiting = 0;
        }
        if (g_mouse_clicked)
            waiting = 0;
        sync_frame(0, waiting);
        if (g_autoplay && get_ticks() >= start + 120)
            waiting = 0;
    } while (waiting);
    return key;
}

void flush_keys(void)
{
    while (key_ready())
        key_get();
}

int16_t mouse_in_rect(int16_t x, int16_t y, int16_t w, int16_t h)
{
    if (x <= g_mouse_x && (int16_t)((x + w) - 1) >= g_mouse_x && y <= g_mouse_y
        && (int16_t)((y + h) - 1) >= g_mouse_y)
        return 1;
    return 0;
}

int16_t wrap_index(int16_t i, int16_t n)
{
    if (i < 0)
        i = n - 1;
    if (i >= n)
        i = 0;
    return i;
}

void cycle_install(void)
{
    timer_set_hook(cycle_tick);
}

void demo_slide(int16_t n)
{
    DOS_LOCAL(char, pal, [0x300]);
    DOS_LOCAL(char, name, [80]);
    int16_t savex;
    int16_t savey;

    strcpy(name, LIT("LEVN00"));
    if (n < 10)
        strcat(name, LIT_AT("0", 0x0079));
    say_number(name, n);
    if (n == 1)
        clear_screen();
    if (pic_load_181f_044e(name, g_screen_port, 0, pal) == 0) {
        port_blit(0, 0, 320, g_screen_port, g_europe_port, 200);
        switch (n) {
        case 2:
            popup_say(0, g_difficulty_words[g_game.difficulty]);
            set_name_slot(1, g_nation_text__char + g_game.player_nation * 52);
            break;
        case 3:
            popup_say(0, g_nation_name_word[g_game.player_nation]);
            break;
        case 4:
            name[0] = 0;
            say_country(g_game.player_nation, 0, name);
            set_name_slot(0, name);
            text_search(g_popup_game_txt, LIT("MYLEADER"), g_game.player_nation);
            set_name_slot(1, g_text_buf);
            break;
        }
        popup_next_bare();
        g_popup_flags__u8 |= 0x20;
        g_popup_defer_show = 1;
        g_popup_palette = 0;
        strcpy(name, LIT("BUILD"));
        say_number(name, n);
        savex = g_popup_text_color;
        savey = g_popup_text_shadow;
        g_popup_text_color = 14;
        g_popup_text_shadow = 54;
        show_text_dialog(name);
        g_popup_text_color = savex;
        g_popup_text_shadow = savey;
        if (n == 1)
            set_palette((uint8_t *)(pal));
        refresh_map(8);
    }
    g_popup_defer_show = 0;
    g_popup_palette = 1;
}

/* opencol: build_check does nothing while the map editor's Generate random map runs the
 * generator (map_generate_for_editor): the editor has the screen and the input then */
static int16_t s_build_quiet;

void build_quiet(int16_t on)
{
    s_build_quiet = on;
}

int16_t build_check(void)
{
    int32_t now;
    int16_t key;
    DOS_LOCAL(int16_t, mx, );
    DOS_LOCAL(int16_t, my, );

    if (s_build_quiet)
        return 0;
    now = get_ticks();
    if (g_demo_time < 0 || now - g_demo_time >= 570L) {
        if (g_demo_slide >= 10) {
            g_demo_stop = 1;
            g_demo_time = now;
        } else {
            g_demo_time = now;
            g_demo_slide++;
            demo_slide(g_demo_slide);
        }
    }
    if (key_ready()) {
        key = key_get();
        flush_keys();
        g_demo_stop = 1;
        if (key == 0x12d || key == 0x110)
            g_debug_mode = 1;
        if (g_debug_mode) {
            shutdown_screen();
            exit(3);
        }
    }
    if (mouse_read(&my, &mx)) {
        g_demo_stop = 1;
        if (g_debug_mode) {
            shutdown_screen();
            exit(3);
        }
    }
    return g_demo_stop;
}

int16_t mouse_in_box(int16_t x0, int16_t y0, int16_t x1, int16_t y1)
{
    if (x0 <= g_mouse_x && x1 >= g_mouse_x && y0 <= g_mouse_y && y1 >= g_mouse_y)
        return 1;
    return 0;
}

void input_reset(void)
{
    g_mouse_prev_y = g_mouse_prev_x = -1;
    g_dragging = g_mouse_buttons = mouse_read(&g_mouse_x, &g_mouse_y);
    g_mouse_pressed = g_mouse_was_down = 0;
}

void poll_input(int16_t flag)
{
    int16_t pressed;

    g_mouse_prev_x = g_mouse_x;
    g_mouse_prev_y = g_mouse_y;
    g_mouse_buttons = mouse_read(&g_mouse_x, &g_mouse_y);
    g_input_tick = get_ticks();
    if (g_mouse_was_down && !g_mouse_buttons)
        g_mouse_clicked = 1;
    else
        g_mouse_clicked = 0;
    pressed = (g_mouse_buttons && !g_dragging) ? 1 : 0;
    g_dragging = g_mouse_buttons;
    if (!g_mouse_buttons)
        g_mouse_was_down = g_mouse_buttons;
    if (g_mouse_prev_x == g_mouse_x && g_mouse_prev_y == g_mouse_y && !pressed
        && (&g_mouse_clicked)[0] == pressed)
        g_mouse_in_bar = pressed;
    else
        g_mouse_in_bar = 1;
    (*(int16_t *)&g_mouse_pressed) = pressed;
    if (pressed) {
        g_mouse_was_down = 1;
        g_mouse_right = (g_mouse_buttons & 1) == 0;
    }
    if (!g_mouse_buttons && g_mouse_clicked == g_mouse_buttons)
        g_mouse_held = g_mouse_buttons;
    else
        g_mouse_held = 1;
}

void sync_frame(int16_t a, int16_t hold)
{
    if (hold)
        while (get_ticks() == g_input_tick)
            ;
}

int16_t key_ready(void)
{
    /* int 16h, ah=1: is a key waiting? */
    return bios_key_peek() ? 1 : 0;
}

int16_t key_get(void)
{
    /* int 16h, ah=0: wait for a key; a character in AL, else the scan code with AH=1 */
    uint16_t k = bios_key_read();
    if (k & 0xff)
        return (int16_t)(k & 0xff);
    return (int16_t)(0x100 | (k >> 8));
}

void key_flush(void)
{
    while (key_ready())
        key_get();
}

int16_t alt_letter(int16_t key)
{
    switch (key) {
    case 0x110:
        return 'Q';
    case 0x111:
        return 'W';
    case 0x112:
        return 'E';
    case 0x113:
        return 'R';
    case 0x114:
        return 'T';
    case 0x115:
        return 'Y';
    case 0x116:
        return 'U';
    case 0x117:
        return 'I';
    case 0x118:
        return 'O';
    case 0x119:
        return 'P';
    case 0x11e:
        return 'A';
    case 0x11f:
        return 'S';
    case 0x120:
        return 'D';
    case 0x121:
        return 'F';
    case 0x122:
        return 'G';
    case 0x123:
        return 'H';
    case 0x124:
        return 'J';
    case 0x125:
        return 'K';
    case 0x126:
        return 'L';
    case 0x12c:
        return 'Z';
    case 0x12d:
        return 'X';
    case 0x12e:
        return 'C';
    case 0x12f:
        return 'V';
    case 0x130:
        return 'B';
    case 0x131:
        return 'N';
    case 0x132:
        return 'M';
    default:
        if (key >= 'a' && key <= 'z')
            return key - 0x20;
        return key;
    }
}
