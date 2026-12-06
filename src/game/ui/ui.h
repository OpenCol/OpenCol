/* ui/ui.h -- menus, popups, dialogs, input.
 *
 * The functions src/game/ui/ defines, by file, in the order of their definitions. C linkage:
 * the tests call the port's functions by their names. */
#ifndef GAME_UI_H
#define GAME_UI_H
// clang-format off: one declaration per line, the table the tools read
#include "records.h"
extern "C" {

/* ui/drag.cpp */
void drag_stop(int16_t n, void *sheet);
void drag_start(int16_t icon, int16_t shadow, IconSheet__v1 *sheet);

/* ui/human_input.cpp */
void land_ho(void);
void check_tut(void);
void site_routine(void);
void strategy_routine(void);
void test_routine(void);
void GameBrains_SetViewMode(void);
void check_for_colonist(int16_t u, int16_t *is_colonist, int16_t *is_pioneer);
void MainWin_CheckMenuItems(void);
int16_t GameBrains_EndUnitTurn(int16_t force);
void set_zoom(int16_t z);
void orders_wait(void);
void orders_hold(void);
void clear_selected_orders(void);
void orders_overboard(void);
void orders_sentry(void);
void orders_fortify(void);
void orders_clear(void);
void orders_road(void);
void orders_europe(void);
void orders_build(void);
void orders_load(void);
void orders_unload(void);
void orders_disband(void);
int16_t orders_activate(int16_t x, int16_t y);
void orders_port(void);
void orders_route(void);
void map_frames(void);
void memory_check(void);
void find_city(void);
void game_menu_options(void);
void game_colony_options(void);
void game_menu_sound(void);
void game_menu_music(void);
void game_menu_debug(void);
void menu_command(int16_t cmd);
int16_t map_key(void);
int16_t unit_mode_key(void);
int16_t view_mode_key(void);
int16_t mouse_area(void);
void cursor_reset(int16_t n);
void cursor_arrow(void);
int16_t map_mouse(void);
void mini_mouse(void);
int16_t status_click(void);
int16_t mouse_dispatch(void);
void human_input(void);
void process_active_unit(void);
void human_turn(void);

/* ui/input.cpp */
int16_t shift_key(void);
void clear_screen(void);
int16_t get_key(void);
int16_t wait_for_key(void);
void flush_keys(void);
int16_t mouse_in_rect(int16_t x, int16_t y, int16_t w, int16_t h);
int16_t wrap_index(int16_t i, int16_t n);
void cycle_install(void);
void demo_slide(int16_t n);
void build_quiet(int16_t on);
int16_t build_check(void);
int16_t mouse_in_box(int16_t x0, int16_t y0, int16_t x1, int16_t y1);
void input_reset(void);
void poll_input(int16_t flag);
void sync_frame(int16_t a, int16_t hold);
int16_t key_ready(void);
int16_t key_get(void);
void key_flush(void);
int16_t alt_letter(int16_t key);

/* ui/menus.cpp */
int16_t menu_font_height(DosFont *f);
void menu_style_init(MenuStyle *st, DosFont *font, int16_t spacing, int16_t color, int16_t hi, int16_t alt);
void menu_fill_rect(int16_t x, int16_t y, int16_t w, DosPort port, int16_t h, int16_t a, int16_t b, int16_t c, char color, char color2, int16_t d, int16_t e);
int16_t menu_text_width(MenuStyle *st, char *s);
int16_t menu_draw_text(MenuStyle *st, char *s, int16_t x, int16_t y, int16_t hilite);
int16_t menu_hotkey_of(uint8_t *s);
Menu *menu_create(int16_t size, DosFont *font);
MenuSub *menu_find_submenu(Menu *m, int16_t id);
MenuItem *menu_find_item(Menu *m, int16_t id);
void menu_hide_item(Menu *m, int16_t id, int16_t on);
void menu_item_disable(Menu *m, int16_t id, int16_t on);
void menu_enable_all(Menu *m);
void menu_item_hide(Menu *m, int16_t id, int16_t on);
void menu_show_all(Menu *m);
MenuSub *menu_add_submenu(Menu *m, char *name, int16_t id, int16_t right);
MenuItem *menu_add_item(Menu *m, int16_t sub_id, char *name, int16_t id);
void menu_draw_bar(Menu *m, MenuSub *sel, int16_t update);
void menu_sub_rect(MenuSub *sub, int16_t *px, int16_t *py, int16_t *pw, int16_t *ph, int16_t *ix, int16_t *iy);
void menu_draw_drop(MenuSub *sub, MenuItem *sel);
void menu_open(MenuSub *sub);
int16_t menu_poll(Menu *m, int16_t mode);
int16_t menu_key(Menu *m, int16_t key);
int16_t menu_hotkey(Menu *m, int16_t key);
void menu_load_colors(void);

/* ui/messages.cpp */
void message_colors(int16_t kind, int16_t *fg, int16_t *bg);
void message_wait(void);
void CancelMessage(int16_t redraw);
void AddStringToMessage(char *s);
void AddToMessage(int16_t word);
void AddNumberToMessage(int16_t n);
void AddLongToMessage(int32_t n);
void AddBucksToMessage(int32_t n);
void BackspaceMessage(void);
void ActivateMessage(int16_t kind, int32_t duration);
int16_t message_shown(void);
void set_message_area(int16_t x, int16_t y, int16_t w, int16_t h);
void DrawAnyMessage(int16_t update, char *s);
void ActivateAnyMessage(int16_t kind, int32_t duration);

/* ui/popups.cpp */
void popup_set_dude_name(char *name, DosPopup *p);
void popup_dude_tribe(DosPopup *p);
void popup_dude_ms(DosPopup *p);
void popup_dude_myr(DosPopup *p);
void popup_load_dude(DosPopup *p);
void popup_fill(int16_t x, int16_t y, int16_t w, DosPort port, int16_t h, int16_t sx, int16_t sy, int16_t c, char color, char color2, int16_t d, int16_t e);
void set_name_slot(int16_t slot, char *s);
void popup_say(int16_t slot, int16_t word);
void popup_country(int16_t slot, int16_t flag, int16_t nation);
void set_text_arg_l(int16_t slot, int32_t v);
void style_init(TextStyle *st, DosFont *font, int16_t spacing, int16_t color, int16_t hi_color, int16_t alt_color, int16_t shadow, int16_t ca);
int16_t style_text_width(TextStyle *st, char *s);
void style_color(int16_t hi, int16_t alt, TextStyle *st);
int16_t style_draw_text(int16_t x, int16_t y, int16_t flags, TextStyle *st, char *s);
int16_t hotkey_of(uint8_t *s);
DosPopup *popup_create(int16_t size, DosFont *font);
DosItem * Popup_find_item(int16_t key, DosPopup *p);
void Popup_grey(DosPopup *p, int16_t key, int16_t on);
void Popup_hilite(DosPopup *p, int16_t key, int16_t on);
void popup_ungrey_all(DosPopup *p);
int16_t Popup_get_value(DosPopup *p, int16_t key);
void Popup_set_value(DosPopup *p, int16_t key, int16_t v);
void Popup_set_active(DosPopup *p, int16_t key);
DosItem *Popup_item(DosPopup *p, char *s, int16_t key);
DosItem *Popup_check(DosPopup *p, char *s, int16_t key, int16_t on);
void Popup_set_width(DosPopup *p, int16_t w);
DosLine *Popup_string(DosPopup *p, char *s);
DosEdit *Popup_edit(DosPopup *p, char *label, char *init, int16_t len);
int16_t font_height(DosFont *c);
DosSprite *Popup_sprite(DosPopup *p, IconSheet *sheet, int16_t idx, char *label, int16_t key);
DosAttach *popup_attach(DosPopup *p, void *a, int16_t b);
int16_t popup_draw_line(int16_t x, int16_t y, DosPopup *p, char *s);
int16_t popup_wrap_lines(int16_t draw, DosPopup *p);
int16_t popup_layout(DosPopup *p);
void popup_show(DosPopup *p);
void popup_draw_help(DosPopup *p);
void popup_draw_dude(DosPopup *p);
void popup_draw_items(int16_t full, DosPopup *p);
void popup_draw_edits(int16_t full, DosPopup *p);
void popup_draw_sprites(int16_t labels, int16_t full, int16_t hilite, DosPopup *p);
void popup_frame(DosPopup *p, int16_t x, int16_t y, int16_t w, int16_t h);
int16_t popup_draw(DosPopup *p);
void popup_select_sprite(DosPopup *p, DosSprite *spr);
int16_t Popup_exec(DosPopup *p);
void popup_font(DosFont *font, int16_t size);
void expand_text_template(char *src, char *dst);
DosPopup * text_dialog_plain(char *txt, char *key, int16_t sel);
int16_t ask_text_resource(char *file, char *key, int16_t sel);
void check_mask_reset(void);
void set_flag_bit(int16_t bit, int16_t on);
int16_t test_check_mask(int16_t n);
int16_t show_text_dialog(char *key);
void begin_menu_page(int16_t page); /* opencol: the page of its main menu (game.cpp) */
int16_t game_text_dialog(char *key, int16_t sel);
int16_t popi(char *key, int16_t tribe);
int16_t text_dialog_tribe(char *key, int16_t sel, int16_t tribe);
int16_t popk(char *key);
int16_t popm(char *key, int16_t dude);
int16_t text_dialog_dude(char *key, int16_t sel, int16_t dude);
int16_t text_dialog_sel(char *key, int16_t nation);
int16_t text_dialog_nation(char *key, int16_t sel, int16_t nation);
void popup_next_bare(void);
int16_t popup_ask(char *txt, char *key, char *dflt, int16_t max);
int16_t popup_ask_number(char *txt, char *key, int16_t dflt);
void popup_load_colors(void);

/* ui/text.cpp */
void space_string(char *buf);
void spacer(char *buf, int16_t n);
void comma_string(char *buf);
void colon_string(char *buf);
void period_string(char *buf);
void percent_string(char *buf);
void open_string(char *buf);
void close_string(char *buf);
void lbrace_string(char *buf);
void rbrace_string(char *buf);
void plus_string(char *buf);
void minus_string(char *buf);
void times_string(char *buf);
void say_string(char *buf, int16_t word);
void say_string_hilite(char *buf, int16_t word);
void say_number(char *s, int16_t number);
void say_binary(char *s, int16_t number);
void say_long(char *s, int32_t number);
void say_bucks(char *s, int32_t number);
int16_t text_width_far(char *s);
int16_t text_width_big(char *s);
int16_t draw_string_plain(char *s, int16_t x, int16_t y);
int16_t draw_string(char *s, int16_t x, int16_t y, int16_t color);
int16_t draw_string_right(char *s, int16_t x, int16_t y, int16_t color);
void draw_centered(char *s, int16_t x, int16_t w, int16_t y, int16_t color);
void big_text_plain(char *s, int16_t x, int16_t y);
void big_text_color(char *s, int16_t x, int16_t y, int16_t color, int16_t shadow);
int16_t big_text_at(char *s, int16_t x, int16_t y, int16_t color, int16_t shadow);
void big_text(char *s, int16_t x, int16_t w, int16_t y, int16_t color, int16_t shadow);
void say_terrain(char *buf, int16_t t);
}

#define POPUP_EXEC Popup_exec
// clang-format on
#endif
