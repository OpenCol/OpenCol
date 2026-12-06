/* canvas.h -- the wide view's screens: bitmaps larger than 64 KB, outside the 1 MB
 * (docs/resolution-plan.md).
 *
 * The original's ports are 16-bit bitmaps in DOS memory, addressed by segment and a 16-bit
 * offset; a port larger than 64 KB cannot exist there. A canvas is an 8-bit bitmap in the
 * port's own memory, named by an ordinary DosPort record (h, w, bits) whose bits are a tag:
 * FFFF:0010 + 10h * n, real mode's HMA, which the game never allocates. The drawing functions
 * see the tag and draw on the canvas:
 *   - the rectangle operations (fills, blits, lines, single pixels) have flat versions here;
 *   - the operations written as the original's assembly (icons, tiles, text) run unchanged on
 *     a band of the canvas's rows copied into DOS memory at C000:0000 (STAGE_SEG, upper
 *     memory the game never has), then copied back: canvas_band.
 * Any other code that addresses a canvas by its segment reaches the HMA, which
 * OPENCOL_CANVAS_TRAP=1 makes unreadable, so such code is found the first time it runs.
 *
 * Without the wide view (--view classic, the default and the tests') no canvas exists and
 * every check here is false: the original's code paths run unchanged. */
#ifndef PORT_CANVAS_H
#define PORT_CANVAS_H
#include <stdint.h>
#include <string.h>
#include "mem.h"
#include "records.h"
#include "numbers.h"

enum { CANVAS_SEG = 0xffff, CANVAS_OFF = 0x0010, STAGE_SEG = 0xc000, STAGE_BYTES = 0xfff0 };

struct Canvas {
    int w, h;
    uint8_t *px;            /* w * h bytes, row by row */
    uint8_t *tag = nullptr; /* the screen's and the front's: what drew each pixel (canvas_layer) */
};

static inline bool port_is_canvas(const DosPort &p)
{
    return p.bits.seg == CANVAS_SEG && p.bits.off >= CANVAS_OFF;
}

/* the canvas a port names, or nullptr */
Canvas *canvas_of(const DosPort &p);
/* a canvas over pixels the caller owns (w * h bytes, row by row: the map editor's screens,
 * src/port/map_api.cpp), named by rec until canvas_unwrap; false when both such canvases are in
 * use */
bool canvas_wrap(DosPort *rec, uint8_t *px, int w, int h);
void canvas_unwrap(const DosPort &rec);

/* ---- the wide view ---- */

/* the wide view's size, set before the game starts (main.cpp): 0 x 0 is the classic game; -1 x -1
 * fits the window: the canvas is the window's size divided by the UI scale */
void wide_configure(int w, int h);
/* the UI scale: the window's points to a game pixel (2 by default; the window's) */
void display_set_scale(int k);
int display_scale(void);
/* true once a scale was set (display_set_scale). Until then the window opens at the largest whole
 * scale whose window, title bar and borders included, fits the display's usable area
 * (display_fit_scale, the backend's, before its window), 1x to 6x; a canvas that fills the window
 * takes the largest scale that leaves the display at least 360 game rows tall */
bool display_scale_chosen(void);
void display_fit_scale(int usable_w, int usable_h);
/* machine.cpp: the software cursor, for a window that draws it over the canvas */
extern "C" int cursor_overlay(int *x, int *y, const uint8_t **shape);
/* its hot spot in the shape: a cursor drawn at the pointer itself (the world view, sdl.cpp) */
extern "C" void cursor_hot_spot(int *x, int *y);
/* fit: the window took another size (a backend's): the canvas's new size, applied at the map's
 * next safe point (wide_resize_point, human_input's loop: the map shown, no popup open) */
void wide_request_fit(int w, int h);
void wide_resize_point(void);
/* A new screen setting (the Settings menus, settings.cpp): w x h, 0 x 0 the original's, w -1
 * the window's size divided by the UI scale; lines: fit, the canvas then follows the window.
 * Applied at once outside a game; in one, at the map's safe point
 * (wide_resize_point), where the map screen is redrawn in it with the game's state kept as it
 * was (the sidebar's redraw sorts a stack, sets the current colony). */
void screen_request(int w, int h, bool lines);
/* the same at once, where no map is shown (the main menu): the next map mode uses it */
void screen_set_now(int w, int h, bool lines);
/* the setting chosen (pending, or shown): 0 x 0 the original's; lines: fit, the canvas follows the window */
void screen_current(int *w, int *h, bool *lines);
void page_depth(int d); /* PageScope's count */
bool wide_on(void);
int wide_w(void);
int wide_h(void);

/* The screen's two modes. In map mode g_screen_port and g_europe_port are canvases of the wide
 * view's size and the window shows the front canvas; in page mode they are the original's
 * 320 x 200 ports and the window shows A000. Without the wide view, always page mode. */
bool screen_is_map(void);
void screen_mode_map(void); /* before the map screen is drawn (main_screen_redraw) */
void screen_mode_page(void);
/* game_main's ports, once created: the original's records kept for page mode, the canvases
 * made for map mode */
void wide_ports_created(void);
/* the program is run again (Exit to Main Menu, main.cpp): the next run's ports are not known yet */
void wide_restart(void);

/* The original's view around the map's centre (ComputeViewParameters at 320 x 200): its first
 * and last columns and rows. The wide view decides where to recentre by it (possibly_center),
 * since a recentring moves the map cursor, and the status panel sorts the stack under the cursor
 * (sort_stack_by_class): the original's display reaches its rules there. */
void classic_view(int16_t *x0, int16_t *y0, int16_t *x1, int16_t *y1);

/* the wide view's map leaves pixels over at its right or bottom edge (less than a square):
 * map_draw_view fills them as it fills the room around a map smaller than the view */
bool wide_view_has_margin(void);

/* A page's entry: page mode while it runs, the mode it found afterwards. */
struct PageScope {
    bool was_map;
    PageScope() : was_map(screen_is_map())
    {
        page_depth(1);
        screen_mode_page();
    }
    ~PageScope()
    {
        page_depth(-1);
        if (was_map)
            screen_mode_map();
    }
};

/* --aspect 4:3: each pixel shown 6/5 as tall as wide, as mode 13h's 320 x 200 filled a 4:3
 * monitor (the window's; 1:1 by default) */
void display_set_tall_pixels(bool on);
int display_height(int h); /* h pixels' height as shown */
/* Stretch: the picture as large as the window holds, its shape kept (sharp: sdl.cpp's draw_frame),
 * instead of the UI scale's size centred in black (the window's; off by default) */
void display_set_stretch(bool on);
bool display_stretch(void);

/* the wide view's pages (the colony, Europe, the reports...) shown over the map they left, the map
 * dimmed and still, or alone (the window's; over the map by default) */
void display_set_pages_over_map(bool on);
bool display_pages_over_map_setting(void);
bool display_pages_over_map(void); /* now: the setting, the wide view, a game, a page shown */

/* what the window shows: the front canvas in map mode, else mode 13h's 320 x 200 at A000 */
void display_frame(const uint8_t **px, int *w, int *h);
/* that frame through the DAC, as a PPM file (screenshots of runs nobody watches) */
void display_write_ppm(const char *path);

/* what the window shows in map mode: screen_update's and refresh_map's copies of the screen
 * canvas */
Canvas *canvas_front(void);
void canvas_to_front(const DosPort &src, int sx, int sy, int dx, int dy, int w, int h);

/* The screen's layout (docs/resolution-plan.md). n is a position on the original's 320 x 200
 * screen, kept at its distance from the screen's right edge (LAYOUT_R), its bottom edge
 * (LAYOUT_B) or its centre (LAYOUT_CX, LAYOUT_CY). The screen is g_screen_port: the wide
 * view's canvas in map mode, the original's 320 x 200 otherwise, where each is n itself. */
int16_t screen_w(void);
int16_t screen_h(void);
static inline int16_t layout_r(int n)
{
    return (int16_t)(screen_w() - 0x140 + n);
}
static inline int16_t layout_b(int n)
{
    return (int16_t)(screen_h() - 0xc8 + n);
}
static inline int16_t layout_cx(int n)
{
    return (int16_t)(((screen_w() - 0x140) >> 1) + n);
}
static inline int16_t layout_cy(int n)
{
    return (int16_t)(((screen_h() - 0xc8) >> 1) + n);
}
#define SCREEN_W     screen_w()
#define SCREEN_H     screen_h()
#define LAYOUT_R(n)  layout_r(n)
#define LAYOUT_B(n)  layout_b(n)
#define LAYOUT_CX(n) layout_cx(n)
#define LAYOUT_CY(n) layout_cy(n)

/* settings.cpp: opencol's Settings (docs/settings-plan.md) */
void settings_enable(const char *path, bool screen_given, bool pixels_given, bool scale_given);
bool settings_offered(void);
void settings_save(void);
/* a new game's options, as the main menu's Settings chose them (start_new_game; opencol only) */
void settings_new_game(void);
/* a loaded game's sound, as Settings' SOUND has it, over the switches the save holds (load_save;
 * opencol only) */
void settings_loaded_game(void);
/* the Settings menu: Display, then Screen Size and Pixels; 0 from the main menu, 1 from the GAME
 * menu (a size chosen there changes the screen at once) */
void settings_menu(int in_game);
/* a question in the game's popup, answered Yes or No (yes_first: Yes first chosen, else No):
 * true for Yes */
bool settings_ask(const char *question, bool yes_first);
/* a question in the game's popup with its own answers (count of them, open_on the one first
 * chosen, from 1): the answer's number from 1, or 0 for Esc */
int settings_choose(const char *question, const char *const *answers, int count, int open_on);
/* a sentence in the game's popup, with OK */
void settings_tell(const char *text);
/* Settings' INPUT: the map scrolls at the window's edge; the middle button drags the map */
bool settings_edge_scroll(void);
int settings_edge_scroll_speed(void); /* 1 to 10, 5 the first: how fast it scrolls */
bool settings_middle_drag(void);
/* the left button dragged on the world view's map pans it, but from the active unit (world_view.h) */
bool settings_left_drag(void);
bool settings_wheel_zoom(void);
int settings_list_wheel(void); /* the pixels a notch of the wheel moves a long list (scroll_list.cpp) */
/* Settings' INPUT: the go-to route shown on the map (path_preview.cpp) */
bool settings_path_preview(void);
/* the map editor's Paint Without Shift (src/mapedit/run.cpp), kept in OPENCOL.INI */
bool settings_editor_click_paint(void);
void settings_set_editor_click_paint(bool on);
bool settings_action_cursors(void);
/* Load Game's "Quick save and autosaves...": whether there is one; the one chosen (NAME.SAV in out)
 * or false */
bool settings_has_more_saves(void);
bool settings_choose_more_saves(char out[13]);

/* saves.cpp: Quick Save and Quick Load on the map (Ctrl+S, Ctrl+L: true when the key was one), and
 * the original's autosave kept turn by turn (after demo_turn_check's; the last saves_keep()) */
bool saves_map_key(int16_t key);
void saves_autosaved(int slot);
void saves_set_keep(int n);
int saves_keep(void);

/* map_pan.cpp: at human_input's loop (the map shown, no menu open, no key), the map scrolled as
 * Settings' INPUT has it, by the original's centring (opencol only) */
void map_pan_point(void);
/* path_preview.cpp: at the same place, the go-to route the map shows worked out (a dragged unit's,
 * a unit on its way under the pointer, the goto a click woke); path_preview_woken: unit u's goto,
 * before the click that wakes it ends it (orders_activate); path_overlay_draw: the route drawn
 * over the window's frame (argb, w x h), 1 when there is one */
void path_preview_point(void);
void path_preview_woken(UnitNum u);
int path_overlay_draw(uint32_t *argb, int w, int h);
/* a file of the game's folders matching pattern ("*.SAV"), chosen from a list under title, ten to a
 * page: true and its name in out, or false (Esc, or none). The names may be longer than DOS's 8.3
 * (dos_list) */
bool settings_choose_file(const char *title, const char *pattern, char out[DOS_NAME_MAX]);
/* Custom Scenario's list: every .MPX, and every .MP without one, but the America map (AMER2): true
 * and the map's name as the game names it (NAME.MP) in out, or false. As settings_choose_file's,
 * the names may be long */
bool settings_choose_map(char out[DOS_NAME_MAX]);

/* ---- what drew each pixel ----
 * The screen canvas and the front keep a tag beside each pixel: what drew it last, for the world
 * view's window (world_view.h), which shows the world where the map drew and the game's own pixels
 * elsewhere. The operations write the tag in force as they draw, the ones written as the original's
 * assembly on the pixels they changed: a layer a scope names (CanvasLayer), else TAG_UI while a
 * menu or popup is open on the screen (port_save_under's rectangle not yet restored), else TAG_GAME.
 * port_restore_under puts back the tags with the pixels (CanvasRestore). Outside the game's memory:
 * nothing the game reads. */
enum : uint8_t {
    TAG_GAME, /* drawn by the game, no layer named: over the map an effect, around it the menu bar and sidebar */
    TAG_MAP, /* the map's own drawing: its terrain, units, cursor and slides, which the world shows */
    TAG_UI,  /* a menu or a popup */
};
enum { LAYER_NONE = -1, LAYER_KEEP = 0xff }; /* (no layer named; the tags left as they are) */
/* the layer in force from now: a TAG_ value, LAYER_KEEP or LAYER_NONE; the one it replaced */
int canvas_layer(int layer);
struct CanvasLayer {
    int was;
    explicit CanvasLayer(int layer) : was(canvas_layer(layer)) {}
    ~CanvasLayer() { canvas_layer(was); }
    CanvasLayer(const CanvasLayer &) = delete;
    CanvasLayer &operator=(const CanvasLayer &) = delete;
};
/* port_save_under (gfx/ports.cpp): a menu or popup opens over the rectangle; its tags kept */
void canvas_saved_under(const DosPort *port, int x, int y, int w, int h);
/* port_restore_under: the rectangle's tags put back, and none written while the pixels are */
struct CanvasRestore {
    int was;
    CanvasRestore(const DosPort *port, int x, int y, int w, int h);
    ~CanvasRestore();
    CanvasRestore(const CanvasRestore &) = delete;
    CanvasRestore &operator=(const CanvasRestore &) = delete;
};
/* the menus and popups open on the screen now */
int canvas_open_under(void);
/* a function called after each copy to the front (the world view's self-test) */
void canvas_front_watch(void (*fn)(void));
/* changes with each copy to the front */
unsigned canvas_front_gen(void);
/* the front's tags (canvas_front's size), NULL without them */
const uint8_t *canvas_front_tags(void);
/* canvas_band's: row y's columns [xa, xb) were drawn as `drawn` has them: those changed take the tag */
void canvas_tag_changed(Canvas *c, int y, int xa, int xb, const uint8_t *drawn);

/* ---- the operations ---- */

/* canvas_draw.cpp: the original's icon, tile and text drawing, on a band of a canvas's rows */
void canvas_draw_icon(int16_t icon, IconSheet__v2 *sheet, DosPort *port, int16_t x, int16_t y);
void canvas_draw_icon_under(int16_t icon, IconSheet__v2 *sheet, DosPort *port, int16_t x, int16_t y);
void canvas_draw_icon_scaled(int16_t icon, IconSheet__v2 *sheet, DosPort *port, int16_t x, int16_t y,
                             int16_t scale);
void canvas_draw_icon_scaled_under(int16_t icon, IconSheet__v2 *sheet, DosPort *port, int16_t x, int16_t y,
                                   int16_t scale);
void canvas_draw_icon_shadow(int16_t icon, IconSheet__v2 *sheet, DosPort *port, int16_t x, int16_t y,
                             char color);
void canvas_tile_draw(int kind, char *tiles, int16_t t, DosPort *port, int16_t x, int16_t y, int16_t shift);
int16_t canvas_draw_text(DosPort *port, int16_t x, int16_t y, uint8_t *font, char *s, int16_t gap);

int16_t canvas_fill_rect(int16_t x, int16_t y, int16_t w, const DosPort &port, int16_t h, char color);
int16_t canvas_blit(int16_t sx, int16_t sy, int16_t dx, const DosPort &src, const DosPort &dst, int16_t dy,
                    int16_t w, int16_t h);
void canvas_hline(int16_t x0, int16_t x1, int16_t y, const DosPort &port, char color);
void canvas_vline(int16_t x, int16_t y0, int16_t y1, const DosPort &port, char color);
int16_t canvas_replace_colour(int16_t x, int16_t y, int16_t w, const DosPort &port, int16_t h, char from,
                              char to);

/* a row of a canvas, [x, x + w) of row y, copied into DOS memory (STAGE_SEG:0000) for the
 * original's file and string functions, and back */
char *canvas_row_out(const DosPort &port, int16_t x, int16_t y, int16_t w);
char *canvas_row_buffer(void);
void canvas_row_in(const DosPort &port, int16_t x, int16_t y, int16_t w);
/* an operation the canvases do not have yet: said once, with the callers, and skipped */
void canvas_unsupported(const char *what);

/* The rows [y, y + hmax) of the canvas port names, columns [xa, xb) (all of them when xa >= xb),
 * copied into DOS memory at STAGE_SEG:0000 as a port of the canvas's width, in bands of at most
 * 64 KB; op(staged port, y relative to the band) runs on each band, which is then copied back.
 * An operation that changes only the rows it draws, and clips to its port's width and height,
 * does on the canvas exactly what it does on a port of the canvas's size. op's result is the
 * first band's. */
uint8_t *canvas_stage_mem(void);
template <class F>
auto canvas_band(const DosPort &port, int y, int hmax, int xa, int xb, F op) -> decltype(op(nullptr, 0))
{
    Canvas *c = canvas_of(port);
    int rows_per = STAGE_BYTES / c->w;
    int y0 = y < 0 ? 0 : y, y1 = y + hmax > c->h ? c->h : y + hmax;
    if (xa < 0)
        xa = 0;
    if (xb > c->w)
        xb = c->w;
    if (xa >= xb)
        xa = 0, xb = c->w;
    uint8_t *stage = canvas_stage_mem();
    DosPort staged;
    staged.w = (int16_t)c->w;
    staged.bits.seg = STAGE_SEG;
    staged.bits.off = 0;
    if (y0 >= y1) { /* nothing of it on the canvas: the operation clips it */
        staged.h = 0;
        return op(&staged, (int16_t)(y - y0));
    }
    decltype(op(nullptr, 0)) *first = nullptr;
    decltype(op(nullptr, 0)) result{};
    for (int a = y0; a < y1; a += rows_per) {
        int b = a + rows_per < y1 ? a + rows_per : y1;
        for (int r = a; r < b; r++)
            memcpy(stage + (r - a) * c->w + xa, c->px + (size_t)r * c->w + xa, xb - xa);
        staged.h = (int16_t)(b - a);
        auto v = op(&staged, (int16_t)(y - a));
        if (!first)
            result = v, first = &result;
        if (c->tag)
            for (int r = a; r < b; r++)
                canvas_tag_changed(c, r, xa, xb, stage + (r - a) * c->w + xa);
        for (int r = a; r < b; r++)
            memcpy(c->px + (size_t)r * c->w + xa, stage + (r - a) * c->w + xa, xb - xa);
    }
    return result;
}

/* the same for an operation with no result */
struct CanvasVoid {};
template <class F> void canvas_band_void(const DosPort &port, int y, int hmax, int xa, int xb, F op)
{
    canvas_band(port, y, hmax, xa, xb, [&](DosPort *p, int16_t yy) {
        op(p, yy);
        return CanvasVoid{};
    });
}

#endif
