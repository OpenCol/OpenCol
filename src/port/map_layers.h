/* map_layers.h -- what an .MPX places beyond the .MP's planes (docs/proposals/svx-mpx.md, step 7;
 * docs/proposals/mpx-editor.md): its resources and rumours, square by square, the European
 * nations' start squares, and its villages, exactly. In the port's memory, outside the 1994's.
 *
 * Chunks (mpx.h): RSRC and RUMR (w*h bytes, row by row as the planes: 0 none, 1 a resource -- the
 * terrain's bonus -- or a rumour), STRT (count u16, then x i16, y i16 per European nation; -1, -1
 * for the computed square), VILL version 2 (count u16, then tribe u8 0-7, flags u8 (1: the
 * capital), x u16, y u16 per village). VILL version 1 is the .MPP's text, which the game reads as
 * it always did (dos.cpp): no layer.
 *
 * A new game loads them from its map's .MPX (start_new_game); a saved game carries the resources
 * and rumours (the stream's OpenCol part, records 3 and 4: an .SVX's RSRC and RUMR chunks).
 * Every other game has none, and the game's own rules decide, unchanged. */
#ifndef PORT_MAP_LAYERS_H
#define PORT_MAP_LAYERS_H
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

enum { LAYER_RESOURCES, LAYER_RUMOURS, LAYERS };

/* no layers: the game's rules, as the original's */
void map_layers_clear(void);
/* the layers of map_name's .MPX (NAME.MP's NAME.MPX), for a map of the game's size: 1 when it has
 * any, 0 when none (or no .MPX), -1 when the .MPX's layers are not a map of that size */
int map_layers_load(const char *map_name);
/* why map_name's .MPX (NAME.MP's NAME.MPX) cannot be read, in words (ocf_error: "damaged" ...);
 * NULL when it reads, or there is none */
const char *map_mpx_refusal(const char *map_name);

/* the layer's value on a square: 0 or 1, or -1 when the map has no such layer */
int16_t map_layer_at(int layer, int16_t x, int16_t y);
/* for a while, another map's layers (the map editor's, src/port/map_api.cpp): w * h bytes each,
 * or NULL for none; map_layer_at answers from them until map_layers_unlend */
void map_layers_lend(const uint8_t *resources, const uint8_t *rumours, int16_t w, int16_t h);
void map_layers_unlend(void);
/* a European nation's start square: 1 and *x, *y when the map places it, else 0 (computed) */
int map_layer_start(int16_t european, int16_t *x, int16_t *y);
/* the map's villages: how many (0: none, the game places them as it always did), and the i-th */
int map_layer_villages(void);
void map_layer_village(int i, int16_t *tribe, int16_t *x, int16_t *y, int16_t *capital);

/* step 8 (docs/proposals/mpx-scenario.md): the roads and plowed squares (w * h bytes, the feature
 * plane's MAP1_ROAD and MAP1_PLOWED bits), or NULL when the map has none */
const uint8_t *map_layer_improvements(void);
/* the units the map places for the European nations: how many, and the i-th (its job: 0xff for
 * create_unit's own); a nation's placed units replace its standard start (1) or come as well (0) */
int map_layer_units(void);
void map_layer_unit(int i, int16_t *nation, int16_t *type, int16_t *spec, int16_t *x, int16_t *y);
int map_layer_units_instead(int16_t european);
/* step 9: the scenario's start year (0: the game's), and what a European nation starts with where
 * it sets it: MPX_SET_GOLD, _TAX, _FATHERS (mpx.h) in the result, the values in *tax, *gold,
 * *fathers (bit f: Founding Father f) */
int map_layer_year(void);
int map_layer_nation(int16_t european, int16_t *tax, int32_t *gold, uint32_t *fathers);

/* a layer's plane, for the saved game: its bytes, or NULL (and *n 0) when the map has none */
const uint8_t *map_layer_plane(int layer, uint32_t *n);
/* a saved game's plane back, for a map of the game's size; 0 when it is not one */
int map_layer_set_plane(int layer, const uint8_t *data, uint32_t n);

#ifdef __cplusplus
}
#endif
#endif
