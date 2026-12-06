/* turn/game_loop.cpp -- the game loop.
 *
 * From decomp/src/root_030d. */
#include "port.h"
#include "turn/turn.h"
#include "ai/ai.h"
#include "colony/colony.h"
#include "europe/europe.h"
#include "gfx/gfx.h"
#include "lib/lib.h"
#include "natives/natives.h"
#include "politics/politics.h"
#include "screens/screens.h"
#include "sound/sound.h"
#include "start/start.h"
#include "ui/ui.h"
#include "view/view.h"
#include "canvas.h" /* opencol: settings_offered */

void run_program(char *cmd)
{
    char *p;
    char *argv[11];
    DOS_LOCAL(int16_t, tries, );
    DOS_LOCAL(char, args3, [10][80]);
    int16_t n2;
    char *sp;

    tries = n2 = 0;
    p = cmd;
    while (*p) {
        sp = strchr(p, ' ');
        if (sp)
            *sp = 0;
        if (n2 < 10) {
            strcpy(args3[n2], p);
            argv[n2] = args3[n2];
            n2++;
        }
        if (sp)
            *sp = ' ';
        while (*p && *p != ' ')
            p++;
        while (*p && *p == ' ')
            p++;
    }
    argv[n2] = 0;
    if (n2 <= 0)
        return;
    if (sound_driver_loaded()) {
        g_sound_music = 0;
        sound_control(1);
    }
    g_water_cycling = 0;
    palette_refresh();
    port_fill(0, g_screen_port);
    screen_update(0, 0, 0, 0, SCREEN_W, SCREEN_H);
    if (sound_driver_loaded()) {
        while (sound_control(8) && tries++ < 30000)
            ;
        sound_driver_stop();
    }
    timer_remove();
    mouse_init(0, 19);
    dos_175d_06b3();
    execv(argv[0], argv);
    printf(LIT("Chain failed.\n"));
    exit(3);
}

void demo_turn_check(void)
{
    if (g_game.year % 10 == 0 && g_game.season == 0 && g_game.turn_counter > 2) {
        demo_stop(8);
        saves_autosaved(8); /* opencol: the save kept as this turn's (saves.cpp) */
    } else {
        demo_stop(9);
        saves_autosaved(9);
    }
}

void begin_game_nop(void) {}

void play_opening(void)
{
    DOS_LOCAL(char, buf, [276]);

    strcpy(buf, LIT("opening "));
    strcat(buf, LIT("-o"));
    if (g_switch_l)
        strcat(buf, LIT("l"));
    if (g_debug_mode)
        strcat(buf, LIT("d"));
    if (g_data_path_given) {
        strcat(buf, LIT(" -p:"));
        strcat(buf, g_data_path);
    }
    run_program(buf);
}

/* The war won: the original ran CLOSING.EXE (the closing pictures), which ran the game again with
 * -W: slot 10 loaded, the game scored, Keep Playing asked (game_loop). opencol: the port runs no
 * other program, so the game runs again with -W at once, as Exit to Main Menu runs it again
 * (port_restart_request_arg); without that restart (opencol-headless), the run just ends. */
void play_closing(void)
{
    DOS_LOCAL(char, buf, [276]);

    if (settings_offered()) {
        port_restart_request_arg("-W");
        return;
    }

    strcpy(buf, LIT("closing "));
    strcat(buf, LIT("-gok"));
    if (g_switch_l)
        strcat(buf, LIT_AT("l", 0x0129));
    if (g_data_path_given) {
        strcat(buf, LIT(" -p:"));
        strcat(buf, g_data_path);
    }
    run_program(buf);
}

void game_loop(void)
{
    /* names chosen for the frame slots */
    int16_t started9;
    int16_t wk;
    int16_t r;
    DOS_LOCAL(int16_t, mx, );
    DOS_LOCAL(int16_t, my, );
    int16_t i;
    int16_t u7;
    int16_t humans;
    int16_t ck;
    DOS_LOCAL(int16_t, n, );

    started9 = 0;
    create_main_menu();
    bottom_box(4);
    mini_recenter();
    bottom_box(5);
    main_screen_redraw();
    if (g_game_loaded) {
        for (n = 0; n < 4; n++) {
            set_europe(n);
            for (i = 0; i < 16; i++)
                g_goods_value[n][i] =
                    g_cur_nation_rec->price[i] - 1 >= 0 ? g_cur_nation_rec->price[i] - 1 : 0;
        }
    }
    if (g_independence_won) {
        flush_keys();
        force_mood(MOOD_INDEPENDENCE);
        FinalScore();
        main_screen_redraw();
        g_game.game_in_progress = 0;
        g_game.reveal_all = 1;
        r = DECIDE(Ask(Q_KEEP_PLAYING).nation(g_game.player_nation), show_text_dialog(LIT("SCORED")));
        if (r == 2)
            g_game.game_in_progress = 1;
        g_game.game_flags |= GAMEFLAG_SCORED;
        g_independence_won = 0;
        if (g_game.game_in_progress == 0)
            return;
    }
    do {
        humans = 0;
        if (!g_game_loaded)
            g_game.end_of_turn_pending = 0;
        if (!started9) {
            status_redraw(1, 1);
            started9 = 1;
        }
        if (!g_game_loaded) {
            set_ranks();
            for (u7 = 0; g_game.unit_count > u7; u7++)
                g_units[u7].moves_used = 0;
            g_game.view_nation = g_game.player_nation;
            if (g_game.view_override >= 0)
                g_game.view_nation = g_game.view_override;
            indian_turns();
        }
        for (n = 0; g_game.game_in_progress && n < 4; n++) {
            if (g_game_loaded && g_game.player_nation > n)
                continue;
            g_game.turn_nation = n;
            if (nation_is_human(n) && (g_game.tutorial_flags & 0x8000)) {
                port_fill(0, g_screen_port);
                screen_update(0, 0, 0, 0, SCREEN_W, SCREEN_H);
                popup_say(0, get_true_adjective(n));
                popm(LIT("MULTINEXT"), DUDE_TRADE);
                g_game.view_nation = n;
                if (g_game.view_override >= 0)
                    g_game.view_nation = g_game.view_override;
                ck = find_close_colony(g_map_size.w >> 1, g_map_size.h >> 1, n, -1);
                if (ck >= 0) {
                    g_map_center_x = g_cursor_x = g_cur_colony_rec->x;
                    g_map_center_y = g_cursor_y = g_cur_colony_rec->y;
                }
                main_screen_redraw();
            }
            if (!g_game_loaded && g_nation_text[n].control != CONTROL_DEFEATED)
                new_turn_bookkeeping();
            if (g_nation_text[n].control == CONTROL_AI) {
                if (g_game.view_nation == n || g_game.reveal_all)
                    status_redraw(1, 1);
                if (!g_game_loaded && g_game.player_nation == n && (g_game.game_flags & GAMEFLAG_AUTOSAVE))
                    demo_turn_check();
                foreign_turn(n);
            } else if (nation_is_human(n)) {
                g_game.view_nation = n;
                if (g_game.view_override >= 0)
                    g_game.view_nation = g_game.view_override;
                status_redraw(1, 1);
                if (!g_game_loaded && (g_game.game_flags & GAMEFLAG_AUTOSAVE))
                    demo_turn_check();
                buy_mercs();
                human_turn();
                humans++;
            }
            g_game_loaded = 0;
            g_game.end_of_turn_pending = 0;
        }
        if (g_autoplay && !g_debug_mode) {
            if (mouse_read(&mx, &my))
                g_autoplay = 0;
        }
        if (humans == 0 && !g_autoplay && !g_debug_mode) {
            g_game.view_nation = g_game.player_nation;
            if (g_game.view_override >= 0)
                g_game.view_nation = g_game.view_override;
            human_turn();
        }
        if (g_game.game_in_progress) {
            g_game.turn_counter++;
            if (g_game.year < 1600)
                g_game.year++;
            else {
                if (g_game.year == 1600 && g_game.season == 0)
                    show_text_dialog(LIT("TIMECHANGE"));
                g_game.season++;
                if (g_game.season > 1) {
                    g_game.season = 0;
                    g_game.year++;
                }
            }
        }
        if (!g_debug_mode && !g_autoplay && g_game.game_in_progress) {
            end_of_game_check();
            if (g_independence_won) {
                demo_stop(10);
                g_game.game_in_progress = 0;
                play_closing();
            }
        }
        if (g_debug_mode) {
            if (g_game.turn_counter % 4 == 0) {
                if (g_game.turn_counter % 3 == 0) {
                    if (g_woodcut_tour < 25)
                        do {
                            wk = woodcut(++g_woodcut_tour);
                            if (wk == 0)
                                break;
                        } while (g_woodcut_tour < 25);
                } else if (g_game.turn_counter % 3 == 1) {
                    /* Microsoft C evaluated the arguments right to left: y is drawn before x */
                    int16_t ry = rand_range(2, g_map_size.h - 2);
                    int16_t rx = rand_range(2, g_map_size.w - 2);
                    ck = find_close_colony(rx, ry, g_game.player_nation, -1);
                    if (ck >= 0)
                        colony_show(ck);
                } else
                    europe_show(g_game.player_nation, -1);
            }
            if ((g_game.game_flags & GAMEFLAG_INDEPENDENCE) || g_game.year > 1725)
                g_debug_jump = 1;
            /* the debug demo ends after 0x3840 ticks; a test run plays on (the tests' original has the
             * time test patched out, get_ticks still called) */
            int32_t demo_t = get_ticks();
            if ((demo_t >= 14400L && !platform_virtual_clock()) || g_debug_jump) {
                demo_stop(5);
                g_game.game_in_progress = 0;
                play_opening();
            }
        }
    } while (g_game.game_in_progress);
}
