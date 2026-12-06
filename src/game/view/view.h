/* view/view.h -- the map screen: the view, the sidebar, the pieces drawn.
 *
 * The functions src/game/view/ defines, by file, in the order of their definitions. C linkage:
 * the tests call the port's functions by their names. */
#ifndef GAME_VIEW_H
#define GAME_VIEW_H
// clang-format off: one declaration per line, the table the tools read
#include "records.h"
extern "C" {

/* view/draw_map.cpp */
void DrawMapRegion(int16_t x, int16_t y, int16_t w, int16_t h, int16_t flag);
void DrawMap(int16_t flag);
void redraw_active_unit_tile(int16_t flag);
void save_map_view(void);
void restore_map_view(void);

/* view/draw_units.cpp */
void DrawVillagesRegion(int16_t x0, int16_t y0, int16_t w, int16_t h);
void DrawVillages(void);
void DrawColoniesRegion(int16_t x0, int16_t y0, int16_t w, int16_t h);
void DrawColonies(void);
int16_t unit_stack_icon(int16_t u, int16_t ships, int16_t both, int16_t *more);
void GenerateUnitStack(int16_t u, int16_t active, int16_t blink);
void GenerateActiveUnit(int16_t flag);
void GenerateUnit(int16_t u);
void GenerateUnitsRegion(int16_t x0, int16_t y0, int16_t w, int16_t h);
void GenerateUnits(void);

/* view/icon_rows.cpp */
int16_t compute_icon_row(int16_t pic, int16_t n, int16_t m, int16_t *px, int16_t y, int16_t span_a, int16_t span_b, int16_t *a, int16_t *b, int16_t flags);
void icon_count_label(int16_t n, int16_t x, int16_t y, int16_t color, int16_t boxed);
void draw_icon_row(int16_t pic, int16_t n, int16_t m, int16_t x, int16_t y, int16_t span_a, int16_t span_b, int16_t a, int16_t flags);
int16_t in_icon_row(int16_t pic, int16_t n, int16_t m, int16_t x, int16_t y, int16_t span_a, int16_t span_b, int16_t flags);
void draw_multi_icon_row(int16_t x, int16_t y, int16_t avail, int16_t gap);
void reset_multi_icon(void);
void add_multi_icon(int16_t pic, int16_t a, int16_t b);

/* view/main_screen.cpp */
void refresh_map(int16_t n);
void minimap_cell(int16_t x, int16_t y, int16_t color);
void minimap_pixel(int16_t x, int16_t y, int16_t color);
void bottom_box_column(int16_t i, int16_t color);
void bottom_box(int16_t color);
void set_cursor_pos(int16_t x, int16_t y);
void cursor_toggle(void);
void set_center(int16_t x, int16_t y, int16_t flag);
int16_t possibly_center(int16_t x1, int16_t y1, int16_t x2, int16_t y2, int16_t flag);
int16_t force_map(int16_t x, int16_t y);
void move_cursor(int16_t dir);
void viceroy_activate_message(int16_t kind, int32_t ms);
void viceroy_message(int16_t idx);
void viceroy_do_message(int16_t idx, int16_t kind);
void menu_bar_redraw(int16_t update);
void main_screen_redraw(void);
void main_screen_draw(void);
void tell_unit_to_europe(int16_t u);
void tell_unit_in_europe(int16_t u);
void tell_unit_from_europe(int16_t u);

/* view/minimap.cpp */
uint8_t icon_centre_colour(int16_t icon);
uint8_t tile_centre_colour(int16_t tile);
void init_terrain_colours(void);
int16_t mini_zero(void);
void mini_recenter(void);
void BlastMiniRegion(int16_t x, int16_t y, int16_t cols, int16_t rows, int16_t viewer, int16_t white);
void mini_draw(int16_t viewer);
void mini_update_region(int16_t x, int16_t y, int16_t w, int16_t h, int16_t update, int16_t viewer, int16_t white);
void mini_redraw(int16_t update, int16_t viewer);
void mini_recenter_far(void);

/* view/pieces.cpp */
int16_t ColonistIcon(int16_t spec);
int16_t unit_icon(int16_t u);
int16_t pick_ship_in_chain(int16_t u, int16_t flag, int16_t *out);
void piece_icon_draw(int16_t icon, int16_t x, int16_t y, int16_t flags);
void piece_draw(int16_t u, int16_t flags, int16_t x, int16_t y, int16_t span, int16_t scale);
void TeepeeDraw(int16_t v, int16_t x, int16_t y, DosPort port, int16_t zoom);
void FortDraw(int16_t c, int16_t x, int16_t y, DosPort port, int16_t zoom, int16_t show_pop, int16_t show_name);
void slide_icon(int16_t u, int16_t flags, int16_t other, int16_t x1, int16_t y1, int16_t x2, int16_t y2);

/* view/show_map.cpp */
void ConformToView(int16_t *x0, int16_t *y0, int16_t *x1, int16_t *y1);
void ConformToViewSize(int16_t *x, int16_t *y, int16_t *w, int16_t *h);
void UpdateTerrainRegion(int16_t x, int16_t y, int16_t w, int16_t h);
void UpdateTerrain(void);
void show_map_dissolve(void);
void ShowMap(void);
void ShowMapRegion(int16_t x, int16_t y, int16_t w, int16_t h);

/* view/status_panel.cpp */
void status_clear(void);
void status_flush(void);
void InfoTerrain(int16_t kind, int16_t *px, int16_t *py);
void InfoTerrain2(int16_t kind, int16_t *px, int16_t *py);
void status_title(int16_t update);
void InfoCargo(int16_t u, int16_t x, int16_t y);
void say_where(char *buf, int16_t x, int16_t y, int16_t nation, int16_t flag);
void say_special(char *buf, int16_t u, int16_t flag);
void status_redraw(int16_t flush, int16_t own);
void status_draw(int16_t flush, int16_t own);

/* view/terrain.cpp */
void ComputeViewParameters(void);
int16_t coast_scan(void);
void range_count(int16_t off, int16_t n);
int16_t range_scan(char lo, char hi, int16_t maxzoom);
int16_t nb_mask_p0(int16_t mask, int16_t maxzoom);
int16_t nb_match_p0(int16_t val, int16_t maxzoom);
int16_t is_land_seam(int16_t unused, int16_t off);
int16_t nb_land_seam(int16_t a, int16_t maxzoom);
int16_t nb_mask_p1(int16_t mask, int16_t maxzoom);
int16_t nb8_mask_p1(int16_t mask, int16_t maxzoom);
void draw_map_icon(int16_t icon);
void draw_map_tile(int16_t tile);
void draw_map_icon2(int16_t icon);
void draw_map_tile2(int16_t tile);
void draw_seams(int16_t hidden_only, int16_t no_scan, int16_t always);
void draw_square(int16_t hidden);
void GenerateTerrainMapRegion(int16_t x, int16_t y, int16_t w, int16_t h, int16_t nation);
void map_draw_view(int16_t nation);
void redraw_map_in_mode(int16_t nation, int16_t mode);
void map_init(void);

/* view/tiles.cpp */
char *tiles_alloc(int16_t n);
int16_t tile_index(int16_t t);
void tile_draw(char *tiles, int16_t t, DosPort *port, int16_t x, int16_t y);
void tile_draw_under(char *tiles, int16_t t, DosPort *port, int16_t x, int16_t y);
void tile_draw_small(char *tiles, int16_t t, DosPort *port, int16_t x, int16_t y, int16_t shift);
void tile_draw_small_under(char *tiles, int16_t t, DosPort *port, int16_t x, int16_t y, int16_t shift);
}
// clang-format on
#endif
