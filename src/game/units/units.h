/* units/units.h -- units: orders, moves, pathing, trade routes.
 *
 * The functions src/game/units/ defines, by file, in the order of their definitions. C linkage:
 * the tests call the port's functions by their names. */
#ifndef GAME_UNITS_H
#define GAME_UNITS_H
// clang-format off: one declaration per line, the table the tools read
#include "records.h"
extern "C" {

/* units/fake_units.cpp */
void make_fake_type(int16_t icon, int16_t strength);
int16_t make_fake_unit(int16_t icon, int16_t x, int16_t y, int16_t owner, int16_t strength);
int16_t make_fake_unit_2(int16_t kind, int16_t tile_x, int16_t tile_y, int16_t owner);
void blow_fake_unit(void);

/* units/move.cpp */
void move_unit(int16_t u, int16_t x, int16_t y);
void move_a_unit(int16_t u, int16_t dir);

/* units/move_rules.cpp */
int16_t cargo_check(int16_t u, int16_t need, int16_t last_ship);
int16_t move_is_legal(int16_t u, int16_t x, int16_t y);
int16_t execute_move_unit(int16_t dx, int16_t dy);

/* units/orders.cpp */
void get_colony_name(int16_t nation, char *out);
int16_t buy_this(int16_t kind, int16_t nation, int16_t x, int16_t y);
void use_tools(int16_t u);
void perform_orders_clear(int16_t u);
void perform_orders_road(int16_t u);
void perform_orders_build(int16_t u);
void perform_orders_move_to(int16_t u);
int16_t ocean_tile_yield(int16_t x, int16_t y);
void perform_orders_fortify(int16_t u);
int16_t in_port(int16_t u, int16_t colony);
void perform_orders_route(int16_t u, int16_t at_stop);
int16_t perform_orders_unload(int16_t u, int16_t in_europe);
int16_t perform_orders_load(int16_t u);

/* units/passengers.cpp */
int16_t passenger_ship(int16_t u);
void passenger_set(int16_t u, int16_t ship);
int16_t passenger_room(int16_t ship);
int16_t passenger_of_pass(int16_t u, int16_t ship, int16_t x, int16_t y, int16_t pass);
void passengers_gathered(int16_t ship, int16_t x, int16_t y);
void passengers_moving(int16_t u, int16_t x, int16_t y);
void passenger_boarded(int16_t u);
void passengers_work_out(void);
int16_t ship_passengers(int16_t ship, int16_t *list);
void passengers_loading(void);
void passengers_loaded(void);

/* units/planting.cpp: the rule option pioneers-plant-forest (rules.h) */
int16_t unit_planting(int16_t u);
void unit_planting_set(int16_t u, int16_t planting);
int16_t plant_forest_land(int16_t x, int16_t y);
void perform_orders_plant(int16_t u);
void orders_plant(void);
int plant_forest_key(int16_t key);

/* units/pathing.cpp */
int16_t get_valid_square(int16_t corner_x, int16_t y0, int16_t *px, int16_t *py, int16_t want);
int16_t which_move(int16_t dx, int16_t dy);
int16_t close_move(int16_t x, int16_t y, int16_t limit);
int16_t move_dist(int16_t tx, int16_t ty, int16_t x, int16_t y, int16_t want, int16_t limit);
int16_t find_4(int16_t x, int16_t y, int16_t want);
int16_t far_move(int16_t sx, int16_t sy, int16_t tx, int16_t ty);
int16_t move_to(int16_t u);

/* units/trade_routes.cpp */
void set_dest(int16_t n);
void set_route(int16_t i);
char *dest_name(int16_t n);
int16_t valid_port(int16_t colony, int16_t unit);
int16_t ask_port(int16_t unit, int16_t cur, int16_t mark_here, int16_t offer_extra);
char *orders_pointer(int16_t i);
int16_t get_num_orders(int16_t high);
void set_num_orders(int16_t high, int16_t count);
int16_t get_order(int16_t slot);
void set_order(int16_t i, int16_t goods);
void new_dest(int16_t colony);
void kill_dest(int16_t idx);
void route_remove(int16_t idx);
int16_t route_get(int16_t kind, int16_t cur, char *title);
int16_t dest_get(int16_t cur);
void route_draw(void);
void route_name(void);
int16_t choose_cargo(char *title);
void route_order(int16_t side);
void route_box_parse(void);
void route_click(void);
void route_edit(int16_t r);
void route_create(void);
void route_delete(void);

/* units/units.cpp */
int16_t top_unit(int16_t u);
int16_t bottom_unit(int16_t u);
int16_t next_unit(int16_t u);
int16_t top_unit_in_square(int16_t x, int16_t y);
int16_t nth_in_chain(int16_t u, int16_t n);
int16_t place_in_stack(int16_t u);
int16_t nth_noncarrier_in_chain(int16_t u, int16_t n);
int16_t unit_chain_count(int16_t u);
int16_t count_units_of_type(int16_t u, uint8_t type);
void pick_up_unit(int16_t u);
void put_down_unit(int16_t u, int16_t x, int16_t y);
void relocate_unit(int16_t u, int16_t x, int16_t y);
void move_to_top(int16_t u);
void move_to_bottom(int16_t u);
void relocate_stacked_units(int16_t u, int16_t x, int16_t y);
void unit_swap_links(int16_t unit_a, int16_t unit_b);
void sort_stack_by_class(int16_t u, int16_t by_role);
int16_t master_unit_in_stack(int16_t u);
uint8_t move_rate(int16_t u);
int16_t create_unit(int16_t type, int16_t nation, int16_t x, int16_t y);
void delete_unit(int16_t u);
void unit_activate(int16_t u);
void unspot_unit(int16_t u);
void unspot_stack(int16_t u);
void spot_unit(int16_t u, int16_t n);
void spot_stack(int16_t u, int16_t nation);
int16_t zoc_4(int16_t x, int16_t y, int16_t nation);
int16_t zoc_1(int16_t x, int16_t y, int16_t nation);
int16_t zoc_2(int16_t x, int16_t y, int16_t nation);
int16_t zoc(int16_t x, int16_t y, int16_t n);
int16_t in_view(int16_t x, int16_t y, int16_t nation);
void additional_spotting(int16_t u, int16_t bits);
int16_t get_spotting(int16_t x, int16_t y, int16_t nation);
void possibly_spot_stack(int16_t u);
void set_owner(int16_t u, int16_t owner);
int16_t stack_check(int16_t u, int16_t kind);
int16_t get_unit_region(int16_t u);
void kill_stack(int16_t u);
int16_t get_unit_route(int16_t u);
void set_unit_route(int16_t u, int16_t n);
int16_t get_unit_dest(int16_t u);
void set_unit_dest(int16_t u, int16_t n);
int16_t is_horse(int16_t u);
int16_t is_armed(int16_t u);
int16_t find_orphan_cargo_units(int16_t u);
void stack_ship(int16_t s);
int16_t any_ship_in_stack(int16_t u);
void issue_stack_orders(int16_t u, int16_t orders);
void stack_units(int16_t u);
int16_t unit_is_active(int16_t u);
int16_t enemy_is_active(int16_t u);
int16_t unit_special_active(int16_t u);
int16_t get_next_active_unit(int16_t unit);
int16_t find_my_close_unit(uint8_t nation, int16_t skip, int16_t x, int16_t y);
void end_unit_turn(int16_t u);
}
// clang-format on

/* The unit record read in the game's words: each accessor is the expression it names, reading the
 * same fields, and u is any index g_units[] takes. */
#include "dgroup.h"
#include "game.h"

/* the nation that owns unit u: the low nibble of its flags */
static inline uint8_t unit_nation(long u)
{
    return (uint8_t)(g_units[u].flags & UNIT_NATION_MASK);
}

/* unit u is a ship: a caravel up to a man-o'-war */
static inline bool unit_is_ship(long u)
{
    return g_units[u].type >= UNIT_SHIP_FIRST && g_units[u].type <= UNIT_SHIP_LAST;
}

/* unit u's type record: its name, strengths, moves, holds */
static inline UnitType &unit_type_of(long u)
{
    return g_unit_types[g_units[u].type];
}
#endif
