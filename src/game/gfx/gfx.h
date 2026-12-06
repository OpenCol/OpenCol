/* gfx/gfx.h -- drawing: ports, icons, text, primitives.
 *
 * The functions src/game/gfx/ defines, by file, in the order of their definitions. C linkage:
 * the tests call the port's functions by their names. */
#ifndef GAME_GFX_H
#define GAME_GFX_H
// clang-format off: one declaration per line, the table the tools read
#include "records.h"
extern "C" {

/* gfx/icons.cpp */
void draw_icon(int16_t icon, IconSheet__v2 *sheet, DosPort *port, int16_t x, int16_t y);
void draw_icon_scaled(int16_t icon, IconSheet__v2 *sheet, DosPort *port, int16_t x, int16_t y, int16_t scale);
void icon_scaled_rect(int16_t icon, int16_t x, int16_t y, void *sheet, int16_t pct, int16_t *out);
void draw_icon_under(int16_t icon, IconSheet__v2 *sheet, DosPort *port, int16_t x, int16_t y);
void draw_icon_scaled_under(int16_t icon, IconSheet__v2 *sheet, DosPort *port, int16_t x, int16_t y, int16_t scale);
void draw_icon_shadow(int16_t icon, IconSheet__v2 *sheet, DosPort *port, int16_t x, int16_t y, char color);
void sort_16x16(int16_t n, char *payload, uint16_t *key);
void sort_16x16_wide(int16_t n, int16_t *payload, uint16_t *key);

/* gfx/palette.cpp */
void cycle_start(int16_t on);
void cycle_tick(void);
void vram_stash(int16_t save);
void set_palette(uint8_t *pal);
void vsync(void);
void set_palette_range(int16_t first, int16_t count, char *pal);
int16_t dac_write_range(int16_t first, int16_t count, char *pal);
void dac_calibrate(void);
void palette_scale(char *src, char *dst, int16_t shift);
void palette_fade_out(int16_t delay, char *pal);
void palette_fade_in(int16_t delay, char *pal);

/* gfx/ports.cpp */
void mouse_screen_init(void);
void screen_update(int16_t sx, int16_t sy, int16_t dx, int16_t dy, int16_t w, int16_t h);
void set_equip_video(int16_t mode);
int16_t port_save_under(DosPort * port, int16_t mode, Rect4 r);
void port_restore_under(DosPort * port, int16_t handle, int16_t unused, Rect4 r);
int16_t port_create(DosPort *port, uint16_t w, uint16_t h);
int16_t port_create_named(DosPort *port, uint16_t w, uint16_t h, char *tag);
int16_t port_free(DosPort *port);

/* gfx/primitives.cpp */
void fill_rect_parch(DosPort port, int16_t x, int16_t y, int16_t w, int16_t h, char color);
void fill_rect_wood(DosPort port, int16_t x, int16_t y, int16_t w, int16_t h, char color);
void shade_pixel(void);
void shade_blit(DosPort sport, DosPort dport, int16_t sx, int16_t sy, int16_t dx, int16_t dy, int16_t w, int16_t h);
char * port_pixel(DosPort *port, int16_t x, int16_t y);
int16_t port_clip(DosPort *port, int16_t *x, int16_t *y, int16_t *w, int16_t *h);
char *mouse_stack_base(void);
void port_fill(char c, DosPort port);
int16_t port_blit(int16_t x, int16_t y, int16_t w, DosPort src, DosPort dst, int16_t h);
int16_t fill_rect(int16_t x, int16_t y, int16_t w, DosPort port, int16_t h, char color);
int16_t port_blit_xy(int16_t sx, int16_t sy, int16_t dx, DosPort src, DosPort dst, int16_t dy, int16_t w, int16_t h);
void buffer_put(int16_t x, int16_t y, int16_t v, DosPort port);
uint8_t buffer_get(int16_t x, int16_t y, DosPort port);
void hline(int16_t x0, int16_t x1, int16_t y, DosPort port, char color);
void vline(int16_t x, int16_t y0, int16_t y1, DosPort port, char color);
void frame_rect(int16_t x0, int16_t y0, int16_t x1, DosPort port, int16_t y1, char color);
int16_t replace_colour(int16_t x, int16_t y, int16_t w, DosPort port, int16_t h, char from, char to);
int16_t swap_out_rect(DosPort *port, int16_t x, int16_t y, int16_t w, int16_t h);
void swap_in_rect(DosPort *port, int16_t slot, int16_t keep, int16_t x, int16_t y, int16_t w, int16_t h);
void fill_rect_tiled(DosPort dst, DosPort src, int16_t x, int16_t y, int16_t w, int16_t h, int16_t sx, int16_t sy);

/* gfx/text.cpp */
int16_t draw_text(DosPort *port, int16_t x, int16_t y, uint8_t *font, char *s, int16_t gap);
void text_colors(int16_t a, int16_t b, int16_t c, int16_t d);
int16_t text_width(int16_t spacing, void *font, char *s);
}
// clang-format on
#endif
