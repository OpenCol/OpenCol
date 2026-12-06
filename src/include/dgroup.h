/* dgroup.h -- the data segment's globals: struct Dgroup, its layout in 1994.

 * g_dgroup is DS:0 of the original's memory (mem.h); Dgroup is what lies there, every global a
 * field at its 1994 offset, with the bytes nobody named as pads. g_NAME is the field: `g_units[u]`
 * is `g_dg->g_units[u]`. A field keeps the global's own name, so renaming a global is one
 * whole-word substitution over the tree (the field, its macro, its offset check, every use).
 *
 * Every field's offset is checked below (DG_AT); a field of the wrong size moves the ones after
 * it and the build stops there. An array whose length the original did not declare runs to the
 * next global ("its length: to the next global"): the code may index it that far, never further
 * without reading the next global, which the 1994 code sometimes did on purpose.
 *
 * A table the code indexes past the next name (g_misc_words, g_colour_table, g_goods_wanted)
 * has the length its indexes show, and the names inside it are its elements (macros).
 *
 * To name bytes of a pad: split the pad into pad, field, pad (the pads are named by their
 * offsets), add its DG_AT line and its macro. A second reading of a global as another type (a
 * view, NAME__type) is not a field: its macro reads the same offset as that type. (A view's macro
 * spells the offset: the field's name inside another macro would expand to its macro.)
 *
 * In a debugger: `p ((Dgroup *)g_dgroup)->g_units[3]`, `p *(Dgroup *)g_dgroup`. */
#ifndef PORT_DGROUP_H
#define PORT_DGROUP_H
#include <stddef.h>
#include <stdint.h>
#include <string.h>
#include "mem.h"
#include "records.h"

// clang-format off: one field per line, a table to read across
#pragma pack(push, 1)
struct Dgroup {
    uint8_t pad_0000[0x4a];                                  /* 0000 */
    uint8_t g_msg_active;                                    /* 004a */
    uint8_t g_msg_dragging;                                  /* 004b */
    uint8_t g_msg_kind;                                      /* 004c */
    uint8_t pad_004d[0x23];                                  /* 004d */
    int16_t g_draw_labels;                                   /* 0070 */
    uint8_t pad_0072[0x18];                                  /* 0072 */
    int16_t g_demo_stop;                                     /* 008a */
    int16_t g_demo_slide;                                    /* 008c */
    uint8_t pad_008e[0x2];                                   /* 008e */
    int32_t g_demo_time;                                     /* 0090 */
    int16_t g_pending_track;                                 /* 0094 */
    int16_t g_cur_track;                                     /* 0096 */
    int16_t g_next_mood;                                     /* 0098 */
    int16_t g_mood;                                          /* 009a */
    int16_t g_prev_group;                                    /* 009c */
    int16_t g_music_change;                                  /* 009e */
    int16_t g_sound_event_music;                             /* 00a0 */
    int16_t g_sound_music;                                   /* 00a2 */
    int16_t g_sound_effects;                                 /* 00a4 */
    uint8_t pad_00a6[0x2];                                   /* 00a6 */
    int8_t g_ortho_dx[6];                                    /* 00a8: its length: to the next global */
    int8_t g_ortho_dy[6];                                    /* 00ae: its length: to the next global */
    int8_t g_dir_dx[10];                                     /* 00b4: its length: to the next global */
    int8_t g_dir_dy[10];                                     /* 00be: its length: to the next global */
    int8_t g_ring_dx[22];                                    /* 00c8: its length: to the next global */
    int8_t g_ring_dy[38];                                    /* 00de: its length: to the next global */
    int16_t g_independence_won;                              /* 0104: set when the war is won (and by -W, which loads slot 10): score the game */
    uint8_t pad_0106[0x46];                                  /* 0106 */
    int16_t g_show_europe;                                   /* 014c */
    int16_t g_europe_arrival_unit;                           /* 014e */
    int16_t g_woodcut_tour;                                  /* 0150 */
    int16_t g_map_version;                                   /* 0152 */
    char g_map_ext[4];                                       /* 0154 */
    int16_t g_map_load_error;                                /* 0158 */
    int16_t g_map_oversize;                                  /* 015a: map_check: the map has more than 12000 cells */
    far_ptr<uint8_t> g_plane0;                               /* 015c */
    far_ptr<uint8_t> g_plane1;                               /* 0160 */
    far_ptr<uint8_t> g_plane2;                               /* 0164 */
    far_ptr<uint8_t> g_plane3;                               /* 0168 */
    far_ptr<void> g_terrain_tiles;                           /* 016c: tiles_load("terrain") */
    uint8_t pad_0170[0x4];                                   /* 0170 */
    far_ptr<IconSheet> g_map_icons;                          /* 0174 */
    far_ptr<char> g_map_icons2;                              /* 0178 */
    int16_t g_map_center_x;                                  /* 017c */
    int16_t g_map_center_y;                                  /* 017e */
    uint32_t g_map_bytes;                                    /* 0180 */
    int16_t g_zoom;                                          /* 0184 */
    int16_t g_map_scale;                                     /* 0186 */
    int16_t g_scroll_step;                                   /* 0188 */
    int16_t g_redraw_mode;                                   /* 018a */
    int16_t g_no_map_file;                                   /* 018c */
    int16_t g_map_frame;                                     /* 018e */
    int16_t g_scenery_seed;                                  /* 0190 */
    int16_t g_terrain_bonus[43];                             /* 0192: its length: to the next global */
    int16_t g_hint6_shown;                                   /* 01e8 */
    uint8_t pad_01ea[0x16];                                  /* 01ea */
    int16_t g_boarding_in_progress;                          /* 0200 */
    char g_treaty_on_error[16];                              /* 0202 */
    char g_treaty_off_error[17];                             /* 0212 */
    uint8_t pad_0223[0x1];                                   /* 0223 */
    uint8_t g_kind_count[6];                                 /* 0224: its length: to the next global */
    uint8_t g_kind_base[6];                                  /* 022a: its length: to the next global */
    int8_t g_label_w[6];                                     /* 0230: its length: to the next global */
    int8_t g_label_h[6];                                     /* 0236: its length: to the next global */
    int8_t g_kind_row_x[6];                                  /* 023c: its length: to the next global */
    int8_t g_kind_row_y[6];                                  /* 0242: its length: to the next global */
    int8_t g_slot_span[6];                                   /* 0248: its length: to the next global */
    int8_t g_kind_out_x[6];                                  /* 024e: its length: to the next global */
    int8_t g_kind_out_y[6];                                  /* 0254: its length: to the next global */
    int8_t g_kind_out_w[6];                                  /* 025a: its length: to the next global */
    int8_t g_site_ground[6];                                 /* 0260: its length: to the next global */
    Pos g_site_pos[15];                                      /* 0266: its length: to the next global */
    int8_t g_goods_input[20];                                /* 02a2: its length: to the next global */
    int8_t g_paired_job[20];                                 /* 02b6: its length: to the next global */
    int8_t g_job_of_building[42];                            /* 02ca */
    int8_t g_building_of_job[26];                            /* 02f4 */
    int8_t g_unit_type_class[28];                            /* 030e */
    uint8_t g_ring_tile_count[4];                            /* 032a: its length: to the next global */
    int16_t g_panel_mode;                                    /* 032e */
    int16_t g_cell_col;                                      /* 0330 */
    int16_t g_cell_row;                                      /* 0332 */
    int16_t g_panel_toggle;                                  /* 0334 */
    uint8_t g_show_icon_counts;                              /* 0336 */
    uint8_t g_colony_mode;                                   /* 0337 */
    uint8_t g_prev_colony_mode;                              /* 0338 */
    uint8_t g_hover_mode;                                    /* 0339 */
    uint8_t g_colony_market_goods;                           /* 033a */
    uint8_t pad_033b[0x1];                                   /* 033b */
    int16_t g_carrier_count;                                 /* 033c */
    int16_t g_selected_carrier;                              /* 033e */
    int16_t g_carrier_highlight;                             /* 0340 */
    int16_t g_pressed_button;                                /* 0342 */
    int16_t g_drag_active;                                   /* 0344 */
    int16_t g_open_flag;                                     /* 0346 */
    int16_t g_abandon_flag;                                  /* 0348 */
    int16_t g_new_building;                                  /* 034a */
    char g_grid_marks_done;                                  /* 034c */
    char g_trial_placement;                                  /* 034d */
    int16_t g_colony_c24;                                    /* 034e */
    uint8_t pad_0350[0xc];                                   /* 0350 */
    int16_t g_menu_active;                                   /* 035c */
    int16_t g_ai_managing_colony;                            /* 035e */
    DosPort g_minimap_port;                                  /* 0360 */
    uint8_t pad_0368[0x4];                                   /* 0368 */
    int16_t g_data_path_given;                               /* 036c: the -P switch: files are read from g_data_path */
    far_ptr<uint8_t> g_palette;                              /* 036e */
    int16_t g_water_cycling;                                 /* 0372: !(game_flags & GAMEFLAG_NO_WATER_CYCLING); popups pause it */
    int16_t g_cycle_wait;                                    /* 0374 */
    uint8_t pad_0376[0x256];                                 /* 0376 */
    char g_mouse_stack[536];                                 /* 05cc: the mouse handler's stack (mouse_stack_base) */
    int16_t g_mouse_right;                                   /* 07e4 */
    int16_t g_mouse_buttons;                                 /* 07e6 */
    int16_t g_mouse_x;                                       /* 07e8 */
    int16_t g_mouse_y;                                       /* 07ea */
    int16_t g_mouse_pressed;                                 /* 07ec */
    int16_t g_dragging;                                      /* 07ee */
    int16_t g_mouse_in_bar;                                  /* 07f0 */
    int16_t g_mouse_was_down;                                /* 07f2 */
    int16_t g_mouse_clicked;                                 /* 07f4 */
    int16_t g_mouse_held;                                    /* 07f6 */
    int16_t g_mouse_prev_x;                                  /* 07f8 */
    int16_t g_mouse_prev_y;                                  /* 07fa */
    int32_t g_input_tick;                                    /* 07fc */
    int16_t g_dac_calibrated;                                /* 0800 */
    uint16_t g_frame_ticks;                                  /* 0802 */
    int16_t g_dac_budget;                                    /* 0804 */
    int16_t g_dac_budget3;                                   /* 0806 */
    int16_t g_palette_busy;                                  /* 0808 */
    int16_t g_fast_dac;                                      /* 080a */
    uint8_t pad_080c[0xe];                                   /* 080c */
    int16_t g_save_version;                                  /* 081a */
    int16_t g_flag_081c;                                     /* 081c */
    int16_t g_cmdline_map;                                   /* 081e */
    uint8_t pad_0820[0x2];                                   /* 0820 */
    int16_t g_exit_value;                                    /* 0822: printed as "Exit value" when the game ends (801 from the main menu) */
    uint8_t pad_0824[0x2];                                   /* 0824 */
    int16_t g_autoplay;                                      /* 0826 */
    char g_debug_mode;                                       /* 0828 */
    char g_game_loaded;                                      /* 0829: a saved game was loaded: its first turn resumes at the player */
    char g_from_opening;                                     /* 082a: the -O switch: started by OPENING, the video mode is already set */
    char g_debug_jump;                                       /* 082b */
    near_ptr<DosPort> g_wood_tile;                           /* 082c: fill_rect_wood's tile (g_woodtile_port) */
    near_ptr<DosPort> g_parch_tile;                          /* 082e: fill_rect_parch's tile (g_parch_port) */
    uint8_t g_colour_table[10];                              /* 0830: its length: the code's indexes */
    far_ptr<void> g_cursor_sprite;                           /* 083a */
    far_ptr<IconSheet> g_icons;                              /* 083e */
    far_ptr<IconSheet> g_building_icons;                     /* 0842 */
    int16_t g_pedia_count;                                   /* 0846 */
    uint8_t g_nation_colour[4];                              /* 0848: its length: to the next global */
    uint8_t g_tribe_colour[8];                               /* 084c: its length: to the next global */
    uint8_t pad_0854[0x10];                                  /* 0854 */
    BuildNeed g_build_needs[6];                              /* 0864: its length: to the next global */
    char g_popup_game_txt[6];                                /* 087c: its length: to the next global */
    char g_names_txt[6];                                     /* 0882: its length: to the next global */
    char g_labels_txt[8];                                    /* 0888: its length: to the next global */
    int16_t g_colony_window_open;                            /* 0890 */
    int16_t g_europe_screen_open;                            /* 0892 */
    int16_t g_debug_flags;                                   /* 0894 */
    far_ptr<void> g_menu;                                    /* 0896 */
    uint8_t pad_089a[0x4];                                   /* 089a */
    far_ptr<DosFont> g_font;                                 /* 089e */
    uint8_t pad_08a2[0x2f0];                                 /* 08a2 */
    int16_t g_cheat_step;                                    /* 0b92 */
    char g_map_drag;                                         /* 0b94 */
    uint8_t pad_0b95[0x1];                                   /* 0b95 */
    int16_t g_alt_menu;                                      /* 0b96 */
    int16_t g_scout_visit;                                   /* 0b98 */
    uint8_t g_labelled_building;                             /* 0b9a */
    uint8_t g_label_shown;                                   /* 0b9b */
    uint8_t g_labelled_goods;                                /* 0b9c */
    uint8_t g_colony_market_locked;                          /* 0b9d */
    uint8_t g_labelled_cell;                                 /* 0b9e */
    uint8_t g_map_locked;                                    /* 0b9f */
    uint8_t pad_0ba0[0x18];                                  /* 0ba0 */
    int16_t g_pending_flag;                                  /* 0bb8 */
    uint8_t pad_0bba[0x14a];                                 /* 0bba */
    int16_t g_carrier_last;                                  /* 0d04 */
    uint8_t pad_0d06[0x294];                                 /* 0d06 */
    int16_t g_selection_kind;                                /* 0f9a */
    uint8_t pad_0f9c[0x2];                                   /* 0f9c */
    uint8_t g_market_goods;                                  /* 0f9e */
    uint8_t pad_0f9f[0x3];                                   /* 0f9f */
    int16_t g_ships_in_port;                                 /* 0fa2 */
    int16_t g_damaged_in_port;                               /* 0fa4 */
    uint8_t g_market_label;                                  /* 0fa6 */
    uint8_t g_market_locked;                                 /* 0fa7 */
    uint8_t pad_0fa8[0x20];                                  /* 0fa8 */
    int16_t g_big_y;                                         /* 0fc8 */
    uint8_t pad_0fca[0x7a];                                  /* 0fca */
    int16_t g_drag_from_ship;                                /* 1044 */
    uint8_t pad_1046[0x456];                                 /* 1046 */
    int16_t g_menu_bar_col;                                  /* 149c: Menu.bar_col */
    int16_t g_menu_bar_col2;                                 /* 149e: Menu.bar_col2 */
    int16_t g_menu_drop_col;                                 /* 14a0: Menu.drop_col */
    int16_t g_menu_drop_col2;                                /* 14a2: Menu.drop_col2 */
    int16_t g_menu_sel_col;                                  /* 14a4: Menu.sel_col */
    int16_t g_menu_sel_col2;                                 /* 14a6: Menu.sel_col2 */
    int16_t g_menu_title_col;                                /* 14a8: Menu.title_col */
    int16_t g_menu_title_col2;                               /* 14aa: Menu.title_col2 */
    int16_t g_menu_frame_col;                                /* 14ac: Menu.frame_col */
    int16_t g_menu_drop_color;                               /* 14ae: Menu.drop's style: color */
    int16_t g_menu_drop_hi;                                  /* 14b0: Menu.drop's style: hi */
    int16_t g_menu_drop_alt;                                 /* 14b2: Menu.drop's style: alt */
    int16_t g_menu_bar_color;                                /* 14b4: Menu.bar's style: color */
    int16_t g_menu_bar_hi;                                   /* 14b6: Menu.bar's style: hi */
    int16_t g_menu_bar_alt;                                  /* 14b8: Menu.bar's style: alt */
    near_ptr<DosPort> g_menu_tile;                           /* 14ba: the menus' background tile */
    uint8_t pad_14bc[0x278];                                 /* 14bc */
    int16_t g_colony_tally[4];                               /* 1734: its length: to the next global */
    int16_t g_land_claim;                                    /* 173c */
    int16_t g_sea_claim;                                     /* 173e */
    int16_t g_units_expelled;                                /* 1740 */
    uint8_t pad_1742[0xa6];                                  /* 1742 */
    char g_str_usa[796];                                     /* 17e8: its length: to the next global */
    int16_t g_defence_village;                               /* 1b04 */
    int16_t g_defence_colony;                                /* 1b06 */
    uint8_t pad_1b08[0x261];                                 /* 1b08 */
    char g_last_route;                                       /* 1d69 */
    uint8_t pad_1d6a[0x5c];                                  /* 1d6a */
    uint8_t g_rumours_seen;                                  /* 1dc6 */
    uint8_t g_treasures_found;                               /* 1dc7 */
    uint8_t pad_1dc8[0x2];                                   /* 1dc8 */
    DosPort g_debug_port;                                    /* 1dca */
    int16_t g_path_unit_type;                                /* 1dd2 */
    int16_t g_flat_step_cost;                                /* 1dd4 */
    int16_t g_moving_nation;                                 /* 1dd6 */
    uint8_t pad_1dd8[0x1a];                                  /* 1dd8 */
    int16_t g_path_shown;                                    /* 1df2 */
    int16_t g_far_shown;                                     /* 1df4 */
    uint8_t pad_1df6[0x88];                                  /* 1df6 */
    int16_t g_custom_choice[18];                             /* 1e7e: the custom rules screen: each row's choice, 0..2; its length: to the next global */
    int16_t g_unit_blinking;                                 /* 1ea2 */
    uint8_t g_icon_dx;                                       /* 1ea4 */
    uint8_t g_icon_dy;                                       /* 1ea5 */
    far_ptr<int16_t> g_pedia_list_word;                      /* 1ea6 */
    far_ptr<uint8_t> g_pedia_list_cat;                       /* 1eaa */
    far_ptr<uint8_t> g_pedia_list_idx;                       /* 1eae */
    uint8_t pad_1eb2[0x8a];                                  /* 1eb2 */
    int16_t g_popup_col0;                                    /* 1f3c: DosPopup.col0 */
    int16_t g_popup_col1;                                    /* 1f3e: DosPopup.col1 */
    int16_t g_popup_col2;                                    /* 1f40: DosPopup.col2 */
    int16_t g_popup_col3;                                    /* 1f42: DosPopup.col3 */
    int16_t g_popup_col4;                                    /* 1f44: DosPopup.col4 */
    int16_t g_popup_edge_tr;                                 /* 1f46: the popup frame's top and right inner edge */
    int16_t g_popup_edge_bl;                                 /* 1f48: the popup frame's bottom and left inner edge */
    int16_t g_popup_text_color;                              /* 1f4a: DosPopup.style: color */
    int16_t g_popup_text_hi;                                 /* 1f4c: DosPopup.style: hi_color */
    int16_t g_popup_text_alt;                                /* 1f4e: DosPopup.style: alt_color */
    int16_t g_popup_text_shadow;                             /* 1f50: the popup text's shadow colour (TextStyle.shadow) */
    int16_t g_popup_1f52;                                    /* 1f52 */
    int16_t g_check_mask;                                    /* 1f54 */
    int16_t g_popup_flags;                                   /* 1f56: DosPopup.flags of the next popup */
    int16_t g_popup_x;                                       /* 1f58: DosPopup.pos_x of the next popup */
    int16_t g_popup_y;                                       /* 1f5a: DosPopup.pos_y of the next popup */
    int16_t g_popup_tribe;                                   /* 1f5c */
    int16_t g_popup_dude;                                    /* 1f5e */
    int16_t g_popup_nation;                                  /* 1f60 */
    int16_t g_text_alt;                                      /* 1f62 */
    int16_t g_popup_palette;                                 /* 1f64: a popup sets the palette first (the game's colours) */
    int16_t g_popup_help;                                    /* 1f66: the next popup offers help: it shows "F1 for help", and F1 or a right click sets g_dialog_help_used */
    int16_t g_dialog_help_used;                              /* 1f68 */
    int16_t g_popup_defer_show;                              /* 1f6a: a popup with flags & 0x20 is not copied to the screen when shown (popup_show) */
    int16_t g_popup_tile;                                    /* 1f6c: popup_fill's tile: woodtile with the game colours, opentile with the plain ones */
    int16_t g_king_anim;                                     /* 1f6e: the popup shows the king, animated */
    int16_t g_dude_anim;                                     /* 1f70 */
    uint8_t pad_1f72[0x18];                                  /* 1f72 */
    int16_t g_popup_over_europe;                             /* 1f8a: the popup (flags & 0x10) is drawn over Europe: its background comes from g_europe_port */
    uint8_t pad_1f8c[0x12];                                  /* 1f8c */
    far_ptr<DosFont> g_popup_cur_font;                       /* 1f9e */
    int16_t g_popup_heap_size;                               /* 1fa2 */
    uint8_t pad_1fa4[0x64];                                  /* 1fa4 */
    int16_t g_dialog_edit;                                   /* 2008 */
    uint8_t pad_200a[0xa];                                   /* 200a */
    near_ptr<FILE> g_text_file;                              /* 2014 */
    uint8_t pad_2016[0x8];                                   /* 2016 */
    int16_t g_multi;                                         /* 201e */
    uint8_t pad_2020[0x146];                                 /* 2020 */
    char g_map_file[14];                                     /* 2166 */
    int16_t g_custom_map;                                    /* 2174 */
    uint8_t pad_2176[0x4];                                   /* 2176 */
    char g_save_magic[9];                                    /* 217a */
    uint8_t pad_2183[0x243];                                 /* 2183 */
    far_ptr<char> g_work_buf;                                /* 23c6 */
    int32_t g_pool_left;                                     /* 23ca */
    int16_t g_pool_count;                                    /* 23ce */
    uint8_t pad_23d0[0x20];                                  /* 23d0 */
    int16_t g_load_error;                                    /* 23f0 */
    far_ptr<char> g_palette_dest;                            /* 23f2 */
    far_ptr<char> g_load_dest;                               /* 23f6 */
    uint8_t pad_23fa[0x34];                                  /* 23fa */
    int32_t g_ff_opens;                                      /* 242e */
    uint8_t pad_2432[0x1a];                                  /* 2432 */
    char g_ff_name[14];                                      /* 244c: its length: to the next global */
    code_ptr<void(void)> g_io_hook_a;                        /* 245a */
    code_ptr<void(void)> g_io_hook;                          /* 245e */
    uint8_t pad_2462[0xc];                                   /* 2462 */
    code_ptr<void(void)> g_exit_hook_a;                      /* 246e */
    code_ptr<void(void)> g_exit_hook_b;                      /* 2472 */
    volatile int16_t g_err_level;                            /* 2476 */
    char g_dialog_key[306];                                  /* 2478: its length: to the next global */
    uint8_t pad_25aa[0x2];                                   /* 25aa */
    DosPort g_screen;                                        /* 25ac */
    uint8_t pad_25b4[0x3c];                                  /* 25b4 */
    char g_log_opened;                                       /* 25f0 */
    uint8_t pad_25f1[0x13];                                  /* 25f1 */
    int16_t g_sound_slot;                                    /* 2604 */
    int16_t g_switch_l;                                      /* 2606: the -L switch: sound drivers from the current directory, passed on to OPENING and CLOSING */
    char g_sound_letter;                                     /* 2608: replaces '#' in "#SOUND.COL": the driver from CONFIG.COL, 'N' for none (-C:) */
    uint8_t pad_2609[0x1];                                   /* 2609 */
    int16_t g_snd_260a;                                      /* 260a */
    int16_t g_sound_device;                                  /* 260c: CONFIG.COL's card type: the key of g_snd_recs */
    int16_t g_snd_260e;                                      /* 260e */
    int16_t g_snd_2610;                                      /* 2610 */
    int16_t g_snd_2612;                                      /* 2612 */
    int16_t g_snd_2614;                                      /* 2614 */
    int16_t g_snd_2616;                                      /* 2616 */
    char g_tmp_tag[10];                                      /* 2618 */
    int16_t g_keep_under;                                    /* 2622: swap_in_rect's keep: the saved-under copy is kept after restoring */
    int16_t g_2624;                                          /* 2624 */
    uint8_t pad_2626[0x6];                                   /* 2626 */
    int16_t g_hot_x;                                         /* 262c */
    int16_t g_hot_y;                                         /* 262e */
    char g_swap_wb[4];                                       /* 2630: its length: to the next global */
    char g_swap_name[8];                                     /* 2634: its length: to the next global */
    uint8_t g_swap_slot;                                     /* 263c */
    uint8_t pad_263d[0x1];                                   /* 263d */
    uint8_t g_swap_used[10];                                 /* 263e */
    char g_swap_rb[4];                                       /* 2648: its length: to the next global */
    uint8_t pad_264c[0x1];                                   /* 264c */
    char g_dos_low_set;                                      /* 264d */
    char g_heap_low_set;                                     /* 264e */
    char g_mem_trace;                                        /* 264f */
    int16_t g_io_module;                                     /* 2650 */
    int32_t g_mem_request;                                   /* 2652 */
    int32_t g_mem_avail;                                     /* 2656 */
    int32_t g_mem_heap;                                      /* 265a */
    int32_t g_dos_first;                                     /* 265e */
    int32_t g_dos_low;                                       /* 2662 */
    int32_t g_heap_first;                                    /* 2666 */
    int32_t g_heap_low;                                      /* 266a */
    code_ptr<void(void)> g_free_hook;                        /* 266e */
    int16_t g_in_callback;                                   /* 2672 */
    uint8_t pad_2674[0x6];                                   /* 2674 */
    far_ptr<int32_t> g_tick_ptr;                             /* 267a */
    uint8_t pad_267e[0xc];                                   /* 267e */
    far_ptr<DosFont> g_popup_font;                           /* 268a */
    uint8_t pad_268e[0x10];                                  /* 268e */
    Colours g_text_color;                                    /* 269e */
    uint8_t pad_26a2[0x24];                                  /* 26a2 */
    int16_t g_ff_level;                                      /* 26c6 */
    uint8_t pad_26c8[0x1];                                   /* 26c8 */
    char g_26c9;                                             /* 26c9 */
    int16_t g_ff_type;                                       /* 26ca */
    code_ptr<int16_t(FFIO rd, FFIO wr, void *work, int16_t *type, uint16_t *dsize)> g_ff_implode; /* 26cc */
    code_ptr<int16_t(FFIO rd, FFIO wr, void *work)> g_ff_explode; /* 26d0 */
    code_ptr<int16_t(FFIO rd, FFIO wr, void *work, int16_t *type, uint16_t *dsize)> g_ff_implode_b; /* 26d4 */
    code_ptr<int16_t(FFIO rd, FFIO wr, void *work)> g_ff_explode_b; /* 26d8 */
    code_ptr<int16_t(FFIO rd, void *dst, void *work)> g_ff_explode_to_mem; /* 26dc */
    code_ptr<int16_t(void *src, void *dst, void *work)> g_ff_explode_mem; /* 26e0 */
    int16_t g_xms_ok;                                        /* 26e4 */
    int16_t g_xms_off;                                       /* 26e6: xms_probe skips the driver when set: main sets it, so no XMS */
    code_ptr<void(void)> g_xms_entry;                        /* 26e8 */
    uint16_t g_umb_arena_seg;                                /* 26ec: the upper memory block's arena header, found at start (memory.cpp) */
    uint8_t pad_26ee[0x2];                                   /* 26ee */
    SndRec g_snd_recs[16];                                   /* 26f0 */
    uint8_t pad_2770[0x556];                                 /* 2770 */
    int16_t g_msg_w;                                         /* 2cc6 */
    int16_t g_msg_h;                                         /* 2cc8 */
    int16_t g_msg_x;                                         /* 2cca */
    int16_t g_msg_y;                                         /* 2ccc */
    int16_t g_multi_a[9];                                    /* 2cce */
    int16_t g_multi_count;                                   /* 2ce0 */
    int16_t g_multi_b[9];                                    /* 2ce2 */
    int16_t g_multi_pic[9];                                  /* 2cf4: its length: to the next global */
    uint8_t g_cycle_rgb[3];                                  /* 2d06 */
    uint8_t pad_2d09[0x1];                                   /* 2d09 */
    int32_t g_press_ticks;                                   /* 2d0a */
    int16_t g_layout_x;                                      /* 2d0e */
    int16_t g_layout_y;                                      /* 2d10 */
    int16_t g_ai_repeat_unit;                                /* 2d12 */
    int16_t g_ai_repeat_count;                               /* 2d14 */
    int16_t g_queue_tail;                                    /* 2d16 */
    int16_t g_queue_head;                                    /* 2d18 */
    int16_t g_near_last_x;                                   /* 2d1a */
    int16_t g_near_last_y;                                   /* 2d1c */
    int8_t g_x_hi;                                           /* 2d1e */
    int8_t g_y_hi;                                           /* 2d1f */
    int8_t g_x_lo;                                           /* 2d20 */
    int8_t g_y_lo;                                           /* 2d21 */
    int16_t g_land_count;                                    /* 2d22 */
    uint8_t g_corner[4];                                     /* 2d24: its length: to the next global */
    DosPort g_tmp_port;                                      /* 2d28 */
    uint8_t pad_2d30[0x10];                                  /* 2d30 */
    Arena g_text_pool;                                       /* 2d40 */
    int16_t g_text_count;                                    /* 2d52 */
    char g_msg_text[80];                                     /* 2d54: its length: to the next global */
    int32_t g_msg_due;                                       /* 2da4 */
    DosPort g_screen_port;                                   /* 2da8 */
    int16_t g_feature_words[5];                              /* 2db0: its length: to the next global */
    int16_t g_misc_words[221];                               /* 2dba: its length: the code's indexes */
    TerrainRec g_terrain_rows[29];                           /* 2f74: its length: to the next global */
    Unit g_units[301];                                       /* 3144: its length: to the next global */
    UnitType g_unit_types[24];                               /* 5230: its length: to the next global */
    GameState g_game;                                        /* 5380 */
    NationText g_nation_text[4];                             /* 540e: its length: to the next global */
    char g_order_letter[14];                                 /* 54de: its length: to the next global */
    Settlement g_settlements[84];                            /* 54ec: its length: to the next global */
    int16_t g_tile_w;                                        /* 5ad4 */
    Tribe g_tribes[8];                                       /* 5ad6: its length: to the next global */
    Colony g_colonies[48];                                   /* 5d46: its length: to the next global */
    int16_t g_tile_h;                                        /* 8326 */
    int16_t g_view_x0;                                       /* 8328 */
    int16_t g_map_scr_x;                                     /* 832a */
    int16_t g_map_scr_y;                                     /* 832c */
    int16_t g_view_y0;                                       /* 832e */
    DosPort g_slide_port;                                    /* 8330: 32x32: the map under a sliding piece */
    int32_t g_fast_ticks;                                    /* 8338: fast_ticks() */
    char g_text_buf[80];                                     /* 833c: its length: to the next global */
    int16_t g_nation_name_word[4];                           /* 838c: its length: to the next global */
    int16_t g_difficulty_words[5];                           /* 8394: its length: to the next global */
    DosPort g_europe_port;                                   /* 839e */
    int16_t g_random_seed;                                   /* 83a6 */
    int16_t g_music_seed;                                    /* 83a8: the music's random stream */
    int16_t g_video_mode;                                    /* 83aa */
    int16_t g_mouse_on;                                      /* 83ac: the mouse is on */
    uint8_t pad_83ae[0x10e];                                 /* 83ae */
    uint8_t g_goods_value[4][16];                            /* 84bc: its length: to the next global */
    near_ptr<Nation> g_cur_nation_rec;                       /* 84fc */
    char g_data_path[60];                                    /* 84fe: its length: to the next global */
    MapSize g_map_size;                                      /* 853a */
    int16_t g_cursor_y;                                      /* 853e */
    int16_t g_cursor_x;                                      /* 8540 */
    near_ptr<Colony> g_cur_colony_rec;                       /* 8542 */
    int16_t g_view_cols;                                     /* 8544 */
    int16_t g_view_rows;                                     /* 8546 */
    int16_t g_gen_w;                                         /* 8548 */
    int16_t g_gen_h;                                         /* 854a */
    int16_t g_gen_x;                                         /* 854c */
    int16_t g_gen_y;                                         /* 854e */
    int16_t g_view_pw;                                       /* 8550 */
    int16_t g_view_ph;                                       /* 8552 */
    char g_map_file_name[80];                                /* 8554: its length: to the next global */
    int32_t g_map_cells;                                     /* 85a4 */
    DosPort g_plane0_port;                                   /* 85a8 */
    DosPort g_plane1_port;                                   /* 85b0 */
    DosPort g_plane2_port;                                   /* 85b8 */
    DosPort g_plane3_port;                                   /* 85c0 */
    int16_t g_region_size[16];                               /* 85c8 */
    uint8_t g_coarse_grid_land[15][18];                      /* 85e8 */
    uint8_t g_coarse_grid_sea[15][18];                       /* 86f6 */
    int16_t g_view_x1;                                       /* 8804 */
    int16_t g_view_y1;                                       /* 8806 */
    Nation g_nations[4];                                     /* 8808: its length: to the next global */
    int16_t g_nearest_unit_dist;                             /* 8cf8 */
    int16_t g_foreign_owner;                                 /* 8cfa */
    uint8_t g_nation_unit_count[4];                          /* 8cfc: its length: to the next global */
    int16_t g_combat_flags[2];                               /* 8d00 */
    int16_t g_terrain_defence;                               /* 8d04 */
    int16_t g_combat_str[2];                                 /* 8d06 */
    int16_t g_nation_adjective[4];                           /* 8d0a: its length: to the next global */
    TribeName g_tribe[8];                                    /* 8d12: its length: to the next global */
    int16_t g_nation_name[4];                                /* 8d42: its length: to the next global */
    near_ptr<Settlement> g_cur_settlement_rec;               /* 8d4a */
    int16_t g_cur_settlement;                                /* 8d4c */
    near_ptr<Tribe> g_cur_tribe_rec;                         /* 8d4e */
    int16_t g_cur_tribe_nation;                              /* 8d50 */
    int16_t g_cur_tribe;                                     /* 8d52 */
    int16_t g_colony_drag_mode;                              /* 8d54 */
    int16_t g_drag_moved;                                    /* 8d56 */
    int16_t g_drag_armed;                                    /* 8d58 */
    int32_t g_colony_blink_time;                             /* 8d5a */
    int32_t g_colony_hint_time;                              /* 8d5e */
    uint8_t g_site_kind[16];                                 /* 8d62: its length: to the next global */
    int16_t g_tile_colonists;                                /* 8d72 */
    int16_t g_tile_units;                                    /* 8d74 */
    int16_t g_tile_noncarriers;                              /* 8d76 */
    int16_t g_tile_first_unit;                               /* 8d78 */
    int16_t g_tile_sel;                                      /* 8d7a */
    int16_t g_selected_colonist;                             /* 8d7c */
    int16_t g_row_colonist;                                  /* 8d7e */
    int32_t g_seed_base;                                     /* 8d80 */
    int8_t g_cell_claim[5][5];                               /* 8d84 */
    uint8_t pad_8d9d[0x1];                                   /* 8d9d */
    int8_t g_tile_tribe[5][5];                               /* 8d9e */
    uint8_t pad_8db7[0x1];                                   /* 8db7 */
    int16_t g_nearest_dist;                                  /* 8db8 */
    int16_t g_ocean_x;                                       /* 8dba */
    int16_t g_ocean_y;                                       /* 8dbc */
    int16_t g_best_job_amount;                               /* 8dbe */
    int16_t g_best_job_score;                                /* 8dc0 */
    int16_t g_wanted_specialty;                              /* 8dc2 */
    int16_t g_cargo_amount;                                  /* 8dc4 */
    int16_t g_cur_colony_idx;                                /* 8dc6 */
    uint16_t g_prod[20];                                     /* 8dc8: its length: to the next global */
    int8_t g_grid_marks[5][5];                               /* 8df0 */
    uint8_t pad_8e09[0x1];                                   /* 8e09 */
    int16_t g_consumption[20];                               /* 8e0a: its length: to the next global */
    int16_t g_deficit[20];                                   /* 8e32: its length: to the next global */
    int16_t g_shortfall[20];                                 /* 8e5a: its length: to the next global */
    int8_t g_site_building[16];                              /* 8e82: its length: to the next global */
    int8_t g_site_slot[16];                                  /* 8e92: its length: to the next global */
    SpecRec g_spec_recs[28];                                 /* 8ea2: its length: to the next global */
    BuildingRec g_buildings[42];                             /* 8f82: its length: to the next global */
    int16_t g_event_seed;                                    /* 917a */
    uint8_t g_rank[4];                                       /* 917c: its length: to the next global */
    uint8_t g_nation_land_strength[4];                       /* 9180: its length: to the next global */
    uint8_t g_tribe_strength[8];                             /* 9184: its length: to the next global */
    uint8_t g_nation_region[4][16];                          /* 918c: its length: to the next global */
    uint8_t g_tribe_region[8][16];                           /* 91cc: its length: to the next global */
    uint8_t g_unit_tally[4][0x13];                           /* 924c: its length: to the next global */
    uint8_t g_nation_colony_count[4];                        /* 9298: its length: to the next global */
    int16_t g_cursor_visible;                                /* 929c */
    ColorCycle g_color_cycle;                                /* 929e */
    int16_t g_cycle_delay;                                   /* 92c0 */
    int16_t g_cycle_colors;                                  /* 92c2 */
    int32_t g_cycle_due[8];                                  /* 92c4 */
    uint8_t pad_92e4[0x4];                                   /* 92e4 */
    int32_t g_timer_ticks;                                   /* 92e8: timer_ticks() */
    uint8_t pad_92ec[0x14];                                  /* 92ec */
    DosPort g_cursor_port;                                   /* 9300 */
    uint8_t pad_9308[0x2];                                   /* 9308 */
    int16_t g_key_handled;                                   /* 930a */
    int16_t g_resource_name[14];                             /* 930c: its length: to the next global */
    int16_t g_area_down;                                     /* 9328 */
    int16_t g_action_word[10];                               /* 932a: its length: to the next global */
    int16_t g_area_now;                                      /* 933e */
    int16_t g_value_word[4];                                 /* 9340: its length: to the next global */
    int16_t g_attitude_word[5];                              /* 9348: its length: to the next global */
    int16_t g_attitudinal_word[5];                           /* 9352: its length: to the next global */
    int16_t g_pedia_word[30];                                /* 935c: its length: to the next global */
    int16_t g_cmisc_word[3];                                 /* 9398: its length: to the next global */
    int16_t g_ctitle_word[10];                               /* 939e: its length: to the next global */
    int16_t g_colony_message_words[19];                      /* 93b2: its length: to the next global */
    int16_t g_eurolabel_word[3];                             /* 93d8: its length: to the next global */
    int16_t g_route_label[9];                                /* 93de: its length: to the next global */
    DosPort g_woodtile_port;                                 /* 93f0: WOODTILE's picture */
    DosPort g_parch_port;                                    /* 93f8: PARCH's picture */
    DosPort g_opentile_port;                                 /* 9400: OPENTILE's picture, in g_slide_port's bits */
    uint8_t g_nation_free_colonists[4];                      /* 9408: its length: to the next global */
    uint8_t g_pop_by_nation[4];                              /* 940c: its length: to the next global */
    uint8_t g_nation_population[4];                          /* 9410: its length: to the next global */
    uint8_t g_nation_cargo_capacity[4];                      /* 9414: its length: to the next global */
    uint8_t g_nation_ship_count[4];                          /* 9418: its length: to the next global */
    uint16_t g_military_power[4];                            /* 941c: its length: to the next global */
    uint8_t g_nation_armed_ships[4];                         /* 9424: its length: to the next global */
    uint8_t g_ai_military_target[4];                         /* 9428: its length: to the next global */
    uint8_t g_nation_strength[4];                            /* 942c: its length: to the next global */
    uint8_t g_specialty_tally[30];                           /* 9430: its length: to the next global */
    int16_t g_avg_colony_size[4];                            /* 944e: its length: to the next global */
    uint8_t g_nation_ships_in_transit[4];                    /* 9456: its length: to the next global */
    uint8_t g_europe_land_units[4];                          /* 945a: its length: to the next global */
    int16_t g_region_farmland[16];                           /* 945e */
    uint8_t g_region_settlements[16];                        /* 947e: its length: to the next global */
    MapView g_nation_views[4];                               /* 948e: each nation's view of the map, as saved (draw_map) */
    uint8_t g_region_unit_count[4][16];                      /* 94a6: its length: to the next global */
    uint8_t g_region_colony_count[4][16];                    /* 94e6: its length: to the next global */
    uint8_t g_region_population[4][16];                      /* 9526: its length: to the next global */
    int8_t g_leader_traits[4][3];                            /* 9566: its length: to the next global */
    uint8_t g_region_attack[4][16];                          /* 9572: its length: to the next global */
    uint8_t g_nation_region_strength[4][16];                 /* 95b2: its length: to the next global */
    uint8_t g_region_flags[16];                              /* 95f2: its length: to the next global */
    ClassRec g_class[8];                                     /* 9602: its length: to the next global */
    uint8_t g_tribe_pop[8];                                  /* 9622: its length: to the next global */
    uint8_t g_tribe_settlement_count[8];                     /* 962a: its length: to the next global */
    LevelRec g_level[5];                                     /* 9632: its length: to the next global */
    int16_t g_unclaimed_regions;                             /* 9650 */
    Father g_fathers[25];                                    /* 9652: its length: to the next global */
    int16_t g_founding_word[6];                              /* 96e8: its length: to the next global */
    int16_t g_info_label[4];                                 /* 96f4: its length: to the next global */
    DosGoods g_goods[16];                                    /* 96fc: its length: to the next global */
    Recruit g_recruit[6];                                    /* 978c: its length: to the next global */
    int16_t g_player_took_control;                           /* 97b0 */
    uint8_t g_resource_value[14];                            /* 97b2: its length: to the next global */
    int16_t g_goods_name_word[20];                           /* 97c0: its length: to the next global */
    int32_t g_now;                                           /* 97e8 */
    int32_t g_blink_due;                                     /* 97ec */
    int16_t g_nation_abbrev[4];                              /* 97f0: its length: to the next global */
    int16_t g_mission_word[4];                               /* 97f8: its length: to the next global */
    int16_t g_season_word[2];                                /* 9800: its length: to the next global */
    int16_t g_order_word[13];                                /* 9804: its length: to the next global */
    int16_t g_key;                                           /* 981e */
    char g_popup_input[80];                                  /* 9820: its length: to the next global */
    uint8_t g_region_state[4][16];                           /* 9870: its length: to the next global */
    Plan g_plans[4][64];                                     /* 98b0: its length: to the next global */
    int32_t g_text_args[6];                                  /* 9cb0: its length: to the next global */
    int16_t g_popup_number;                                  /* 9cc8 */
    int16_t g_mini_y;                                        /* 9cca */
    int16_t g_mini_x;                                        /* 9ccc */
    int16_t g_pending_col;                                   /* 9cce */
    int16_t g_pending_row;                                   /* 9cd0 */
    char g_name_slots[5][0x40];                              /* 9cd2: its length: to the next global */
    int16_t g_cur_nation;                                    /* 9e12 */
    far_ptr<RouteRec> g_cur_route_rec;                       /* 9e14 */
    far_ptr<Stop> g_cur_route_stop;                          /* 9e18 */
    int16_t g_europe_selected_ship;                          /* 9e1c */
    int16_t g_goods_drag_slot;                               /* 9e1e */
    int16_t g_europe_ship_highlight;                         /* 9e20 */
    int16_t g_goods_drag_from_market;                        /* 9e22 */
    int16_t g_selected_goods;                                /* 9e24 */
    int16_t g_goods_drag_amount;                             /* 9e26 */
    int16_t g_drag_target;                                   /* 9e28 */
    int16_t g_land_unit_count;                               /* 9e2a */
    int16_t g_land_unit_index;                               /* 9e2c */
    int16_t g_europe_pressed;                                /* 9e2e */
    int32_t g_blink_time;                                    /* 9e30 */
    int32_t g_click_time;                                    /* 9e34 */
    int16_t g_modal_active;                                  /* 9e38 */
    int16_t g_drag_mode;                                     /* 9e3a */
    int16_t g_hover_area;                                    /* 9e3c */
    int16_t g_drag_goods;                                    /* 9e3e */
    int16_t g_selection_active;                              /* 9e40 */
    int16_t g_drag_unit;                                     /* 9e42 */
    int16_t g_drag_from;                                     /* 9e44 */
    int16_t g_merc[4];                                       /* 9e46 */
    int16_t g_move_reason;                                   /* 9e4e */
    int16_t g_move_reason_unit;                              /* 9e50 */
    int16_t g_pop_blockaded;                                 /* 9e52 */
    int16_t g_pop_besieged;                                  /* 9e54 */
    int16_t g_end_turn_y;                                    /* 9e56: "End of Turn"'s line in the status panel */
    int16_t g_native_buy[16];                                /* 9e58: its length: to the next global */
    int16_t g_native_sell[16];                               /* 9e78: its length: to the next global */
    uint8_t g_region_pop[16];                                /* 9e98: its length: to the next global */
    int16_t g_adjacent_colony_nation;                        /* 9ea8 */
    Plan g_strategies[4][16];                                /* 9eaa: its length: to the next global */
    int8_t g_sketch[15][0x12];                               /* 9faa: its length: to the next global */
    int8_t g_colonies_with_room[4];                          /* a0b8: its length: to the next global */
    uint8_t g_goods_wanted_prev[16];                         /* a0bc: its length: to the next global */
    int8_t g_goods_wanted[16];                               /* a0cc: its length: the code's indexes */
    Pickup g_cargo_pickups[16];                              /* a0dc: its length: to the next global */
    uint8_t g_region_unit_tally[16];                         /* a13c: its length: to the next global */
    int16_t g_grid_y;                                        /* a14c */
    int16_t g_grid_x;                                        /* a14e */
    uint8_t g_rank_ids[4];                                   /* a150: its length: to the next global */
    int16_t g_cargo_captured;                                /* a154 */
    int16_t g_combat_flags2[2];                              /* a156 */
    uint8_t pad_a15a[0x2];                                   /* a15a */
    int16_t g_cur_route;                                     /* a15c */
    int16_t g_route_stop;                                    /* a15e */
    int16_t g_route_unit;                                    /* a160 */
    uint8_t g_grid_depth[15][18];                            /* a162 */
    uint8_t g_near_depth[16][16];                            /* a270 */
    int16_t g_path_result;                                   /* a370 */
    uint8_t g_queue_x[256];                                  /* a372: its length: to the next global */
    uint8_t g_queue_y[256];                                  /* a472: its length: to the next global */
    int16_t g_far_start_x;                                   /* a572 */
    int16_t g_far_start_y;                                   /* a574 */
    uint8_t g_terrain_colour[30];                            /* a576: its length: to the next global */
    far_ptr<uint8_t> g_cur_p1;                               /* a594 */
    far_ptr<uint8_t> g_cur_p0;                               /* a598 */
    far_ptr<uint8_t> g_cur_p3;                               /* a59c */
    int16_t g_cur_x;                                         /* a5a0 */
    int16_t g_cur_y;                                         /* a5a2 */
    int16_t g_cur_px;                                        /* a5a4 */
    int16_t g_cur_py;                                        /* a5a6 */
    int16_t g_parity;                                        /* a5a8 */
    int16_t g_pedia_list_n;                                  /* a5aa */
    int16_t g_pedia_top;                                     /* a5ac */
    int16_t g_king_frame;                                    /* a5ae: the king's frame */
    int32_t g_king_next_frame;                               /* a5b0: the tick of the king's next frame */
    near_ptr<char> g_dialog_default;                         /* a5b4 */
    int16_t g_dialog_length;                                 /* a5b6 */
    char g_field[80];                                        /* a5b8: its length: to the next global */
    near_ptr<char> g_text_cursor;                            /* a608 */
    int16_t g_menu_sel;                                      /* a60a */
    uint8_t g_slot_ok[10];                                   /* a60c: its length: to the next global */
    far_ptr<char> g_pool_ptr;                                /* a616 */
    int32_t g_load_size;                                     /* a61a */
    int32_t g_load_room;                                     /* a61e */
    far_ptr<void> g_ff_work;                                 /* a622 */
    uint16_t g_ff_work_size;                                 /* a626 */
    int32_t g_ff_out;                                        /* a628 */
    int32_t g_ff_out_left;                                   /* a62c */
    int32_t g_ff_in_left;                                    /* a630 */
    int32_t g_ff_in;                                         /* a634 */
    near_ptr<FILE> g_ff_dst_fp;                              /* a638 */
    code_ptr<uint16_t(void *buf, uint16_t *n)> g_ff_writer;  /* a63a */
    far_ptr<char> g_ff_dst;                                  /* a63e */
    near_ptr<FILE> g_ff_src_fp;                              /* a642 */
    code_ptr<uint16_t(void *buf, uint16_t *n)> g_ff_reader;  /* a644 */
    far_ptr<char> g_ff_src;                                  /* a648 */
    int32_t g_dos_low_saved;                                 /* a64c */
    int32_t g_heap_low_saved;                                /* a650 */
    uint8_t pad_a654[0x14];                                  /* a654 */
    uint16_t g_xms_version;                                  /* a668 */
    uint8_t pad_a66a[0x220];                                 /* a66a */
    int8_t g_button_group;                                   /* a88a */
    uint8_t g_cargo_drag_flag;                               /* a88b */
    uint8_t g_drag_source;                                   /* a88c */
    uint8_t g_colony_drag_goods;                             /* a88d */
    uint8_t g_drag_amount;                                   /* a88e */
    uint8_t g_drag_slot;                                     /* a88f */
    int8_t g_portrait_gap;                                   /* a890 */
    uint8_t g_center_food;                                   /* a891 */
    uint8_t g_bells_extra;                                   /* a892 */
    int8_t g_center_kind;                                    /* a893 */
    int8_t g_center_amount;                                  /* a894 */
    uint8_t g_fish_food;                                     /* a895 */
    uint8_t g_depletion_rolls;                               /* a896 */
    char g_cur_colony_is_players;                            /* a897 */
    char g_msg_seen;                                         /* a898 */
    uint8_t pad_a899[0x1];                                   /* a899 */
    uint8_t g_colonies_besieged;                             /* a89a */
    uint8_t g_colonies_blockaded;                            /* a89b */
    uint8_t g_garrisoned_regions;                            /* a89c */
    char g_route_editing;                                    /* a89d */
    uint8_t g_vis_mask;                                      /* a89e */
    uint8_t g_sq_feat;                                       /* a89f */
    uint8_t g_sq_site;                                       /* a8a0 */
    uint8_t g_sq_terr;                                       /* a8a1 */
    uint8_t g_sq_class;                                      /* a8a2 */
    uint8_t g_coast_count;                                   /* a8a3 */
    uint8_t g_range_lo;                                      /* a8a4 */
    uint8_t g_range_hi;                                      /* a8a5 */
    uint8_t g_coast_mask;                                    /* a8a6 */
    uint8_t pad_a8a7[0x9];                                   /* a8a7: the end of the BSS */
};
#pragma pack(pop)
static_assert(sizeof(Dgroup) == 0xa8b0, "the data segment, to the end of the BSS");

#define DG_AT(field, off) static_assert(offsetof(Dgroup, field) == off, #field " is at " #off)
DG_AT(g_msg_active, 0x004a);
DG_AT(g_msg_dragging, 0x004b);
DG_AT(g_msg_kind, 0x004c);
DG_AT(g_draw_labels, 0x0070);
DG_AT(g_demo_stop, 0x008a);
DG_AT(g_demo_slide, 0x008c);
DG_AT(g_demo_time, 0x0090);
DG_AT(g_pending_track, 0x0094);
DG_AT(g_cur_track, 0x0096);
DG_AT(g_next_mood, 0x0098);
DG_AT(g_mood, 0x009a);
DG_AT(g_prev_group, 0x009c);
DG_AT(g_music_change, 0x009e);
DG_AT(g_sound_event_music, 0x00a0);
DG_AT(g_sound_music, 0x00a2);
DG_AT(g_sound_effects, 0x00a4);
DG_AT(g_ortho_dx, 0x00a8);
DG_AT(g_ortho_dy, 0x00ae);
DG_AT(g_dir_dx, 0x00b4);
DG_AT(g_dir_dy, 0x00be);
DG_AT(g_ring_dx, 0x00c8);
DG_AT(g_ring_dy, 0x00de);
DG_AT(g_independence_won, 0x0104);
DG_AT(g_show_europe, 0x014c);
DG_AT(g_europe_arrival_unit, 0x014e);
DG_AT(g_woodcut_tour, 0x0150);
DG_AT(g_map_version, 0x0152);
DG_AT(g_map_ext, 0x0154);
DG_AT(g_map_load_error, 0x0158);
DG_AT(g_map_oversize, 0x015a);
DG_AT(g_plane0, 0x015c);
DG_AT(g_plane1, 0x0160);
DG_AT(g_plane2, 0x0164);
DG_AT(g_plane3, 0x0168);
DG_AT(g_terrain_tiles, 0x016c);
DG_AT(g_map_icons, 0x0174);
DG_AT(g_map_icons2, 0x0178);
DG_AT(g_map_center_x, 0x017c);
DG_AT(g_map_center_y, 0x017e);
DG_AT(g_map_bytes, 0x0180);
DG_AT(g_zoom, 0x0184);
DG_AT(g_map_scale, 0x0186);
DG_AT(g_scroll_step, 0x0188);
DG_AT(g_redraw_mode, 0x018a);
DG_AT(g_no_map_file, 0x018c);
DG_AT(g_map_frame, 0x018e);
DG_AT(g_scenery_seed, 0x0190);
DG_AT(g_terrain_bonus, 0x0192);
DG_AT(g_hint6_shown, 0x01e8);
DG_AT(g_boarding_in_progress, 0x0200);
DG_AT(g_treaty_on_error, 0x0202);
DG_AT(g_treaty_off_error, 0x0212);
DG_AT(g_kind_count, 0x0224);
DG_AT(g_kind_base, 0x022a);
DG_AT(g_label_w, 0x0230);
DG_AT(g_label_h, 0x0236);
DG_AT(g_kind_row_x, 0x023c);
DG_AT(g_kind_row_y, 0x0242);
DG_AT(g_slot_span, 0x0248);
DG_AT(g_kind_out_x, 0x024e);
DG_AT(g_kind_out_y, 0x0254);
DG_AT(g_kind_out_w, 0x025a);
DG_AT(g_site_ground, 0x0260);
DG_AT(g_site_pos, 0x0266);
DG_AT(g_goods_input, 0x02a2);
DG_AT(g_paired_job, 0x02b6);
DG_AT(g_job_of_building, 0x02ca);
DG_AT(g_building_of_job, 0x02f4);
DG_AT(g_unit_type_class, 0x030e);
DG_AT(g_ring_tile_count, 0x032a);
DG_AT(g_panel_mode, 0x032e);
DG_AT(g_cell_col, 0x0330);
DG_AT(g_cell_row, 0x0332);
DG_AT(g_panel_toggle, 0x0334);
DG_AT(g_show_icon_counts, 0x0336);
DG_AT(g_colony_mode, 0x0337);
DG_AT(g_prev_colony_mode, 0x0338);
DG_AT(g_hover_mode, 0x0339);
DG_AT(g_colony_market_goods, 0x033a);
DG_AT(g_carrier_count, 0x033c);
DG_AT(g_selected_carrier, 0x033e);
DG_AT(g_carrier_highlight, 0x0340);
DG_AT(g_pressed_button, 0x0342);
DG_AT(g_drag_active, 0x0344);
DG_AT(g_open_flag, 0x0346);
DG_AT(g_abandon_flag, 0x0348);
DG_AT(g_new_building, 0x034a);
DG_AT(g_grid_marks_done, 0x034c);
DG_AT(g_trial_placement, 0x034d);
DG_AT(g_colony_c24, 0x034e);
DG_AT(g_menu_active, 0x035c);
DG_AT(g_ai_managing_colony, 0x035e);
DG_AT(g_minimap_port, 0x0360);
DG_AT(g_data_path_given, 0x036c);
DG_AT(g_palette, 0x036e);
DG_AT(g_water_cycling, 0x0372);
DG_AT(g_cycle_wait, 0x0374);
DG_AT(g_mouse_stack, 0x05cc);
DG_AT(g_mouse_right, 0x07e4);
DG_AT(g_mouse_buttons, 0x07e6);
DG_AT(g_mouse_x, 0x07e8);
DG_AT(g_mouse_y, 0x07ea);
DG_AT(g_mouse_pressed, 0x07ec);
DG_AT(g_dragging, 0x07ee);
DG_AT(g_mouse_in_bar, 0x07f0);
DG_AT(g_mouse_was_down, 0x07f2);
DG_AT(g_mouse_clicked, 0x07f4);
DG_AT(g_mouse_held, 0x07f6);
DG_AT(g_mouse_prev_x, 0x07f8);
DG_AT(g_mouse_prev_y, 0x07fa);
DG_AT(g_input_tick, 0x07fc);
DG_AT(g_dac_calibrated, 0x0800);
DG_AT(g_frame_ticks, 0x0802);
DG_AT(g_dac_budget, 0x0804);
DG_AT(g_dac_budget3, 0x0806);
DG_AT(g_palette_busy, 0x0808);
DG_AT(g_fast_dac, 0x080a);
DG_AT(g_save_version, 0x081a);
DG_AT(g_flag_081c, 0x081c);
DG_AT(g_cmdline_map, 0x081e);
DG_AT(g_exit_value, 0x0822);
DG_AT(g_autoplay, 0x0826);
DG_AT(g_debug_mode, 0x0828);
DG_AT(g_game_loaded, 0x0829);
DG_AT(g_from_opening, 0x082a);
DG_AT(g_debug_jump, 0x082b);
DG_AT(g_wood_tile, 0x082c);
DG_AT(g_parch_tile, 0x082e);
DG_AT(g_colour_table, 0x0830);
DG_AT(g_cursor_sprite, 0x083a);
DG_AT(g_icons, 0x083e);
DG_AT(g_building_icons, 0x0842);
DG_AT(g_pedia_count, 0x0846);
DG_AT(g_nation_colour, 0x0848);
DG_AT(g_tribe_colour, 0x084c);
DG_AT(g_build_needs, 0x0864);
DG_AT(g_popup_game_txt, 0x087c);
DG_AT(g_names_txt, 0x0882);
DG_AT(g_labels_txt, 0x0888);
DG_AT(g_colony_window_open, 0x0890);
DG_AT(g_europe_screen_open, 0x0892);
DG_AT(g_debug_flags, 0x0894);
DG_AT(g_menu, 0x0896);
DG_AT(g_font, 0x089e);
DG_AT(g_cheat_step, 0x0b92);
DG_AT(g_map_drag, 0x0b94);
DG_AT(g_alt_menu, 0x0b96);
DG_AT(g_scout_visit, 0x0b98);
DG_AT(g_labelled_building, 0x0b9a);
DG_AT(g_label_shown, 0x0b9b);
DG_AT(g_labelled_goods, 0x0b9c);
DG_AT(g_colony_market_locked, 0x0b9d);
DG_AT(g_labelled_cell, 0x0b9e);
DG_AT(g_map_locked, 0x0b9f);
DG_AT(g_pending_flag, 0x0bb8);
DG_AT(g_carrier_last, 0x0d04);
DG_AT(g_selection_kind, 0x0f9a);
DG_AT(g_market_goods, 0x0f9e);
DG_AT(g_ships_in_port, 0x0fa2);
DG_AT(g_damaged_in_port, 0x0fa4);
DG_AT(g_market_label, 0x0fa6);
DG_AT(g_market_locked, 0x0fa7);
DG_AT(g_big_y, 0x0fc8);
DG_AT(g_drag_from_ship, 0x1044);
DG_AT(g_menu_bar_col, 0x149c);
DG_AT(g_menu_bar_col2, 0x149e);
DG_AT(g_menu_drop_col, 0x14a0);
DG_AT(g_menu_drop_col2, 0x14a2);
DG_AT(g_menu_sel_col, 0x14a4);
DG_AT(g_menu_sel_col2, 0x14a6);
DG_AT(g_menu_title_col, 0x14a8);
DG_AT(g_menu_title_col2, 0x14aa);
DG_AT(g_menu_frame_col, 0x14ac);
DG_AT(g_menu_drop_color, 0x14ae);
DG_AT(g_menu_drop_hi, 0x14b0);
DG_AT(g_menu_drop_alt, 0x14b2);
DG_AT(g_menu_bar_color, 0x14b4);
DG_AT(g_menu_bar_hi, 0x14b6);
DG_AT(g_menu_bar_alt, 0x14b8);
DG_AT(g_menu_tile, 0x14ba);
DG_AT(g_colony_tally, 0x1734);
DG_AT(g_land_claim, 0x173c);
DG_AT(g_sea_claim, 0x173e);
DG_AT(g_units_expelled, 0x1740);
DG_AT(g_str_usa, 0x17e8);
DG_AT(g_defence_village, 0x1b04);
DG_AT(g_defence_colony, 0x1b06);
DG_AT(g_last_route, 0x1d69);
DG_AT(g_rumours_seen, 0x1dc6);
DG_AT(g_treasures_found, 0x1dc7);
DG_AT(g_debug_port, 0x1dca);
DG_AT(g_path_unit_type, 0x1dd2);
DG_AT(g_flat_step_cost, 0x1dd4);
DG_AT(g_moving_nation, 0x1dd6);
DG_AT(g_path_shown, 0x1df2);
DG_AT(g_far_shown, 0x1df4);
DG_AT(g_custom_choice, 0x1e7e);
DG_AT(g_unit_blinking, 0x1ea2);
DG_AT(g_icon_dx, 0x1ea4);
DG_AT(g_icon_dy, 0x1ea5);
DG_AT(g_pedia_list_word, 0x1ea6);
DG_AT(g_pedia_list_cat, 0x1eaa);
DG_AT(g_pedia_list_idx, 0x1eae);
DG_AT(g_popup_col0, 0x1f3c);
DG_AT(g_popup_col1, 0x1f3e);
DG_AT(g_popup_col2, 0x1f40);
DG_AT(g_popup_col3, 0x1f42);
DG_AT(g_popup_col4, 0x1f44);
DG_AT(g_popup_edge_tr, 0x1f46);
DG_AT(g_popup_edge_bl, 0x1f48);
DG_AT(g_popup_text_color, 0x1f4a);
DG_AT(g_popup_text_hi, 0x1f4c);
DG_AT(g_popup_text_alt, 0x1f4e);
DG_AT(g_popup_text_shadow, 0x1f50);
DG_AT(g_popup_1f52, 0x1f52);
DG_AT(g_check_mask, 0x1f54);
DG_AT(g_popup_flags, 0x1f56);
DG_AT(g_popup_x, 0x1f58);
DG_AT(g_popup_y, 0x1f5a);
DG_AT(g_popup_tribe, 0x1f5c);
DG_AT(g_popup_dude, 0x1f5e);
DG_AT(g_popup_nation, 0x1f60);
DG_AT(g_text_alt, 0x1f62);
DG_AT(g_popup_palette, 0x1f64);
DG_AT(g_popup_help, 0x1f66);
DG_AT(g_dialog_help_used, 0x1f68);
DG_AT(g_popup_defer_show, 0x1f6a);
DG_AT(g_popup_tile, 0x1f6c);
DG_AT(g_king_anim, 0x1f6e);
DG_AT(g_dude_anim, 0x1f70);
DG_AT(g_popup_over_europe, 0x1f8a);
DG_AT(g_popup_cur_font, 0x1f9e);
DG_AT(g_popup_heap_size, 0x1fa2);
DG_AT(g_dialog_edit, 0x2008);
DG_AT(g_text_file, 0x2014);
DG_AT(g_multi, 0x201e);
DG_AT(g_map_file, 0x2166);
DG_AT(g_custom_map, 0x2174);
DG_AT(g_save_magic, 0x217a);
DG_AT(g_work_buf, 0x23c6);
DG_AT(g_pool_left, 0x23ca);
DG_AT(g_pool_count, 0x23ce);
DG_AT(g_load_error, 0x23f0);
DG_AT(g_palette_dest, 0x23f2);
DG_AT(g_load_dest, 0x23f6);
DG_AT(g_ff_opens, 0x242e);
DG_AT(g_ff_name, 0x244c);
DG_AT(g_io_hook_a, 0x245a);
DG_AT(g_io_hook, 0x245e);
DG_AT(g_exit_hook_a, 0x246e);
DG_AT(g_exit_hook_b, 0x2472);
DG_AT(g_err_level, 0x2476);
DG_AT(g_dialog_key, 0x2478);
DG_AT(g_screen, 0x25ac);
DG_AT(g_log_opened, 0x25f0);
DG_AT(g_sound_slot, 0x2604);
DG_AT(g_switch_l, 0x2606);
DG_AT(g_sound_letter, 0x2608);
DG_AT(g_snd_260a, 0x260a);
DG_AT(g_sound_device, 0x260c);
DG_AT(g_snd_260e, 0x260e);
DG_AT(g_snd_2610, 0x2610);
DG_AT(g_snd_2612, 0x2612);
DG_AT(g_snd_2614, 0x2614);
DG_AT(g_snd_2616, 0x2616);
DG_AT(g_tmp_tag, 0x2618);
DG_AT(g_keep_under, 0x2622);
DG_AT(g_2624, 0x2624);
DG_AT(g_hot_x, 0x262c);
DG_AT(g_hot_y, 0x262e);
DG_AT(g_swap_wb, 0x2630);
DG_AT(g_swap_name, 0x2634);
DG_AT(g_swap_slot, 0x263c);
DG_AT(g_swap_used, 0x263e);
DG_AT(g_swap_rb, 0x2648);
DG_AT(g_dos_low_set, 0x264d);
DG_AT(g_heap_low_set, 0x264e);
DG_AT(g_mem_trace, 0x264f);
DG_AT(g_io_module, 0x2650);
DG_AT(g_mem_request, 0x2652);
DG_AT(g_mem_avail, 0x2656);
DG_AT(g_mem_heap, 0x265a);
DG_AT(g_dos_first, 0x265e);
DG_AT(g_dos_low, 0x2662);
DG_AT(g_heap_first, 0x2666);
DG_AT(g_heap_low, 0x266a);
DG_AT(g_free_hook, 0x266e);
DG_AT(g_in_callback, 0x2672);
DG_AT(g_tick_ptr, 0x267a);
DG_AT(g_popup_font, 0x268a);
DG_AT(g_text_color, 0x269e);
DG_AT(g_ff_level, 0x26c6);
DG_AT(g_26c9, 0x26c9);
DG_AT(g_ff_type, 0x26ca);
DG_AT(g_ff_implode, 0x26cc);
DG_AT(g_ff_explode, 0x26d0);
DG_AT(g_ff_implode_b, 0x26d4);
DG_AT(g_ff_explode_b, 0x26d8);
DG_AT(g_ff_explode_to_mem, 0x26dc);
DG_AT(g_ff_explode_mem, 0x26e0);
DG_AT(g_xms_ok, 0x26e4);
DG_AT(g_xms_off, 0x26e6);
DG_AT(g_xms_entry, 0x26e8);
DG_AT(g_umb_arena_seg, 0x26ec);
DG_AT(g_snd_recs, 0x26f0);
DG_AT(g_msg_w, 0x2cc6);
DG_AT(g_msg_h, 0x2cc8);
DG_AT(g_msg_x, 0x2cca);
DG_AT(g_msg_y, 0x2ccc);
DG_AT(g_multi_a, 0x2cce);
DG_AT(g_multi_count, 0x2ce0);
DG_AT(g_multi_b, 0x2ce2);
DG_AT(g_multi_pic, 0x2cf4);
DG_AT(g_cycle_rgb, 0x2d06);
DG_AT(g_press_ticks, 0x2d0a);
DG_AT(g_layout_x, 0x2d0e);
DG_AT(g_layout_y, 0x2d10);
DG_AT(g_ai_repeat_unit, 0x2d12);
DG_AT(g_ai_repeat_count, 0x2d14);
DG_AT(g_queue_tail, 0x2d16);
DG_AT(g_queue_head, 0x2d18);
DG_AT(g_near_last_x, 0x2d1a);
DG_AT(g_near_last_y, 0x2d1c);
DG_AT(g_x_hi, 0x2d1e);
DG_AT(g_y_hi, 0x2d1f);
DG_AT(g_x_lo, 0x2d20);
DG_AT(g_y_lo, 0x2d21);
DG_AT(g_land_count, 0x2d22);
DG_AT(g_corner, 0x2d24);
DG_AT(g_tmp_port, 0x2d28);
DG_AT(g_text_pool, 0x2d40);
DG_AT(g_text_count, 0x2d52);
DG_AT(g_msg_text, 0x2d54);
DG_AT(g_msg_due, 0x2da4);
DG_AT(g_screen_port, 0x2da8);
DG_AT(g_feature_words, 0x2db0);
DG_AT(g_misc_words, 0x2dba);
DG_AT(g_terrain_rows, 0x2f74);
DG_AT(g_units, 0x3144);
DG_AT(g_unit_types, 0x5230);
DG_AT(g_game, 0x5380);
DG_AT(g_nation_text, 0x540e);
DG_AT(g_order_letter, 0x54de);
DG_AT(g_settlements, 0x54ec);
DG_AT(g_tile_w, 0x5ad4);
DG_AT(g_tribes, 0x5ad6);
DG_AT(g_colonies, 0x5d46);
DG_AT(g_tile_h, 0x8326);
DG_AT(g_view_x0, 0x8328);
DG_AT(g_map_scr_x, 0x832a);
DG_AT(g_map_scr_y, 0x832c);
DG_AT(g_view_y0, 0x832e);
DG_AT(g_slide_port, 0x8330);
DG_AT(g_fast_ticks, 0x8338);
DG_AT(g_text_buf, 0x833c);
DG_AT(g_nation_name_word, 0x838c);
DG_AT(g_difficulty_words, 0x8394);
DG_AT(g_europe_port, 0x839e);
DG_AT(g_random_seed, 0x83a6);
DG_AT(g_music_seed, 0x83a8);
DG_AT(g_video_mode, 0x83aa);
DG_AT(g_mouse_on, 0x83ac);
DG_AT(g_goods_value, 0x84bc);
DG_AT(g_cur_nation_rec, 0x84fc);
DG_AT(g_data_path, 0x84fe);
DG_AT(g_map_size, 0x853a);
DG_AT(g_cursor_y, 0x853e);
DG_AT(g_cursor_x, 0x8540);
DG_AT(g_cur_colony_rec, 0x8542);
DG_AT(g_view_cols, 0x8544);
DG_AT(g_view_rows, 0x8546);
DG_AT(g_gen_w, 0x8548);
DG_AT(g_gen_h, 0x854a);
DG_AT(g_gen_x, 0x854c);
DG_AT(g_gen_y, 0x854e);
DG_AT(g_view_pw, 0x8550);
DG_AT(g_view_ph, 0x8552);
DG_AT(g_map_file_name, 0x8554);
DG_AT(g_map_cells, 0x85a4);
DG_AT(g_plane0_port, 0x85a8);
DG_AT(g_plane1_port, 0x85b0);
DG_AT(g_plane2_port, 0x85b8);
DG_AT(g_plane3_port, 0x85c0);
DG_AT(g_region_size, 0x85c8);
DG_AT(g_coarse_grid_land, 0x85e8);
DG_AT(g_coarse_grid_sea, 0x86f6);
DG_AT(g_view_x1, 0x8804);
DG_AT(g_view_y1, 0x8806);
DG_AT(g_nations, 0x8808);
DG_AT(g_nearest_unit_dist, 0x8cf8);
DG_AT(g_foreign_owner, 0x8cfa);
DG_AT(g_nation_unit_count, 0x8cfc);
DG_AT(g_combat_flags, 0x8d00);
DG_AT(g_terrain_defence, 0x8d04);
DG_AT(g_combat_str, 0x8d06);
DG_AT(g_nation_adjective, 0x8d0a);
DG_AT(g_tribe, 0x8d12);
DG_AT(g_nation_name, 0x8d42);
DG_AT(g_cur_settlement_rec, 0x8d4a);
DG_AT(g_cur_settlement, 0x8d4c);
DG_AT(g_cur_tribe_rec, 0x8d4e);
DG_AT(g_cur_tribe_nation, 0x8d50);
DG_AT(g_cur_tribe, 0x8d52);
DG_AT(g_colony_drag_mode, 0x8d54);
DG_AT(g_drag_moved, 0x8d56);
DG_AT(g_drag_armed, 0x8d58);
DG_AT(g_colony_blink_time, 0x8d5a);
DG_AT(g_colony_hint_time, 0x8d5e);
DG_AT(g_site_kind, 0x8d62);
DG_AT(g_tile_colonists, 0x8d72);
DG_AT(g_tile_units, 0x8d74);
DG_AT(g_tile_noncarriers, 0x8d76);
DG_AT(g_tile_first_unit, 0x8d78);
DG_AT(g_tile_sel, 0x8d7a);
DG_AT(g_selected_colonist, 0x8d7c);
DG_AT(g_row_colonist, 0x8d7e);
DG_AT(g_seed_base, 0x8d80);
DG_AT(g_cell_claim, 0x8d84);
DG_AT(g_tile_tribe, 0x8d9e);
DG_AT(g_nearest_dist, 0x8db8);
DG_AT(g_ocean_x, 0x8dba);
DG_AT(g_ocean_y, 0x8dbc);
DG_AT(g_best_job_amount, 0x8dbe);
DG_AT(g_best_job_score, 0x8dc0);
DG_AT(g_wanted_specialty, 0x8dc2);
DG_AT(g_cargo_amount, 0x8dc4);
DG_AT(g_cur_colony_idx, 0x8dc6);
DG_AT(g_prod, 0x8dc8);
DG_AT(g_grid_marks, 0x8df0);
DG_AT(g_consumption, 0x8e0a);
DG_AT(g_deficit, 0x8e32);
DG_AT(g_shortfall, 0x8e5a);
DG_AT(g_site_building, 0x8e82);
DG_AT(g_site_slot, 0x8e92);
DG_AT(g_spec_recs, 0x8ea2);
DG_AT(g_buildings, 0x8f82);
DG_AT(g_event_seed, 0x917a);
DG_AT(g_rank, 0x917c);
DG_AT(g_nation_land_strength, 0x9180);
DG_AT(g_tribe_strength, 0x9184);
DG_AT(g_nation_region, 0x918c);
DG_AT(g_tribe_region, 0x91cc);
DG_AT(g_unit_tally, 0x924c);
DG_AT(g_nation_colony_count, 0x9298);
DG_AT(g_cursor_visible, 0x929c);
DG_AT(g_color_cycle, 0x929e);
DG_AT(g_cycle_delay, 0x92c0);
DG_AT(g_cycle_colors, 0x92c2);
DG_AT(g_cycle_due, 0x92c4);
DG_AT(g_timer_ticks, 0x92e8);
DG_AT(g_cursor_port, 0x9300);
DG_AT(g_key_handled, 0x930a);
DG_AT(g_resource_name, 0x930c);
DG_AT(g_area_down, 0x9328);
DG_AT(g_action_word, 0x932a);
DG_AT(g_area_now, 0x933e);
DG_AT(g_value_word, 0x9340);
DG_AT(g_attitude_word, 0x9348);
DG_AT(g_attitudinal_word, 0x9352);
DG_AT(g_pedia_word, 0x935c);
DG_AT(g_cmisc_word, 0x9398);
DG_AT(g_ctitle_word, 0x939e);
DG_AT(g_colony_message_words, 0x93b2);
DG_AT(g_eurolabel_word, 0x93d8);
DG_AT(g_route_label, 0x93de);
DG_AT(g_woodtile_port, 0x93f0);
DG_AT(g_parch_port, 0x93f8);
DG_AT(g_opentile_port, 0x9400);
DG_AT(g_nation_free_colonists, 0x9408);
DG_AT(g_pop_by_nation, 0x940c);
DG_AT(g_nation_population, 0x9410);
DG_AT(g_nation_cargo_capacity, 0x9414);
DG_AT(g_nation_ship_count, 0x9418);
DG_AT(g_military_power, 0x941c);
DG_AT(g_nation_armed_ships, 0x9424);
DG_AT(g_ai_military_target, 0x9428);
DG_AT(g_nation_strength, 0x942c);
DG_AT(g_specialty_tally, 0x9430);
DG_AT(g_avg_colony_size, 0x944e);
DG_AT(g_nation_ships_in_transit, 0x9456);
DG_AT(g_europe_land_units, 0x945a);
DG_AT(g_region_farmland, 0x945e);
DG_AT(g_region_settlements, 0x947e);
DG_AT(g_nation_views, 0x948e);
DG_AT(g_region_unit_count, 0x94a6);
DG_AT(g_region_colony_count, 0x94e6);
DG_AT(g_region_population, 0x9526);
DG_AT(g_leader_traits, 0x9566);
DG_AT(g_region_attack, 0x9572);
DG_AT(g_nation_region_strength, 0x95b2);
DG_AT(g_region_flags, 0x95f2);
DG_AT(g_class, 0x9602);
DG_AT(g_tribe_pop, 0x9622);
DG_AT(g_tribe_settlement_count, 0x962a);
DG_AT(g_level, 0x9632);
DG_AT(g_unclaimed_regions, 0x9650);
DG_AT(g_fathers, 0x9652);
DG_AT(g_founding_word, 0x96e8);
DG_AT(g_info_label, 0x96f4);
DG_AT(g_goods, 0x96fc);
DG_AT(g_recruit, 0x978c);
DG_AT(g_player_took_control, 0x97b0);
DG_AT(g_resource_value, 0x97b2);
DG_AT(g_goods_name_word, 0x97c0);
DG_AT(g_now, 0x97e8);
DG_AT(g_blink_due, 0x97ec);
DG_AT(g_nation_abbrev, 0x97f0);
DG_AT(g_mission_word, 0x97f8);
DG_AT(g_season_word, 0x9800);
DG_AT(g_order_word, 0x9804);
DG_AT(g_key, 0x981e);
DG_AT(g_popup_input, 0x9820);
DG_AT(g_region_state, 0x9870);
DG_AT(g_plans, 0x98b0);
DG_AT(g_text_args, 0x9cb0);
DG_AT(g_popup_number, 0x9cc8);
DG_AT(g_mini_y, 0x9cca);
DG_AT(g_mini_x, 0x9ccc);
DG_AT(g_pending_col, 0x9cce);
DG_AT(g_pending_row, 0x9cd0);
DG_AT(g_name_slots, 0x9cd2);
DG_AT(g_cur_nation, 0x9e12);
DG_AT(g_cur_route_rec, 0x9e14);
DG_AT(g_cur_route_stop, 0x9e18);
DG_AT(g_europe_selected_ship, 0x9e1c);
DG_AT(g_goods_drag_slot, 0x9e1e);
DG_AT(g_europe_ship_highlight, 0x9e20);
DG_AT(g_goods_drag_from_market, 0x9e22);
DG_AT(g_selected_goods, 0x9e24);
DG_AT(g_goods_drag_amount, 0x9e26);
DG_AT(g_drag_target, 0x9e28);
DG_AT(g_land_unit_count, 0x9e2a);
DG_AT(g_land_unit_index, 0x9e2c);
DG_AT(g_europe_pressed, 0x9e2e);
DG_AT(g_blink_time, 0x9e30);
DG_AT(g_click_time, 0x9e34);
DG_AT(g_modal_active, 0x9e38);
DG_AT(g_drag_mode, 0x9e3a);
DG_AT(g_hover_area, 0x9e3c);
DG_AT(g_drag_goods, 0x9e3e);
DG_AT(g_selection_active, 0x9e40);
DG_AT(g_drag_unit, 0x9e42);
DG_AT(g_drag_from, 0x9e44);
DG_AT(g_merc, 0x9e46);
DG_AT(g_move_reason, 0x9e4e);
DG_AT(g_move_reason_unit, 0x9e50);
DG_AT(g_pop_blockaded, 0x9e52);
DG_AT(g_pop_besieged, 0x9e54);
DG_AT(g_end_turn_y, 0x9e56);
DG_AT(g_native_buy, 0x9e58);
DG_AT(g_native_sell, 0x9e78);
DG_AT(g_region_pop, 0x9e98);
DG_AT(g_adjacent_colony_nation, 0x9ea8);
DG_AT(g_strategies, 0x9eaa);
DG_AT(g_sketch, 0x9faa);
DG_AT(g_colonies_with_room, 0xa0b8);
DG_AT(g_goods_wanted_prev, 0xa0bc);
DG_AT(g_goods_wanted, 0xa0cc);
DG_AT(g_cargo_pickups, 0xa0dc);
DG_AT(g_region_unit_tally, 0xa13c);
DG_AT(g_grid_y, 0xa14c);
DG_AT(g_grid_x, 0xa14e);
DG_AT(g_rank_ids, 0xa150);
DG_AT(g_cargo_captured, 0xa154);
DG_AT(g_combat_flags2, 0xa156);
DG_AT(g_cur_route, 0xa15c);
DG_AT(g_route_stop, 0xa15e);
DG_AT(g_route_unit, 0xa160);
DG_AT(g_grid_depth, 0xa162);
DG_AT(g_near_depth, 0xa270);
DG_AT(g_path_result, 0xa370);
DG_AT(g_queue_x, 0xa372);
DG_AT(g_queue_y, 0xa472);
DG_AT(g_far_start_x, 0xa572);
DG_AT(g_far_start_y, 0xa574);
DG_AT(g_terrain_colour, 0xa576);
DG_AT(g_cur_p1, 0xa594);
DG_AT(g_cur_p0, 0xa598);
DG_AT(g_cur_p3, 0xa59c);
DG_AT(g_cur_x, 0xa5a0);
DG_AT(g_cur_y, 0xa5a2);
DG_AT(g_cur_px, 0xa5a4);
DG_AT(g_cur_py, 0xa5a6);
DG_AT(g_parity, 0xa5a8);
DG_AT(g_pedia_list_n, 0xa5aa);
DG_AT(g_pedia_top, 0xa5ac);
DG_AT(g_king_frame, 0xa5ae);
DG_AT(g_king_next_frame, 0xa5b0);
DG_AT(g_dialog_default, 0xa5b4);
DG_AT(g_dialog_length, 0xa5b6);
DG_AT(g_field, 0xa5b8);
DG_AT(g_text_cursor, 0xa608);
DG_AT(g_menu_sel, 0xa60a);
DG_AT(g_slot_ok, 0xa60c);
DG_AT(g_pool_ptr, 0xa616);
DG_AT(g_load_size, 0xa61a);
DG_AT(g_load_room, 0xa61e);
DG_AT(g_ff_work, 0xa622);
DG_AT(g_ff_work_size, 0xa626);
DG_AT(g_ff_out, 0xa628);
DG_AT(g_ff_out_left, 0xa62c);
DG_AT(g_ff_in_left, 0xa630);
DG_AT(g_ff_in, 0xa634);
DG_AT(g_ff_dst_fp, 0xa638);
DG_AT(g_ff_writer, 0xa63a);
DG_AT(g_ff_dst, 0xa63e);
DG_AT(g_ff_src_fp, 0xa642);
DG_AT(g_ff_reader, 0xa644);
DG_AT(g_ff_src, 0xa648);
DG_AT(g_dos_low_saved, 0xa64c);
DG_AT(g_heap_low_saved, 0xa650);
DG_AT(g_xms_version, 0xa668);
DG_AT(g_button_group, 0xa88a);
DG_AT(g_cargo_drag_flag, 0xa88b);
DG_AT(g_drag_source, 0xa88c);
DG_AT(g_colony_drag_goods, 0xa88d);
DG_AT(g_drag_amount, 0xa88e);
DG_AT(g_drag_slot, 0xa88f);
DG_AT(g_portrait_gap, 0xa890);
DG_AT(g_center_food, 0xa891);
DG_AT(g_bells_extra, 0xa892);
DG_AT(g_center_kind, 0xa893);
DG_AT(g_center_amount, 0xa894);
DG_AT(g_fish_food, 0xa895);
DG_AT(g_depletion_rolls, 0xa896);
DG_AT(g_cur_colony_is_players, 0xa897);
DG_AT(g_msg_seen, 0xa898);
DG_AT(g_colonies_besieged, 0xa89a);
DG_AT(g_colonies_blockaded, 0xa89b);
DG_AT(g_garrisoned_regions, 0xa89c);
DG_AT(g_route_editing, 0xa89d);
DG_AT(g_vis_mask, 0xa89e);
DG_AT(g_sq_feat, 0xa89f);
DG_AT(g_sq_site, 0xa8a0);
DG_AT(g_sq_terr, 0xa8a1);
DG_AT(g_sq_class, 0xa8a2);
DG_AT(g_coast_count, 0xa8a3);
DG_AT(g_range_lo, 0xa8a4);
DG_AT(g_range_hi, 0xa8a5);
DG_AT(g_coast_mask, 0xa8a6);
#undef DG_AT

#define g_dg ((Dgroup *)g_dgroup)

/* A record's field the original kept in a byte, which a raised limit takes past it (a unit's home,
 * unit_home; a nation's villages burned, villages_burned: src/port/tables.h): the byte in its
 * record, and a high byte in the port's memory. Its value is the byte read as the original read it
 * (Lo: unsigned or signed) plus 256 times the high byte, so the high byte is 0 whenever the value
 * fits the byte: always, with the original's limits, and the byte is then the original's. Past
 * the byte, the byte keeps the value's low 8 bits. (The counts the data segment kept in bytes are
 * native values since docs/memory-plan.md's step 6: Count, below.) */
extern uint8_t g_wide_sink; /* src/port/tables.cpp: the high byte of a place past a record's array */
template <class Lo> struct Wide {
    Lo &lo;
    uint8_t *hi;   /* past the original's array, g_wide_sink: written, never read */
    uint8_t has;   /* 1 within the array; 0 past it, the original's byte alone */
    operator int16_t() const
    {
        return (int16_t)(lo + *hi * has * 256);
    }
    const Wide &operator=(int v) const
    {
        lo = (Lo)v;
        /* only upwards: below the byte's range the byte wraps, as the original's did (a
         * count taken past 0 reads 255) */
        *hi = v > ((Lo)-1 < 0 ? 127 : 255) ? (uint8_t)((v - (Lo)v) >> 8) : 0;
        if (*hi && has)
            classic_check("a count past its byte");
        return *this;
    }
    const Wide &operator=(const Wide &w) const
    {
        return *this = (int)(int16_t)w;
    }
    const Wide &operator+=(int d) const
    {
        return *this = (int16_t)*this + d;
    }
    const Wide &operator-=(int d) const
    {
        return *this = (int16_t)*this - d;
    }
    int16_t operator++(int) const
    {
        int16_t v = *this;
        *this = v + 1;
        return v;
    }
    int16_t operator--(int) const
    {
        int16_t v = *this;
        *this = v - 1;
        return v;
    }
    const Wide &operator++() const
    {
        return *this += 1;
    }
    const Wide &operator--() const
    {
        return *this -= 1;
    }
};
/* A count the original kept in a byte, which a raised limit takes past it (docs/limits-plan.md),
 * native since docs/memory-plan.md's step 6. Its value is one int16_t in the port's memory
 * (NAME_native, src/port/tables.cpp), the truth, read and written whole. The data segment keeps
 * its projection, the value's low 8 bits at the original's place (NAME_projected), written with
 * every write of the value: the 1994 code reads those bytes by address past its own arrays' ends
 * (colony_plan's nation index of a tribe reads a nation's ship count through the cargo room, and
 * more: docs/memory-plan.md, step 6), so the byte is the original's whenever the game may read it,
 * not only at the sync points. A byte written there by address (a test, the original's code in
 * tests/unit) is taken into the value at the next sync point (src/port/projection.h), its high
 * byte kept. The value is what the original's byte held, read as the original read it (Lo:
 * unsigned or signed), as long as it fits the byte: always, with the original's limits, and the
 * projection is then the original's byte. Past the byte only upwards: a count taken below 0 wraps
 * in its byte, as the original's did (255). */
template <class Lo> static inline int16_t count_value(int v)
{
    if (v <= ((Lo)-1 < 0 ? 127 : 255))
        return (int16_t)(Lo)v;
    if ((int16_t)v != (Lo)(int16_t)v) /* the value's high byte set */
        classic_check("a count past its byte");
    return (int16_t)v;
}
/* the value's two bytes as the original's byte and the high byte the port kept beside it before
 * step 6 (the OpenCol part's WIDE record holds those) */
template <class Lo> static inline uint8_t count_hi(int16_t v)
{
    return (uint8_t)((v - (Lo)(uint8_t)v) >> 8);
}
template <class Lo> static inline int16_t count_join(uint8_t lo, uint8_t hi)
{
    return (int16_t)((Lo)lo + hi * 256);
}
/* a byte the original's index wrote past a count's array: a neighbour count's (its value's low 8
 * bits, its high byte kept), a moved table's row through the address map, or the 1 MB's
 * (src/port/projection.cpp) */
extern "C" void count_set_byte(uint8_t *p, uint8_t b);
template <class Lo> struct Count {
    int16_t *v;    /* the value; null past the original's array */
    uint8_t *byte; /* its projection; past the array, the byte the original's index reached */
    operator int16_t() const
    {
        return v ? *v : (int16_t)(Lo)*mem_mapped(byte);
    }
    const Count &operator=(int x) const
    {
        if (v)
            *byte = (uint8_t)(*v = count_value<Lo>(x));
        else
            count_set_byte(byte, (uint8_t)(Lo)x); /* the byte alone, as the original wrote it */
        return *this;
    }
    const Count &operator=(const Count &c) const
    {
        return *this = (int)(int16_t)c;
    }
    const Count &operator+=(int d) const
    {
        return *this = (int16_t)*this + d;
    }
    const Count &operator-=(int d) const
    {
        return *this = (int16_t)*this - d;
    }
    int16_t operator++(int) const
    {
        int16_t v = *this;
        *this = v + 1;
        return v;
    }
    int16_t operator--(int) const
    {
        int16_t v = *this;
        *this = v - 1;
        return v;
    }
    const Count &operator++() const
    {
        return *this += 1;
    }
    const Count &operator--() const
    {
        return *this -= 1;
    }
};
/* an array of such counts: N values (Values), their projection at Projected(). An index past the
 * array reaches the place the original's reached (in the corpus only reads, by colony_plan: a
 * nation's colonies at -1 read the last unit tally's byte). */
template <class Lo, long N, Lo *(*Projected)(), int16_t *Values> struct CountArray {
    enum { LEN = N };
    Count<Lo> operator[](long i) const
    {
        return Count<Lo>{(unsigned long)i < (unsigned long)N ? &Values[i] : nullptr, (uint8_t *)(Projected() + i)};
    }
    /* the array's place in the data segment (its projection): an address (diplomacy's 1994 bug
     * takes one as a number) */
    Lo *projected() const
    {
        return Projected();
    }
    /* entry i (0 .. LEN - 1) as the original's byte and the high byte beside it (saving, loading) */
    uint8_t low(long i) const
    {
        return (uint8_t)Values[i];
    }
    uint8_t hi(long i) const
    {
        return count_hi<Lo>(Values[i]);
    }
    void set_low(long i, uint8_t b) const
    {
        Values[i] = count_join<Lo>(b, hi(i));
        ((uint8_t *)Projected())[i] = b;
    }
    void set_hi(long i, uint8_t h) const
    {
        Values[i] = count_join<Lo>(low(i), h);
    }
};
/* N rows of M counts; a column past its row is the next row's, as in the original's array */
template <class Lo, long N, long M, Lo *(*Projected)(), int16_t *Values>
struct CountArray2 : CountArray<Lo, N * M, Projected, Values> {
    struct Row {
        long r;
        Count<Lo> operator[](long j) const
        {
            return CountArray<Lo, N * M, Projected, Values>{}[r * M + j];
        }
        Lo *projected() const
        {
            return Projected() + r * M;
        }
    };
    Row operator[](long i) const
    {
        return Row{i};
    }
};
#define DG_COUNT(name, Lo, n)                                                                                  \
    static inline Lo *name##_projected()                                                                       \
    {                                                                                                          \
        return (Lo *)((uint8_t *)g_dg + offsetof(Dgroup, name)); /* the projection, in the segment */          \
    }                                                                                                          \
    extern int16_t name##_native[n];
/* the counts of units, colonies and settlements the original kept in bytes (docs/limits-plan.md),
 * in the order their high bytes were hashed before step 6 (port_native_state) */
#define PROJECTED_COUNTS(X)                                                                                    \
    X(g_nation_unit_count, uint8_t, 4)                                                                         \
    X(g_nation_ships_in_transit, uint8_t, 4)                                                                   \
    X(g_nation_armed_ships, uint8_t, 4)                                                                        \
    X(g_europe_land_units, uint8_t, 4)                                                                         \
    X(g_nation_free_colonists, uint8_t, 4)                                                                     \
    X(g_specialty_tally, uint8_t, 30)                                                                          \
    X(g_region_unit_count, uint8_t, 4 * 16)                                                                    \
    X(g_unit_tally, uint8_t, 4 * 0x13)                                                                         \
    X(g_nation_colony_count, uint8_t, 4)                                                                       \
    X(g_region_colony_count, uint8_t, 4 * 16)                                                                  \
    X(g_colonies_besieged, uint8_t, 1)                                                                         \
    X(g_colonies_blockaded, uint8_t, 1)                                                                        \
    X(g_colonies_with_room, int8_t, 4)                                                                         \
    X(g_region_settlements, uint8_t, 16)                                                                       \
    X(g_tribe_settlement_count, uint8_t, 8)                                                                    \
    X(g_nation_ship_count, uint8_t, 4)                                                                         \
    X(g_last_route, char, 1) /* an index: the route the trade route list opens on */                          \
    X(g_x_hi, int8_t, 1)     /* the generator's bounds: coordinates (docs/map-size-plan.md) */                \
    X(g_y_hi, int8_t, 1)
PROJECTED_COUNTS(DG_COUNT)
#undef DG_COUNT

/* The map's 4 x 4 blocks (docs/map-size-plan.md): the coarse grids the long-distance paths
 * search (which blocks connect), their search's depths, the computer's sketch. The original's are
 * 15 x 18 arrays in the data segment, enough for a map up to 60 x 72, indexed [x >> 2][y >> 2].
 * For every such map they stay the original's, its overruns into the next globals included; a
 * bigger map's are the port's, (w + 3) / 4 x (h + 3) / 4 blocks, with a spare row each side. */
enum { BLOCKS_W = 15, BLOCKS_H = 18, BLOCKS_SIDE_MAX = (228 + 3) / 4, BLOCKS_NATIVE = (BLOCKS_SIDE_MAX + 2) * BLOCKS_SIDE_MAX };
static inline bool blocks_big()
{
    if (g_dg->g_map_size.w <= BLOCKS_W * 4 && g_dg->g_map_size.h <= BLOCKS_H * 4)
        return false;
    classic_check("a map past 60 x 72");
    return true;
}
static inline int16_t blocks_w()
{
    return blocks_big() ? (int16_t)((g_dg->g_map_size.w + 3) / 4) : (int16_t)BLOCKS_W;
}
static inline int16_t blocks_h()
{
    return blocks_big() ? (int16_t)((g_dg->g_map_size.h + 3) / 4) : (int16_t)BLOCKS_H;
}
template <class T, T *(*Classic)(), T *Native> struct BlockGrid {
    T *operator[](long i) const
    {
        return blocks_big() ? Native + BLOCKS_SIDE_MAX + i * blocks_h() : Classic() + i * BLOCKS_H;
    }
    T *bytes() const
    {
        return blocks_big() ? Native + BLOCKS_SIDE_MAX : Classic();
    }
    int16_t size() const /* 270, the original's, for a map up to 60 x 72 */
    {
        return (int16_t)(blocks_w() * blocks_h());
    }
};
#define DG_BLOCKS(name, T)                                                                                     \
    static inline T *name##_lo()                                                                               \
    {                                                                                                          \
        return (T *)((uint8_t *)g_dg + offsetof(Dgroup, name)); /* in the segment: the 1994 overruns */        \
    }                                                                                                          \
    extern T name##_native[BLOCKS_NATIVE];
DG_BLOCKS(g_coarse_grid_land, uint8_t)
DG_BLOCKS(g_coarse_grid_sea, uint8_t)
DG_BLOCKS(g_grid_depth, uint8_t)
DG_BLOCKS(g_sketch, int8_t)
#undef DG_BLOCKS
/* the long-distance search's queue of blocks (far_move): the original's 256 places (g_queue_x,
 * g_queue_y), enough for its 270 blocks; a bigger map's search queues in the port's */
enum { BLOCK_QUEUE_NATIVE = 4096 };
extern uint8_t g_block_queue_x[BLOCK_QUEUE_NATIVE], g_block_queue_y[BLOCK_QUEUE_NATIVE];
static inline uint8_t &block_queue_x(int16_t i)
{
    return blocks_big() ? g_block_queue_x[i] : g_dg->g_queue_x[i];
}
static inline uint8_t &block_queue_y(int16_t i)
{
    return blocks_big() ? g_block_queue_y[i] : g_dg->g_queue_y[i];
}
static inline int16_t block_queue_mask()
{
    return blocks_big() ? (int16_t)(BLOCK_QUEUE_NATIVE - 1) : (int16_t)0xff;
}

/* A table moved out of the original's memory (docs/memory-plan.md): every entry, the original's
 * first ones too, in the port's own rows (Rows, the table's room), which are the truth. The data
 * segment keeps the projection of the original's entries, at their 1994 place (Projected) and in
 * their 1994 layout, written there at the sync points (src/port/projection.h); between them
 * nothing reads it by address. Stored pointers into it reach the rows through the address map
 * (mem.h, mem_mapped). An index below 0 reads the bytes before the projection, as the original's
 * did, through the same map; past the original's entries the path is a raised limit's. */
template <class T, int Classic, int Max, T *(*Rows)(), T *(*Projected)()> struct NativeTable {
    enum { CLASSIC = Classic, MAX = Max };
    /* One comparison for an entry of the original's, and kept small so that the compiler inlines
     * it at most of the 1994 code's sites: the units' table is read about 4 billion times over the
     * recordings. An entry below 0 (the units' -1, 2 million times) is a call into the address
     * map (projection_before). */
    T &operator[](long i) const
    {
        if ((unsigned long)i < (unsigned long)Classic)
            return Rows()[i];
        if (i < 0)
            return *(T *)projection_before(Projected(), i * (long)sizeof(T));
        classic_check("a native table's entry past the original's");
        return Rows()[i];
    }
    /* the index of the entry p points at (the original's pointer arithmetic, p - table) */
    long index_of(const T *p) const
    {
        return p - Rows();
    }
    /* the rows themselves: the table as a block (the saved game's), and FarRecRef's tags */
    static T *rows()
    {
        return Rows();
    }
};
/* A table of a fixed length, N entries in Rows, whose index the 1994 code takes below 0 or past
 * N into its neighbours (docs/memory-plan.md): the tribes -1 to -5 and the nations' texts 5 to 11,
 * which lie in the settlements, about 10,000 times a game, the tribes 8 to 11, which lie in the
 * colonies, about 540,000, the nations' text -1 and unit type 24, which lie in the game record.
 * Such an entry is reached through the address map by its first byte's 1994 address (Projected,
 * the table's place in the data segment), so in a moved neighbour it is read in its rows, not in
 * its projection (tribe -1's last 2 bytes, past the 84th settlement, then read the 85th row's
 * first, where the original read the 2 bytes between the tables); an entry inside the table costs
 * one comparison. The unit types stay in the 1 MB (Rows is Projected); the tribes, the terrain
 * rows, the nations and their texts are native (below). */
template <class T, long N, T *(*Rows)(), T *(*Projected)()> struct FixedTable {
    /* (ptrdiff_t, the built-in subscript's own index, as for far_ptr: mem.h) */
    T &operator[](ptrdiff_t i) const
    {
        if ((unsigned long)i < (unsigned long)N)
            return Rows()[i];
        return *(T *)mem_mapped((uint8_t *)Projected() + i * (long)sizeof(T));
    }
    operator T *() const /* the table as a block (the saved game's) */
    {
        return Rows();
    }
};
/* The native units (docs/memory-plan.md, step 5), one block in the port's memory with the terrain
 * rows before them, as the data segment has them (the terrain rows at DS:2F74, the units right
 * after them at DS:3144), each projected to its place: the original's 301 units (300 and a fake
 * unit's place), and the 29 terrain rows. A unit below 0 (top_unit_in_square's -1 for none, read
 * about 2 million times in the recordings) is the terrain rows' last 28 bytes, reached through the
 * address map; the block keeps a field run past it (the hold of unit -1 indexed by the terrain
 * row's bytes, which the cargo functions do with -1) reaching unit 0's row, as it reached unit 0
 * in 1994. A terrain row past the 29th is the units' rows. */
enum { UNITS_CLASSIC = 301, UNITS_MAX = 4000 }; /* the most a rule allows: UNITS_MAX - 1 and a fake unit */
enum { TERRAIN_ROWS = 29 };
struct TerrainAndUnits {
    TerrainRec terrain[TERRAIN_ROWS];
    Unit units[UNITS_MAX];
};
static_assert(offsetof(TerrainAndUnits, units) == TERRAIN_ROWS * sizeof(TerrainRec),
              "the units' rows follow the terrain rows as in the data segment");
static_assert(offsetof(Dgroup, g_units) == offsetof(Dgroup, g_terrain_rows) + TERRAIN_ROWS * sizeof(TerrainRec),
              "the data segment's units follow its terrain rows");
extern TerrainAndUnits g_terrain_and_units; /* src/port/tables.cpp */
static inline Unit *unit_rows()
{
    return g_terrain_and_units.units;
}
static inline Unit *units_projection()
{
    return g_dg->g_units;
}
typedef NativeTable<Unit, UNITS_CLASSIC, UNITS_MAX, unit_rows, units_projection> UnitTable;
/* the terrain rows (rule data, filled from the game's text by load_data): a row past the 29th is in
 * the units' rows */
static inline TerrainRec *terrain_rows()
{
    return g_terrain_and_units.terrain;
}
static inline TerrainRec *terrain_projection()
{
    return g_dg->g_terrain_rows;
}
typedef FixedTable<TerrainRec, TERRAIN_ROWS, terrain_rows, terrain_projection> TerrainTable;
/* The game record, the nations' texts, the order letters and the settlements, native
 * (docs/memory-plan.md, steps 1 and 7), one block in the port's memory as they are one in the data
 * segment (the game record at DS:5380, the texts right after it at DS:540E, the 14 order letters
 * at DS:54DE, the settlements at DS:54EC), each projected to its place. They move together
 * because the 1994 code reaches from one into the next: a settlement below 0 (a unit's home of -1,
 * menace's anger, delete_village(-1)'s copy) is nation 3's text's last 4 bytes and the order
 * letters, a text past the fourth the order letters and the settlements, a text below 0 the game
 * record's last 52 bytes (and unit type 24, below, its first 14). In one block those reads and
 * writes land where they landed in 1994. Measured over the recordings, no field runs past these
 * records but the settlement -1's (never in the recordings: the raised games and the unit checks),
 * no index of a nation leaves 0-3, and what reads them by address goes through the address map: a
 * text outside 0-3, unit type 24 (colony_plan reads unit -1's type, a terrain row's byte), the
 * popups' default text, the current nation's pointer (the nations, below). */
enum { SETTLEMENTS_CLASSIC = 84, SETTLEMENTS_MAX = 1000, NATIONS_CLASSIC = 4 };
enum { ORDER_LETTERS = 14 };
struct GameAndSettlements {
    GameState game;
    NationText texts[NATIONS_CLASSIC];
    char order_letter[ORDER_LETTERS];
    Settlement settlements[SETTLEMENTS_MAX];
};
static_assert(offsetof(GameAndSettlements, texts) == sizeof(GameState)
                  && offsetof(GameAndSettlements, order_letter) == offsetof(GameAndSettlements, texts) + 4 * sizeof(NationText)
                  && offsetof(GameAndSettlements, settlements) == offsetof(GameAndSettlements, order_letter) + ORDER_LETTERS,
              "the block's records follow one another as in the data segment");
static_assert(offsetof(Dgroup, g_nation_text) == offsetof(Dgroup, g_game) + sizeof(GameState)
                  && offsetof(Dgroup, g_order_letter) == offsetof(Dgroup, g_nation_text) + 4 * sizeof(NationText)
                  && offsetof(Dgroup, g_settlements) == offsetof(Dgroup, g_order_letter) + ORDER_LETTERS,
              "the data segment's game record, texts, order letters and settlements follow one another");
extern GameAndSettlements g_game_and_settlements; /* src/port/tables.cpp */
static inline GameState *game_projection()
{
    return &g_dg->g_game;
}
static inline NationText *nation_text_rows()
{
    return g_game_and_settlements.texts;
}
static inline NationText *nation_text_projection()
{
    return g_dg->g_nation_text;
}
/* a text past the fourth (a tribe's) lies in the order letters and the settlements, below 0 in the
 * game record */
typedef FixedTable<NationText, NATIONS_CLASSIC, nation_text_rows, nation_text_projection> NationTextTable;
static inline char *order_letter_projection()
{
    return g_dg->g_order_letter;
}
/* the settlements: all of them in the block's rows, the original's 84 projected into the data
 * segment */
static inline Settlement *settlement_rows()
{
    return g_game_and_settlements.settlements;
}
static inline Settlement *settlements_projection()
{
    return g_dg->g_settlements;
}
typedef NativeTable<Settlement, SETTLEMENTS_CLASSIC, SETTLEMENTS_MAX, settlement_rows, settlements_projection>
    SettlementTable;
/* The native tribes and colonies (docs/memory-plan.md, step 4), one block in the port's memory as
 * they are one in the data segment (the tribes at DS:5AD6, the colonies right after them at
 * DS:5D46), each table projected to its place. They move together because the 1994 code reaches
 * from one into the other: a tribe's anger with a nation past the fourth (piss_off, pissed: tribe
 * 7's anger[4] and up) is a byte of colony 0, and tribes 8 to 11 (a nation's index read as a
 * tribe's) are colonies 0 and 1. In one block those reads and writes reach the colonies' rows as
 * they reached the colonies in 1994. */
enum { TRIBES_CLASSIC = 8, COLONIES_CLASSIC = 48, COLONIES_MAX = 1000 };
struct TribesAndColonies {
    Tribe tribes[TRIBES_CLASSIC];
    Colony colonies[COLONIES_MAX];
};
static_assert(offsetof(TribesAndColonies, colonies) == TRIBES_CLASSIC * sizeof(Tribe),
              "the colonies' rows follow the tribes' as in the data segment");
static_assert(offsetof(Dgroup, g_colonies) == offsetof(Dgroup, g_tribes) + TRIBES_CLASSIC * sizeof(Tribe),
              "the data segment's colonies follow its tribes");
extern TribesAndColonies g_tribes_and_colonies; /* src/port/tables.cpp */
static inline Colony *colony_rows()
{
    return g_tribes_and_colonies.colonies;
}
static inline Colony *colonies_projection()
{
    return g_dg->g_colonies;
}
typedef NativeTable<Colony, COLONIES_CLASSIC, COLONIES_MAX, colony_rows, colonies_projection> ColonyTable;
/* the tribes: a tribe below 0 lies in the settlements' rows, a tribe past the eighth in the
 * colonies' */
static inline Tribe *tribe_rows()
{
    return g_tribes_and_colonies.tribes;
}
static inline Tribe *tribes_projection()
{
    return g_dg->g_tribes;
}
typedef FixedTable<Tribe, TRIBES_CLASSIC, tribe_rows, tribes_projection> TribeTable;
/* The European nations, native (docs/memory-plan.md, step 7): the port's four rows, the truth,
 * projected to DS:8808. Nothing runs a field past one, no index leaves 0-3, and the current
 * nation's pointer (g_cur_nation_rec) keeps the row's 1994 offset and reaches the row through the
 * address map. The game record and the nations' texts are native too (above, with the
 * settlements). */
extern Nation g_nation_rows[NATIONS_CLASSIC]; /* src/port/tables.cpp */
static inline Nation *nation_rows()
{
    return g_nation_rows;
}
static inline Nation *nations_projection()
{
    return g_dg->g_nations;
}
typedef FixedTable<Nation, NATIONS_CLASSIC, nation_rows, nations_projection> NationTable;
/* the unit types (rule data, in the 1 MB): type 24, past the table, is the game record's first
 * bytes, reached through the address map */
static inline UnitType *unit_types_base()
{
    return g_dg->g_unit_types;
}
typedef FixedTable<UnitType, 24, unit_types_base, unit_types_base> UnitTypeTable;

/* A near pointer the original kept to the current entry of a native table (the current colony,
 * the current settlement), its 2 bytes in the data segment (Slot). For the original's entries
 * they are the entry's offset there, as in 1994, which reaches the row through the address map
 * (mem_near, mem_near_of); an entry past them is NEAR_TAG + its index
 * past the original's, a value no entry's offset takes (the data segment's top, the C library's
 * buffers), decoded here. */
template <class T, class Table, near_ptr<T> &(*Slot)()> struct NearRecRef {
    enum { NEAR_TAG = 0xf000 };
    static T *decode(uint16_t off)
    {
        if (off >= NEAR_TAG)
            return &Table()[Table::CLASSIC + (off - NEAR_TAG)];
        return (T *)mem_near(off);
    }
    T *get() const
    {
        return decode(Slot().off);
    }
    operator T *() const
    {
        return get();
    }
    T *operator->() const
    {
        T *c = get();
        return c ? c : (T *)g_dgroup; /* DS:0000 too is an address, as the original read */
    }
    template <class U> explicit operator U *() const
    {
        return (U *)get();
    }
    const NearRecRef &operator=(T *c) const
    {
        long i = c ? Table().index_of(c) : -1;
        if (i >= Table::CLASSIC)
            classic_check("a near pointer tagged past the original's entries");
        Slot().off = !c ? 0 : i < Table::CLASSIC ? mem_near_of(c) : (uint16_t)(NEAR_TAG + (i - Table::CLASSIC));
        return *this;
    }
};
static inline near_ptr<Colony> &cur_colony_slot()
{
    return g_dg->g_cur_colony_rec;
}
static inline near_ptr<Settlement> &cur_settlement_slot()
{
    return g_dg->g_cur_settlement_rec;
}
typedef NearRecRef<Colony, ColonyTable, cur_colony_slot> ColonyRecRef;
typedef NearRecRef<Settlement, SettlementTable, cur_settlement_slot> SettlementRecRef;

/* the native trade routes (docs/memory-plan.md, step 3): all of them in the port's rows, the
 * original's 12 projected into the program's far data segment (load + 1B22h, 888 bytes) */
enum { ROUTES_CLASSIC = 12, ROUTES_MAX = 512 };
extern RouteRec g_route_rows[ROUTES_MAX]; /* src/port/tables.cpp */
static inline RouteRec *routes_projection()
{
    return (RouteRec *)mem_load_rel(0x1b22, 0x0000);
}
static inline RouteRec *route_rows()
{
    return g_route_rows;
}
typedef NativeTable<RouteRec, ROUTES_CLASSIC, ROUTES_MAX, route_rows, routes_projection> RouteTable;
#define g_routes (RouteTable{}) /* the port's rows, projected into the far data segment (NativeTable) */

/* A far pointer the original kept into a native table (the current route; the current stop,
 * inside a route), its 4 bytes in the data segment (Slot). For a byte of the original's entries
 * they are the 1994 seg:off, the projection's, which reaches the row through the address map
 * (mem_at, mem_far_of), byte for byte the original's. A byte past them is FAR_TAG:n, n its distance
 * from the first entry past the original's, a segment the original never forms (below the native
 * regions' FFF0), decoded here: the table's room is at most 64 KB past its original entries, so
 * the original's far arithmetic, which moves the offset only, stays inside it. T is what the
 * pointer points at (a route, a stop), Table the table it points into. */
template <class T, class Table, far_ptr<T> &(*Slot)()> struct FarRecRef {
    enum { FAR_TAG = 0xffef };
    static uint8_t *past()
    {
        return (uint8_t *)(Table::rows() + Table::CLASSIC);
    }
    static T *decode(const far_ptr<T> &f)
    {
        if (f.seg == FAR_TAG)
            return (T *)(past() + f.off);
        return f.get();
    }
    T *get() const
    {
        return decode(Slot());
    }
    operator T *() const
    {
        return get();
    }
    T *operator->() const
    {
        const far_ptr<T> &f = Slot();
        return f.seg == FAR_TAG ? (T *)(past() + f.off) : f.operator->(); /* 0:0 too is an address */
    }
    template <class U> explicit operator U *() const
    {
        return (U *)get();
    }
    const FarRecRef &operator=(T *p) const
    {
        const uint8_t *b = (const uint8_t *)p;
        if (b >= past() && b < (const uint8_t *)(Table::rows() + Table::MAX)) {
            classic_check("a far pointer tagged past the original's entries");
            Slot().off = (uint16_t)(b - past());
            Slot().seg = FAR_TAG;
        } else
            Slot() = p; /* the 1994 address, through the address map */
        return *this;
    }
};
static_assert((ROUTES_MAX - ROUTES_CLASSIC) * sizeof(RouteRec) <= 0x10000, "a route's tag is a 16-bit offset");
static inline far_ptr<RouteRec> &cur_route_slot()
{
    return g_dg->g_cur_route_rec;
}
static inline far_ptr<Stop> &cur_route_stop_slot()
{
    return g_dg->g_cur_route_stop;
}
typedef FarRecRef<RouteRec, RouteTable, cur_route_slot> RouteRecRef;
typedef FarRecRef<Stop, RouteTable, cur_route_stop_slot> RouteStopRef;

/* The map's planes (docs/memory-plan.md, step 8): native for every map, a bigger map's in native
 * regions of their own, the original's map's in native regions whose projection is the game's DOS
 * blocks (src/port/projection.h). g_plane0..3 keep the original's far pointers. The map's readers
 * (map/map.cpp: map_get, feature_loc, ...) take their byte through plane_byte, which keeps per plane
 * the native address its far pointer reaches (a PlaneView) while that pointer and its memory stay
 * the same, so a square's byte costs no address map: one comparison of the pointer, one of the
 * offset. An offset past the native bytes (an off-map square past the plane's end, or below 0,
 * wrapping inside the segment as the original's did) goes through the address map (mem_at), into
 * the next plane's native bytes, the bytes between two blocks or what follows them, as in 1994. */
struct PlaneView {
    uint32_t key;  /* the far pointer (seg << 16 | off) the view was made for */
    uint32_t room; /* the bytes from it that lie at base (0: every byte through mem_at) */
    uint8_t *base; /* the native byte the pointer reaches */
};
extern PlaneView g_plane_views[4]; /* src/port/projection.cpp */
uint8_t *plane_byte_slow(int p, long n);
static inline far_ptr<uint8_t> &plane_ptr(int p)
{
    return p == 0 ? g_dg->g_plane0 : p == 1 ? g_dg->g_plane1 : p == 2 ? g_dg->g_plane2 : g_dg->g_plane3;
}
/* g_planeP + n, as a native pointer: plane P's byte at the offset n from its far pointer (16 bits,
 * wrapping inside the plane's segment) */
static inline uint8_t *plane_byte(int p, long n)
{
    const PlaneView &v = g_plane_views[p];
    uint16_t o = (uint16_t)n;
    if (plane_ptr(p).value() == v.key && o < v.room)
        return v.base + o;
    return plane_byte_slow(p, n);
}

#define g_msg_active (g_dg->g_msg_active)
#define g_msg_dragging (g_dg->g_msg_dragging)
#define g_msg_kind (g_dg->g_msg_kind)
#define g_draw_labels (g_dg->g_draw_labels)
#define g_demo_stop (g_dg->g_demo_stop)
#define g_demo_slide (g_dg->g_demo_slide)
#define g_demo_time (g_dg->g_demo_time)
#define g_pending_track (g_dg->g_pending_track)
#define g_cur_track (g_dg->g_cur_track)
#define g_next_mood (g_dg->g_next_mood)
#define g_mood (g_dg->g_mood)
#define g_prev_group (g_dg->g_prev_group)
#define g_music_change (g_dg->g_music_change)
#define g_sound_event_music (g_dg->g_sound_event_music)
#define g_sound_music (g_dg->g_sound_music)
#define g_sound_effects (g_dg->g_sound_effects)
#define g_ortho_dx (g_dg->g_ortho_dx)
#define g_ortho_dy (g_dg->g_ortho_dy)
#define g_dir_dx (g_dg->g_dir_dx)
#define g_dir_dy (g_dg->g_dir_dy)
#define g_ring_dx (g_dg->g_ring_dx)
#define g_ring_dy (g_dg->g_ring_dy)
#define g_independence_won (g_dg->g_independence_won)
#define g_show_europe (g_dg->g_show_europe)
#define g_europe_arrival_unit (g_dg->g_europe_arrival_unit)
#define g_woodcut_tour (g_dg->g_woodcut_tour)
#define g_map_version (g_dg->g_map_version)
#define g_map_ext (g_dg->g_map_ext)
#define g_map_load_error (g_dg->g_map_load_error)
#define g_map_oversize (g_dg->g_map_oversize)
#define g_plane0 (g_dg->g_plane0)
#define g_plane1 (g_dg->g_plane1)
#define g_plane2 (g_dg->g_plane2)
#define g_plane3 (g_dg->g_plane3)
#define g_terrain_tiles (g_dg->g_terrain_tiles)
#define g_map_icons (g_dg->g_map_icons)
#define g_map_icons__far_char (*(far_ptr<char> *)(g_dgroup + 0x0174))   /* g_map_icons, read as another type */
#define g_map_icons2 (g_dg->g_map_icons2)
#define g_map_center_x (g_dg->g_map_center_x)
#define g_map_center_y (g_dg->g_map_center_y)
#define g_map_bytes (g_dg->g_map_bytes)
#define g_map_bytes__i32 (*(int32_t *)(g_dgroup + 0x0180))   /* g_map_bytes, read as another type */
#define g_map_bytes__u16 (*(uint16_t *)(g_dgroup + 0x0180))   /* g_map_bytes, read as another type */
#define g_zoom (g_dg->g_zoom)
#define g_map_scale (g_dg->g_map_scale)
#define g_scroll_step (g_dg->g_scroll_step)
#define g_redraw_mode (g_dg->g_redraw_mode)
#define g_no_map_file (g_dg->g_no_map_file)
#define g_map_frame (g_dg->g_map_frame)
#define g_scenery_seed (g_dg->g_scenery_seed)
#define g_scenery_seed__i32 (*(int32_t *)(g_dgroup + 0x0190))   /* g_scenery_seed, read as another type */
#define g_terrain_bonus (g_dg->g_terrain_bonus)
#define g_hint6_shown (g_dg->g_hint6_shown)
#define g_boarding_in_progress (g_dg->g_boarding_in_progress)
#define g_treaty_on_error (g_dg->g_treaty_on_error)
#define g_treaty_off_error (g_dg->g_treaty_off_error)
#define g_kind_count (g_dg->g_kind_count)
#define g_kind_base (g_dg->g_kind_base)
#define g_label_w (g_dg->g_label_w)
#define g_label_h (g_dg->g_label_h)
#define g_kind_row_x (g_dg->g_kind_row_x)
#define g_kind_row_y (g_dg->g_kind_row_y)
#define g_slot_span (g_dg->g_slot_span)
#define g_kind_out_x (g_dg->g_kind_out_x)
#define g_kind_out_y (g_dg->g_kind_out_y)
#define g_kind_out_w (g_dg->g_kind_out_w)
#define g_site_ground (g_dg->g_site_ground)
#define g_site_pos (g_dg->g_site_pos)
#define g_goods_input (g_dg->g_goods_input)
#define g_paired_job (g_dg->g_paired_job)
#define g_job_of_building (g_dg->g_job_of_building)
#define g_building_of_job (g_dg->g_building_of_job)
#define g_unit_type_class (g_dg->g_unit_type_class)
#define g_ring_tile_count (g_dg->g_ring_tile_count)
#define g_panel_mode (g_dg->g_panel_mode)
#define g_cell_col (g_dg->g_cell_col)
#define g_cell_row (g_dg->g_cell_row)
#define g_panel_toggle (g_dg->g_panel_toggle)
#define g_show_icon_counts (g_dg->g_show_icon_counts)
#define g_colony_mode (g_dg->g_colony_mode)
#define g_prev_colony_mode (g_dg->g_prev_colony_mode)
#define g_hover_mode (g_dg->g_hover_mode)
#define g_colony_market_goods (g_dg->g_colony_market_goods)
#define g_carrier_count (g_dg->g_carrier_count)
#define g_selected_carrier (g_dg->g_selected_carrier)
#define g_carrier_highlight (g_dg->g_carrier_highlight)
#define g_pressed_button (g_dg->g_pressed_button)
#define g_drag_active (g_dg->g_drag_active)
#define g_open_flag (g_dg->g_open_flag)
#define g_abandon_flag (g_dg->g_abandon_flag)
#define g_new_building (g_dg->g_new_building)
#define g_grid_marks_done (g_dg->g_grid_marks_done)
#define g_trial_placement (g_dg->g_trial_placement)
#define g_colony_c24 (g_dg->g_colony_c24)
#define g_menu_active (g_dg->g_menu_active)
#define g_ai_managing_colony (g_dg->g_ai_managing_colony)
#define g_minimap_port (g_dg->g_minimap_port)
#define g_data_path_given (g_dg->g_data_path_given)
#define g_palette (g_dg->g_palette)
#define g_water_cycling (g_dg->g_water_cycling)
#define g_cycle_wait (g_dg->g_cycle_wait)
#define g_mouse_stack (g_dg->g_mouse_stack)
#define g_mouse_right (g_dg->g_mouse_right)
#define g_mouse_buttons (g_dg->g_mouse_buttons)
#define g_mouse_x (g_dg->g_mouse_x)
#define g_mouse_y (g_dg->g_mouse_y)
#define g_mouse_pressed (g_dg->g_mouse_pressed)
#define g_dragging (g_dg->g_dragging)
#define g_mouse_in_bar (g_dg->g_mouse_in_bar)
#define g_mouse_was_down (g_dg->g_mouse_was_down)
#define g_mouse_clicked (g_dg->g_mouse_clicked)
#define g_mouse_held (g_dg->g_mouse_held)
#define g_mouse_prev_x (g_dg->g_mouse_prev_x)
#define g_mouse_prev_y (g_dg->g_mouse_prev_y)
#define g_input_tick (g_dg->g_input_tick)
#define g_dac_calibrated (g_dg->g_dac_calibrated)
#define g_frame_ticks (g_dg->g_frame_ticks)
#define g_dac_budget (g_dg->g_dac_budget)
#define g_dac_budget3 (g_dg->g_dac_budget3)
#define g_palette_busy (g_dg->g_palette_busy)
#define g_fast_dac (g_dg->g_fast_dac)
#define g_save_version (g_dg->g_save_version)
#define g_flag_081c (g_dg->g_flag_081c)
#define g_cmdline_map (g_dg->g_cmdline_map)
#define g_exit_value (g_dg->g_exit_value)
#define g_autoplay (g_dg->g_autoplay)
#define g_debug_mode (g_dg->g_debug_mode)
#define g_game_loaded (g_dg->g_game_loaded)
#define g_from_opening (g_dg->g_from_opening)
#define g_debug_jump (g_dg->g_debug_jump)
#define g_wood_tile (g_dg->g_wood_tile)
#define g_wood_tile__i16 (*(int16_t *)(g_dgroup + 0x082c))   /* g_wood_tile, read as another type */
#define g_parch_tile (g_dg->g_parch_tile)
#define g_colour_table (g_dg->g_colour_table)
#define g_map_frame_colour (g_colour_table[5])   /* g_colour_table[5] (DS:0835) */
#define g_colour_table__u8 (*(uint8_t *)(g_dgroup + 0x0830))   /* g_colour_table, read as another type */
#define g_cursor_sprite (g_dg->g_cursor_sprite)
#define g_icons (g_dg->g_icons)
#define g_icons__far_IconSheet__v1 (*(far_ptr<IconSheet__v1> *)(g_dgroup + 0x083e))   /* g_icons, read as another type */
#define g_icons__far_char (*(far_ptr<char> *)(g_dgroup + 0x083e))   /* g_icons, read as another type */
#define g_icons__far_i16 (*(far_ptr<int16_t> *)(g_dgroup + 0x083e))   /* g_icons, read as another type */
#define g_icons__far_void (*(far_ptr<void> *)(g_dgroup + 0x083e))   /* g_icons, read as another type */
#define g_building_icons (g_dg->g_building_icons)
#define g_building_icons__far_char (*(far_ptr<char> *)(g_dgroup + 0x0842))   /* g_building_icons, read as another type */
#define g_pedia_count (g_dg->g_pedia_count)
#define g_nation_colour (g_dg->g_nation_colour)
#define g_tribe_colour (g_dg->g_tribe_colour)
#define g_build_needs (g_dg->g_build_needs)
#define g_popup_game_txt (g_dg->g_popup_game_txt)
#define g_names_txt (g_dg->g_names_txt)
#define g_labels_txt (g_dg->g_labels_txt)
#define g_colony_window_open (g_dg->g_colony_window_open)
#define g_europe_screen_open (g_dg->g_europe_screen_open)
#define g_debug_flags (g_dg->g_debug_flags)
#define g_menu (g_dg->g_menu)
#define g_font (g_dg->g_font)
#define g_font__far_DosFont__v1 (*(far_ptr<DosFont__v1> *)(g_dgroup + 0x089e))   /* g_font, read as another type */
#define g_font__far_char (*(far_ptr<char> *)(g_dgroup + 0x089e))   /* g_font, read as another type */
#define g_font__far_void (*(far_ptr<void> *)(g_dgroup + 0x089e))   /* g_font, read as another type */
#define g_cheat_step (g_dg->g_cheat_step)
#define g_map_drag (g_dg->g_map_drag)
#define g_alt_menu (g_dg->g_alt_menu)
#define g_scout_visit (g_dg->g_scout_visit)
#define g_labelled_building (g_dg->g_labelled_building)
#define g_label_shown (g_dg->g_label_shown)
#define g_labelled_goods (g_dg->g_labelled_goods)
#define g_colony_market_locked (g_dg->g_colony_market_locked)
#define g_labelled_cell (g_dg->g_labelled_cell)
#define g_map_locked (g_dg->g_map_locked)
#define g_pending_flag (g_dg->g_pending_flag)
#define g_carrier_last (g_dg->g_carrier_last)
#define g_selection_kind (g_dg->g_selection_kind)
#define g_market_goods (g_dg->g_market_goods)
#define g_ships_in_port (g_dg->g_ships_in_port)
#define g_damaged_in_port (g_dg->g_damaged_in_port)
#define g_market_label (g_dg->g_market_label)
#define g_market_locked (g_dg->g_market_locked)
#define g_big_y (g_dg->g_big_y)
#define g_drag_from_ship (g_dg->g_drag_from_ship)
#define g_menu_bar_col (g_dg->g_menu_bar_col)
#define g_menu_bar_col2 (g_dg->g_menu_bar_col2)
#define g_menu_drop_col (g_dg->g_menu_drop_col)
#define g_menu_drop_col2 (g_dg->g_menu_drop_col2)
#define g_menu_sel_col (g_dg->g_menu_sel_col)
#define g_menu_sel_col2 (g_dg->g_menu_sel_col2)
#define g_menu_title_col (g_dg->g_menu_title_col)
#define g_menu_title_col2 (g_dg->g_menu_title_col2)
#define g_menu_frame_col (g_dg->g_menu_frame_col)
#define g_menu_drop_color (g_dg->g_menu_drop_color)
#define g_menu_drop_hi (g_dg->g_menu_drop_hi)
#define g_menu_drop_alt (g_dg->g_menu_drop_alt)
#define g_menu_bar_color (g_dg->g_menu_bar_color)
#define g_menu_bar_hi (g_dg->g_menu_bar_hi)
#define g_menu_bar_alt (g_dg->g_menu_bar_alt)
#define g_menu_tile (g_dg->g_menu_tile)
#define g_colony_tally (g_dg->g_colony_tally)
#define g_land_claim (g_dg->g_land_claim)
#define g_sea_claim (g_dg->g_sea_claim)
#define g_units_expelled (g_dg->g_units_expelled)
#define g_str_usa (g_dg->g_str_usa)
#define g_defence_village (g_dg->g_defence_village)
#define g_defence_colony (g_dg->g_defence_colony)
#define g_last_route (Count<char>{g_last_route_native, (uint8_t *)g_last_route_projected()}) /* a count: native (Count) */
#define g_rumours_seen (g_dg->g_rumours_seen)
#define g_treasures_found (g_dg->g_treasures_found)
#define g_debug_port (g_dg->g_debug_port)
#define g_path_unit_type (g_dg->g_path_unit_type)
#define g_flat_step_cost (g_dg->g_flat_step_cost)
#define g_moving_nation (g_dg->g_moving_nation)
#define g_path_shown (g_dg->g_path_shown)
#define g_far_shown (g_dg->g_far_shown)
#define g_custom_choice (g_dg->g_custom_choice)
#define g_unit_blinking (g_dg->g_unit_blinking)
#define g_icon_dx (g_dg->g_icon_dx)
#define g_icon_dy (g_dg->g_icon_dy)
#define g_pedia_list_word (g_dg->g_pedia_list_word)
#define g_pedia_list_cat (g_dg->g_pedia_list_cat)
#define g_pedia_list_idx (g_dg->g_pedia_list_idx)
#define g_popup_col0 (g_dg->g_popup_col0)
#define g_popup_col1 (g_dg->g_popup_col1)
#define g_popup_col2 (g_dg->g_popup_col2)
#define g_popup_col3 (g_dg->g_popup_col3)
#define g_popup_col4 (g_dg->g_popup_col4)
#define g_popup_edge_tr (g_dg->g_popup_edge_tr)
#define g_popup_edge_bl (g_dg->g_popup_edge_bl)
#define g_popup_text_color (g_dg->g_popup_text_color)
#define g_popup_text_hi (g_dg->g_popup_text_hi)
#define g_popup_text_alt (g_dg->g_popup_text_alt)
#define g_popup_text_shadow (g_dg->g_popup_text_shadow)
#define g_popup_1f52 (g_dg->g_popup_1f52)
#define g_check_mask (g_dg->g_check_mask)
#define g_popup_flags (g_dg->g_popup_flags)
#define g_popup_flags__u8 (*(uint8_t *)(g_dgroup + 0x1f56))   /* g_popup_flags, read as another type */
#define g_popup_x (g_dg->g_popup_x)
#define g_popup_y (g_dg->g_popup_y)
#define g_popup_tribe (g_dg->g_popup_tribe)
#define g_popup_dude (g_dg->g_popup_dude)
#define g_popup_nation (g_dg->g_popup_nation)
#define g_text_alt (g_dg->g_text_alt)
#define g_popup_palette (g_dg->g_popup_palette)
#define g_popup_help (g_dg->g_popup_help)
#define g_dialog_help_used (g_dg->g_dialog_help_used)
#define g_popup_defer_show (g_dg->g_popup_defer_show)
#define g_popup_tile (g_dg->g_popup_tile)
#define g_popup_tile__near_DosPort (*(near_ptr<DosPort> *)(g_dgroup + 0x1f6c))   /* g_popup_tile, read as another type */
#define g_king_anim (g_dg->g_king_anim)
#define g_dude_anim (g_dg->g_dude_anim)
#define g_popup_over_europe (g_dg->g_popup_over_europe)
#define g_popup_cur_font (g_dg->g_popup_cur_font)
#define g_popup_cur_font__far_DosFont__v1 (*(far_ptr<DosFont__v1> *)(g_dgroup + 0x1f9e))   /* g_popup_cur_font, read as another type */
#define g_popup_cur_font__far_void (*(far_ptr<void> *)(g_dgroup + 0x1f9e))   /* g_popup_cur_font, read as another type */
#define g_popup_heap_size (g_dg->g_popup_heap_size)
#define g_dialog_edit (g_dg->g_dialog_edit)
#define g_text_file (g_dg->g_text_file)
#define g_multi (g_dg->g_multi)
#define g_map_file (g_dg->g_map_file)
#define g_custom_map (g_dg->g_custom_map)
#define g_save_magic (g_dg->g_save_magic)
#define g_work_buf (g_dg->g_work_buf)
#define g_work_buf__far_i16 (*(far_ptr<int16_t> *)(g_dgroup + 0x23c6))   /* g_work_buf, read as another type */
#define g_pool_left (g_dg->g_pool_left)
#define g_pool_count (g_dg->g_pool_count)
#define g_load_error (g_dg->g_load_error)
#define g_palette_dest (g_dg->g_palette_dest)
#define g_load_dest (g_dg->g_load_dest)
#define g_ff_opens (g_dg->g_ff_opens)
#define g_ff_name (g_dg->g_ff_name)
#define g_io_hook_a (g_dg->g_io_hook_a)
#define g_io_hook (g_dg->g_io_hook)
#define g_exit_hook_a (g_dg->g_exit_hook_a)
#define g_exit_hook_b (g_dg->g_exit_hook_b)
#define g_err_level (g_dg->g_err_level)
#define g_dialog_key (g_dg->g_dialog_key)
#define g_screen (g_dg->g_screen)
#define g_log_opened (g_dg->g_log_opened)
#define g_sound_slot (g_dg->g_sound_slot)
#define g_switch_l (g_dg->g_switch_l)
#define g_sound_letter (g_dg->g_sound_letter)
#define g_snd_260a (g_dg->g_snd_260a)
#define g_sound_device (g_dg->g_sound_device)
#define g_snd_260e (g_dg->g_snd_260e)
#define g_snd_2610 (g_dg->g_snd_2610)
#define g_snd_2612 (g_dg->g_snd_2612)
#define g_snd_2614 (g_dg->g_snd_2614)
#define g_snd_2616 (g_dg->g_snd_2616)
#define g_tmp_tag (g_dg->g_tmp_tag)
#define g_keep_under (g_dg->g_keep_under)
#define g_2624 (g_dg->g_2624)
#define g_hot_x (g_dg->g_hot_x)
#define g_hot_y (g_dg->g_hot_y)
#define g_swap_wb (g_dg->g_swap_wb)
#define g_swap_name (g_dg->g_swap_name)
#define g_swap_slot (g_dg->g_swap_slot)
#define g_swap_used (g_dg->g_swap_used)
#define g_swap_rb (g_dg->g_swap_rb)
#define g_dos_low_set (g_dg->g_dos_low_set)
#define g_heap_low_set (g_dg->g_heap_low_set)
#define g_mem_trace (g_dg->g_mem_trace)
#define g_io_module (g_dg->g_io_module)
#define g_mem_request (g_dg->g_mem_request)
#define g_mem_avail (g_dg->g_mem_avail)
#define g_mem_heap (g_dg->g_mem_heap)
#define g_dos_first (g_dg->g_dos_first)
#define g_dos_low (g_dg->g_dos_low)
#define g_heap_first (g_dg->g_heap_first)
#define g_heap_low (g_dg->g_heap_low)
#define g_free_hook (g_dg->g_free_hook)
#define g_in_callback (g_dg->g_in_callback)
#define g_tick_ptr (g_dg->g_tick_ptr)
#define g_popup_font (g_dg->g_popup_font)
#define g_popup_font__far_DosFont__v1 (*(far_ptr<DosFont__v1> *)(g_dgroup + 0x268a))   /* g_popup_font, read as another type */
#define g_popup_font__far_void (*(far_ptr<void> *)(g_dgroup + 0x268a))   /* g_popup_font, read as another type */
#define g_text_color (g_dg->g_text_color)
#define g_text_color__u8 (*(uint8_t (*)[4])(g_dgroup + 0x269e))   /* g_text_color, read as another type */
#define g_ff_level (g_dg->g_ff_level)
#define g_26c9 (g_dg->g_26c9)
#define g_ff_type (g_dg->g_ff_type)
#define g_ff_implode (g_dg->g_ff_implode)
#define g_ff_explode (g_dg->g_ff_explode)
#define g_ff_implode_b (g_dg->g_ff_implode_b)
#define g_ff_explode_b (g_dg->g_ff_explode_b)
#define g_ff_explode_to_mem (g_dg->g_ff_explode_to_mem)
#define g_ff_explode_mem (g_dg->g_ff_explode_mem)
#define g_xms_ok (g_dg->g_xms_ok)
#define g_xms_off (g_dg->g_xms_off)
#define g_xms_entry (g_dg->g_xms_entry)
#define g_umb_arena_seg (g_dg->g_umb_arena_seg)
#define g_snd_recs (g_dg->g_snd_recs)
#define g_msg_w (g_dg->g_msg_w)
#define g_msg_h (g_dg->g_msg_h)
#define g_msg_x (g_dg->g_msg_x)
#define g_msg_y (g_dg->g_msg_y)
#define g_multi_a (g_dg->g_multi_a)
#define g_multi_count (g_dg->g_multi_count)
#define g_multi_b (g_dg->g_multi_b)
#define g_multi_pic (g_dg->g_multi_pic)
#define g_cycle_rgb (g_dg->g_cycle_rgb)
#define g_press_ticks (g_dg->g_press_ticks)
#define g_layout_x (g_dg->g_layout_x)
#define g_layout_y (g_dg->g_layout_y)
#define g_ai_repeat_unit (g_dg->g_ai_repeat_unit)
#define g_ai_repeat_count (g_dg->g_ai_repeat_count)
#define g_queue_tail (g_dg->g_queue_tail)
#define g_queue_head (g_dg->g_queue_head)
#define g_near_last_x (g_dg->g_near_last_x)
#define g_near_last_y (g_dg->g_near_last_y)
#define g_x_hi (Count<int8_t>{g_x_hi_native, (uint8_t *)g_x_hi_projected()}) /* a count: native (Count) */
#define g_y_hi (Count<int8_t>{g_y_hi_native, (uint8_t *)g_y_hi_projected()}) /* a count: native (Count) */
#define g_x_lo (g_dg->g_x_lo)
#define g_y_lo (g_dg->g_y_lo)
#define g_land_count (g_dg->g_land_count)
#define g_corner (g_dg->g_corner)
#define g_tmp_port (g_dg->g_tmp_port)
#define g_text_pool (g_dg->g_text_pool)
#define g_text_count (g_dg->g_text_count)
#define g_msg_text (g_dg->g_msg_text)
#define g_msg_due (g_dg->g_msg_due)
#define g_screen_port (g_dg->g_screen_port)
#define g_screen_port__MapRect (*(MapRect *)(g_dgroup + 0x2da8))   /* g_screen_port, read as another type */
#define g_feature_words (g_dg->g_feature_words)
#define g_feature_words__i16 (*(int16_t *)(g_dgroup + 0x2db0))   /* g_feature_words, read as another type */
#define g_misc_words (g_dg->g_misc_words)
#define g_custom_row_word (&g_misc_words[144])   /* g_misc_words[144] (DS:2eda) */
#define g_custom_choice_word ((int16_t (*)[3])&g_misc_words[148])   /* g_misc_words[148] (DS:2ee2) */
#define g_custom_title_word (g_misc_words[160])   /* g_misc_words[160] (DS:2efa) */
#define g_done_hint_word (g_misc_words[161])   /* g_misc_words[161] (DS:2efc) */
#define g_difficulty_title_word (g_misc_words[162])   /* g_misc_words[162] (DS:2efe) */
#define g_difficulty_sub_word (g_misc_words[163])   /* g_misc_words[163] (DS:2f00) */
#define g_difficulty_desc_word (&g_misc_words[165])   /* g_misc_words[165] (DS:2f04) */
#define g_nation_title_word (g_misc_words[170])   /* g_misc_words[170] (DS:2f0e) */
#define g_nation_sub_word (g_misc_words[171])   /* g_misc_words[171] (DS:2f10) */
#define g_nation_desc_word (&g_misc_words[173])   /* g_misc_words[173] (DS:2f14) */
#define g_terrain_rows (TerrainTable{})   /* the port's rows, projected into g_dg->g_terrain_rows; a row past them in the units' rows (FixedTable) */
#define g_units (UnitTable{})   /* the port's rows, projected into g_dg->g_units (NativeTable) */
#define g_unit_types (UnitTypeTable{})   /* the 1 MB's; type 24 (the game record's first bytes) through the address map (FixedTable) */
#define g_game (g_game_and_settlements.game)   /* the port's record, projected into g_dg->g_game */
#define g_nation_text (NationTextTable{})   /* the port's rows, projected into g_dg->g_nation_text; an entry outside them through the address map (FixedTable) */
#define g_nation_text__char ((char *)nation_text_rows())   /* g_nation_text (its native rows), read as another type */
#define g_order_letter (g_game_and_settlements.order_letter)   /* the port's, projected into g_dg->g_order_letter */
#define g_settlements (SettlementTable{})   /* the port's rows, projected into g_dg->g_settlements (NativeTable) */
#define g_tile_w (g_dg->g_tile_w)
#define g_tribes (TribeTable{})   /* the port's rows, projected into g_dg->g_tribes; an entry outside them through the address map (FixedTable) */
#define g_tribes__u8 ((uint8_t *)tribe_rows())   /* g_tribes (its native rows), read as another type */
#define g_colonies (ColonyTable{})   /* the port's rows, projected into g_dg->g_colonies (NativeTable) */
#define g_tile_h (g_dg->g_tile_h)
#define g_view_x0 (g_dg->g_view_x0)
#define g_map_scr_x (g_dg->g_map_scr_x)
#define g_map_scr_y (g_dg->g_map_scr_y)
#define g_view_y0 (g_dg->g_view_y0)
#define g_slide_port (g_dg->g_slide_port)
#define g_fast_ticks (g_dg->g_fast_ticks)
#define g_text_buf (g_dg->g_text_buf)
#define g_nation_name_word (g_dg->g_nation_name_word)
#define g_difficulty_words (g_dg->g_difficulty_words)
#define g_europe_port (g_dg->g_europe_port)
#define g_europe_port__MapRect (*(MapRect *)(g_dgroup + 0x839e))   /* g_europe_port, read as another type */
#define g_random_seed (g_dg->g_random_seed)
#define g_music_seed (g_dg->g_music_seed)
#define g_video_mode (g_dg->g_video_mode)
#define g_mouse_on (g_dg->g_mouse_on)
#define g_goods_value (g_dg->g_goods_value)
#define g_cur_nation_rec (g_dg->g_cur_nation_rec)
#define g_data_path (g_dg->g_data_path)
#define g_map_size (g_dg->g_map_size)
#define g_cursor_y (g_dg->g_cursor_y)
#define g_cursor_x (g_dg->g_cursor_x)
#define g_cur_colony_rec (ColonyRecRef{}) /* its 2 bytes in g_dg->g_cur_colony_rec (NearRecRef) */
#define g_view_cols (g_dg->g_view_cols)
#define g_view_rows (g_dg->g_view_rows)
#define g_gen_w (g_dg->g_gen_w)
#define g_gen_h (g_dg->g_gen_h)
#define g_gen_x (g_dg->g_gen_x)
#define g_gen_y (g_dg->g_gen_y)
#define g_view_pw (g_dg->g_view_pw)
#define g_view_ph (g_dg->g_view_ph)
#define g_map_file_name (g_dg->g_map_file_name)
#define g_map_cells (g_dg->g_map_cells)
#define g_plane0_port (g_dg->g_plane0_port)
#define g_plane1_port (g_dg->g_plane1_port)
#define g_plane2_port (g_dg->g_plane2_port)
#define g_plane3_port (g_dg->g_plane3_port)
#define g_region_size (g_dg->g_region_size)
#define g_coarse_grid_land (BlockGrid<uint8_t, g_coarse_grid_land_lo, g_coarse_grid_land_native>{}) /* the map's blocks (BlockGrid) */
#define g_coarse_grid_sea (BlockGrid<uint8_t, g_coarse_grid_sea_lo, g_coarse_grid_sea_native>{}) /* the map's blocks (BlockGrid) */
#define g_view_x1 (g_dg->g_view_x1)
#define g_view_y1 (g_dg->g_view_y1)
#define g_nations (NationTable{})   /* the port's rows, projected into g_dg->g_nations (FixedTable) */
#define g_nearest_unit_dist (g_dg->g_nearest_unit_dist)
#define g_foreign_owner (g_dg->g_foreign_owner)
#define g_nation_unit_count (CountArray<uint8_t, 4, g_nation_unit_count_projected, g_nation_unit_count_native>{}) /* a count: native (Count) */
#define g_combat_flags (g_dg->g_combat_flags)
#define g_terrain_defence (g_dg->g_terrain_defence)
#define g_combat_str (g_dg->g_combat_str)
#define g_nation_adjective (g_dg->g_nation_adjective)
#define g_tribe (g_dg->g_tribe)
#define g_nation_name (g_dg->g_nation_name)
#define g_cur_settlement_rec (SettlementRecRef{}) /* its 2 bytes in g_dg->g_cur_settlement_rec (NearRecRef) */
#define g_cur_settlement (g_dg->g_cur_settlement)
#define g_cur_tribe_rec (g_dg->g_cur_tribe_rec)
#define g_cur_tribe_nation (g_dg->g_cur_tribe_nation)
#define g_cur_tribe (g_dg->g_cur_tribe)
#define g_colony_drag_mode (g_dg->g_colony_drag_mode)
#define g_drag_moved (g_dg->g_drag_moved)
#define g_drag_armed (g_dg->g_drag_armed)
#define g_colony_blink_time (g_dg->g_colony_blink_time)
#define g_colony_hint_time (g_dg->g_colony_hint_time)
#define g_site_kind (g_dg->g_site_kind)
#define g_tile_colonists (g_dg->g_tile_colonists)
#define g_tile_units (g_dg->g_tile_units)
#define g_tile_noncarriers (g_dg->g_tile_noncarriers)
#define g_tile_first_unit (g_dg->g_tile_first_unit)
#define g_tile_sel (g_dg->g_tile_sel)
#define g_selected_colonist (g_dg->g_selected_colonist)
#define g_row_colonist (g_dg->g_row_colonist)
#define g_seed_base (g_dg->g_seed_base)
#define g_cell_claim (g_dg->g_cell_claim)
#define g_tile_tribe (g_dg->g_tile_tribe)
#define g_nearest_dist (g_dg->g_nearest_dist)
#define g_ocean_x (g_dg->g_ocean_x)
#define g_ocean_y (g_dg->g_ocean_y)
#define g_best_job_amount (g_dg->g_best_job_amount)
#define g_best_job_score (g_dg->g_best_job_score)
#define g_wanted_specialty (g_dg->g_wanted_specialty)
#define g_cargo_amount (g_dg->g_cargo_amount)
#define g_cur_colony_idx (g_dg->g_cur_colony_idx)
#define g_prod (g_dg->g_prod)
#define g_prod__i16 ((int16_t *)(g_dgroup + 0x8dc8))   /* g_prod, read as another type */
#define g_grid_marks (g_dg->g_grid_marks)
#define g_consumption (g_dg->g_consumption)
#define g_deficit (g_dg->g_deficit)
#define g_shortfall (g_dg->g_shortfall)
#define g_site_building (g_dg->g_site_building)
#define g_site_slot (g_dg->g_site_slot)
#define g_spec_recs (g_dg->g_spec_recs)
#define g_buildings (g_dg->g_buildings)
#define g_event_seed (g_dg->g_event_seed)
#define g_rank (g_dg->g_rank)
#define g_nation_land_strength (g_dg->g_nation_land_strength)
#define g_tribe_strength (g_dg->g_tribe_strength)
#define g_nation_region (g_dg->g_nation_region)
#define g_nation_region__u8 ((uint8_t *)(g_dgroup + 0x918c))   /* g_nation_region, read as another type */
#define g_tribe_region (g_dg->g_tribe_region)
#define g_unit_tally (CountArray2<uint8_t, 4, 0x13, g_unit_tally_projected, g_unit_tally_native>{}) /* a count: native (Count) */
#define g_nation_colony_count (CountArray<uint8_t, 4, g_nation_colony_count_projected, g_nation_colony_count_native>{}) /* a count: native (Count) */
#define g_cursor_visible (g_dg->g_cursor_visible)
#define g_color_cycle (g_dg->g_color_cycle)
#define g_color_cycle__i16 ((int16_t *)(g_dgroup + 0x929e))   /* g_color_cycle, read as another type */
#define g_cycle_delay (g_dg->g_cycle_delay)
#define g_cycle_colors (g_dg->g_cycle_colors)
#define g_cycle_due (g_dg->g_cycle_due)
#define g_timer_ticks (g_dg->g_timer_ticks)
#define g_cursor_port (g_dg->g_cursor_port)
#define g_key_handled (g_dg->g_key_handled)
#define g_resource_name (g_dg->g_resource_name)
#define g_area_down (g_dg->g_area_down)
#define g_action_word (g_dg->g_action_word)
#define g_area_now (g_dg->g_area_now)
#define g_value_word (g_dg->g_value_word)
#define g_attitude_word (g_dg->g_attitude_word)
#define g_attitudinal_word (g_dg->g_attitudinal_word)
#define g_pedia_word (g_dg->g_pedia_word)
#define g_cmisc_word (g_dg->g_cmisc_word)
#define g_ctitle_word (g_dg->g_ctitle_word)
#define g_colony_message_words (g_dg->g_colony_message_words)
#define g_eurolabel_word (g_dg->g_eurolabel_word)
#define g_route_label (g_dg->g_route_label)
#define g_woodtile_port (g_dg->g_woodtile_port)
#define g_parch_port (g_dg->g_parch_port)
#define g_opentile_port (g_dg->g_opentile_port)
#define g_nation_free_colonists (CountArray<uint8_t, 4, g_nation_free_colonists_projected, g_nation_free_colonists_native>{}) /* a count: native (Count) */
#define g_pop_by_nation (g_dg->g_pop_by_nation)
#define g_nation_population (g_dg->g_nation_population)
#define g_nation_cargo_capacity (g_dg->g_nation_cargo_capacity)
#define g_nation_ship_count (CountArray<uint8_t, 4, g_nation_ship_count_projected, g_nation_ship_count_native>{}) /* a count: native (Count) */
#define g_military_power (g_dg->g_military_power)
#define g_military_power__i16 ((int16_t *)(g_dgroup + 0x941c))   /* g_military_power, read as another type */
#define g_nation_armed_ships (CountArray<uint8_t, 4, g_nation_armed_ships_projected, g_nation_armed_ships_native>{}) /* a count: native (Count) */
#define g_ai_military_target (g_dg->g_ai_military_target)
#define g_nation_strength (g_dg->g_nation_strength)
#define g_specialty_tally (CountArray<uint8_t, 30, g_specialty_tally_projected, g_specialty_tally_native>{}) /* a count: native (Count) */
#define g_avg_colony_size (g_dg->g_avg_colony_size)
#define g_nation_ships_in_transit (CountArray<uint8_t, 4, g_nation_ships_in_transit_projected, g_nation_ships_in_transit_native>{}) /* a count: native (Count) */
#define g_europe_land_units (CountArray<uint8_t, 4, g_europe_land_units_projected, g_europe_land_units_native>{}) /* a count: native (Count) */
#define g_region_farmland (g_dg->g_region_farmland)
#define g_region_farmland__u8 ((uint8_t *)(g_dgroup + 0x945e))   /* g_region_farmland, read as another type */
#define g_region_settlements (CountArray<uint8_t, 16, g_region_settlements_projected, g_region_settlements_native>{}) /* a count: native (Count) */
#define g_nation_views (g_dg->g_nation_views)
#define g_region_unit_count (CountArray2<uint8_t, 4, 16, g_region_unit_count_projected, g_region_unit_count_native>{}) /* a count: native (Count) */
#define g_region_colony_count (CountArray2<uint8_t, 4, 16, g_region_colony_count_projected, g_region_colony_count_native>{}) /* a count: native (Count) */
#define g_region_population (g_dg->g_region_population)
#define g_leader_traits (g_dg->g_leader_traits)
#define g_leader_traits__DosLeaderFace ((DosLeaderFace *)(g_dgroup + 0x9566))   /* g_leader_traits, read as another type */
#define g_region_attack (g_dg->g_region_attack)
#define g_nation_region_strength (g_dg->g_nation_region_strength)
#define g_region_flags (g_dg->g_region_flags)
#define g_class (g_dg->g_class)
#define g_tribe_pop (g_dg->g_tribe_pop)
#define g_tribe_settlement_count (CountArray<uint8_t, 8, g_tribe_settlement_count_projected, g_tribe_settlement_count_native>{}) /* a count: native (Count) */
#define g_level (g_dg->g_level)
#define g_unclaimed_regions (g_dg->g_unclaimed_regions)
#define g_fathers (g_dg->g_fathers)
#define g_founding_word (g_dg->g_founding_word)
#define g_info_label (g_dg->g_info_label)
#define g_goods (g_dg->g_goods)
#define g_recruit (g_dg->g_recruit)
#define g_player_took_control (g_dg->g_player_took_control)
#define g_resource_value (g_dg->g_resource_value)
#define g_goods_name_word (g_dg->g_goods_name_word)
#define g_now (g_dg->g_now)
#define g_blink_due (g_dg->g_blink_due)
#define g_nation_abbrev (g_dg->g_nation_abbrev)
#define g_mission_word (g_dg->g_mission_word)
#define g_season_word (g_dg->g_season_word)
#define g_order_word (g_dg->g_order_word)
#define g_key (g_dg->g_key)
#define g_popup_input (g_dg->g_popup_input)
#define g_region_state (g_dg->g_region_state)
#define g_plans (g_dg->g_plans)
#define g_text_args (g_dg->g_text_args)
#define g_popup_number (g_dg->g_popup_number)
#define g_popup_number__i32 (*(int32_t *)(g_dgroup + 0x9cc8))   /* g_popup_number, read as another type */
#define g_mini_y (g_dg->g_mini_y)
#define g_mini_x (g_dg->g_mini_x)
#define g_pending_col (g_dg->g_pending_col)
#define g_pending_row (g_dg->g_pending_row)
#define g_name_slots (g_dg->g_name_slots)
#define g_name_slots__char ((char *)(g_dgroup + 0x9cd2))   /* g_name_slots, read as another type */
#define g_cur_nation (g_dg->g_cur_nation)
#define g_cur_route_rec (RouteRecRef{}) /* its 4 bytes in g_dg->g_cur_route_rec (FarRecRef) */
#define g_cur_route_stop (RouteStopRef{}) /* its 4 bytes in g_dg->g_cur_route_stop (FarRecRef) */
#define g_europe_selected_ship (g_dg->g_europe_selected_ship)
#define g_goods_drag_slot (g_dg->g_goods_drag_slot)
#define g_europe_ship_highlight (g_dg->g_europe_ship_highlight)
#define g_goods_drag_from_market (g_dg->g_goods_drag_from_market)
#define g_selected_goods (g_dg->g_selected_goods)
#define g_goods_drag_amount (g_dg->g_goods_drag_amount)
#define g_drag_target (g_dg->g_drag_target)
#define g_land_unit_count (g_dg->g_land_unit_count)
#define g_land_unit_index (g_dg->g_land_unit_index)
#define g_europe_pressed (g_dg->g_europe_pressed)
#define g_blink_time (g_dg->g_blink_time)
#define g_click_time (g_dg->g_click_time)
#define g_modal_active (g_dg->g_modal_active)
#define g_drag_mode (g_dg->g_drag_mode)
#define g_hover_area (g_dg->g_hover_area)
#define g_drag_goods (g_dg->g_drag_goods)
#define g_selection_active (g_dg->g_selection_active)
#define g_drag_unit (g_dg->g_drag_unit)
#define g_drag_from (g_dg->g_drag_from)
#define g_merc (g_dg->g_merc)
#define g_move_reason (g_dg->g_move_reason)
#define g_move_reason_unit (g_dg->g_move_reason_unit)
#define g_pop_blockaded (g_dg->g_pop_blockaded)
#define g_pop_besieged (g_dg->g_pop_besieged)
#define g_end_turn_y (g_dg->g_end_turn_y)
#define g_native_buy (g_dg->g_native_buy)
#define g_native_sell (g_dg->g_native_sell)
#define g_region_pop (g_dg->g_region_pop)
#define g_adjacent_colony_nation (g_dg->g_adjacent_colony_nation)
#define g_strategies (g_dg->g_strategies)
#define g_sketch (BlockGrid<int8_t, g_sketch_lo, g_sketch_native>{}) /* the map's blocks (BlockGrid) */
#define g_sketch__i8 ((int8_t *)(g_dgroup + 0x9faa))   /* g_sketch, read as another type */
#define g_colonies_with_room (CountArray<int8_t, 4, g_colonies_with_room_projected, g_colonies_with_room_native>{}) /* a count: native (Count) */
#define g_goods_wanted_prev (g_dg->g_goods_wanted_prev)
#define g_goods_wanted (g_dg->g_goods_wanted)
#define g_want_tools (g_goods_wanted[14])   /* g_goods_wanted[14] (DS:a0da) */
#define g_want_muskets (g_goods_wanted[15])   /* g_goods_wanted[15] (DS:a0db) */
#define g_cargo_pickups (g_dg->g_cargo_pickups)
#define g_region_unit_tally (g_dg->g_region_unit_tally)
#define g_grid_y (g_dg->g_grid_y)
#define g_grid_x (g_dg->g_grid_x)
#define g_rank_ids (g_dg->g_rank_ids)
#define g_cargo_captured (g_dg->g_cargo_captured)
#define g_combat_flags2 (g_dg->g_combat_flags2)
#define g_cur_route (g_dg->g_cur_route)
#define g_route_stop (g_dg->g_route_stop)
#define g_route_unit (g_dg->g_route_unit)
#define g_grid_depth (BlockGrid<uint8_t, g_grid_depth_lo, g_grid_depth_native>{}) /* the map's blocks (BlockGrid) */
#define g_near_depth (g_dg->g_near_depth)
#define g_path_result (g_dg->g_path_result)
#define g_queue_x (g_dg->g_queue_x)
#define g_queue_y (g_dg->g_queue_y)
#define g_far_start_x (g_dg->g_far_start_x)
#define g_far_start_y (g_dg->g_far_start_y)
#define g_terrain_colour (g_dg->g_terrain_colour)
#define g_cur_p1 (g_dg->g_cur_p1)
#define g_cur_p0 (g_dg->g_cur_p0)
#define g_cur_p3 (g_dg->g_cur_p3)
#define g_cur_x (g_dg->g_cur_x)
#define g_cur_y (g_dg->g_cur_y)
#define g_cur_px (g_dg->g_cur_px)
#define g_cur_py (g_dg->g_cur_py)
#define g_parity (g_dg->g_parity)
#define g_pedia_list_n (g_dg->g_pedia_list_n)
#define g_pedia_top (g_dg->g_pedia_top)
#define g_king_frame (g_dg->g_king_frame)
#define g_king_next_frame (g_dg->g_king_next_frame)
#define g_dialog_default (g_dg->g_dialog_default)
#define g_dialog_length (g_dg->g_dialog_length)
#define g_field (g_dg->g_field)
#define g_text_cursor (g_dg->g_text_cursor)
#define g_menu_sel (g_dg->g_menu_sel)
#define g_slot_ok (g_dg->g_slot_ok)
#define g_pool_ptr (g_dg->g_pool_ptr)
#define g_load_size (g_dg->g_load_size)
#define g_load_room (g_dg->g_load_room)
#define g_ff_work (g_dg->g_ff_work)
#define g_ff_work_size (g_dg->g_ff_work_size)
#define g_ff_out (g_dg->g_ff_out)
#define g_ff_out_left (g_dg->g_ff_out_left)
#define g_ff_in_left (g_dg->g_ff_in_left)
#define g_ff_in (g_dg->g_ff_in)
#define g_ff_dst_fp (g_dg->g_ff_dst_fp)
#define g_ff_dst_fp__i16 (*(int16_t *)(g_dgroup + 0xa638))   /* g_ff_dst_fp, read as another type */
#define g_ff_writer (g_dg->g_ff_writer)
#define g_ff_dst (g_dg->g_ff_dst)
#define g_ff_src_fp (g_dg->g_ff_src_fp)
#define g_ff_src_fp__i16 (*(int16_t *)(g_dgroup + 0xa642))   /* g_ff_src_fp, read as another type */
#define g_ff_reader (g_dg->g_ff_reader)
#define g_ff_src (g_dg->g_ff_src)
#define g_dos_low_saved (g_dg->g_dos_low_saved)
#define g_heap_low_saved (g_dg->g_heap_low_saved)
#define g_xms_version (g_dg->g_xms_version)
#define g_button_group (g_dg->g_button_group)
#define g_cargo_drag_flag (g_dg->g_cargo_drag_flag)
#define g_drag_source (g_dg->g_drag_source)
#define g_colony_drag_goods (g_dg->g_colony_drag_goods)
#define g_drag_amount (g_dg->g_drag_amount)
#define g_drag_slot (g_dg->g_drag_slot)
#define g_portrait_gap (g_dg->g_portrait_gap)
#define g_center_food (g_dg->g_center_food)
#define g_bells_extra (g_dg->g_bells_extra)
#define g_center_kind (g_dg->g_center_kind)
#define g_center_amount (g_dg->g_center_amount)
#define g_fish_food (g_dg->g_fish_food)
#define g_depletion_rolls (g_dg->g_depletion_rolls)
#define g_cur_colony_is_players (g_dg->g_cur_colony_is_players)
#define g_msg_seen (g_dg->g_msg_seen)
#define g_colonies_besieged (Count<uint8_t>{g_colonies_besieged_native, (uint8_t *)g_colonies_besieged_projected()}) /* a count: native (Count) */
#define g_colonies_blockaded (Count<uint8_t>{g_colonies_blockaded_native, (uint8_t *)g_colonies_blockaded_projected()}) /* a count: native (Count) */
#define g_garrisoned_regions (g_dg->g_garrisoned_regions)
#define g_route_editing (g_dg->g_route_editing)
#define g_vis_mask (g_dg->g_vis_mask)
#define g_sq_feat (g_dg->g_sq_feat)
#define g_sq_site (g_dg->g_sq_site)
#define g_sq_terr (g_dg->g_sq_terr)
#define g_sq_class (g_dg->g_sq_class)
#define g_coast_count (g_dg->g_coast_count)
#define g_range_lo (g_dg->g_range_lo)
#define g_range_hi (g_dg->g_range_hi)
#define g_coast_mask (g_dg->g_coast_mask)

// clang-format on
#endif
