/* europe/europe.h -- Europe: the dock, the market, the King.
 *
 * The functions src/game/europe/ defines, by file, in the order of their definitions. C linkage:
 * the tests call the port's functions by their names. */
#ifndef GAME_EUROPE_H
#define GAME_EUROPE_H
// clang-format off: one declaration per line, the table the tools read
#include "records.h"
extern "C" {

/* europe/europe.cpp */
void set_europe(int16_t n);
int16_t europe_ask_price(int16_t goods);
int16_t europe_bid_price(int16_t goods);
void europe_adjust_prices(int16_t reset, int16_t only);
int16_t boycott(int16_t goods);
int16_t num_cargo_vessels(int16_t *damaged);
int16_t nth_europe_vessel(int16_t n);
int16_t nth_land_unit(int16_t n);
int16_t unit_from_docks(int16_t code);
void reset_europe_units(void);
void compute_europe_parameters(void);
void europe_restore(int16_t x, int16_t y, int16_t w, int16_t h);
void europe_load_backdrop(void);
void europe_label_cargo(int16_t goods);
void europe_draw_title(int16_t refresh);
void europe_draw_market(int16_t refresh);
void get_transit_loc(int16_t idx, int16_t base_x, int16_t count3, int16_t extra, int16_t *tier, int16_t *x, int16_t *y, int16_t *w, int16_t *size);
void europe_draw_transit_unit(int16_t u, int16_t base_x, int16_t count3, int16_t extra, int16_t *n, int16_t colour);
void compute_europe_cargo_box(int16_t i, int16_t *x, int16_t *y, int16_t *w, int16_t *h);
void europe_draw_ships(int16_t redraw);
void europe_draw_inbound(int16_t refresh);
void europe_draw_outbound(int16_t refresh);
void europe_draw_transit(int16_t refresh);
void get_unit_loc(int16_t index, int16_t x, int16_t *band, int16_t *pos, int16_t *row_y, int16_t *w, int16_t *h);
void europe_draw_land_unit(int16_t u, int16_t x, int16_t *n, int16_t colour);
void europe_draw_units(int16_t refresh);
void europe_button_size(int16_t word, int16_t *w, int16_t *y, int16_t *h);
int16_t europe_draw_button(int16_t word, int16_t x, int16_t y, int16_t flags);
void europe_draw_buttons(int16_t refresh);
void draw_europe_screen(void);
void europe_screen_draw(void);
void europe_reload_screen(void);
void europe_blink(void);
void europe_change_mode(void);
void europe_activate_message(int16_t kind, int32_t ms);
void europe_message(int16_t i);
void europe_error(int16_t word, int32_t ms);
void europe_market_message(int16_t goods, int16_t price, int16_t buy, int16_t qty);
int16_t europe_mouse_area(void);
void europe_pick_goods(int16_t goods, int16_t amount);
void europe_unit_message(int16_t u, int16_t what);
void europe_drag_port_ship(int16_t u, int16_t what);
void europe_drag_transit_ship(int16_t u, int16_t what);
void europe_drop(void);
void market_price_rise(int16_t goods);
void market_price_fall(int16_t goods);
int16_t cargo_diff_adjust(int16_t amount);
void traffic_from_europe(int16_t good, int16_t amount);
void traffic_to_europe(int16_t good, int16_t amount);
int16_t cargo_from_europe(int16_t unit, int16_t good, int16_t want);
int16_t cargo_to_europe(int16_t unit, int16_t slot, int16_t sell_max);
void europe_clear_big(void);
void europe_big_newline(void);
void europe_show_big(void);
int16_t attempt_cargo_from_europe(int16_t u, int16_t goods, int16_t allowed, int16_t ask);
int16_t attempt_cargo_to_europe(int16_t unit, int16_t goods, int16_t ask);
int16_t attempt_europe_ship2ship(int16_t from, int16_t to, int16_t slot, int16_t ask);
void attempt_to_set_sail(int16_t ship);
void europe_click_ship(int16_t unit, int16_t in_port);
int16_t free_boycott(int16_t good);
void europe_mouse_ships(void);
void europe_mouse_cargo(void);
void europe_mouse_dock(void);
void europe_mouse_transit(int16_t region);
void europe_mouse_market(void);
void europe_select_unit(void);
void europe_click_unit(void);
void europe_mouse_units(void);
void raise_taxes(char *key, int16_t delta);
void europe_recruit_any(void);
void king_grant_funds(void);
void king_adjust_tax(void);
void king_welcome(void);
void king_meeting(void);
uint8_t fill_docks(int16_t from_pool);
void europe_recruit(int16_t youth, int16_t choose);
void europe_purchase(void);
void europe_mouse_buttons(void);
void europe_mouse_exit(void);
void europe_mouse(void);
void europe_key(int16_t key);
void europe_poll_mouse(void);
void europe_show(int16_t nation, int16_t unit);
int16_t europe_religious_threshold(int16_t nation, int16_t *rate);
void europe_new_wars(void);
int16_t europe_new_taxes(void);
void europe_new_turn(int16_t nation);
void europe_init(void);

/* europe/voyages.cpp */
int16_t get_voyage_delay(int16_t u, int16_t tile_x, int16_t unused1);
void send_unit_to_europe(void);
void set_course_for_europe(int16_t u);
void set_course_for_new_world(int16_t unit);
void transit_class(int16_t from, int16_t to);
int16_t square_ok(int16_t u, int16_t x, int16_t y);
int16_t exact_start_square(int16_t x, int16_t y);
void stack_to_board(int16_t u);
void arrivals_to_mapboard(void);
void process_off_board_ships(void);
}
// clang-format on
#endif
