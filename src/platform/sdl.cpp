/* sdl.cpp -- the backend with a window (backend.h), on SDL3: the game played by a person.
 *
 *   the screen  mode 13h's 320 x 200 bytes at A000 through the DAC's 256 colours (6 bits each,
 *               scaled to 8), in a window scaled by whole multiples (3x at first, resizable,
 *               the aspect kept), presented at most 60 times a second from the game's polling
 *               places and at the start of a retrace the game waits for;
 *   the clock   the host's: the timer interrupts (machine.cpp) follow it, the BIOS's day count
 *               (0040:006C) starts at the time of day as a PC's does;
 *   keyboard    the host's key presses as the BIOS's codes (scan code << 8 | ASCII, with the
 *               shift, ctrl and alt variants of int 16h 00h) into the BIOS's buffer at
 *               0040:001E (head 001A, tail 001C), and the shift flags at 0040:0017/0018;
 *   mouse       the position over the screen as the driver's (x 0..639, y 0..199 in mode 13h),
 *               its movements to the driver's handler, left button 1 and right 2; a press
 *               released before the game looked is still seen down once;
 *   sound       the sound card's samples (soundcard.cpp), through an SDL audio stream.
 *
 * The game is single-threaded and polls; nothing here runs on another thread. The game runs on a
 * fiber (fiber.h, main.cpp): its polling places yield to the host's loop (backend_poll), which
 * takes the events, presents the screen and sleeps here (backend_host), on the program's stack,
 * between two slices of the game. F11 or Alt+Enter switches to full screen and back.
 *
 * For runs nobody watches (SDL_VIDEODRIVER=dummy works; `opencol --help-env` lists every switch,
 * src/port/debug_env.cpp):
 *   OPENCOL_SHOT=PREFIX        the screen as PREFIX-0001.png, ... every OPENCOL_SHOT_EVERY
 *                              seconds (default 5), and PREFIX-last.png at the end
 *   OPENCOL_SHOT_SCALE=N       the screenshots' scale (default 2)
 *   OPENCOL_SCRIPT="..."       input, in order: wait:MS, key:NAME (an SDL scancode name, with
 *                              shift+ ctrl+ alt+ before it: key:Return, key:alt+F), move:X,Y
 *                              and click:X,Y / rclick:X,Y (screen pixels), down:B, up:B,
 *                              shot[:NAME], winshot:NAME (the window's pixels), size:W,H
 *                              and wmove:X,Y (the window's points, as an SDL event), pmove:X,Y,
 *                              mdown, mup, ldown, lup, pwheel:N, pinch:N (the pointer, its
 *                              buttons, the wheel and a pinch, as the window's events), quit
 *   OPENCOL_SCALE=N            the window's first scale (default 3)
 *
 * OPENCOL_RECORD=FILE (with --virtual-clock and a --seed) writes what the player does as a key
 * script, tests/oracle's: each key with the polls before it (0xSSAA@N), each change of the mouse
 * at a read with the reads before it (mouse@X,Y,B,N). The mouse then moves only at the game's
 * reads, and the shift flags stay as the oracle's BIOS has them, so that the original replays
 * the session as it was played: record it (oracle.py run ... --script "$(cat FILE)") and the
 * lockstep compares the two. */
#define MSC_IMPL      /* the native C library, not the game's */
#include <SDL3/SDL.h> /* (not SDL_main.h: our own main()) */
#include "sdl_window.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <string>
#include <vector>
#include "port.h"
#include "lib/lib.h"
#include "map/map.h"
#include "run.h"
#include "backend.h"
#include "debug_env.h"
#include "log.h"
#include "world_compose.h"
#include "world_view.h"

static SDL_Window *s_win;
static SDL_Renderer *s_ren;
static SDL_Texture *s_tex; /* the frame, s_tex_w x s_tex_h */
static int s_tex_w, s_tex_h;
static SDL_Texture *s_big; /* sharp scaling: the frame at a whole multiple, smoothed down */
static int s_big_w, s_big_h;
static std::vector<uint32_t> s_rgb; /* the frame shown, s_fw x s_fh */
static int s_fw = 320, s_fh = 200;
static int s_gw = 320, s_gh = 200; /* the game's screen in it (display_frame) */
/* a page over the map (display_pages_over_map): the map's last frame, dimmed, and where the page
 * goes on it, at a whole multiple (s_pk; 0: no page over the map) */
static std::vector<uint32_t> s_backdrop;
static int s_bw, s_bh, s_px, s_py, s_pk;
/* the window's size for the settings (the game's screen, or the wide view's canvas, times the UI
 * scale): what it was last given, so that only a change of the settings resizes it */
static int s_want_w, s_want_h;
int display_fit_canvas(int *w, int *h);
static int s_ptr_wx = -1, s_ptr_wy = -1; /* the pointer's last place in the window (its points) */
static void mouse_at_window(int wx, int wy);
/* the game's mouse (the driver's: x doubled), its buttons; the middle button, the host's */
static uint16_t s_mx = 320, s_my = 100, s_buttons, s_latched;
static bool s_middle;
static uint64_t s_freq, s_start;
static uint64_t s_last_host, s_last_present, s_poll_ms;
static int s_poll_count, s_open;
/* the window closed, or a script's quit: the game ends at its next polling place (the host's
 * loop cannot end it: platform_exit unwinds the game's stack) */
static bool s_quit;
/* a retrace the game waits for: the screen presented by the host at once */
static bool s_present_now;

/* the BIOS data area's cells, 0040:off */
static uint16_t &bda_w(uint16_t off)
{
    return *(uint16_t *)(g_mem + 0x400 + off);
}

static uint8_t &bda_b(uint16_t off)
{
    return g_mem[0x400 + off];
}

/* ---------------------------------------------------------------- the screen */

/* the window lent to another program (sdl_window.h): its last frame, shown instead of the
 * game's; s_lending while its session runs (OPENCOL_SCRIPT then sends it host events) */
static std::vector<uint32_t> s_lent;
static int s_lent_w = 320, s_lent_h = 200;
static bool s_lent_on, s_lending;

/* the game's frame (canvas.h: the wide view's canvas on the map, else A000's 320 x 200) through
 * the DAC; on the canvas the software cursor too, which the game draws only into A000 */
static void palette(uint32_t pal[256])
{
    const uint8_t *dac = platform_dac();
    for (int i = 0; i < 256; i++) {
        uint32_t r = dac[3 * i] & 0x3f, g = dac[3 * i + 1] & 0x3f, b = dac[3 * i + 2] & 0x3f;
        r = r << 2 | r >> 4;
        g = g << 2 | g >> 4;
        b = b << 2 | b >> 4;
        pal[i] = 0xff000000u | r << 16 | g << 8 | b;
    }
}

/* the pointer is over the world view's map: the window draws the cursor there, not the game */
static bool s_world_ptr;

static void convert(void)
{
    uint32_t pal[256];
    palette(pal);
    const uint8_t *src;
    display_frame(&src, &s_gw, &s_gh);
    s_fw = s_gw;
    s_fh = s_gh;
    s_pk = 0;
    s_rgb.resize((size_t)s_fw * s_fh);
    for (size_t i = 0; i < s_rgb.size(); i++)
        s_rgb[i] = pal[src[i]];
    if (screen_is_map()) { /* the map, kept dimmed by 30% for the pages over it */
        s_bw = s_fw;
        s_bh = s_fh;
        s_backdrop.resize(s_rgb.size());
        for (size_t i = 0; i < s_rgb.size(); i++) {
            uint32_t c = s_rgb[i];
            s_backdrop[i] = 0xff000000u | ((c >> 16 & 0xff) * 179 >> 8) << 16
                | ((c >> 8 & 0xff) * 179 >> 8) << 8 | ((c & 0xff) * 179 >> 8);
        }
    } else if (!g_game.game_in_progress)
        s_backdrop.clear(); /* no game: no map behind its pages */
    int cx, cy;
    const uint8_t *shape;
    /* the go-to route over the map; the original's cursor, in the frame's pixels, drawn again over it */
    bool route = path_overlay_draw(s_rgb.data(), s_fw, s_fh) != 0;
    if ((screen_is_map() || route) && !s_world_ptr && cursor_overlay(&cx, &cy, &shape))
        for (int y = 0; y < 16; y++)
            for (int x = 0; x < 16; x++) {
                uint8_t c = shape[y * 16 + x];
                if (c != 0xff && cx + x >= 0 && cx + x < s_fw && cy + y >= 0 && cy + y < s_fh)
                    s_rgb[(size_t)(cy + y) * s_fw + cx + x] = pal[c];
            }
    if (!display_pages_over_map() || s_backdrop.empty())
        return;
    /* the page over the map, a game pixel for a game pixel: the same size as the map's */
    int k = 1;
    if (s_gw * k > s_bw || s_gh * k > s_bh)
        return; /* no room: the page alone */
    std::vector<uint32_t> page;
    page.swap(s_rgb);
    s_rgb = s_backdrop;
    s_fw = s_bw;
    s_fh = s_bh;
    s_pk = k;
    s_px = (s_fw - s_gw * k) / 2;
    s_py = (s_fh - s_gh * k) / 2;
    for (int y = -2; y < s_gh * k + 2; y++) /* a border of 2, then the page */
        for (int x = -2; x < s_gw * k + 2; x++) {
            int fx = s_px + x, fy = s_py + y;
            if (fx < 0 || fy < 0 || fx >= s_fw || fy >= s_fh)
                continue;
            bool in = x >= 0 && y >= 0 && x < s_gw * k && y < s_gh * k;
            s_rgb[(size_t)fy * s_fw + fx] = in ? page[(size_t)(y / k) * s_gw + x / k] : 0xff000000u;
        }
}

/* where the frame goes in the window's pixels: centred, each game pixel the UI scale's points
 * (display_scale, times the window's pixel density); a frame larger than the window at that
 * scale, as large as fits, its aspect kept */
static SDL_Rect s_dst = {0, 0, 320, 200};

static double pixel_density(void)
{
    int ww = 1, wh = 1, ow = 1, oh = 1;
    if (!s_win || !s_ren)
        return 1;
    SDL_GetWindowSize(s_win, &ww, &wh);
    SDL_GetRenderOutputSize(s_ren, &ow, &oh);
    return ww > 0 && ow > 0 ? (double)ow / ww : 1;
}

static void layout(void)
{
    int fh = display_height(s_fh); /* --aspect 4:3: taller pixels */
    int ow = s_fw, oh = fh;
    if (s_ren)
        SDL_GetRenderOutputSize(s_ren, &ow, &oh);
    double k = display_scale() * pixel_density();
    int w = (int)(s_fw * k + 0.5), h = (int)(fh * k + 0.5);
    if (w <= ow && h <= oh && !display_stretch()) {
        s_dst.w = w;
        s_dst.h = h;
    } else if ((long)ow * fh < (long)oh * s_fw) {
        s_dst.w = ow;
        s_dst.h = (int)((long)ow * fh / s_fw);
    } else {
        s_dst.h = oh;
        s_dst.w = (int)((long)oh * s_fw / fh);
    }
    s_dst.x = (ow - s_dst.w) / 2;
    s_dst.y = (oh - s_dst.h) / 2;
}

/* the window's size for the settings: the wide view's canvas (or the original's 320 x 200) times
 * the UI scale, in points; none when the canvas fits the window */
static bool settings_window(int *w, int *h)
{
    bool fit;
    int cw, ch;
    screen_current(&cw, &ch, &fit);
    if (fit)
        return false;
    if (!ch) {
        cw = 320;
        ch = 200;
    }
    *w = cw * display_scale();
    *h = display_height(ch) * display_scale();
    return true;
}

/* the settings changed the window's size: a window neither full screen nor maximized takes it,
 * within the display (where it cannot, layout fits the frame into the window) */
static void window_follows_settings(void)
{
    int w, h;
    if (!s_win || !settings_window(&w, &h) || (w == s_want_w && h == s_want_h))
        return;
    s_want_w = w;
    s_want_h = h;
    if (SDL_GetWindowFlags(s_win) & (SDL_WINDOW_FULLSCREEN | SDL_WINDOW_MAXIMIZED))
        return;
    SDL_Rect usable;
    if (SDL_GetDisplayUsableBounds(SDL_GetDisplayForWindow(s_win), &usable)) {
        w = w < usable.w ? w : usable.w;
        h = h < usable.h ? h : usable.h;
    }
    SDL_SetWindowSize(s_win, w, h);
}

static SDL_Texture *texture(SDL_Texture *t, int *tw, int *th, int w, int h, SDL_TextureAccess access,
                            SDL_ScaleMode mode)
{
    if (t && *tw == w && *th == h)
        return t;
    if (t)
        SDL_DestroyTexture(t);
    t = SDL_CreateTexture(s_ren, SDL_PIXELFORMAT_ARGB8888, access, w, h);
    if (t)
        SDL_SetTextureScaleMode(t, mode);
    *tw = t ? w : 0;
    *th = t ? h : 0;
    return t;
}

/* argb (w x h) into the window at s_dst: a whole multiple by nearest; any other scale sharp, the
 * frame first enlarged by nearest to the next whole multiple, then reduced smoothly, so that no
 * column of pixels is drawn wider than another */
static void draw_frame(const uint32_t *argb, int w, int h)
{
    s_tex = texture(s_tex, &s_tex_w, &s_tex_h, w, h, SDL_TEXTUREACCESS_STREAMING, SDL_SCALEMODE_NEAREST);
    if (!s_tex)
        return;
    SDL_UpdateTexture(s_tex, nullptr, argb, w * 4);
    SDL_SetRenderDrawColor(s_ren, 0, 0, 0, 255);
    SDL_RenderClear(s_ren);
    bool whole = s_dst.w % w == 0 && s_dst.h % h == 0 && s_dst.w / w == s_dst.h / h;
    int k = (s_dst.w + w - 1) / w > (s_dst.h + h - 1) / h ? (s_dst.w + w - 1) / w : (s_dst.h + h - 1) / h;
    if (!whole && k > 1 && (long)w * k <= 8192 && (long)h * k <= 8192)
        s_big =
            texture(s_big, &s_big_w, &s_big_h, w * k, h * k, SDL_TEXTUREACCESS_TARGET, SDL_SCALEMODE_LINEAR);
    SDL_FRect dst = {(float)s_dst.x, (float)s_dst.y, (float)s_dst.w, (float)s_dst.h};
    if (!whole && k > 1 && s_big && s_big_w == w * k && s_big_h == h * k
        && SDL_SetRenderTarget(s_ren, s_big)) {
        SDL_RenderTexture(s_ren, s_tex, nullptr, nullptr);
        SDL_SetRenderTarget(s_ren, nullptr);
        SDL_RenderTexture(s_ren, s_big, nullptr, &dst);
    } else
        SDL_RenderTexture(s_ren, s_tex, nullptr, &dst);
}

/* ---------------------------------------------------------------- the world view (world_view.h) */

static SDL_Texture *s_world, *s_cur, *s_route, *s_wood, *s_blink, *s_slide_tex;
static int s_world_w, s_world_h, s_cur_w, s_cur_h, s_route_w, s_route_h;
static std::vector<uint32_t> s_route_on[2]; /* the route over black and over white: its alpha */
static unsigned s_world_gen = ~0u;
static uint32_t s_world_pal; /* the palette's hash when the world was converted (the water cycles it) */
static uint32_t s_wood_pal;  /* and when the wood was */
static int s_wood_w, s_wood_h;
static std::vector<uint32_t> s_world_rgb;
static int s_blink_w, s_blink_h, s_slide_w, s_slide_h;
static SDL_Texture *s_in_place, *s_through; /* the game's own pixels over the map (world_compose.h) */
static int s_in_place_w, s_in_place_h, s_through_w, s_through_h;
static WorldLayerBox s_in_place_box, s_through_box;
static std::vector<uint32_t> s_in_place_px, s_through_px;
static unsigned s_layers_gen = ~0u; /* the front's copy, and the palette, the layers were made from */
static uint32_t s_layers_pal;
static uint64_t s_world_tick, s_edge_since;
static bool s_world_drag; /* the middle button took the world's map */
/* A left press on the world's map, held back from the game (world_view_left_pans): a drag past a few
 * points pans the map and the game never sees the press; a release before that is the game's click */
static bool s_left_held, s_left_pan;
static float s_left_x, s_left_y;

/* the window's pixels per screen pixel, and the map's rectangle in the window's pixels: false
 * when the world is not shown */
static bool world_frame(double *sx, double *sy, SDL_FRect *map)
{
    if (!s_ren || s_pk || s_lent_on || !world_view_shown() || s_fw != s_gw || s_fh != s_gh)
        return false;
    *sx = (double)s_dst.w / s_fw;
    *sy = (double)s_dst.h / s_fh;
    int x, y, w, h;
    world_view_map_rect(&x, &y, &w, &h);
    map->x = (float)(s_dst.x + x * *sx);
    map->y = (float)(s_dst.y + y * *sy);
    map->w = (float)(w * *sx);
    map->h = (float)(h * *sy);
    return true;
}

/* a point of the window (its points) on the world's map: the world's pixel under it */
static bool world_at(float wx, float wy, double *ax, double *ay)
{
    double sx, sy;
    SDL_FRect m;
    if (!world_frame(&sx, &sy, &m))
        return false;
    double d = pixel_density(), px = wx * d, py = wy * d;
    if (px < m.x || py < m.y || px >= m.x + m.w || py >= m.y + m.h)
        return false;
    double cx, cy, z;
    world_view_camera(&cx, &cy, &z);
    *ax = cx + (px - (m.x + m.w / 2)) / (sx * z);
    *ay = cy + (py - (m.y + m.h / 2)) / (sy * z);
    return true;
}

/* the camera's frame: its glide, and the pointer resting at the window's edge */
static void world_move(void)
{
    uint64_t now = backend_now_us();
    double dt = s_world_tick && now > s_world_tick ? (now - s_world_tick) / 1e6 : 0;
    s_world_tick = now;
    dt = dt > 0.1 ? 0.1 : dt;
    double sx, sy;
    SDL_FRect m;
    if (!world_frame(&sx, &sy, &m)) {
        s_edge_since = 0;
        return;
    }
    world_view_tick(dt);
    int dx, dy;
    if (!settings_edge_scroll() || s_middle || s_buttons || s_left_held || !backend_pointer_edge(&dx, &dy)) {
        s_edge_since = 0;
        return;
    }
    if (!s_edge_since)
        s_edge_since = now;
    if (now - s_edge_since < 300000) /* (as map_pan.cpp: a moment at the edge first) */
        return;
    /* the window's points a second: 900 at speed 5 */
    double cx, cy, z, v = 180 * settings_edge_scroll_speed() * pixel_density() * dt;
    world_view_camera(&cx, &cy, &z);
    world_view_pan(dx * v / (sx * z), dy * v / (sy * z));
}

/* the world over the map's rectangle, through the camera; the pointer again over it */
static void world_draw(void)
{
    double sx, sy;
    SDL_FRect m;
    if (!world_frame(&sx, &sy, &m))
        return;
    int ww, wh;
    unsigned gen;
    const uint8_t *px = world_view_picture(&ww, &wh, &gen);
    if (!px || ww <= 0 || wh <= 0)
        return;
    uint32_t pal[256], ph = 2166136261u;
    palette(pal);
    for (int i = 0; i < 256; i++)
        ph = (ph ^ pal[i]) * 16777619u;
    s_world =
        texture(s_world, &s_world_w, &s_world_h, ww, wh, SDL_TEXTUREACCESS_STREAMING, SDL_SCALEMODE_NEAREST);
    if (!s_world)
        return;
    if (gen != s_world_gen || ph != s_world_pal) {
        s_world_rgb.resize((size_t)ww * wh);
        for (size_t i = 0; i < s_world_rgb.size(); i++)
            s_world_rgb[i] = pal[px[i]];
        SDL_UpdateTexture(s_world, nullptr, s_world_rgb.data(), ww * 4);
        s_world_gen = gen;
        s_world_pal = ph;
    }
    double cx, cy, z;
    world_view_camera(&cx, &cy, &z);
    double kx = sx * z, ky = sy * z; /* the window's pixels per world pixel */
    double x0 = cx - m.w / 2 / kx, y0 = cy - m.h / 2 / ky, x1 = cx + m.w / 2 / kx, y1 = cy + m.h / 2 / ky;
    double cx0 = x0 < 0 ? 0 : x0, cy0 = y0 < 0 ? 0 : y0, cx1 = x1 > ww ? ww : x1, cy1 = y1 > wh ? wh : y1;
    SDL_SetRenderDrawColor(s_ren, 0, 0, 0, 255);
    SDL_RenderFillRect(s_ren, &m);
    int tw, th;
    const uint8_t *tile = world_view_wood() ? world_view_wood_tile(&tw, &th) : nullptr;
    if (tile
        && (x0 < 0 || y0 < 0 || x1 > ww || y1 > wh)) { /* past the edges: the wood, at the screen's scale */
        SDL_Texture *was = s_wood;
        s_wood =
            texture(s_wood, &s_wood_w, &s_wood_h, tw, th, SDL_TEXTUREACCESS_STREAMING, SDL_SCALEMODE_NEAREST);
        if (s_wood && (s_wood != was || ph != s_wood_pal)) {
            std::vector<uint32_t> rgb((size_t)tw * th);
            for (size_t i = 0; i < rgb.size(); i++)
                rgb[i] = pal[tile[i]];
            SDL_UpdateTexture(s_wood, nullptr, rgb.data(), tw * 4);
            s_wood_pal = ph;
        }
        if (s_wood)
            SDL_RenderTextureTiled(s_ren, s_wood, nullptr, (float)sx, &m);
    }
    if (cx1 > cx0 && cy1 > cy0) {
        SDL_FRect src = {(float)cx0, (float)cy0, (float)(cx1 - cx0), (float)(cy1 - cy0)};
        SDL_FRect dst = {(float)(m.x + (cx0 - x0) * kx), (float)(m.y + (cy0 - y0) * ky),
                         (float)((cx1 - cx0) * kx), (float)((cy1 - cy0) * ky)};
        SDL_SetTextureScaleMode(s_world, kx < 1 ? SDL_SCALEMODE_LINEAR : SDL_SCALEMODE_NEAREST);
        SDL_Rect clip = {(int)m.x, (int)m.y, (int)(m.w + 0.5f), (int)(m.h + 0.5f)};
        SDL_SetRenderClipRect(s_ren, &clip);
        SDL_RenderTexture(s_ren, s_world, &src, &dst);
        SDL_SetRenderClipRect(s_ren, nullptr);
    }
    int mx, my, mw, mh;
    double gx, gy, gw, gh;
    world_view_map_rect(&mx, &my, &mw, &mh);
    world_view_game_rect(&gx, &gy, &gw, &gh);
    SDL_FRect game_src = {(float)mx, (float)my, (float)mw, (float)mh};
    SDL_FRect game_dst = {(float)(m.x + (gx - x0) * kx), (float)(m.y + (gy - y0) * ky), (float)(gw * kx),
                          (float)(gh * ky)};
    SDL_Rect clip = {(int)m.x, (int)m.y, (int)(m.w + 0.5f), (int)(m.h + 0.5f)};
    /* a unit sliding (world_view.h's WorldSlide): its picture between its two squares */
    double sx0, sy0;
    const uint8_t *spx, *smask;
    if (world_view_slide_sprite(&sx0, &sy0, &spx, &smask)) {
        enum { T = 16 };
        uint32_t px16[T * T];
        for (int i = 0; i < T * T; i++)
            px16[i] = smask[i] ? 0 : pal[spx[i]];
        s_slide_tex = texture(s_slide_tex, &s_slide_w, &s_slide_h, T, T, SDL_TEXTUREACCESS_STREAMING,
                              SDL_SCALEMODE_NEAREST);
        if (s_slide_tex) {
            SDL_SetTextureBlendMode(s_slide_tex, SDL_BLENDMODE_BLEND);
            SDL_SetTextureScaleMode(s_slide_tex, kx < 1 ? SDL_SCALEMODE_LINEAR : SDL_SCALEMODE_NEAREST);
            SDL_UpdateTexture(s_slide_tex, nullptr, px16, T * 4);
            SDL_FRect dst = {(float)(m.x + (sx0 - x0) * kx), (float)(m.y + (sy0 - y0) * ky), (float)(T * kx),
                             (float)(T * ky)};
            SDL_SetRenderClipRect(s_ren, &clip);
            SDL_RenderTexture(s_ren, s_slide_tex, nullptr, &dst);
            SDL_SetRenderClipRect(s_ren, nullptr);
        }
    }
    /* the cursor's blink, from the world's own pictures: the square bare, or view mode's cursor */
    int qx, qy;
    uint8_t bpx[256], bmask[256];
    if (world_blink(&qx, &qy, bpx, bmask)) {
        enum { T = 16 };
        uint32_t px16[T * T];
        for (int i = 0; i < T * T; i++)
            px16[i] = bmask[i] ? 0 : pal[bpx[i]];
        s_blink = texture(s_blink, &s_blink_w, &s_blink_h, T, T, SDL_TEXTUREACCESS_STREAMING,
                          SDL_SCALEMODE_NEAREST);
        if (s_blink) {
            SDL_SetTextureBlendMode(s_blink, SDL_BLENDMODE_BLEND);
            SDL_SetTextureScaleMode(s_blink, kx < 1 ? SDL_SCALEMODE_LINEAR : SDL_SCALEMODE_NEAREST);
            SDL_UpdateTexture(s_blink, nullptr, px16, T * 4);
            SDL_FRect dst = {(float)(m.x + (qx * T - x0) * kx), (float)(m.y + (qy * T - y0) * ky),
                             (float)(T * kx), (float)(T * ky)};
            SDL_SetRenderClipRect(s_ren, &clip);
            SDL_RenderTexture(s_ren, s_blink, nullptr, &dst);
            SDL_SetRenderClipRect(s_ren, nullptr);
        }
    }
    /* the game's own pixels over its map, by what drew them (world_compose.h): made again when the
     * front or the palette changed */
    const uint8_t *frame, *tags = canvas_front_tags();
    int fw, fh;
    display_frame(&frame, &fw, &fh);
    bool layers = tags && mw > 0 && mh > 0 && mx + mw <= fw && my + mh <= fh;
    if (layers
        && (canvas_front_gen() != s_layers_gen || ph != s_layers_pal
            || (int)s_in_place_px.size() != mw * mh)) {
        s_in_place_px.resize((size_t)mw * mh);
        s_through_px.resize((size_t)mw * mh);
        world_layers(frame, tags, fw, mx, my, mw, mh, pal, s_in_place_px.data(), s_through_px.data(),
                     &s_in_place_box, &s_through_box);
        /* (each its box alone: most of the time nothing, the map the map's own) */
        for (int k = 0; k < 2; k++) {
            const WorldLayerBox &b = k ? s_through_box : s_in_place_box;
            SDL_Texture *&t = k ? s_through : s_in_place;
            if (!b.n)
                continue;
            t = k ? texture(t, &s_through_w, &s_through_h, mw, mh, SDL_TEXTUREACCESS_STREAMING,
                            SDL_SCALEMODE_NEAREST)
                  : texture(t, &s_in_place_w, &s_in_place_h, mw, mh, SDL_TEXTUREACCESS_STREAMING,
                            SDL_SCALEMODE_NEAREST);
            if (!t)
                continue;
            const std::vector<uint32_t> &px = k ? s_through_px : s_in_place_px;
            SDL_Rect r = {b.x0, b.y0, b.x1 - b.x0, b.y1 - b.y0};
            SDL_SetTextureBlendMode(t, SDL_BLENDMODE_BLEND);
            SDL_UpdateTexture(t, &r, px.data() + (size_t)b.y0 * mw + b.x0, mw * 4);
        }
        s_layers_gen = canvas_front_gen();
        s_layers_pal = ph;
    }
    /* what else the game drew over its map (an effect): through the camera, where it is in the world */
    const WorldLayerBox &tb = s_through_box, &ib = s_in_place_box;
    if (layers && s_through && tb.n) {
        SDL_FRect src = {(float)tb.x0, (float)tb.y0, (float)(tb.x1 - tb.x0), (float)(tb.y1 - tb.y0)};
        float ex = game_dst.w / mw, ey = game_dst.h / mh;
        SDL_FRect dst = {game_dst.x + tb.x0 * ex, game_dst.y + tb.y0 * ey, src.w * ex, src.h * ey};
        SDL_SetTextureScaleMode(s_through, kx < 1 ? SDL_SCALEMODE_LINEAR : SDL_SCALEMODE_NEAREST);
        SDL_SetRenderClipRect(s_ren, &clip);
        SDL_RenderTexture(s_ren, s_through, &src, &dst);
        SDL_SetRenderClipRect(s_ren, nullptr);
    }
    /* the go-to route (path_preview.cpp), drawn over the game's map, through the camera: drawn over
     * black and over white, its colour and its see-through come back */
    for (int k = 0; k < 2; k++)
        s_route_on[k].assign((size_t)s_fw * s_fh, k ? 0xffffffffu : 0xff000000u);
    if (path_overlay_draw(s_route_on[0].data(), s_fw, s_fh)
        && path_overlay_draw(s_route_on[1].data(), s_fw, s_fh)) {
        std::vector<uint32_t> &a = s_route_on[0], &b = s_route_on[1];
        for (size_t i = 0; i < a.size(); i++) {
            uint32_t al = 255 - ((b[i] >> 8 & 0xff) - (a[i] >> 8 & 0xff));
            uint32_t r = al ? (a[i] >> 16 & 0xff) * 255 / al : 0, g = al ? (a[i] >> 8 & 0xff) * 255 / al : 0,
                     bl = al ? (a[i] & 0xff) * 255 / al : 0;
            a[i] = al << 24 | (r > 255 ? 255 : r) << 16 | (g > 255 ? 255 : g) << 8 | (bl > 255 ? 255 : bl);
        }
        s_route = texture(s_route, &s_route_w, &s_route_h, s_fw, s_fh, SDL_TEXTUREACCESS_STREAMING,
                          SDL_SCALEMODE_NEAREST);
        if (s_route) {
            SDL_SetTextureBlendMode(s_route, SDL_BLENDMODE_BLEND);
            SDL_SetTextureScaleMode(s_route, kx < 1 ? SDL_SCALEMODE_LINEAR : SDL_SCALEMODE_NEAREST);
            SDL_UpdateTexture(s_route, nullptr, a.data(), s_fw * 4);
            SDL_SetRenderClipRect(s_ren, &clip);
            SDL_RenderTexture(s_ren, s_route, &game_src, &game_dst);
            SDL_SetRenderClipRect(s_ren, nullptr);
        }
    }
    /* the menus and popups: their own pixels, where the game drew them, at its scale */
    if (layers && s_in_place && ib.n) {
        SDL_FRect src = {(float)ib.x0, (float)ib.y0, (float)(ib.x1 - ib.x0), (float)(ib.y1 - ib.y0)};
        SDL_FRect dst = {(float)(s_dst.x + (mx + ib.x0) * sx), (float)(s_dst.y + (my + ib.y0) * sy),
                         (float)(src.w * sx), (float)(src.h * sy)};
        SDL_RenderTexture(s_ren, s_in_place, &src, &dst);
    }
    /* the game's cursor at the pointer itself (the game's mouse is at the same place on its own map) */
    int hx0, hy0;
    const uint8_t *shape;
    double pd = pixel_density();
    if (s_ptr_wx < 0 || s_ptr_wx * pd < m.x || s_ptr_wy * pd < m.y || s_ptr_wx * pd >= m.x + m.w
        || s_ptr_wy * pd >= m.y + m.h || !cursor_overlay(&hx0, &hy0, &shape))
        return;
    uint32_t c[256];
    for (int i = 0; i < 256; i++)
        c[i] = shape[i] == 0xff ? 0 : pal[shape[i]];
    s_cur = texture(s_cur, &s_cur_w, &s_cur_h, 16, 16, SDL_TEXTUREACCESS_STREAMING, SDL_SCALEMODE_NEAREST);
    if (!s_cur)
        return;
    SDL_SetTextureBlendMode(s_cur, SDL_BLENDMODE_BLEND);
    SDL_UpdateTexture(s_cur, nullptr, c, 16 * 4);
    double d = pixel_density();
    int hsx, hsy; /* the hot spot at the pointer (the game's drawn cursor trails a moving camera) */
    cursor_hot_spot(&hsx, &hsy);
    float hx = (float)(-hsx * sx), hy = (float)(-hsy * sy);
    SDL_FRect dst = {(float)(s_ptr_wx * d) + hx, (float)(s_ptr_wy * d) + hy, (float)(16 * sx),
                     (float)(16 * sy)};
    SDL_RenderTexture(s_ren, s_cur, nullptr, &dst);
}

static void present(void)
{
    s_last_present = backend_now_us();
    int fw = s_fw, fh = s_fh, gw = s_gw, gh = s_gh, pk = s_pk;
    convert();
    if (!s_ren)
        return;
    window_follows_settings();
    layout();
    world_view_frame(); /* the world drawn again where the game's data changed, the loop away or not */
    world_move();
    bool world = world_view_shown();
    if ((fw != s_fw || fh != s_fh || gw != s_gw || gh != s_gh || pk != s_pk || world || s_world_ptr)
        && s_ptr_wx >= 0)
        mouse_at_window(s_ptr_wx, s_ptr_wy); /* another screen, or the camera moved: the pointer's place */
    draw_frame(s_rgb.data(), s_fw, s_fh);
    world_draw();
    SDL_RenderPresent(s_ren);
}

/* ---------------------------------------------------------------- screenshots (PNG, stored) */

static uint32_t crc32_update(uint32_t crc, const uint8_t *p, size_t n)
{
    static uint32_t table[256];
    if (!table[1])
        for (uint32_t i = 0; i < 256; i++) {
            uint32_t c = i;
            for (int k = 0; k < 8; k++)
                c = c & 1 ? 0xedb88320u ^ (c >> 1) : c >> 1;
            table[i] = c;
        }
    crc = ~crc;
    while (n--)
        crc = table[(crc ^ *p++) & 0xff] ^ (crc >> 8);
    return ~crc;
}

static void put32(std::vector<uint8_t> &v, uint32_t x)
{
    v.push_back((uint8_t)(x >> 24));
    v.push_back((uint8_t)(x >> 16));
    v.push_back((uint8_t)(x >> 8));
    v.push_back((uint8_t)x);
}

static void chunk(FILE *f, const char *type, const std::vector<uint8_t> &data)
{
    std::vector<uint8_t> c;
    put32(c, (uint32_t)data.size());
    c.insert(c.end(), type, type + 4);
    c.insert(c.end(), data.begin(), data.end());
    put32(c, crc32_update(0, c.data() + 4, c.size() - 4));
    fwrite(c.data(), 1, c.size(), f);
}

/* pixels (w x h, ARGB) as a PNG, each scale x scale */
static void write_png(const char *path, const uint32_t *pixels, int pw, int ph, int scale)
{
    int w = pw * scale, h = ph * scale;
    std::vector<uint8_t> raw;
    raw.reserve((size_t)h * (1 + 3 * w));
    for (int y = 0; y < h; y++) {
        raw.push_back(0);
        for (int x = 0; x < w; x++) {
            uint32_t p = pixels[(y / scale) * pw + x / scale];
            raw.push_back((uint8_t)(p >> 16));
            raw.push_back((uint8_t)(p >> 8));
            raw.push_back((uint8_t)p);
        }
    }
    std::vector<uint8_t> z = {0x78, 0x01};
    for (size_t at = 0; at < raw.size(); at += 65535) {
        size_t n = raw.size() - at < 65535 ? raw.size() - at : 65535;
        z.push_back(at + n == raw.size() ? 1 : 0);
        z.push_back((uint8_t)n);
        z.push_back((uint8_t)(n >> 8));
        z.push_back((uint8_t)~n);
        z.push_back((uint8_t)(~n >> 8));
        z.insert(z.end(), raw.begin() + at, raw.begin() + at + n);
    }
    uint32_t a = 1, b = 0;
    for (uint8_t c : raw) {
        a = (a + c) % 65521;
        b = (b + a) % 65521;
    }
    put32(z, b << 16 | a);
    FILE *f = fopen(path, "wb");
    if (!f) {
        log_msg(LOG_WARN, "cannot write %s", path);
        return;
    }
    static const uint8_t sig[8] = {0x89, 'P', 'N', 'G', '\r', '\n', 0x1a, '\n'};
    fwrite(sig, 1, 8, f);
    std::vector<uint8_t> ihdr;
    put32(ihdr, (uint32_t)w);
    put32(ihdr, (uint32_t)h);
    ihdr.insert(ihdr.end(), {8, 2, 0, 0, 0}); /* 8 bits, RGB */
    chunk(f, "IHDR", ihdr);
    chunk(f, "IDAT", z);
    chunk(f, "IEND", {});
    fclose(f);
}

static const char *s_shot;
static uint64_t s_shot_every, s_next_shot;
static int s_shot_n, s_shot_scale = 2;

static void shot(const char *name)
{
    char path[1024];
    if (name)
        snprintf(path, sizeof path, "%s-%s.png", s_shot ? s_shot : "opencol", name);
    else
        snprintf(path, sizeof path, "%s-%04d.png", s_shot, ++s_shot_n);
    if (s_lent_on) {
        write_png(path, s_lent.data(), s_lent_w, s_lent_h, s_shot_scale);
        return;
    }
    convert();
    write_png(path, s_rgb.data(), s_fw, s_fh, s_shot_scale);
}

/* the window as the renderer drew it (its pixels), for checking the scaling */
static void window_shot(const char *name)
{
    if (!s_ren)
        return;
    int ow, oh;
    SDL_GetRenderOutputSize(s_ren, &ow, &oh);
    std::vector<uint32_t> px((size_t)ow * oh);
    convert();
    layout();
    draw_frame(s_rgb.data(), s_fw, s_fh);
    world_draw();
    SDL_Surface *read = SDL_RenderReadPixels(s_ren, nullptr);
    SDL_Surface *argb = read ? SDL_ConvertSurface(read, SDL_PIXELFORMAT_ARGB8888) : nullptr;
    if (argb && argb->w == ow && argb->h == oh)
        for (int y = 0; y < oh; y++)
            memcpy(&px[(size_t)y * ow], (const uint8_t *)argb->pixels + (size_t)y * argb->pitch,
                   (size_t)ow * 4);
    else
        log_msg(LOG_WARN, "SDL_RenderReadPixels: %s", SDL_GetError());
    SDL_DestroySurface(argb);
    SDL_DestroySurface(read);
    SDL_RenderPresent(s_ren);
    char path[1024];
    snprintf(path, sizeof path, "%s-%s.png", s_shot ? s_shot : "opencol", name);
    write_png(path, px.data(), ow, oh, 1);
}

/* ---------------------------------------------------------------- OPENCOL_RECORD */

static FILE *s_record;                    /* the session as a key script, or none */
static uint32_t s_rec_peeks, s_rec_reads; /* "no key" polls and mouse reads since the last step */

static void record(const char *fmt, unsigned a, unsigned b, unsigned c, unsigned d)
{
    fprintf(s_record, fmt, a, b, c, d);
    fputc(' ', s_record);
    fflush(s_record);
    s_rec_peeks = s_rec_reads = 0;
}

/* ---------------------------------------------------------------- keyboard */

/* the BIOS's buffer: a ring of words from 0040:[0080] to 0040:[0082], the head and tail at
 * 001A and 001C; full when the tail would meet the head (15 keys) */
static void key_push(uint16_t key)
{
    uint16_t tail = bda_w(0x1c), next = (uint16_t)(tail + 2);
    if (next >= bda_w(0x82))
        next = bda_w(0x80);
    if (next == bda_w(0x1a))
        return; /* full: the BIOS beeps */
    bda_w(tail) = key;
    bda_w(0x1c) = next;
}

extern "C" uint16_t backend_key_peek(void)
{
    uint16_t head = bda_w(0x1a);
    if (head == bda_w(0x1c)) {
        s_rec_peeks++;
        return 0;
    }
    return bda_w(head);
}

static uint16_t key_pop(void)
{
    uint16_t head = bda_w(0x1a), key = bda_w(head), next = (uint16_t)(head + 2);
    if (next >= bda_w(0x82))
        next = bda_w(0x80);
    bda_w(0x1a) = next;
    return key;
}

extern "C" uint16_t backend_key_read(void)
{
    for (;;) {
        platform_poll();
        if (bda_w(0x1a) != bda_w(0x1c)) {
            uint16_t key = key_pop();
            if (s_record)
                record("0x%04x@%u", key, s_rec_peeks, 0, 0);
            return key;
        }
        port_yield(1); /* nothing to do until a key: the host may sleep */
    }
}

/* a key press as int 16h 00h returns it: scan code << 8 | ASCII; 0 for a key it does not
 * return (the PC/AT's set 1 scan codes, a US layout) */
static uint16_t bios_code(SDL_Scancode sc, int shift, int ctrl, int alt, int caps, int numlock)
{
    if (sc >= SDL_SCANCODE_A && sc <= SDL_SCANCODE_Z) {
        static const uint8_t scan[26] = {0x1e, 0x30, 0x2e, 0x20, 0x12, 0x21, 0x22, 0x23, 0x17,
                                         0x24, 0x25, 0x26, 0x32, 0x31, 0x18, 0x19, 0x10, 0x13,
                                         0x1f, 0x14, 0x16, 0x2f, 0x11, 0x2d, 0x15, 0x2c};
        int i = sc - SDL_SCANCODE_A;
        if (alt)
            return (uint16_t)(scan[i] << 8);
        if (ctrl)
            return (uint16_t)(scan[i] << 8 | (i + 1));
        return (uint16_t)(scan[i] << 8 | (((shift ^ caps) ? 'A' : 'a') + i));
    }
    if (sc >= SDL_SCANCODE_1 && sc <= SDL_SCANCODE_0) {
        int i = sc - SDL_SCANCODE_1; /* 1..9, 0 */
        if (alt)
            return (uint16_t)((0x78 + i) << 8);
        if (ctrl)
            return i == 1 ? 0x0300 : i == 5 ? 0x071e : 0; /* ctrl-2 NUL, ctrl-6 RS */
        static const char normal[] = "1234567890", shifted[] = "!@#$%^&*()";
        return (uint16_t)((0x02 + i) << 8 | (uint8_t)(shift ? shifted[i] : normal[i]));
    }
    if (sc >= SDL_SCANCODE_F1 && sc <= SDL_SCANCODE_F10) {
        int i = sc - SDL_SCANCODE_F1;
        return (uint16_t)((alt ? 0x68 : ctrl ? 0x5e : shift ? 0x54 : 0x3b) + i) << 8;
    }
    static const struct {
        SDL_Scancode sc;
        uint8_t scan;
        char lo, hi;
        uint16_t ctrl, alt;
    } keys[] = {
        {SDL_SCANCODE_ESCAPE, 0x01, 0x1b, 0x1b, 0x011b, 0},
        {SDL_SCANCODE_MINUS, 0x0c, '-', '_', 0x0c1f, 0x8200},
        {SDL_SCANCODE_EQUALS, 0x0d, '=', '+', 0, 0x8300},
        {SDL_SCANCODE_BACKSPACE, 0x0e, 0x08, 0x08, 0x0e7f, 0},
        {SDL_SCANCODE_TAB, 0x0f, 0x09, 0, 0, 0}, /* shift-tab 0F00 */
        {SDL_SCANCODE_LEFTBRACKET, 0x1a, '[', '{', 0x1a1b, 0},
        {SDL_SCANCODE_RIGHTBRACKET, 0x1b, ']', '}', 0x1b1d, 0},
        {SDL_SCANCODE_RETURN, 0x1c, 0x0d, 0x0d, 0x1c0a, 0},
        {SDL_SCANCODE_KP_ENTER, 0x1c, 0x0d, 0x0d, 0x1c0a, 0},
        {SDL_SCANCODE_SEMICOLON, 0x27, ';', ':', 0, 0},
        {SDL_SCANCODE_APOSTROPHE, 0x28, '\'', '"', 0, 0},
        {SDL_SCANCODE_GRAVE, 0x29, '`', '~', 0, 0},
        {SDL_SCANCODE_BACKSLASH, 0x2b, '\\', '|', 0x2b1c, 0},
        {SDL_SCANCODE_COMMA, 0x33, ',', '<', 0, 0},
        {SDL_SCANCODE_PERIOD, 0x34, '.', '>', 0, 0},
        {SDL_SCANCODE_SLASH, 0x35, '/', '?', 0, 0},
        {SDL_SCANCODE_KP_DIVIDE, 0x35, '/', '/', 0, 0},
        {SDL_SCANCODE_KP_MULTIPLY, 0x37, '*', '*', 0, 0},
        {SDL_SCANCODE_SPACE, 0x39, ' ', ' ', 0x3920, 0x3920},
        {SDL_SCANCODE_KP_MINUS, 0x4a, '-', '-', 0, 0},
        {SDL_SCANCODE_KP_PLUS, 0x4e, '+', '+', 0, 0},
    };
    for (auto &k : keys)
        if (k.sc == sc) {
            if (alt)
                return k.alt;
            if (ctrl)
                return k.ctrl;
            return (uint16_t)(k.scan << 8 | (uint8_t)(shift ? k.hi : k.lo));
        }
    /* the cursor keys: the gray ones, and the keypad's (digits when NumLock xor shift; the
     * timer driver keeps NumLock off) */
    static const struct {
        SDL_Scancode gray, kp;
        uint8_t scan;
        char digit;
        uint16_t ctrl;
    } nav[] = {
        {SDL_SCANCODE_HOME, SDL_SCANCODE_KP_7, 0x47, '7', 0x7700},
        {SDL_SCANCODE_UP, SDL_SCANCODE_KP_8, 0x48, '8', 0},
        {SDL_SCANCODE_PAGEUP, SDL_SCANCODE_KP_9, 0x49, '9', 0x8400},
        {SDL_SCANCODE_LEFT, SDL_SCANCODE_KP_4, 0x4b, '4', 0x7300},
        {SDL_SCANCODE_UNKNOWN, SDL_SCANCODE_KP_5, 0x4c, '5', 0},
        {SDL_SCANCODE_RIGHT, SDL_SCANCODE_KP_6, 0x4d, '6', 0x7400},
        {SDL_SCANCODE_END, SDL_SCANCODE_KP_1, 0x4f, '1', 0x7500},
        {SDL_SCANCODE_DOWN, SDL_SCANCODE_KP_2, 0x50, '2', 0},
        {SDL_SCANCODE_PAGEDOWN, SDL_SCANCODE_KP_3, 0x51, '3', 0x7600},
        {SDL_SCANCODE_INSERT, SDL_SCANCODE_KP_0, 0x52, '0', 0},
        {SDL_SCANCODE_DELETE, SDL_SCANCODE_KP_PERIOD, 0x53, '.', 0},
    };
    for (auto &n : nav)
        if ((n.gray != SDL_SCANCODE_UNKNOWN && sc == n.gray) || sc == n.kp) {
            if (alt)
                return 0;
            if (ctrl)
                return n.ctrl;
            if (sc == n.kp && (numlock ^ shift))
                return (uint16_t)(n.scan << 8 | (uint8_t)n.digit);
            return (uint16_t)(n.scan << 8);
        }
    return 0;
}

/* 0040:0017 (right shift 01, left shift 02, ctrl 04, alt 08; NumLock 20 and the rest kept,
 * CapsLock 40 the host's) and 0040:0018 (left ctrl 01, left alt 02) */
static void shift_flags(void)
{
    if (s_record)
        return; /* as the oracle's BIOS: none down */
    SDL_Keymod m = SDL_GetModState();
    uint8_t f = (uint8_t)(bda_b(0x17) & 0xb0);
    if (m & SDL_KMOD_RSHIFT)
        f |= 0x01;
    if (m & SDL_KMOD_LSHIFT)
        f |= 0x02;
    if (m & SDL_KMOD_CTRL)
        f |= 0x04;
    if (m & SDL_KMOD_ALT)
        f |= 0x08;
    if (m & SDL_KMOD_CAPS)
        f |= 0x40;
    bda_b(0x17) = f;
    bda_b(0x18) =
        (uint8_t)((bda_b(0x18) & 0xfc) | (m & SDL_KMOD_LCTRL ? 1 : 0) | (m & SDL_KMOD_LALT ? 2 : 0));
}

static void key_press(SDL_Scancode sc, uint16_t mod)
{
    uint8_t f = bda_b(0x17);
    uint16_t key = bios_code(sc, (mod & SDL_KMOD_SHIFT) ? 1 : 0, (mod & SDL_KMOD_CTRL) ? 1 : 0,
                             (mod & SDL_KMOD_ALT) ? 1 : 0, (f & 0x40) ? 1 : 0, (f & 0x20) ? 1 : 0);
    if (key)
        key_push(key);
}

/* --keys: each key typed `ms` milliseconds after the one before */
static std::vector<std::pair<uint16_t, uint16_t>> s_script_keys;
static size_t s_script_key_next;
static uint64_t s_script_key_at;

extern "C" void port_keys(const uint16_t *pairs, int n)
{
    s_script_keys.clear();
    for (int i = 0; i < n; i++)
        s_script_keys.push_back({pairs[2 * i], pairs[2 * i + 1]});
    s_script_key_next = 0;
    s_script_key_at = backend_now_us();
}

/* ---------------------------------------------------------------- mouse */

static int s_moved;

/* a position on the screen (320 x 200) as the driver's */
static void mouse_to(int x, int y);

/* a position in the window (its points; the renderer's pixels may be more) on the screen */
static void mouse_at_window(int wx, int wy)
{
    s_ptr_wx = wx;
    s_ptr_wy = wy;
    int fw, fh;
    const uint8_t *frame;
    display_frame(&frame, &fw, &fh); /* the screen shown now, which a frame not yet presented may change */
    if (!s_lent_on && (fw != s_gw || fh != s_gh)) {
        convert();
        layout();
    }
    int ww = 1, wh = 1, ow = 1, oh = 1;
    SDL_GetWindowSize(s_win, &ww, &wh);
    if (s_ren)
        SDL_GetRenderOutputSize(s_ren, &ow, &oh);
    else
        ow = ww, oh = wh;
    long px = (long)wx * ow / (ww > 0 ? ww : 1), py = (long)wy * oh / (wh > 0 ? wh : 1);
    long x = px - s_dst.x, y = py - s_dst.y;
    s_world_ptr = false;
    if (!s_pk && !s_lent_on && (world_view_live() || world_view_animating()) && s_dst.w > 0 && s_dst.h > 0) {
        int gx, gy; /* the world view: the place on the game's map that shows what the pointer is on */
        if (world_view_to_game((double)x * s_fw / s_dst.w, (double)y * s_fh / s_dst.h, &gx, &gy)) {
            s_world_ptr = true;
            mouse_to(gx, gy);
            return;
        }
    }
    x = x < 0 ? -1 : x * s_fw / s_dst.w;
    y = y < 0 ? -1 : y * s_fh / s_dst.h;
    if (s_pk) { /* a page over the map: its rectangle */
        x = x < s_px ? -1 : (x - s_px) / s_pk;
        y = y < s_py ? -1 : (y - s_py) / s_pk;
    }
    mouse_to((int)x, (int)y);
}

/* the game's screen (s_gw x s_gh: the wide view's canvas, or 320 x 200) */
static void mouse_to(int x, int y)
{
    x = x < 0 ? 0 : x > s_gw - 1 ? s_gw - 1 : x;
    y = y < 0 ? 0 : y > s_gh - 1 ? s_gh - 1 : y;
    uint16_t dx = (uint16_t)(x * 2), dy = (uint16_t)y;
    if (dx != s_mx || dy != s_my) {
        s_mx = dx;
        s_my = dy;
        s_moved = 1;
    }
}

static std::vector<std::string> s_script;

/* ---- the map's edge scroll and the middle button (src/port/map_pan.cpp) */

extern "C" int backend_pointer_edge(int *dx, int *dy)
{
    *dx = *dy = 0;
    bool focus = !s_script.empty() /* (a script's run: the pointer the script moves) */
        || (SDL_GetMouseFocus() == s_win && SDL_GetKeyboardFocus() == s_win);
    if (!s_win || !focus || s_ptr_wx < 0)
        return 0;
    int ww = 0, wh = 0;
    SDL_GetWindowSize(s_win, &ww, &wh);
    enum { EDGE = 4 }; /* the window's points: full screen, the screen's last ones */
    *dx = s_ptr_wx < EDGE ? -1 : s_ptr_wx >= ww - EDGE ? 1 : 0;
    *dy = s_ptr_wy < EDGE ? -1 : s_ptr_wy >= wh - EDGE ? 1 : 0;
    return *dx || *dy;
}

extern "C" int backend_middle_button(void)
{
    return s_middle;
}

/* the wheel's turns since the last call: whole notches (a trackpad's small steps add up), the
 * rest dropped once one is taken, so one flick is one step */
static float s_wheel;

extern "C" int backend_wheel(void)
{
    int n = s_wheel >= 1 ? 1 : s_wheel <= -1 ? -1 : 0;
    if (n)
        s_wheel = 0;
    return n;
}

/* the wheel's turns since the last call, all of them, a trackpad's fractions too: a list scrolls
 * by them a pixel at a time (scroll_list.cpp) */
extern "C" float backend_wheel_amount(void)
{
    float n = s_wheel;
    s_wheel = 0;
    return n;
}

static void mouse_button(int bit, int down)
{
    if (down) {
        s_buttons |= (uint16_t)bit;
        s_latched |= (uint16_t)bit;
    } else
        s_buttons &= (uint16_t)~bit;
}

/* recording: the mouse as the game was last given it; it changes only at a read, as the
 * oracle's script steps do (headless.cpp) */
static uint16_t s_rec_x = 320, s_rec_y = 100, s_rec_b;
static int s_rec_moved;

extern "C" uint16_t backend_mouse(uint16_t *x, uint16_t *y)
{
    uint16_t b = (uint16_t)(s_buttons | s_latched);
    s_latched = 0;
    if (s_record) {
        if (s_mx != s_rec_x || s_my != s_rec_y || b != s_rec_b) {
            record("mouse@%u,%u,%u,%u", s_mx / 2u, s_my, b, s_rec_reads);
            s_rec_moved |= s_mx != s_rec_x || s_my != s_rec_y;
            s_rec_x = s_mx;
            s_rec_y = s_my;
            s_rec_b = b;
        } else
            s_rec_reads++;
        *x = s_rec_x;
        *y = s_rec_y;
        return s_rec_b;
    }
    *x = s_mx;
    *y = s_my;
    return b;
}

extern "C" int backend_mouse_moved(uint16_t *x, uint16_t *y)
{
    if (s_record) {
        if (!s_rec_moved)
            return 0;
        s_rec_moved = 0;
        *x = s_rec_x;
        *y = s_rec_y;
        return 1;
    }
    if (!s_moved)
        return 0;
    s_moved = 0;
    *x = s_mx;
    *y = s_my;
    return 1;
}

/* the reset: the handler gets the pointer's position at its first poll (recording: the driver's
 * reset position, as the oracle's) */
extern "C" void backend_mouse_reset(void)
{
    s_moved = 1;
    s_rec_x = 320;
    s_rec_y = 100;
    s_rec_b = 0;
    s_rec_moved = 0;
}

/* ---------------------------------------------------------------- the retrace
 *
 * Mode 13h's frame is 70.09 a second; 3DA's bit 3 is on for its last 0.6 ms (bit 0 with it, and
 * alternating between reads otherwise, as the horizontal blanking would). A retrace the game
 * waits for is a moment to present the screen (a palette fade shows its steps). */
extern "C" uint8_t backend_input_status(void)
{
    static uint8_t hblank;
    uint64_t now = backend_now_us();
    if (now % 14268 >= 14268 - 600) {
        if (now - s_last_present >= 16666) {
            s_present_now = true;
            port_yield(0);
        }
        return 0x09;
    }
    hblank ^= 1;
    return hblank;
}

/* ---------------------------------------------------------------- OPENCOL_SCRIPT */

static size_t s_script_next;
static uint64_t s_script_at;

static void script_parse(const char *text)
{
    std::string t;
    auto add = [](const std::string &tok) {
        int x, y;
        if (sscanf(tok.c_str(), "click:%d,%d", &x, &y) == 2
            || sscanf(tok.c_str(), "rclick:%d,%d", &x, &y) == 2) {
            const char *b = tok[0] == 'r' ? "2" : "1";
            s_script.push_back("move:" + std::to_string(x) + "," + std::to_string(y));
            s_script.push_back("wait:50");
            s_script.push_back(std::string("down:") + b);
            s_script.push_back("wait:120");
            s_script.push_back(std::string("up:") + b);
        } else
            s_script.push_back(tok);
    };
    for (const char *p = text;; p++) {
        if (*p == ' ' || *p == '\t' || *p == '\n' || !*p) {
            if (!t.empty())
                add(t);
            t.clear();
            if (!*p)
                break;
        } else
            t += *p;
    }
}

static void screen_to_window(int x, int y, int *wx, int *wy);

/* the script's input as the host's events, for the program the window is lent to */
static void lent_key(SDL_Scancode sc, uint16_t mod)
{
    SDL_Event e = {};
    e.type = SDL_EVENT_KEY_DOWN;
    e.key.windowID = SDL_GetWindowID(s_win);
    e.key.down = true;
    e.key.scancode = sc;
    e.key.key = SDL_GetKeyFromScancode(sc, (SDL_Keymod)mod, true);
    e.key.mod = mod;
    SDL_PushEvent(&e);
    e.type = SDL_EVENT_KEY_UP;
    e.key.down = false;
    SDL_PushEvent(&e);
}

static int s_lent_x, s_lent_y;

static void lent_mouse(Uint32 type, int button)
{
    SDL_Event e = {};
    int wx, wy;
    screen_to_window(s_lent_x, s_lent_y, &wx, &wy);
    e.type = type;
    if (type == SDL_EVENT_MOUSE_MOTION) {
        e.motion.windowID = SDL_GetWindowID(s_win);
        e.motion.x = (float)wx;
        e.motion.y = (float)wy;
    } else {
        e.button.windowID = SDL_GetWindowID(s_win);
        e.button.button = (Uint8)(button == 2 ? SDL_BUTTON_RIGHT : SDL_BUTTON_LEFT);
        e.button.down = type == SDL_EVENT_MOUSE_BUTTON_DOWN;
        e.button.x = (float)wx;
        e.button.y = (float)wy;
    }
    SDL_PushEvent(&e);
}

/* pmove:X,Y (the window's points), mdown, mup, ldown, lup (the middle or left button there),
 * pwheel:N (tenths of a notch, there), pinch:N (percent): the host's events, as the window would
 * send them */
static bool script_pointer(const char *s)
{
    static float x = -1, y = -1;
    int a, b;
    SDL_Event e;
    memset(&e, 0, sizeof e);
    if (sscanf(s, "pmove:%d,%d", &a, &b) == 2) {
        e.type = SDL_EVENT_MOUSE_MOTION;
        e.motion.windowID = SDL_GetWindowID(s_win);
        e.motion.xrel = x < 0 ? 0 : a - x;
        e.motion.yrel = y < 0 ? 0 : b - y;
        e.motion.x = x = (float)a;
        e.motion.y = y = (float)b;
    } else if (!strcmp(s, "mdown") || !strcmp(s, "mup") || !strcmp(s, "ldown") || !strcmp(s, "lup")) {
        e.type = s[1] == 'd' ? SDL_EVENT_MOUSE_BUTTON_DOWN : SDL_EVENT_MOUSE_BUTTON_UP;
        e.button.windowID = SDL_GetWindowID(s_win);
        e.button.button = s[0] == 'm' ? SDL_BUTTON_MIDDLE : SDL_BUTTON_LEFT;
        e.button.down = s[1] == 'd';
        e.button.x = x;
        e.button.y = y;
    } else if (sscanf(s, "pwheel:%d", &a) == 1) {
        e.type = SDL_EVENT_MOUSE_WHEEL;
        e.wheel.windowID = SDL_GetWindowID(s_win);
        e.wheel.y = a / 10.0f;
        e.wheel.mouse_x = x;
        e.wheel.mouse_y = y;
#if SDL_VERSION_ATLEAST(3, 4, 0)
    } else if (sscanf(s, "pinch:%d", &a) == 1) {
        e.type = SDL_EVENT_PINCH_UPDATE;
        e.pinch.scale = a / 100.0f;
#endif
    } else
        return false;
    SDL_PushEvent(&e);
    return true;
}

static void script_run(uint64_t now)
{
    while (s_script_next < s_script.size() && now >= s_script_at) {
        const std::string &tok = s_script[s_script_next++];
        const char *s = tok.c_str();
        int a, b;
        fprintf(stderr, "opencol: %.2fs %s\n", now / 1e6, s);
        if (sscanf(s, "wait:%d", &a) == 1)
            s_script_at = now + (uint64_t)a * 1000;
        else if (sscanf(s, "move:%d,%d", &a, &b) == 2) {
            if (s_lending)
                s_lent_x = a, s_lent_y = b, lent_mouse(SDL_EVENT_MOUSE_MOTION, 0);
            else
                mouse_to(a, b);
        } else if (!strcmp(s, "down:3") || !strcmp(s, "up:3")) /* the middle button: map_pan.cpp's */
            s_middle = s[0] == 'd';
        else if (sscanf(s, "wheel:%d", &a) == 1) /* notches: positive away from the player */
            s_wheel += (float)a;
        else if (script_pointer(s)) /* the window's pointer, as SDL's events (the world view's tests) */
            ;
        else if (sscanf(s, "down:%d", &a) == 1) {
            if (s_lending)
                lent_mouse(SDL_EVENT_MOUSE_BUTTON_DOWN, a);
            else
                mouse_button(a, 1);
        } else if (sscanf(s, "up:%d", &a) == 1) {
            if (s_lending)
                lent_mouse(SDL_EVENT_MOUSE_BUTTON_UP, a);
            else
                mouse_button(a, 0);
        } else if (!strncmp(s, "key:", 4)) {
            uint16_t mod = 0;
            const char *name = s + 4;
            for (;;) {
                if (!strncmp(name, "shift+", 6))
                    mod |= SDL_KMOD_LSHIFT, name += 6;
                else if (!strncmp(name, "ctrl+", 5))
                    mod |= SDL_KMOD_LCTRL, name += 5;
                else if (!strncmp(name, "alt+", 4))
                    mod |= SDL_KMOD_LALT, name += 4;
                else
                    break;
            }
            SDL_Scancode sc = SDL_GetScancodeFromName(name);
            if (sc == SDL_SCANCODE_UNKNOWN)
                log_msg(LOG_WARN, "no key named %s", name);
            else if (s_lending)
                lent_key(sc, mod);
            else
                key_press(sc, mod);
        } else if (!strcmp(s, "shot"))
            shot(nullptr);
        else if (!strncmp(s, "shot:", 5))
            shot(s + 5);
        else if (!strncmp(s, "winshot:", 8))
            window_shot(s + 8);
        else if (sscanf(s, "wmove:%d,%d", &a, &b) == 2) {
            SDL_Event e = {}; /* through the event queue, as the host's */
            e.type = SDL_EVENT_MOUSE_MOTION;
            e.motion.windowID = SDL_GetWindowID(s_win);
            e.motion.x = (float)a;
            e.motion.y = (float)b;
            SDL_PushEvent(&e);
        } else if (sscanf(s, "size:%d,%d", &a, &b) == 2)
            SDL_SetWindowSize(s_win, a, b);
        else if (!strcmp(s, "quit"))
            s_quit = true;
        else
            log_msg(LOG_WARN, "what is %s?", s);
    }
}

/* ---------------------------------------------------------------- the backend */

static SDL_AudioStream *s_audio; /* the sound card's samples (backend_audio_start) */

/* the game draws its own pointer: the host's hidden, and see-through besides, so that one the host
 * shows again (macOS: after a switch of focus, the Dock, a full-screen change) shows nothing */
static void hide_os_cursor(void)
{
    static SDL_Cursor *blank;
    if (!blank) {
        SDL_Surface *s = SDL_CreateSurface(1, 1, SDL_PIXELFORMAT_ARGB8888);
        if (s) {
            SDL_FillSurfaceRect(s, nullptr, 0);
            blank = SDL_CreateColorCursor(s, 0, 0);
            SDL_DestroySurface(s);
        }
    }
    if (blank)
        SDL_SetCursor(blank);
    SDL_HideCursor();
}

extern "C" int backend_open(void)
{
    if (!SDL_Init(SDL_INIT_VIDEO)) {
        log_msg(LOG_WARN, "SDL_Init: %s", SDL_GetError());
        return 1;
    }
    if (const char *e = debug_env(ENV_OPENCOL_SCALE)) /* the UI scale, for runs nobody watches */
        display_set_scale(atoi(e));
    SDL_Rect usable = {0, 0, 0, 0};
    SDL_GetDisplayUsableBounds(SDL_GetPrimaryDisplay(), &usable);
    display_fit_scale(usable.w, usable.h); /* no scale chosen yet: the largest that fits */
    /* the window: the game's screen (or the wide view's canvas) times the UI scale; fitting the
     * window, most of the display */
    int win_w, win_h;
    bool sized = settings_window(&win_w, &win_h);
    if (sized) {
        s_want_w = win_w;
        s_want_h = win_h;
    } else {
        win_w = usable.w > 0 ? usable.w * 9 / 10 : 960;
        win_h = usable.h > 0 ? usable.h * 9 / 10 : 600;
    }
    if (usable.w > 0 && win_w > usable.w)
        win_w = usable.w;
    if (usable.h > 0 && win_h > usable.h)
        win_h = usable.h;
    /* the display's own pixels (Retina, a Windows scale past 100%): the UI scale counts points, and
     * each point is pixel_density() pixels, so the frame is not enlarged again by the system */
    s_win = SDL_CreateWindow("OpenCol", win_w, win_h,
                             SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY); /* (centred) */
    if (!s_win) {
        log_msg(LOG_WARN, "SDL_CreateWindow: %s", SDL_GetError());
        return 1;
    }
    SDL_SetWindowMinimumSize(s_win, 320, 200);
    s_ren = SDL_CreateRenderer(s_win, nullptr);
    if (!s_ren)
        s_ren = SDL_CreateRenderer(s_win, SDL_SOFTWARE_RENDERER);
    if (s_ren)
        s_tex =
            texture(s_tex, &s_tex_w, &s_tex_h, 320, 200, SDL_TEXTUREACCESS_STREAMING, SDL_SCALEMODE_NEAREST);
    if (!s_tex)
        log_msg(LOG_WARN, "no renderer (%s): nothing is shown", SDL_GetError());
    if (!sized && wide_on()) /* fit: the canvas from the window just made */
        screen_set_now(-1, 0, true);
    hide_os_cursor();
    SDL_StopTextInput(s_win);
    s_freq = SDL_GetPerformanceFrequency();
    s_start = SDL_GetPerformanceCounter();
    s_open = 1;

    /* the BIOS data area as a PC's: the keyboard buffer empty, the day's count at the time */
    bda_w(0x80) = 0x1e;
    bda_w(0x82) = 0x3e;
    bda_w(0x1a) = 0x1e;
    bda_w(0x1c) = 0x1e;
    time_t t = time(nullptr);
    struct tm lt;
#ifdef _WIN32
    localtime_s(&lt, &t);
#else
    localtime_r(&t, &lt);
#endif
    uint32_t secs = (uint32_t)(lt.tm_hour * 3600 + lt.tm_min * 60 + lt.tm_sec);
    uint32_t ticks = (uint32_t)((uint64_t)secs * 1193182 / 65536);
    memcpy(g_mem + 0x46c, &ticks, 4);

    s_shot = debug_env(ENV_OPENCOL_SHOT);
    if (s_shot) {
        double every = debug_env(ENV_OPENCOL_SHOT_EVERY) ? atof(debug_env(ENV_OPENCOL_SHOT_EVERY)) : 5.0;
        s_shot_every = (uint64_t)(every * 1e6);
        s_next_shot = s_shot_every ? s_shot_every : UINT64_MAX; /* 0: only at the end */
        if (debug_env(ENV_OPENCOL_SHOT_SCALE))
            s_shot_scale =
                atoi(debug_env(ENV_OPENCOL_SHOT_SCALE)) > 0 ? atoi(debug_env(ENV_OPENCOL_SHOT_SCALE)) : 2;
    }
    if (const char *e = debug_env(ENV_OPENCOL_SCRIPT))
        script_parse(e);
    if (const char *e = debug_env(ENV_OPENCOL_RECORD)) {
        s_record = fopen(e, "w");
        if (!s_record)
            log_msg(LOG_WARN, "OPENCOL_RECORD: cannot write %s", e);
    }
    present();
    return 0;
}

extern "C" void backend_close(void)
{
    if (s_record) {
        fputc('\n', s_record);
        fclose(s_record);
        s_record = nullptr;
    }
    if (!s_open)
        return;
    if (s_shot)
        shot("last");
    if (s_audio) {
        SDL_DestroyAudioStream(s_audio);
        s_audio = nullptr;
    }
    if (s_tex)
        SDL_DestroyTexture(s_tex);
    if (s_big)
        SDL_DestroyTexture(s_big);
    if (s_ren)
        SDL_DestroyRenderer(s_ren);
    SDL_DestroyWindow(s_win);
    SDL_Quit();
    s_open = 0;
}

extern "C" int backend_realtime(void)
{
    return 1;
}

static std::string s_game_dir = ".", s_maps_dir;

extern "C" void backend_set_game_dir(const char *dir, const char *maps_dir)
{
    s_game_dir = dir;
    s_maps_dir = maps_dir ? maps_dir : "";
}

#ifdef OPENCOL_MAPEDIT
#include "../mapedit/mapedit_run.h"

extern "C" int backend_mapedit_available(void)
{
    return 1;
}

/* the editor in the window, the game waiting; then the game's picture again, with no button
 * the editor's session left down. Closing the window ends the program, as in the game; an
 * editor that could not start says why. The maps it saves go to opencol's maps/. */
extern "C" int backend_mapedit(const char *open, char *play, int size)
{
    s_lending = true;
    int r = mapedit_run(s_game_dir.c_str(), s_maps_dir.c_str(), open, play, size);
    s_lending = false;
    sdl_window_show(nullptr, 0, 0);
    s_buttons = s_latched = 0;
    if (r == 2)
        platform_exit(0);
    if (r == 1)
        backend_message(mapedit_failure());
    return r == 3;
}
#else
extern "C" int backend_mapedit_available(void)
{
    return 0;
}

extern "C" int backend_mapedit(const char *, char *, int)
{
    return 0;
}
#endif

extern "C" void backend_message(const char *text)
{
    fprintf(stderr, "%s\n", text);
    SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_INFORMATION, "OpenCol", text, s_win);
}

extern "C" void backend_crash_message(const char *text, const char *report)
{
    fprintf(stderr, "%s\n", text);
    if (s_win) /* the game's picture, which no longer moves, out of the way (a full screen hides a dialog) */
        SDL_HideWindow(s_win);
    static const SDL_MessageBoxButtonData buttons[] = {
        {SDL_MESSAGEBOX_BUTTON_ESCAPEKEY_DEFAULT, 0, "Close"},
        {SDL_MESSAGEBOX_BUTTON_RETURNKEY_DEFAULT, 1, "Open the Folder"},
    };
    SDL_MessageBoxData box = {SDL_MESSAGEBOX_ERROR, nullptr, "OpenCol", text, 2, buttons, nullptr};
    int button = 0;
    if (!SDL_ShowMessageBox(&box, &button) || button != 1)
        return;
    /* the report's folder, as a file: URL (spaces and the rest written as %XX) */
    std::string dir = report, url = "file://";
    size_t slash = dir.find_last_of("/\\");
    if (slash != std::string::npos)
        dir.resize(slash);
#ifdef _WIN32
    url += "/";
#endif
    for (unsigned char c : dir) {
        if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || strchr("/-_.~:", c))
            url += (char)c;
        else if (c == '\\')
            url += '/';
        else {
            char hex[4];
            snprintf(hex, sizeof hex, "%%%02X", c);
            url += hex;
        }
    }
    SDL_OpenURL(url.c_str());
}

extern "C" const char *backend_program_dir(void)
{
    static std::string dir;
    if (dir.empty())
        if (const char *p = SDL_GetBasePath()) { /* (SDL's, kept) */
            dir = p;
            while (dir.size() > 1 && (dir.back() == '/' || dir.back() == '\\'))
                dir.pop_back();
        }
    return dir.c_str();
}

extern "C" const char *backend_own_dir(void)
{
    return backend_program_dir();
}

#ifndef __linux__
/* the folder dialog answers on the main thread or its own: a flag set last */
struct FolderPick {
    std::string path;
    int result = 0; /* 1 chosen, 0 cancelled, -1 no dialog here */
    SDL_AtomicInt done;
};

static void SDLCALL folder_picked(void *data, const char *const *list, int)
{
    FolderPick *p = (FolderPick *)data;
    if (!list) {
        log_msg(LOG_WARN, "no folder dialog: %s", SDL_GetError());
        p->result = -1;
    } else if (list[0]) {
        p->path = list[0];
        p->result = 1;
    }
    SDL_SetAtomicInt(&p->done, 1);
}
#endif

#ifdef __linux__
/* Linux: no folder dialog. SDL3's needs xdg-desktop-portal or zenity, which many systems lack (and
 * then answers with nothing): the player is told to start OpenCol in the game's folder instead
 * (main.cpp) */
extern "C" int backend_choose_folder(const char *, const char *, char *, int)
{
    return -1;
}
#else
extern "C" int backend_choose_folder(const char *text, const char *start, char *out, int size)
{
    if (!SDL_InitSubSystem(SDL_INIT_VIDEO)) {
        log_msg(LOG_WARN, "SDL_Init: %s", SDL_GetError());
        return -1;
    }
    int r = 0;
    for (;;) {
        static const SDL_MessageBoxButtonData buttons[] = {
            {SDL_MESSAGEBOX_BUTTON_ESCAPEKEY_DEFAULT, 0, "Quit"},
            {SDL_MESSAGEBOX_BUTTON_RETURNKEY_DEFAULT, 1, "Choose Folder..."},
        };
        SDL_MessageBoxData box = {SDL_MESSAGEBOX_INFORMATION, nullptr, "OpenCol", text, 2, buttons, nullptr};
        int button = 0;
        if (!SDL_ShowMessageBox(&box, &button)) {
            fprintf(stderr, "%s\n", text);
            r = -1;
            break;
        }
        if (button != 1)
            break;
        FolderPick pick;
        SDL_SetAtomicInt(&pick.done, 0);
        SDL_ShowOpenFolderDialog(folder_picked, &pick, nullptr, start && *start ? start : nullptr, false);
        while (!SDL_GetAtomicInt(&pick.done)) {
            SDL_Event e;
            while (SDL_PollEvent(&e)) {
            }
            SDL_Delay(10);
        }
        if (pick.result == 1) {
            snprintf(out, (size_t)size, "%s", pick.path.c_str());
            r = 1;
            break;
        }
        if (pick.result < 0) {
            r = -1;
            break;
        }
        /* cancelled: the question again */
    }
    SDL_QuitSubSystem(SDL_INIT_VIDEO);
    return r;
}
#endif

/* ---------------------------------------------------------------- audio
 *
 * An audio stream on the default playback device: SDL asks for more when its buffer runs low,
 * and the sound card makes that many samples (mono, 16 bits, at its rate; SDL converts them to
 * the device's). */
static void (*s_fill)(int16_t *out, int frames);
static std::vector<int16_t> s_samples;

static void SDLCALL audio_more(void *, SDL_AudioStream *stream, int additional, int)
{
    int frames = additional / 2;
    if (frames <= 0)
        return;
    s_samples.resize((size_t)frames);
    s_fill(s_samples.data(), frames);
    SDL_PutAudioStreamData(stream, s_samples.data(), frames * 2);
}

extern "C" int backend_audio_available(void)
{
    static int ok = -1;
    if (ok < 0)
        ok = SDL_InitSubSystem(SDL_INIT_AUDIO) ? 1 : 0;
    return ok;
}

extern "C" int backend_audio_start(int rate, void (*fill)(int16_t *out, int frames))
{
    if (!backend_audio_available() || s_audio)
        return 1;
    SDL_AudioSpec spec = {SDL_AUDIO_S16, 1, rate};
    s_fill = fill;
    s_audio = SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &spec, audio_more, nullptr);
    if (!s_audio) {
        log_msg(LOG_WARN, "no audio (%s)", SDL_GetError());
        return 1;
    }
    SDL_ResumeAudioStreamDevice(s_audio);
    return 0;
}

extern "C" uint64_t backend_now_us(void)
{
    if (!s_open)
        return 0;
    uint64_t d = SDL_GetPerformanceCounter() - s_start;
    return d / s_freq * 1000000 + d % s_freq * 1000000 / s_freq;
}

/* ---------------------------------------------------------------- the window, lent (sdl_window.h) */

static void show_frame(void)
{
    if (!s_ren)
        return;
    s_fw = s_gw = s_lent_w;
    s_fh = s_gh = s_lent_h;
    s_pk = 0;
    layout();
    draw_frame(s_lent.data(), s_lent_w, s_lent_h);
    SDL_RenderPresent(s_ren);
}

/* the game's screen: the wide view's canvas (fit: the window's size at the UI scale), else 320 x 200 */
extern "C" void sdl_window_screen(int *w, int *h)
{
    *w = wide_on() ? wide_w() : 320;
    *h = wide_on() ? wide_h() : 200;
}

extern "C" void sdl_window_show(const uint32_t *argb, int w, int h)
{
    if (!argb) {
        s_lent_on = false;
        present();
        return;
    }
    s_lent.assign(argb, argb + (size_t)w * h);
    s_lent_w = w;
    s_lent_h = h;
    s_lent_on = true;
    show_frame();
}

static bool window_key(const SDL_Event &e)
{
    SDL_Scancode sc = e.key.scancode;
    uint16_t mod = e.key.mod;
    if (sc == SDL_SCANCODE_F11 || (sc == SDL_SCANCODE_RETURN && (mod & SDL_KMOD_ALT))) {
        if (!e.key.repeat) {
            bool full = (SDL_GetWindowFlags(s_win) & SDL_WINDOW_FULLSCREEN) != 0;
            SDL_SetWindowFullscreen(s_win, !full); /* the desktop's size, borderless */
        }
        return true;
    }
    return false;
}

extern "C" int sdl_window_poll(SDL_Event *e)
{
    script_run(backend_now_us());
    if (s_quit)
        platform_exit(0);
    while (SDL_PollEvent(e)) {
        if (e->type == SDL_EVENT_KEY_DOWN && window_key(*e))
            continue;
        /* the lent program's wheel and middle button, as the game's (map_pan.cpp) */
        if (e->type == SDL_EVENT_MOUSE_WHEEL) {
            s_wheel += e->wheel.direction == SDL_MOUSEWHEEL_FLIPPED ? -e->wheel.y : e->wheel.y;
            continue;
        }
        if ((e->type == SDL_EVENT_MOUSE_BUTTON_DOWN || e->type == SDL_EVENT_MOUSE_BUTTON_UP)
            && e->button.button == SDL_BUTTON_MIDDLE) {
            s_middle = e->type == SDL_EVENT_MOUSE_BUTTON_DOWN;
            continue;
        }
        if (e->type == SDL_EVENT_MOUSE_MOTION) { /* (where the pointer is, for its edge) */
            s_ptr_wx = (int)e->motion.x;
            s_ptr_wy = (int)e->motion.y;
        }
        if (e->type >= SDL_EVENT_WINDOW_FIRST && e->type <= SDL_EVENT_WINDOW_LAST) {
            if (e->type == SDL_EVENT_WINDOW_EXPOSED || e->type == SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED) {
                if (s_lent_on)
                    show_frame();
                else
                    present();
            }
            continue;
        }
        return 1;
    }
    return 0;
}

extern "C" int sdl_window_wheel(void)
{
    return backend_wheel();
}

extern "C" int sdl_window_middle(void)
{
    return s_middle;
}

extern "C" int sdl_window_pointer_edge(int *dx, int *dy)
{
    return backend_pointer_edge(dx, dy);
}

extern "C" void sdl_window_point(int wx, int wy, int *x, int *y)
{
    int ww = 1, wh = 1, ow = 1, oh = 1;
    SDL_GetWindowSize(s_win, &ww, &wh);
    if (s_ren)
        SDL_GetRenderOutputSize(s_ren, &ow, &oh);
    else
        ow = ww, oh = wh;
    long px = (long)wx * ow / (ww > 0 ? ww : 1) - s_dst.x, py = (long)wy * oh / (wh > 0 ? wh : 1) - s_dst.y;
    long sx = px < 0 ? 0 : px * s_lent_w / (s_dst.w > 0 ? s_dst.w : 1),
         sy = py < 0 ? 0 : py * s_lent_h / (s_dst.h > 0 ? s_dst.h : 1);
    *x = sx > s_lent_w - 1 ? s_lent_w - 1 : (int)sx;
    *y = sy > s_lent_h - 1 ? s_lent_h - 1 : (int)sy;
}

/* the middle of a screen pixel, in the window's points */
static void screen_to_window(int x, int y, int *wx, int *wy)
{
    int ww = 1, wh = 1, ow = 1, oh = 1;
    SDL_GetWindowSize(s_win, &ww, &wh);
    if (s_ren)
        SDL_GetRenderOutputSize(s_ren, &ow, &oh);
    else
        ow = ww, oh = wh;
    long px = s_dst.x + ((long)x * 2 + 1) * s_dst.w / (2 * s_lent_w),
         py = s_dst.y + ((long)y * 2 + 1) * s_dst.h / (2 * s_lent_h);
    *wx = (int)(px * ww / (ow > 0 ? ow : 1));
    *wy = (int)(py * wh / (oh > 0 ? oh : 1));
}

extern "C" void sdl_window_warp(int x, int y)
{
    int wx, wy;
    screen_to_window(x, y, &wx, &wy);
    SDL_WarpMouseInWindow(s_win, (float)wx, (float)wy);
}

static void pump(void)
{
    SDL_Event e;
    while (SDL_PollEvent(&e)) {
        switch (e.type) {
        case SDL_EVENT_QUIT:
            s_quit = true;
            break;
        case SDL_EVENT_KEY_DOWN: {
            shift_flags();
            SDL_Scancode sc = e.key.scancode;
            uint16_t mod = e.key.mod;
            if (window_key(e))
                break;
            if (mod & SDL_KMOD_GUI)
                break; /* the host's shortcuts */
            key_press(sc, mod);
            break;
        }
        case SDL_EVENT_KEY_UP:
            shift_flags();
            break;
        case SDL_EVENT_MOUSE_MOTION:
            if (s_left_held && !s_left_pan) {
                float dx = e.motion.x - s_left_x, dy = e.motion.y - s_left_y;
                s_left_pan = dx * dx + dy * dy >= 25; /* (five points: a click's tremble is no drag) */
            }
            if ((s_world_drag && s_middle) || s_left_pan) { /* the world view's map follows the pointer */
                double sx, sy, cx, cy, z, d = pixel_density();
                SDL_FRect m;
                if (world_frame(&sx, &sy, &m)) {
                    world_view_camera(&cx, &cy, &z);
                    world_view_pan(-e.motion.xrel * d / (sx * z), -e.motion.yrel * d / (sy * z));
                }
            }
            mouse_at_window((int)e.motion.x, (int)e.motion.y);
            break;
        case SDL_EVENT_MOUSE_BUTTON_DOWN:
        case SDL_EVENT_MOUSE_BUTTON_UP:
            mouse_at_window((int)e.button.x, (int)e.button.y);
            if (e.button.button == SDL_BUTTON_LEFT) {
                bool down = e.type == SDL_EVENT_MOUSE_BUTTON_DOWN;
                double ax, ay;
                if (down && !s_buttons && world_at(e.button.x, e.button.y, &ax, &ay)
                    && world_view_left_pans(ax, ay)) {
                    s_left_held = true, s_left_pan = false;
                    s_left_x = e.button.x, s_left_y = e.button.y;
                    break;
                }
                if (!down && s_left_held) { /* not dragged: the press and release, the game's click */
                    bool click = !s_left_pan;
                    s_left_held = s_left_pan = false;
                    if (click) {
                        mouse_button(1, 1);
                        mouse_button(1, 0);
                    }
                    break;
                }
                mouse_button(1, down);
            } else if (e.button.button == SDL_BUTTON_RIGHT)
                mouse_button(2, e.type == SDL_EVENT_MOUSE_BUTTON_DOWN);
            else if (e.button.button == SDL_BUTTON_MIDDLE) { /* not the game's: map_pan.cpp's */
                double ax, ay;
                s_middle = e.type == SDL_EVENT_MOUSE_BUTTON_DOWN;
                s_world_drag =
                    s_middle && settings_middle_drag() && world_at(e.button.x, e.button.y, &ax, &ay);
            }
            break;
        case SDL_EVENT_MOUSE_WHEEL: { /* away from the player: up, positive */
            float wx = e.wheel.direction == SDL_MOUSEWHEEL_FLIPPED ? -e.wheel.x : e.wheel.x;
            float wy = e.wheel.direction == SDL_MOUSEWHEEL_FLIPPED ? -e.wheel.y : e.wheel.y;
            (void)wx; /* the Mac's alone (two fingers pan) */
            double ax, ay;
            if (world_at(e.wheel.mouse_x, e.wheel.mouse_y, &ax, &ay)) {
#ifdef __APPLE__
                /* the world view on a Mac: two fingers move the map, as Maps does (a pinch zooms it);
                 * with Ctrl or Cmd, or a mouse's wheel... the wheel zooms */
                if (!(SDL_GetModState() & (SDL_KMOD_CTRL | SDL_KMOD_GUI))) {
                    double sx, sy, cx, cy, z;
                    SDL_FRect m;
                    world_frame(&sx, &sy, &m);
                    world_view_camera(&cx, &cy, &z);
                    /* (the trackpad's x comes the other way round from its y: the map follows the
                     * fingers both ways, as the vertical always did) */
                    world_view_pan(wx * 12 * pixel_density() / (sx * z),
                                   -wy * 12 * pixel_density() / (sy * z));
                    break;
                }
#endif
                if (settings_wheel_zoom())
                    world_view_zoom_at(pow(1.15, wy), ax, ay);
                break;
            }
            s_wheel += wy;
            break;
        }
#if SDL_VERSION_ATLEAST(3, 4, 0)
        case SDL_EVENT_PINCH_UPDATE: { /* the world view: a pinch zooms at the pointer */
            double ax, ay;
            if (s_ptr_wx >= 0 && world_at((float)s_ptr_wx, (float)s_ptr_wy, &ax, &ay) && e.pinch.scale > 0)
                world_view_zoom_at(e.pinch.scale, ax, ay);
            break;
        }
#endif
        case SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED:
            if (s_ren) { /* fit: the canvas follows the window */
                int cw, ch;
                if (display_fit_canvas(&cw, &ch))
                    wide_request_fit(cw, ch);
            }
            present();
            break;
        case SDL_EVENT_WINDOW_EXPOSED:
            present();
            break;
        case SDL_EVENT_WINDOW_FOCUS_GAINED:
        case SDL_EVENT_WINDOW_MOUSE_ENTER:
        case SDL_EVENT_WINDOW_ENTER_FULLSCREEN:
        case SDL_EVENT_WINDOW_LEAVE_FULLSCREEN:
            hide_os_cursor();
            break;
        default:
            break;
        }
    }
}

/* a polling place of the game: the host's loop is due every 4 ms, for a frame (60 a second), and
 * when the game polls in a loop waiting for the time or for input (past 64 polls in the same
 * millisecond: the host may sleep a millisecond) */
extern "C" void backend_poll(void)
{
    if (!s_open)
        return;
    uint64_t now = backend_now_us(), ms = now / 1000;
    int wait = 0;
    if (ms != s_poll_ms) {
        s_poll_ms = ms;
        s_poll_count = 0;
    } else if (++s_poll_count > 64)
        wait = 1;
    if (wait || s_quit || now - s_last_host >= 4000 || now - s_last_present >= 16666)
        port_yield(wait);
    if (s_quit)
        platform_exit(0);
}

/* the host's loop, between two slices of the game: the scripts' input, the host's events, the
 * screen when due, the screenshots; then the wait the game asked for, until an event comes. The
 * window lent to the map editor is the editor's: its events and frames are its own, the host
 * only waits. */
extern "C" void backend_host(int wait_ms)
{
    if (!s_open)
        return;
    if (s_lending) {
        if (wait_ms > 0)
            SDL_Delay((Uint32)wait_ms);
        return;
    }
    uint64_t now = backend_now_us();
    s_last_host = now;
    while (s_script_key_next < s_script_keys.size()
           && now >= s_script_key_at + (uint64_t)s_script_keys[s_script_key_next].first * 1000) {
        s_script_key_at = now;
        key_push(s_script_keys[s_script_key_next++].second);
    }
    script_run(now);
    pump();
    if (s_present_now || now - s_last_present >= 16666) {
        s_present_now = false;
        present();
    }
    if (s_shot && now >= s_next_shot) {
        s_next_shot += s_shot_every;
        shot(nullptr);
    }
    if (wait_ms > 0 && !s_quit)
        SDL_WaitEventTimeout(nullptr, wait_ms);
}

/* the lent program waits ms (sdl_window.h): the host's loop meanwhile */
extern "C" void sdl_window_wait(uint32_t ms)
{
    uint64_t end = backend_now_us() + (uint64_t)ms * 1000;
    do {
        uint64_t now = backend_now_us();
        port_yield(now < end ? (int)((end - now + 999) / 1000) : 0);
    } while (backend_now_us() < end);
}

/* the canvas that fits the window at the UI scale, for the wide view's fit (canvas.cpp) */
int display_fit_canvas(int *w, int *h)
{
    int ow = 0, oh = 0;
    if (s_ren)
        SDL_GetRenderOutputSize(s_ren, &ow, &oh);
    if (ow <= 0 || oh <= 0)
        return 0;
    double k = display_scale() * pixel_density();
    *w = (int)(ow / k);
    *h = (int)(oh / k) * 5 / (display_height(5)); /* --aspect 4:3: fewer, taller rows */
    return 1;
}
