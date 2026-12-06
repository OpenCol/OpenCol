/* combat/combat_analysis.cpp -- the odds of a fight, as the game shows them.
 *
 * From decomp/src/ovl17_5e9b0. */
#include "port.h"
#include "combat/combat.h"
#include "colony/colony.h"
#include "data/data.h"
#include "gfx/gfx.h"
#include "map/map.h"
#include "natives/natives.h"
#include "ui/ui.h"
#include "units/units.h"
#include "view/view.h"

void combat_analysis(int16_t u0, int16_t u1, int16_t unused_a, int16_t unused_b, int16_t x, int16_t y,
                     int16_t nation0, int16_t nation1, int16_t colony, int16_t settlement, int16_t n0,
                     int16_t n1, int16_t n2)
{
    int16_t left;
    int16_t num;
    int16_t top;
    int16_t bonus;
    int16_t ship;
    int16_t wx9;
    int16_t row;
    int16_t sidexk;
    int16_t row0;
    DOS_LOCAL(char, line1, [0x50]);
    int16_t pass2;
    int16_t wy9;
    int16_t side4;
    DOS_LOCAL(int16_t, count, [2]);
    int16_t terr;
    int16_t ww;
    int16_t fb7;
    DOS_LOCAL(char, vall, [0x50]);
    int16_t unit;
    int16_t fa8;
    int16_t col1;
    int16_t wh;

    if (colony >= 0)
        set_colony(colony);
    if (settlement >= 0)
        set_village(settlement);
    left = 0;
    top = 0;
    count[0] = 0;
    count[1] = 0;
    for (pass2 = 0; pass2 < 2; pass2++) {
        sidexk = left;
        row = top;
        if (pass2 == 0) {
            count[0]++;
            count[1]++;
        } else {
            /* the original computes wh first and passes its new value (read from the shipped code) */
            wh = max(count[1], count[0]) * 20 + 6;
            wy9 = LAYOUT_CY(100) - (wh >> 1);
            ww = 214;
            wx9 = LAYOUT_CX(53);
            popup_frame(0, wx9, wy9, ww, wh);
            top = wy9 + 3;
            draw_centered(strings(g_misc_words[MISC_COMBAT_ANALYSIS]), sidexk = left = LAYOUT_CX(56), 208,
                          top + 6, g_colour_table[0]);
            row = top + 20;
        }
        row0 = row;
        for (side4 = 0; side4 <= 1; side4++) {
            row = row0;
            fa8 = g_combat_flags[side4];
            fb7 = g_combat_flags2[side4];
            sidexk = ((side4 == 0) ? 2 : 104) + left;
            unit = (side4 == 0) ? u0 : u1;
            col1 = sidexk;
            if (pass2 != 0)
                piece_draw(unit, 0, col1, row, 0, 100);
            col1 += 17;
            if ((fa8 & 0x200) != 0) {
                line1[0] = 0;
                say_string(line1, job_name(g_units[unit].spec));
                num = 1;
            } else {
                line1[0] = 0;
                say_string(line1, unit_type_of(unit).name);
                num = g_combat_str[side4];
            }
            vall[0] = 0;
            say_number(vall, num);
            EMIT()
            if ((fa8 & 0x400) != 0) {
                if (pass2 != 0)
                    draw_icon(38, (IconSheet__v2 *)(g_icons__far_void), &g_screen_port, col1, row + 2);
                col1 += 8;
                line1[0] = 0;
                say_string(line1, g_goods_name_word[GOODS_MUSKETS]);
                vall[0] = 0;
                plus_string(vall);
                say_number(vall, 1);
                EMIT()
            }
            if ((fa8 & 2) != 0 && (g_units[unit].type == UNIT_SOLDIERS || g_units[unit].type == UNIT_DRAGOONS)
                && g_units[unit].spec == JOB_SOLDIER) {
                line1[0] = 0;
                say_string(line1, g_misc_words[MISC_VETERAN]);
                vall[0] = 0;
                plus_string(vall);
                say_number(vall, 50);
                percent_string(vall);
                EMIT()
            }
            if ((fa8 & 4) != 0) {
                line1[0] = 0;
                say_string(line1, g_misc_words[MISC_CARGO]);
                colon_string(line1);
                space_string(line1);
                say_number(line1, g_units[unit].cargo_count);
                vall[0] = 0;
                minus_string(vall);
                say_number(vall, g_units[unit].cargo_count * 0x64 >> 3);
                percent_string(vall);
                EMIT()
            }
            if ((fa8 & 0x100) != 0) {
                line1[0] = 0;
                say_string(line1, g_misc_words[MISC_FATIGUE]);
                vall[0] = 0;
                minus_string(vall);
                say_number(vall, 33);
                percent_string(vall);
                EMIT()
            }
            if ((fb7 & 8) != 0) {
                line1[0] = 0;
                say_string(line1, g_misc_words[MISC_FATIGUE]);
                vall[0] = 0;
                minus_string(vall);
                say_number(vall, 66);
                percent_string(vall);
                EMIT()
            }
            if ((fa8 & 1) != 0) {
                line1[0] = 0;
                say_string(line1, g_misc_words[MISC_ATTACK_BONUS]);
                vall[0] = 0;
                plus_string(vall);
                say_number(vall, 50);
                percent_string(vall);
                EMIT()
            }
            if ((fa8 & 0x8000) != 0) {
                ship = 1;
                colony = find_colony(x, y);
                if (colony >= 0 && !(g_colonies[colony].status & 0x40))
                    ship = 0;
                if (pass2 != 0) {
                    if (ship != 0)
                        draw_icon(g_unit_types[UNIT_MAN_O_WAR].icon, (IconSheet__v2 *)(g_icons__far_void),
                                  &g_screen_port, col1, row);
                    else
                        draw_icon(g_unit_types[UNIT_ARTILLERY].icon, (IconSheet__v2 *)(g_icons__far_void),
                                  &g_screen_port, col1, row);
                }
                col1 += 16;
                line1[0] = 0;
                say_string(line1, g_misc_words[MISC_BOMBARD]);
                vall[0] = 0;
                plus_string(vall);
                say_number(vall, 50);
                percent_string(vall);
                EMIT()
            }
            if ((fb7 & 2) != 0) {
                colony = find_colony(x, y);
                set_colony(colony);
                line1[0] = 0;
                say_string(line1, g_misc_words[MISC_TORY_UNREST]);
                vall[0] = 0;
                plus_string(vall);
                say_number(vall, 100 - colony_rebel());
                percent_string(vall);
                EMIT()
            }
            if ((fb7 & 4) != 0) {
                line1[0] = 0;
                say_string(line1, g_misc_words[MISC_REBEL_UNREST]);
                vall[0] = 0;
                plus_string(vall);
                say_number(vall, colony_rebel());
                percent_string(vall);
                EMIT()
            }
            if ((fa8 & 0x80) != 0) {
                if (side4 == 0)
                    g_combat_flags[1] &= 0xff7f;
                terr = terrain_at(x, y);
                bonus = g_terrain_rows[terr].defence;
                if (bonus != 0) {
                    if (pass2 != 0)
                        port_blit_xy((x - g_view_x0 + g_map_scr_x) * g_tile_w,
                                     (y - g_view_y0 + g_map_scr_y) * g_tile_h, col1, g_europe_port,
                                     g_screen_port, row, g_tile_w, g_tile_h);
                    col1 += 17;
                    if (side4 == 0) {
                        line1[0] = 0;
                        say_string(line1, g_misc_words[MISC_AMBUSH]);
                    } else {
                        line1[0] = 0;
                        say_string(line1, g_misc_words[MISC_TERRAIN]);
                    }
                    vall[0] = 0;
                    plus_string(vall);
                    say_number(vall, bonus * 25);
                    percent_string(vall);
                    EMIT()
                }
            }
            if ((fa8 & 0x40) != 0) {
                if (pass2 != 0)
                    FortDraw(colony, col1, row, g_screen_port, 100, 0, 0);
                col1 += 20;
                if (has_building(BUILDING_STOCKADE) != 0) {
                    line1[0] = 0;
                    say_string(line1, g_buildings[best_building(0)].name);
                } else {
                    line1[0] = 0;
                    say_string(line1, g_misc_words[MISC_COLONY]);
                }
                vall[0] = 0;
                plus_string(vall);
                say_number(vall, (get_colony_defense() + 1) * 50);
                percent_string(vall);
                EMIT()
            }
            if ((fa8 & 8) != 0) {
                if (pass2 != 0)
                    TeepeeDraw(settlement, col1, row, g_screen_port, 100);
                col1 += 20;
                bonus = 1;
                if ((fa8 & 0x10) != 0)
                    bonus++;
                if ((fa8 & 0x20) != 0) {
                    bonus = bonus * 2;
                    line1[0] = 0;
                    say_string(line1, g_level[LEVEL_CAPITAL_WORDS].settlement);
                } else {
                    line1[0] = 0;
                    say_string(line1, g_level[g_cur_tribe_rec->level].settlement);
                }
                vall[0] = 0;
                plus_string(vall);
                say_number(vall, bonus * 50);
                percent_string(vall);
                EMIT()
            }
            if ((fa8 & 0x800) != 0) {
                line1[0] = 0;
                say_string(line1, g_misc_words[MISC_ARTILLERY_IN_OPEN]);
                vall[0] = 0;
                minus_string(vall);
                say_number(vall, 75);
                percent_string(vall);
                EMIT()
            }
            if ((fb7 & 1) != 0) {
                line1[0] = 0;
                say_string(line1, g_misc_words[MISC_ARTILLERY_VS_RAID]);
                vall[0] = 0;
                plus_string(vall);
                say_number(vall, 100);
                percent_string(vall);
                EMIT()
            }
            if ((fa8 & 0x2000) != 0) {
                line1[0] = 0;
                say_string(line1, g_misc_words[MISC_FORTIFIED]);
                vall[0] = 0;
                plus_string(vall);
                say_number(vall, 50);
                percent_string(vall);
                EMIT()
            }
            if ((fa8 & 0x1000) != 0) {
                line1[0] = 0;
                say_string(line1, g_misc_words[MISC_SPAIN_BONUS]);
                vall[0] = 0;
                plus_string(vall);
                say_number(vall, 50);
                percent_string(vall);
                EMIT()
            }
            if ((fa8 & 0x4000) != 0) {
                line1[0] = 0;
                say_string(line1, g_misc_words[MISC_DRAKE]);
                vall[0] = 0;
                plus_string(vall);
                say_number(vall, 50);
                percent_string(vall);
                EMIT()
            }
            if (g_game.game_flags & 0x2000) {
                if ((fa8 & 0x200) != 0) {
                    line1[0] = 0;
                    say_string(line1, job_name(g_units[unit].spec));
                } else {
                    line1[0] = 0;
                    say_string(line1, unit_type_of(unit).name);
                }
                if (side4 == 0) {
                    vall[0] = 0;
                    plus_string(vall);
                    say_number(vall, n0);
                } else {
                    vall[0] = 0;
                    plus_string(vall);
                    say_number(vall, n1);
                }
                EMIT()
                if (side4 == 0) {
                    vall[0] = 0;
                    plus_string(vall);
                    say_number(vall, n2);
                } else {
                    vall[0] = 0;
                    plus_string(vall);
                    say_number(vall, n0 + n1);
                }
                line1[0] = 0;
                EMIT()
            }
        }
    }
    screen_update(0, 0, 0, 0, SCREEN_W, SCREEN_H);
    wait_for_key();
    main_screen_redraw();
}
