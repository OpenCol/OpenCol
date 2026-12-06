/* menucmd.h -- the map screen's menu bar: its submenus (MENU_*) and command ids (CMD_*).
 *
 * main_menu_items (main_menu.cpp) adds each submenu and item with an id, the item's text being the
 * next line of MENU.TXT's section; the main loop hands the chosen id to menu_command. The names are
 * those lines, paired in that order and checked against what menu_command calls. 2032-2036 are
 * opencol's. 255 and 256 are the ORDERS separators view mode hides with their items. 118 and 119
 * reach pedia_menu, but no item carries them: MENU.TXT's Miscellaneous and Complete are never added.
 */
#ifndef MENUCMD_H
#define MENUCMD_H

#define MENU_GAME    1
#define MENU_VIEW    2
#define MENU_ORDERS  3
#define MENU_REPORTS 4
#define MENU_TRADE   5
#define MENU_CHEAT   6 /* @CUP */
#define MENU_PEDIA   7

#define CMD_GAME_OPTIONS          1
#define CMD_COLONY_REPORT_OPTIONS 2
#define CMD_SOUND_OPTIONS         3
#define CMD_PICK_MUSIC            4
#define CMD_SAVE_GAME             26
#define CMD_LOAD_GAME             27
#define CMD_DECLARE_INDEPENDENCE  28
#define CMD_RETIRE                30
#define CMD_EXIT_TO_DOS           31
#define CMD_MOVE_PIECES           32
#define CMD_VIEW_PIECES           33
#define CMD_EUROPEAN_STATUS       34
#define CMD_FIND_COLONY           35
#define CMD_ZOOM_IN               36
#define CMD_ZOOM_OUT              37
#define CMD_ZOOM_120              38
#define CMD_ZOOM_60               39
#define CMD_ZOOM_30               40
#define CMD_ZOOM_15               41
#define CMD_HIDDEN_TERRAIN        42
#define CMD_CENTER_VIEW           43
#define CMD_TERRAIN_INFO          64
#define CMD_RELIGIOUS_REPORT      65
#define CMD_CONGRESS_REPORT       66
#define CMD_LABOR_REPORT          67
#define CMD_ECONOMIC_REPORT       68
#define CMD_COLONY_REPORT         69 /* "Colony Adviser": colony_military_report */
#define CMD_NAVAL_REPORT          70
#define CMD_FOREIGN_REPORT        71
#define CMD_INDIAN_REPORT         72
#define CMD_SCORE_REPORT          73
#define CMD_EDIT_ROUTE            80
#define CMD_CREATE_ROUTE          81
#define CMD_DELETE_ROUTE          82
#define CMD_CREATE_UNIT           98
#define CMD_DEBUG_FLAGS           99
#define CMD_REVEAL_MAP            101
#define CMD_SET_HUMAN             102
#define CMD_KILL_INDIANS          103
#define CMD_ADVANCE_REVOLUTION    104
#define CMD_SOUND_TEST            105
#define CMD_MEMORY_CHECK          106
#define CMD_SHOW_STRATEGY         107
#define CMD_SHOW_SITES            108
#define CMD_TEST_ROUTINE          111
#define CMD_PEDIA_CARGO           112
#define CMD_PEDIA_UNITS           113
#define CMD_PEDIA_TERRAIN         114
#define CMD_PEDIA_SKILLS          115
#define CMD_PEDIA_BUILDINGS       116
#define CMD_PEDIA_FATHERS         117
#define CMD_SEPARATOR_GOTO        255 /* before Go to Port */
#define CMD_SEPARATOR_NO_ORDERS   256 /* before No Orders */
#define CMD_ACTIVATE              768
#define CMD_WAIT                  769
#define CMD_FORTIFY               770 /* land units: hidden for a ship */
#define CMD_FORTIFY_SHIP          771 /* hidden for a land unit */
#define CMD_SENTRY                772
#define CMD_BUILD_COLONY          784
#define CMD_JOIN_COLONY           785
#define CMD_CLEAR_FOREST          786
#define CMD_PLOW                  787
#define CMD_ROAD                  788
#define CMD_LOAD_CARGO            789
#define CMD_UNLOAD_CARGO          790
#define CMD_PILLAGE               791 /* no arm in menu_command */
#define CMD_GO_TO_PORT            800
#define CMD_GO_TO_PLACE           801
#define CMD_TRADE_ROUTE           802
#define CMD_RETURN_TO_EUROPE      803
#define CMD_NO_ORDERS             816
#define CMD_OVERBOARD             817
#define CMD_DISBAND               818
#define CMD_SETTINGS              2032 /* opencol */
#define CMD_EXIT_TO_MAIN_MENU     2033 /* opencol */
#define CMD_RETURN_TO_EDITOR      2034 /* opencol */
#define CMD_VILLAGE_REPORT        2035 /* opencol: the Village Adviser (village_advisor.cpp) */
#define CMD_TURN_REPORT           2036 /* opencol: the Turn Report (turn_report.cpp) */
#define CMD_PLANT_FOREST          2037 /* opencol: Plant Forest (units/planting.cpp) */

#endif
