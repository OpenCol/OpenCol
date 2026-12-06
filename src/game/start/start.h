/* start/start.h -- starting, loading and saving a game.
 *
 * The functions src/game/start/ defines, by file, in the order of their definitions. C linkage:
 * the tests call the port's functions by their names. */
#ifndef GAME_START_H
#define GAME_START_H
// clang-format off: one declaration per line, the table the tools read
#include "records.h"
extern "C" {

/* start/game.cpp */
int16_t choose_file(char *file, char *key, char *pattern, char *out);
void popup_colours_game(void);
void popup_colours_plain(void);
int16_t save_game(char *name);
int16_t read_save_header(char *name, GameState *game, NationText *text);
int16_t load_game_file(char *name);
int16_t load_saved_game(char *name, int16_t tell); /* opencol: main_menu.cpp */
int16_t get_game_options(void);
void load_terrain(int16_t row);
void setup_building(int16_t i, int16_t prev_level, int16_t prereq2, int16_t next_level, int16_t family);
void setup_purchase(int16_t a, int16_t type, int16_t price, int16_t amount, int16_t d, int16_t i);
void init_data(void);
void load_data(void);
void KingRoom(int16_t scene, int16_t mode, char *msg);
void KingHowdy(void);
int16_t start_new_game(int16_t america);
void enter_game_screen(void);
void enter_plain_screen(void);
int16_t begin_game(void);
void palette_refresh(void);
void game_main(void);

/* start/main_menu.cpp */
int16_t create_main_menu(void);
void *tiles_load(char *name);
int16_t load_terrain_tiles(void);
void save_name(char *s, int16_t slot);
void demo_stop(int16_t n);
DosPopup__v1 *build_slot_menu(char *title, int16_t count);
int16_t save_game_dialog(void);
int16_t load_game_dialog(void);

/* start/setup_screens.cpp */
void custom_cell_xy(int16_t row, int16_t col, int16_t *x, int16_t *y);
void custom_draw_cell(int16_t row, int16_t col);
void custom_draw_screen(void);
int16_t customize(void);
void difficulty_cell_xy(int16_t n, int16_t *x, int16_t *y);
void difficulty_draw_cell(int16_t n);
void difficulty_draw_screen(void);
int16_t set_difficulty(void);
void nation_cell_xy(int16_t n, int16_t *x, int16_t *y);
void nation_draw_cell(int16_t n);
void nation_draw_screen(void);
int16_t set_nation(void);

/* start/startup.cpp */
void startup_nop(void);
int16_t skip_to_char(char **pp, char c);
void parse_switch(char **pp, char *prog);
void load_config(void);
void viceroy_main(int16_t argc, char **argv);

/* start/version.cpp */
void set_version_slots(void);
}
// clang-format on
#endif
