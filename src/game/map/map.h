/* map/map.h -- the map: memory, generation, terrain, continents.
 *
 * The functions src/game/map/ defines, by file, in the order of their definitions. C linkage:
 * the tests call the port's functions by their names. */
#ifndef GAME_MAP_H
#define GAME_MAP_H
// clang-format off: one declaration per line, the table the tools read
#include "records.h"
extern "C" {

/* map/continents.cpp */
int16_t map_find_continents(void);

/* map/exploration.cpp */
void explore_map_square(int16_t x, int16_t y, int16_t nation, int16_t flag);
void coronado_colony(int16_t colony, int16_t nation);
void explore_around_square(int16_t x, int16_t y, int16_t nation, int16_t radius, int16_t is_ship);
void explore_area(int16_t u, int16_t radius);
void explore_square(int16_t u);

/* map/generate.cpp */
int16_t generate_per_area(int32_t n);
int16_t generate_per_width(int32_t n);
void bloop(int16_t x, int16_t y);
void blob(int16_t x, int16_t y);
void blob2(int16_t x, int16_t y);
void island(int16_t x, int16_t y);
void elevate(int16_t pick_land);
int16_t ocean(int16_t x, int16_t y);
void do_rivers(void);
void generate_new_world(int16_t *at_x);
void build_map(int16_t loaded);
void build_map_block(void);
int16_t map_generate_for_editor(const int16_t *choice, uint8_t *terrain, uint8_t *continent, int16_t w, int16_t h);

/* map/geometry.cpp */
int16_t minimax(int16_t value, int16_t lo, int16_t hi);
void swap(int16_t *a, int16_t *b);
int16_t xy_dist(int16_t dx, int16_t dy);
int16_t map_dist(int16_t x1, int16_t y1, int16_t x2, int16_t y2);
int16_t xy_dist_max(int16_t dx, int16_t dy);
int16_t map_dist_max(int16_t x1, int16_t y1, int16_t x2, int16_t y2);
int16_t bearing_adjacent(int16_t a, int16_t b);

/* map/lost_city.cpp */
void lost_city_exploration(int16_t unit, int16_t x, int16_t y);

/* map/map.cpp */
int16_t on_map(int16_t x, int16_t y);
int16_t near_enough(int16_t dx, int16_t dy, int16_t mode);
int16_t on_screen(int16_t x, int16_t y);
uint8_t *map_loc(int16_t x, int16_t y);
uint8_t map_get(int16_t x, int16_t y);
uint8_t *feature_loc(int16_t x, int16_t y);
uint8_t feature_get(int16_t x, int16_t y);
void feature_set(int16_t x, int16_t y, int16_t mask, int16_t on);
uint8_t *continent_loc(int16_t x, int16_t y);
uint8_t continent_get(int16_t x, int16_t y);
uint8_t continent_at(int16_t x, int16_t y);
void continent_set(int16_t x, int16_t y, int16_t c);
char owner_of(int16_t x, int16_t y);
void owner_set(int16_t x, int16_t y, int16_t n);
int16_t land_region_at(int16_t x, int16_t y);
uint8_t *site_loc(int16_t x, int16_t y);
uint8_t site_get(int16_t x, int16_t y);
int16_t is_unit(int16_t x, int16_t y);
int16_t is_colony(int16_t x, int16_t y);
int16_t is_village(int16_t x, int16_t y);
int16_t is_city(int16_t x, int16_t y);
int16_t is_anything(int16_t x, int16_t y);
int16_t is_hostile(int16_t x, int16_t y, int16_t me);
int16_t resource_at(int16_t x, int16_t y);
int16_t lost_city_at(int16_t x, int16_t y);
uint8_t frame_terrain(int16_t t);

/* map/map_analysis.cpp */
void map_analysis(void);

/* map/map_blocks.cpp */
int16_t get_valid_square_2(int16_t x0, int16_t y0, int16_t *px, int16_t *py, int16_t kind);
void compute_moves(void);
int16_t save_write_blocks(void);
int16_t save_read_blocks(void);

/* map/map_memory.cpp */
void set_plane_ports(void);
int16_t allocate_map_memory(int16_t big);
int16_t map_return_one(void);
int16_t map_check(void);
int16_t load_map_file(void);
int16_t save_map_file(void);
int16_t map_alloc(int16_t w, int16_t h);
int16_t map_startup(int16_t big);

/* map/terrain.cpp */
int16_t terrain_type(int16_t b);
int16_t terrain_at(int16_t x, int16_t y);
int16_t terrain_is_ocean(int16_t x, int16_t y);
int16_t terrain_8_to_23(int16_t x, int16_t y);
}
// clang-format on

/* The map's squares read in the game's words. */
#include "dgroup.h"
#include "game.h"

/* the road on square (x, y): its road bit, or its settlement bit, for a colony or a village is a
 * road too; zero when it has neither */
static inline int road_at(int16_t x, int16_t y)
{
    return feature_get(x, y) & (MAP1_SETTLEMENT | MAP1_ROAD);
}
#endif
