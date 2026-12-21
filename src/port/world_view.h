/* world_view.h -- opencol's world view (docs/proposals/world-view.md): the map drawn whole, once,
 * into a picture of its own, and shown in the window through a camera that pans by the pixel and
 * zooms by any amount, apart from the original's view.
 *
 * The game keeps its own view (its centre, zoom and squares: game data the saves hold and the rules
 * read). When the game moves it (a unit near the edge, a key, the minimap) or moves its cursor (the
 * next unit, a move), the camera glides to that square if it is not already well on screen, keeping
 * its own zoom; the game follows the camera a square at a time when the player moves it (the middle
 * button, the wheel, the window's edge), as a minimap click would move it. Clicks on the map go to
 * the square under the pointer in the camera's picture.
 *
 * The world is drawn by the game's own map code (map_draw_view, the settlements, the units) at zoom
 * 0, as a pure draw (draw_check.h): the game's state is given back, so it changes nothing. It is
 * drawn again from the game's data, not its screen: a square whose data changed (its planes, the
 * units, colony or settlement on it) is drawn again, while the loop waits and while it is away (a
 * popup, the computer players' moves). A unit's slide is its picture moving through the camera. The
 * game's own screen shows only around the map (the menu bar, the sidebar) and over it where a menu
 * or a popup is. Only opencol offers it (settings_offered, the wide view). */
#ifndef PORT_WORLD_VIEW_H
#define PORT_WORLD_VIEW_H
#include <stdint.h>

/* the setting (OPENCOL.INI world-view=on|off) */
bool world_view_setting(void);
void world_view_set(bool on);
/* past the map's edges: the original's wood (OPENCOL.INI outside-map=wood, the first), or black */
bool world_view_wood(void);
void world_view_set_wood(bool on);
/* Follow the Active Unit (OPENCOL.INI follow-unit=on|off, off the first): the camera centres on the
 * active unit each time it is chosen or moves, on screen or not */
bool world_view_follow(void);
void world_view_set_follow(bool on);

/* the game's side: at human_input's loop (beside map_pan_point). The world drawn again where the
 * game's data changed; the game's centre and zoom moved to the camera's, or the camera to the game's */
void world_view_point(void);
/* Show Hidden Terrain (human_input.cpp's map_frames): begin starts a new showing, replacing any H
 * restore still playing, and does nothing until the world view has its camera and picture. One
 * frame follows for each of the game's g_map_frame stages (0 to 3), in the order the game draws
 * them: the world view keeps its camera and dissolves each stage in over its own picture.
 * world_view_hidden_done(true) after the H stages puts the layers back, then the whole world; with
 * false (any other key) the world is shown again at once. */
void world_view_hidden_begin(void);
void world_view_hidden_frame(int16_t frame);
void world_view_hidden_done(bool back);
/* the window's frame (sdl.cpp, as it presents): the same while the loop is away, the camera gliding
 * to the game's view when the game moved it; the game's view is not moved */
void world_view_frame(void);

/* A unit slides from a square to the next (slide_icon, pieces.cpp): while one lives the world is
 * drawn without the unit, and the window draws its picture between the two squares, at the step the
 * slide is at (world_view_slide_step), through the camera */
struct WorldSlide {
    WorldSlide(int u, int flags, int x1, int y1, int x2, int y2);
    ~WorldSlide();
    WorldSlide(const WorldSlide &) = delete;
    WorldSlide &operator=(const WorldSlide &) = delete;
    bool active = false;
};
void world_view_slide_step(int step, int steps);
/* the sliding unit's picture: its top left in the world's pixels, 16 x 16 indexed pixels and `mask`
 * 1 where see-through; false when none slides */
bool world_view_slide_sprite(double *x, double *y, const uint8_t **px, const uint8_t **mask);

/* the window's side (sdl.cpp) */
/* the world is shown over the map now (the map screen of a game) */
bool world_view_shown(void);
/* human_input's loop waits for the player: the pointer on the map points through the camera */
bool world_view_live(void);
/* a unit slides, or did a moment ago: the pointer on the map still points through the camera */
bool world_view_animating(void);
/* the cursor's blink, drawn by the window from the world's own pictures while the loop waits: on
 * square (x, y) of the world, nothing over the world (the unit shown, as the world draws it), the
 * square bare (the unit's off phase: world_view_background), or view mode's cursor over it */
enum { WORLD_CURSOR_NONE, WORLD_CURSOR_BARE, WORLD_CURSOR_FRAME };
int world_view_cursor(int *x, int *y);
/* the world's background (the terrain and settlements, no units): as world_view_picture */
const uint8_t *world_view_background(void);
/* view mode's cursor at zoom 0: 16 x 16 indexed pixels, `mask` 1 where see-through; NULL before drawn */
const uint8_t *world_view_cursor_icon(const uint8_t **mask);
/* the map's rectangle on the game's screen (its pixels) */
void world_view_map_rect(int *x, int *y, int *w, int *h);
/* the world's picture: w x h indexed pixels (the game's palette), a square 16 x 16, square (x, y)
 * at (16x, 16y); `gen` changes when it was drawn again */
const uint8_t *world_view_picture(int *w, int *h, unsigned *gen);
/* the wood tile shown past the map's edges: w x h indexed pixels, NULL before a game has one */
const uint8_t *world_view_wood_tile(int *w, int *h);
/* the game's map rectangle (world_view_map_rect) as the world's pixels it shows: a picture drawn
 * over the game's map (the go-to route) is drawn there through the camera */
void world_view_game_rect(double *x, double *y, double *w, double *h);
/* the camera: the world's pixel at the map rectangle's centre, and the screen's pixels per world
 * pixel (1: the original's zoom 0) */
void world_view_camera(double *x, double *y, double *z);
/* the player moves it: by world pixels; a zoom by `factor` keeping the world's pixel (ax, ay) where it is */
void world_view_pan(double dx, double dy);
void world_view_zoom_at(double factor, double ax, double ay);
/* a frame's time (seconds): the camera's glide towards the game's view; true while it moves */
bool world_view_tick(double dt);
/* a point on the game's screen (fx, fy, fractions of its pixels) where the world is shown: the
 * point on the game's own map that shows the same place, for the game's mouse; false outside the map */
bool world_view_to_game(double fx, double fy, int *gx, int *gy);
/* a left press on the world's pixel (ax, ay) while the loop waits: true when a drag from there pans
 * the map (Settings > Input's Left button drags the map) rather than giving the game the press, as
 * everywhere but on the active unit's square, whose hold is the original's go-to drag */
bool world_view_left_pans(double ax, double ay);

#endif
