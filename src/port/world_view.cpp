/* world_view.cpp -- opencol's world view (world_view.h, docs/proposals/world-view.md). */
#define MSC_IMPL /* the native C library, not the game's */
#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <vector>
#include "port.h"
#include "gfx/gfx.h"
#include "map/map.h"
#include "ui/ui.h"
#include "view/view.h"
#include "canvas.h"
#include "debug_env.h"
#include "draw_check.h"
#include "world_compose.h"
#include "world_view.h"

enum : uint64_t {
    LIVE_US = 120000,  /* the world is shown live while human_input's loop came by this recently */
    CHECK_US = 30000,  /* the game's data compared with the world's this often */
    AWAY_US = 1000000, /* the loop away this long (the other nations' turns): all of it drawn again */
};
enum { TILE = 16 };
static const double Z_MIN = 1.0 / 8, Z_MAX = 4;

static bool s_on = true, s_wood = true, s_follow;
static std::vector<uint8_t> s_wood_px; /* the wood tile, past the map's edges */
static int s_wood_w, s_wood_h;
static uint8_t s_cursor_px[TILE * TILE], s_cursor_mask[TILE * TILE]; /* view mode's cursor at zoom 0 */
static bool s_cursor_drawn;
static std::vector<uint8_t> s_bg, s_px; /* the world's background and picture: the game's two ports */
static int s_w, s_h;                    /* the world's pixels, the menu bar's 8 rows not counted */
static unsigned s_gen;
static bool s_drawn, s_busy;
static uint64_t s_live, s_check_next;

static double s_cx, s_cy, s_z = 1;  /* the camera */
static double s_tx, s_ty, s_tz = 1; /* where it glides */
static bool s_glide, s_placed;

/* the game's view, as last seen */
struct ViewKey {
    int16_t x0, y0, cols, rows, zoom, scr_x, scr_y, pw, ph, cx, cy;
    bool operator==(const ViewKey &o) const { return memcmp(this, &o, sizeof *this) == 0; }
};
static ViewKey s_seen;
static int16_t s_seen_x = -1, s_seen_y = -1,
               s_seen_unit = -1; /* the game's cursor and active unit, as last seen */

/* What the world was drawn from: a key a square (its planes' bytes, the units, colony and
 * settlement on it), and one for what every square depends on. A square whose key changed is
 * drawn again, whatever the game shows on its own screen. */
static std::vector<uint64_t> s_keys;
static uint64_t s_global_key;

/* A unit sliding from a square to the next (slide_icon): the world drawn without it, and its picture
 * moving between the two squares */
static struct {
    bool on;
    int u, x1, y1, x2, y2, step, steps;
    uint64_t t_step, dur;
    uint8_t px[TILE * TILE], mask[TILE * TILE];
} s_slide;
static uint64_t s_slide_until; /* (the pointer through the camera a moment after it) */

/* OPENCOL_WORLD_SELFTEST=N: the checks' count, the slides' steps followed, the failures */
static int s_selftest = -1, s_selftest_n;
static long s_st_compared, s_st_steps, s_st_slides, s_st_tags, s_st_frames, s_st_failed;
static double s_st_f;      /* the sliding picture's way along, as last seen */
static int s_st_i, s_st_n; /* the game's own slide: the step it draws, of how many (-1: none yet) */
static bool s_st_far;      /* the sliding picture asked for as it will be however long the step lasts */
static uint64_t s_st_data; /* the game's data at the last comparison */

/* Show Hidden Terrain (human_input.cpp's map_frames): the game's g_map_frame stages, shown by the
 * world view itself at its own camera. A stage is dissolved in over the world picture square by
 * square, in the order show_map_dissolve uses; after the last the picture stays as the game's. */
enum : uint64_t {
    /* one stage, about as long as the original's 180 squares at 608.8 fast ticks a second (~296 ms) */
    HIDDEN_STAGE_US = 300000,
};
static bool s_hidden_on;      /* Show Hidden Terrain is shown through the world view now */
static bool s_hidden_finish;  /* the stages put the layers back (H): show the whole world after them */
static bool s_hidden_playing; /* the front stage of the queue is being dissolved in */
static std::vector<int16_t> s_hidden_queue; /* the stages the game asked for, in order */
static std::vector<uint8_t> s_hidden_to;    /* the stage's whole picture, w x h, no menu bar */
static std::vector<uint8_t> s_hidden_bg, s_hidden_screen; /* its two drawing ports */
static uint32_t s_hidden_revealed, s_hidden_total, s_hidden_pass;
static uint16_t s_hidden_lfsr;
static uint64_t s_hidden_t0;

bool world_view_setting(void)
{
    return s_on;
}

void world_view_set(bool on)
{
    s_on = on;
    s_placed = false;
}

bool world_view_wood(void)
{
    return s_wood;
}

void world_view_set_wood(bool on)
{
    s_wood = on;
}

bool world_view_follow(void)
{
    return s_follow;
}

void world_view_set_follow(bool on)
{
    s_follow = on;
}

static bool selftest(void);
static void selftest_front(void);

static bool wanted(void)
{
    return s_on && (settings_offered() || selftest()) && wide_on() && screen_is_map()
        && g_game.game_in_progress && g_redraw_mode == 0 && g_map_size.w > 2 && g_map_size.h > 2;
}

static ViewKey view_key(void)
{
    ViewKey k;
    memset(&k, 0, sizeof k);
    k.x0 = g_view_x0, k.y0 = g_view_y0, k.cols = g_view_cols, k.rows = g_view_rows, k.zoom = g_zoom;
    k.scr_x = g_map_scr_x, k.scr_y = g_map_scr_y, k.pw = g_view_pw, k.ph = g_view_ph;
    k.cx = g_map_center_x, k.cy = g_map_center_y;
    return k;
}

/* the camera that shows what the game's view shows */
static void game_camera(double *x, double *y, double *z)
{
    int tile = TILE >> g_zoom;
    *z = (double)tile / TILE;
    *x = (g_view_x0 - g_map_scr_x) * TILE + g_view_pw / 2.0 / *z;
    *y = (g_view_y0 - g_map_scr_y) * TILE + g_view_ph / 2.0 / *z;
}

static void clamp_camera(void)
{
    s_cx = s_cx < 0 ? 0 : s_cx > s_w ? s_w : s_cx;
    s_cy = s_cy < 0 ? 0 : s_cy > s_h ? s_h : s_cy;
    s_z = s_z < Z_MIN ? Z_MIN : s_z > Z_MAX ? Z_MAX : s_z;
}

/* ---------------------------------------------------------------- the world, drawn */

static uint64_t mix(uint64_t h, uint64_t v)
{
    h ^= v + 0x9e3779b97f4a7c15ull + (h << 6) + (h >> 2);
    return h * 0xff51afd7ed558ccdull;
}

static uint64_t bytes_key(const void *p, size_t n, uint64_t h)
{
    const uint8_t *b = (const uint8_t *)p;
    for (size_t i = 0; i < n; i++)
        h = (h ^ b[i]) * 0x100000001b3ull;
    return h;
}

/* the keys the world would be drawn from now */
static void data_keys(std::vector<uint64_t> &keys, uint64_t *global)
{
    int w = g_map_size.w, h = g_map_size.h;
    keys.assign((size_t)w * h, 0);
    for (int y = 0; y < h; y++)
        for (int x = 0; x < w; x++) {
            uint64_t k = *map_loc((int16_t)x, (int16_t)y);
            k = k << 8 | *feature_loc((int16_t)x, (int16_t)y);
            k = k << 8 | *continent_loc((int16_t)x, (int16_t)y);
            k = k << 8 | *site_loc((int16_t)x, (int16_t)y);
            keys[(size_t)y * w + x] = k;
        }
    for (int i = 0; i < g_game.unit_count; i++) {
        const Unit &u = g_units[i];
        if (u.x >= w || u.y >= h || (s_slide.on && i == s_slide.u))
            continue;
        uint64_t &k = keys[(size_t)u.y * w + u.x];
        k = mix(k, bytes_key(&u, sizeof u, (uint64_t)i << 1 | (i == g_game.selected_unit)));
    }
    for (int i = 0; i < g_game.colony_count; i++) {
        const Colony &c = g_colonies[i];
        if (c.x < w && c.y < h)
            keys[(size_t)c.y * w + c.x] =
                mix(keys[(size_t)c.y * w + c.x], bytes_key(&c, sizeof c, (uint64_t)i));
    }
    for (int i = 0; i < g_game.settlement_count; i++) {
        const Settlement &s = g_settlements[i];
        if (s.x < w && s.y < h)
            keys[(size_t)s.y * w + s.x] =
                mix(keys[(size_t)s.y * w + s.x], bytes_key(&s, sizeof s, (uint64_t)i));
    }
    uint64_t g = mix(0, (uint64_t)(uint16_t)g_game.view_nation);
    g = mix(g, (uint64_t)(uint16_t)g_game.reveal_all);
    g = mix(g, (uint64_t)(uint16_t)g_game.selected_unit);
    g = mix(g, (uint64_t)(uint16_t)g_game.view_mode);
    g = mix(g, (uint64_t)(uint16_t)g_unit_blinking);
    g = mix(g, (uint64_t)(uint16_t)g_autoplay);
    g = mix(g, (uint64_t)(uint16_t)g_debug_mode);
    *global = mix(g, (uint64_t)w << 16 | (uint64_t)h);
}

/* The map as the game's view would draw it if the view were as large as the map, at zoom 0: the
 * terrain as the viewing nation sees it, the settlements, the units (a sliding one left out). All
 * of it, or the squares x0..x1, y0..y1 (as DrawMapRegion draws a few squares). A pure draw on two
 * canvases of the world's size, kept from one draw to the next: the game's state is given back, as
 * for the editor's views (map_api.cpp). */
static void render(bool all, int x0, int y0, int x1, int y1)
{
    uint64_t t0 = backend_now_us();
    int w = g_map_size.w * TILE, h = g_map_size.h * TILE;
    if (w > 8192 || h > 8192)
        return;
    if (w != s_w || h != s_h || !s_drawn) {
        s_bg.assign((size_t)w * (h + 8), 0);
        s_px.assign((size_t)w * (h + 8), 0);
        s_w = w;
        s_h = h;
        all = true;
    }
    static uint8_t ds[DS_GLOBALS];
    memcpy(ds, g_dgroup, DS_GLOBALS);
    DosPort bg, px;
    memset(&bg, 0, sizeof bg);
    memset(&px, 0, sizeof px);
    bool drawn = false;
    if (canvas_wrap(&bg, s_bg.data(), w, h + 8) && canvas_wrap(&px, s_px.data(), w, h + 8)) {
        PURE_DRAW("world_view");
        g_europe_port = bg;
        g_screen_port = px;
        g_view_pw = (int16_t)w;
        g_view_ph = (int16_t)h;
        g_zoom = 0;
        g_map_center_x = (int16_t)(g_map_size.w / 2);
        g_map_center_y = (int16_t)(g_map_size.h / 2);
        if (s_slide.on) /* (off the map while it slides: given back with the rest) */
            g_units[s_slide.u].x = 255;
        int16_t nation = g_game.reveal_all != 0 ? -1 : g_game.view_nation;
        if (all) {
            map_draw_view(nation);
            DrawVillages();
            DrawColonies();
            UpdateTerrain();
            GenerateUnits();
        } else {
            /* (a settlement's name reaches past its square: two squares more each side) */
            int16_t rx = (int16_t)(x0 - 2), ry = (int16_t)(y0 - 1), rw = (int16_t)(x1 - x0 + 5),
                    rh = (int16_t)(y1 - y0 + 3);
            GenerateTerrainMapRegion(rx, ry, rw, rh, nation);
            DrawVillages();
            DrawColonies();
            UpdateTerrainRegion(rx, ry, rw, rh);
            GenerateUnitsRegion(rx, ry, rw, rh);
        }
        drawn = true;
    }
    if (bg.bits.seg)
        canvas_unwrap(bg);
    if (px.bits.seg)
        canvas_unwrap(px);
    if (!s_cursor_drawn && g_icons__far_void != 0) {
        /* view mode's cursor (cursor_toggle: icon 19 at zoom 0), drawn twice, over 0 and over 255:
         * where the two differ it is see-through */
        uint8_t on[2][TILE * TILE];
        DosPort cur;
        bool ok = true;
        for (int k = 0; k < 2 && ok; k++) {
            memset(on[k], k ? 255 : 0, sizeof on[k]);
            memset(&cur, 0, sizeof cur);
            ok = canvas_wrap(&cur, on[k], TILE, TILE);
            if (ok) {
                PURE_DRAW("world_view cursor");
                draw_icon(19, (IconSheet__v2 *)(g_icons__far_void), &cur, 0, 0);
                canvas_unwrap(cur);
            }
        }
        if (ok) {
            for (int i = 0; i < TILE * TILE; i++) {
                s_cursor_px[i] = on[0][i];
                s_cursor_mask[i] = on[0][i] != on[1][i];
            }
            s_cursor_drawn = true;
        }
    }
    if (s_wood_px.empty() && g_wood_tile != 0) {
        /* the wood the original fills its margins with (fill_rect_wood), a tile of it, drawn once */
        int tw = g_wood_tile->w, th = g_wood_tile->h;
        DosPort wood;
        memset(&wood, 0, sizeof wood);
        std::vector<uint8_t> tile((size_t)(tw > 0 ? tw : 0) * (th > 0 ? th : 0));
        if (!tile.empty() && canvas_wrap(&wood, tile.data(), tw, th)) {
            PURE_DRAW("world_view wood");
            fill_rect_tiled(wood, *g_wood_tile, 0, 0, (int16_t)tw, (int16_t)th, 0, 0);
            canvas_unwrap(wood);
            s_wood_px.swap(tile);
            s_wood_w = tw;
            s_wood_h = th;
        }
    }
    memcpy(g_dgroup, ds, DS_GLOBALS);
    if (!drawn)
        return;
    if (debug_env(ENV_OPENCOL_WORLD_LOG))
        fprintf(stderr, "world: drawn, %s, %.1f ms\n", all ? "all of it" : "a region",
                (backend_now_us() - t0) / 1000.0);
    s_gen++;
    s_drawn = true;
}

/* the world drawn again where the game's data changed since it was last drawn (all of it when
 * what every square depends on changed, or `all`) */
static void update(bool all)
{
    static std::vector<uint64_t> keys;
    uint64_t global;
    data_keys(keys, &global);
    int w = g_map_size.w, h = g_map_size.h;
    if (all || !s_drawn || global != s_global_key || keys.size() != s_keys.size()) {
        render(true, 0, 0, 0, 0);
    } else {
        /* the changed squares, in boxes: a square near a box (3 squares) joins it */
        struct Box {
            int x0, y0, x1, y1;
        };
        std::vector<Box> boxes;
        for (int y = 0; y < h; y++)
            for (int x = 0; x < w; x++) {
                if (keys[(size_t)y * w + x] == s_keys[(size_t)y * w + x])
                    continue;
                bool joined = false;
                for (Box &b : boxes)
                    if (x >= b.x0 - 3 && x <= b.x1 + 3 && y >= b.y0 - 3 && y <= b.y1 + 3) {
                        b.x0 = x < b.x0 ? x : b.x0, b.x1 = x > b.x1 ? x : b.x1;
                        b.y0 = y < b.y0 ? y : b.y0, b.y1 = y > b.y1 ? y : b.y1;
                        joined = true;
                        break;
                    }
                if (!joined)
                    boxes.push_back({x, y, x, y});
            }
        if (boxes.size() > 16)
            render(true, 0, 0, 0, 0);
        else
            for (const Box &b : boxes)
                render(false, b.x0, b.y0, b.x1, b.y1);
    }
    if (s_drawn) {
        s_keys.swap(keys);
        s_global_key = global;
    }
}

/* ---------------------------------------------------------------- Show Hidden Terrain */

/* One stage (a g_map_frame) as the world view draws it: the map as large as the world, at zoom 0,
 * after the original's map_frames would have drawn it there: the terrain alone (no villages,
 * colonies or units), with the frame's details and forests. The game's state is given back. */
static void hidden_render_stage(int16_t frame)
{
    int w = g_map_size.w * TILE, h = g_map_size.h * TILE;
    if (w > 8192 || h > 8192)
        return;
    s_hidden_bg.assign((size_t)w * (h + 8), 0);
    s_hidden_screen.assign((size_t)w * (h + 8), 0);
    s_hidden_to.assign((size_t)w * h, 0);
    static uint8_t ds[DS_GLOBALS];
    memcpy(ds, g_dgroup, DS_GLOBALS);
    DosPort bg, px;
    memset(&bg, 0, sizeof bg);
    memset(&px, 0, sizeof px);
    if (canvas_wrap(&bg, s_hidden_bg.data(), w, h + 8)
        && canvas_wrap(&px, s_hidden_screen.data(), w, h + 8)) {
        PURE_DRAW("world_view hidden terrain");
        g_europe_port = bg;
        g_screen_port = px;
        g_view_pw = (int16_t)w;
        g_view_ph = (int16_t)h;
        g_zoom = 0;
        g_map_center_x = (int16_t)(g_map_size.w / 2);
        g_map_center_y = (int16_t)(g_map_size.h / 2);
        g_map_frame = frame;
        map_draw_view(g_game.reveal_all != 0 ? -1 : g_game.view_nation);
        UpdateTerrain();
        memcpy(s_hidden_to.data(), s_hidden_screen.data() + (size_t)8 * w, (size_t)w * h);
    }
    if (bg.bits.seg)
        canvas_unwrap(bg);
    if (px.bits.seg)
        canvas_unwrap(px);
    memcpy(g_dgroup, ds, DS_GLOBALS);
}

/* one square of the stage's picture, copied into the world picture */
static void hidden_reveal_tile(uint32_t idx)
{
    int w = s_w;
    uint32_t x = idx % (uint32_t)g_map_size.w, y = idx / (uint32_t)g_map_size.w;
    uint8_t *dst = s_px.data() + (size_t)8 * w + (size_t)y * TILE * w + (size_t)x * TILE;
    const uint8_t *src = s_hidden_to.data() + (size_t)y * TILE * w + (size_t)x * TILE;
    for (int r = 0; r < TILE; r++)
        memcpy(dst + (size_t)r * w, src + (size_t)r * w, TILE);
}

/* The next square in show_map_dissolve's order: its LFSR's positions below the count, then the
 * next pass for a map with more squares than the LFSR's 65535. */
static uint32_t hidden_next_tile(void)
{
    for (;;) {
        uint16_t l = s_hidden_lfsr;
        s_hidden_lfsr = (l & 1) ? (uint16_t)((l >> 1) ^ 0xb400) : (uint16_t)(l >> 1);
        uint32_t pos = (uint16_t)(s_hidden_lfsr - 1);
        bool wrap = s_hidden_lfsr == 1;
        uint32_t idx = s_hidden_pass * 65535u + pos;
        if (wrap)
            s_hidden_pass++;
        if (idx < s_hidden_total)
            return idx;
    }
}

/* The world view can play the stages only once its camera is placed and it has a picture of its own. */
static bool hidden_ready(void)
{
    return wanted() && s_drawn && s_placed;
}

static void hidden_reset(void)
{
    s_hidden_on = false;
    s_hidden_finish = false;
    s_hidden_playing = false;
    s_hidden_queue.clear();
}

/* Stop the effect without showing the full world now: our picture may hold a stage, so make the
 * next update draw all of it from the game's data. */
static void hidden_abort(void)
{
    hidden_reset();
    s_live = 0;
    s_keys.clear();
    s_check_next = 0;
}

static void hidden_finish(void)
{
    hidden_reset();
    update(true); /* the world as the game's state is now (the full map: DrawMap has run) */
    uint64_t now = backend_now_us();
    s_live = now; /* the game's input is live again */
    s_check_next = now + CHECK_US;
}

/* start the next stage of the queue, dissolving it in from whatever the picture shows now */
static void hidden_begin_stage(uint64_t now)
{
    int16_t frame = s_hidden_queue.front();
    s_hidden_queue.erase(s_hidden_queue.begin());
    hidden_render_stage(frame);
    s_hidden_playing = true;
    s_hidden_revealed = 0;
    s_hidden_pass = 0;
    s_hidden_lfsr = 1;
    s_hidden_total = (uint32_t)g_map_size.w * (uint32_t)g_map_size.h;
    s_hidden_t0 = now;
}

static void hidden_frame(void)
{
    uint64_t now = backend_now_us();
    if (!s_hidden_playing) {
        if (!s_hidden_queue.empty())
            hidden_begin_stage(now);
        else if (s_hidden_finish)
            hidden_finish();
        return;
    }
    uint32_t want = (uint32_t)((now - s_hidden_t0) * s_hidden_total / HIDDEN_STAGE_US);
    if (want > s_hidden_total)
        want = s_hidden_total;
    if (want > s_hidden_revealed) {
        while (s_hidden_revealed < want) {
            hidden_reveal_tile(hidden_next_tile());
            s_hidden_revealed++;
        }
        s_gen++;
    }
    if (s_hidden_revealed >= s_hidden_total) {
        s_hidden_playing = false;
        if (!s_hidden_queue.empty())
            hidden_begin_stage(now);
        else if (s_hidden_finish)
            hidden_finish();
    }
}

void world_view_hidden_begin(void)
{
    if (s_hidden_on)
        hidden_abort(); /* (Show Hidden Terrain again while H's stages are still playing) */
    if (!hidden_ready())
        return;
    s_hidden_finish = false;
    s_hidden_playing = false;
    s_hidden_queue.clear();
    s_hidden_on = true;
    s_live = 0; /* the loop is inside map_frames: no cursor blink over these frames */
}

void world_view_hidden_frame(int16_t frame)
{
    if (!s_hidden_on)
        return;
    if (!hidden_ready()) {
        hidden_abort();
        return;
    }
    s_hidden_queue.push_back(frame);
}

void world_view_hidden_done(bool back)
{
    if (!s_hidden_on)
        return;
    if (!hidden_ready()) {
        hidden_abort();
        return;
    }
    if (back) {
        s_hidden_finish = true; /* the H stages just queued put the layers back, then the world */
        s_live = backend_now_us(); /* (the game's input is live again while they play) */
    } else
        hidden_finish(); /* any other key: the game restored its map; show the world at once */
}

/* ---------------------------------------------------------------- the game and the camera */

/* a square's middle, in the world's pixels */
static double square_mid(int16_t s)
{
    return s * (double)TILE + TILE / 2.0;
}

static bool square_on_map(int16_t x, int16_t y)
{
    return x >= 0 && y >= 0 && x < g_map_size.w && y < g_map_size.h;
}

/* the unit the player moves now (unit mode), or -1 */
static int16_t active_unit(void)
{
    return g_game.view_mode == VIEWMODE_UNIT ? g_game.selected_unit : (int16_t)-1;
}

/* square (x, y) is on the camera's screen (where it is gliding to, if it glides), short of its edges:
 * two squares from each, or a quarter of what it shows when that is less */
static bool in_sight(int16_t x, int16_t y)
{
    double cx = s_glide ? s_tx : s_cx, cy = s_glide ? s_ty : s_cy, z = s_glide ? s_tz : s_z;
    double hw = g_view_pw / 2.0 / z, hh = g_view_ph / 2.0 / z;
    double mx = fmin(2.0 * TILE, hw / 2), my = fmin(2.0 * TILE, hh / 2);
    return fabs(square_mid(x) - cx) <= hw - mx && fabs(square_mid(y) - cy) <= hh - my;
}

/* The game moved its view (a unit near the edge, a key, the minimap, a slide) or its cursor (the next
 * unit, a move): the camera glides to that square, the view's centre or the cursor, when it is not
 * well on screen already, keeping its own zoom unless the game's changed. (Not to the middle of the
 * game's view: at the map's edges that stops short of the centre, and a view wider than the map is
 * always at the map's middle.) With Follow the Active Unit, it centres on the active unit each time. */
static void camera_follows(void)
{
    ViewKey k = view_key();
    int16_t x = g_cursor_x, y = g_cursor_y, unit = active_unit();
    bool view = !(k == s_seen), cursor = x != s_seen_x || y != s_seen_y || unit != s_seen_unit;
    if (!view && !cursor)
        return;
    if (debug_env(ENV_OPENCOL_WORLD_LOG))
        fprintf(stderr,
                "world: the game's view moved: centre %d,%d zoom %d cursor %d,%d -> centre %d,%d zoom %d "
                "cursor %d,%d\n",
                s_seen.cx, s_seen.cy, s_seen.zoom, s_seen_x, s_seen_y, k.cx, k.cy, k.zoom, x, y);
    bool zoomed = k.zoom != s_seen.zoom;
    s_seen = k;
    s_seen_x = x, s_seen_y = y, s_seen_unit = unit;
    bool follow = s_follow && cursor && unit >= 0;
    int16_t fx = view && !follow ? k.cx : x, fy = view && !follow ? k.cy : y;
    if (!square_on_map(fx, fy))
        return;
    double z = s_glide ? s_tz : s_z;
    if (zoomed) {
        double gx, gy;
        game_camera(&gx, &gy, &z);
    } else if (!follow && in_sight(fx, fy))
        return;
    s_tx = square_mid(fx);
    s_ty = square_mid(fy);
    s_tz = z;
    s_glide = true;
    if (debug_env(ENV_OPENCOL_WORLD_LOG))
        fprintf(stderr, "world: the camera glides from %.0f,%.0f zoom %.2f to square %d,%d zoom %.2f\n", s_cx,
                s_cy, s_z, fx, fy, z);
}

/* the game's view moved to the camera's: the zoom whose view holds all the camera shows, and the
 * centre on the camera's square, set as a minimap click sets it */
static void game_follows(void)
{
    int16_t zoom = 0;
    while (zoom < 3 && (double)(TILE >> zoom) / TILE > s_z + 1e-9)
        zoom++;
    if (zoom != g_zoom)
        set_zoom(zoom);
    /* (the square at the game's view's middle, not its centre: at the map's edges the view stops
     * short of its centre, and the centre is left where it is) */
    double gx, gy, gz;
    game_camera(&gx, &gy, &gz);
    int16_t cx = (int16_t)floor(s_cx / TILE), cy = (int16_t)floor(s_cy / TILE);
    if (cx == (int16_t)floor(gx / TILE) && cy == (int16_t)floor(gy / TILE))
        cx = g_map_center_x, cy = g_map_center_y;
    cx = cx < 1 ? 1 : cx > g_map_size.w - 2 ? (int16_t)(g_map_size.w - 2) : cx;
    cy = cy < 1 ? 1 : cy > g_map_size.h - 2 ? (int16_t)(g_map_size.h - 2) : cy;
    if (cx != g_map_center_x || cy != g_map_center_y)
        set_center(cx, cy, 1);
    s_seen = view_key();
    s_seen_x = g_cursor_x, s_seen_y = g_cursor_y; /* (view mode's cursor goes with the centre) */
    s_seen_unit = active_unit();
}

/* ---------------------------------------------------------------- OPENCOL_WORLD_SELFTEST */

/* The world view's own proofs, in any replay with the wide view (tools/gate.py's wide lines): the
 * world kept by drawing again only what the keys say changed is the world drawn whole; the
 * background the window takes the cursor's blink from is the picture without its units; a slide's
 * picture shows, and goes from its square to the next, never back. The camera is left out: the
 * game's view is never moved, so the replay stays the original's. */
static void selftest_summary(void)
{
    fflush(stdout);
    fprintf(stderr,
            "world view selftest: %ld pictures compared with one drawn whole, %ld slides followed over %ld "
            "steps, the screen's tags checked %ld times, the window's map composed %ld times; failures %ld\n",
            s_st_compared, s_st_slides, s_st_steps, s_st_tags, s_st_frames, s_st_failed);
    fflush(stderr); /* (no exit code of its own: tools/gate.py's "world" lines read this line, and the
                     * action cursors' summary may come after it) */
}

static bool selftest(void)
{
    if (s_selftest < 0) {
        const char *v = debug_env(ENV_OPENCOL_WORLD_SELFTEST);
        s_selftest = v && atoi(v) > 0 ? atoi(v) : 0;
        if (s_selftest) {
            atexit(selftest_summary);
            canvas_front_watch(selftest_front);
        }
    }
    return s_selftest != 0;
}

/* (asked at the start, so that a run whose map never shows says so too) */
static const bool s_selftest_asked = selftest();

static void selftest_fail(const char *fmt, ...)
{
    if (++s_st_failed > 20)
        return;
    va_list ap;
    va_start(ap, fmt);
    fprintf(stderr, "world view selftest: FAILED ");
    vfprintf(stderr, fmt, ap);
    fprintf(stderr, "\n");
    va_end(ap);
}

/* the squares of two pictures (the world's layout: a square 16 x 16, `w` pixels a row) that differ */
static int squares_differ(const uint8_t *a, const uint8_t *b, int w, int sx, int sy, int *fx, int *fy)
{
    int n = 0;
    for (int y = 0; y < sy; y++)
        for (int x = 0; x < sx; x++) {
            bool d = false;
            for (int j = 0; j < TILE && !d; j++)
                d = memcmp(a + (size_t)(y * TILE + j) * w + x * TILE,
                           b + (size_t)(y * TILE + j) * w + x * TILE, TILE)
                    != 0;
            if (d && n++ == 0)
                *fx = x, *fy = y;
        }
    return n;
}

/* the game's data the world is drawn from, whole (not the keys' squares: what they could miss) */
static uint64_t selftest_data(void)
{
    uint64_t h = bytes_key(&g_game, sizeof g_game, 1);
    for (int i = 0; i < g_game.unit_count; i++)
        h = bytes_key(&g_units[i], sizeof g_units[i], h);
    for (int i = 0; i < g_game.colony_count; i++)
        h = bytes_key(&g_colonies[i], sizeof g_colonies[i], h);
    for (int i = 0; i < g_game.settlement_count; i++)
        h = bytes_key(&g_settlements[i], sizeof g_settlements[i], h);
    for (int16_t y = 0; y < g_map_size.h; y++)
        for (int16_t x = 0; x < g_map_size.w; x++)
            h = mix(h,
                    (uint64_t)*map_loc(x, y) | (uint64_t)*feature_loc(x, y) << 8
                        | (uint64_t)*continent_loc(x, y) << 16 | (uint64_t)*site_loc(x, y) << 24);
    return h;
}

static void selftest_compare(bool drew)
{
    uint64_t data = selftest_data();
    if (!s_drawn || (++s_selftest_n < s_selftest && !drew && data == s_st_data))
        return;
    s_st_data = data;
    s_selftest_n = 0;
    int w, h;
    unsigned gen;
    const uint8_t *pic = world_view_picture(&w, &h, &gen), *bg = world_view_background();
    int sx = g_map_size.w, sy = g_map_size.h, fx = 0, fy = 0, n;
    /* the background is the picture where no unit is */
    std::vector<bool> unit((size_t)sx * sy);
    for (int i = 0; i < g_game.unit_count; i++)
        if (g_units[i].x < sx && g_units[i].y < sy)
            unit[(size_t)g_units[i].y * sx + g_units[i].x] = true;
    n = 0;
    for (int y = 0; y < sy; y++)
        for (int x = 0; x < sx; x++) {
            if (unit[(size_t)y * sx + x])
                continue;
            int ax, ay;
            if (squares_differ(pic + (size_t)y * TILE * w + x * TILE, bg + (size_t)y * TILE * w + x * TILE, w,
                               1, 1, &ax, &ay)
                && n++ == 0)
                fx = x, fy = y;
        }
    if (n)
        selftest_fail("the background is not the picture on %d squares with no unit, the first %d,%d", n, fx,
                      fy);
    /* the world kept is the world drawn whole */
    std::vector<uint8_t> was_px(pic, pic + (size_t)w * h), was_bg(bg, bg + (size_t)w * h);
    render(true, 0, 0, 0, 0);
    pic = world_view_picture(&w, &h, &gen);
    bg = world_view_background();
    s_st_compared++;
    if ((n = squares_differ(was_px.data(), pic, w, sx, sy, &fx, &fy)) != 0)
        selftest_fail(
            "the picture kept differs from one drawn whole on %d squares, the first %d,%d (terrain %02x)", n,
            fx, fy, *map_loc((int16_t)fx, (int16_t)fy));
    if ((n = squares_differ(was_bg.data(), bg, w, sx, sy, &fx, &fy)) != 0)
        selftest_fail("the background kept differs from one drawn whole on %d squares, the first %d,%d", n,
                      fx, fy);
}

/* At the loop, nothing open and nothing drawn over the map: the screen's and the front's map pixels
 * are all the map's own (canvas.h's tags), or the window would show the game's pixels there; but at
 * zoom 3 the nation's name over the map's top (DrawMap), in place */
static void selftest_tags(void)
{
    if (canvas_open_under())
        selftest_fail("%d menus or popups open on the screen at the loop", canvas_open_under());
    const Canvas *c = canvas_of(g_screen_port), *f = canvas_front();
    int mx, my, mw, mh;
    world_view_map_rect(&mx, &my, &mw, &mh);
    for (const Canvas *k : {c, f}) {
        if (!k || !k->tag || mx + mw > k->w || my + mh > k->h)
            continue;
        int n = 0, fx = 0, fy = 0, ft = 0;
        int cap = (((int16_t)((g_map_scr_y * g_tile_h) + g_font->height)) >> 1) + 8; /* (DrawMap's) */
        for (int y = my; y < my + mh; y++)
            for (int x = mx; x < mx + mw; x++) {
                uint8_t t = k->tag[(size_t)y * k->w + x];
                if (t != TAG_MAP && !(t == TAG_UI && g_zoom == 3 && y >= cap && y < cap + g_font->height)
                    && n++ == 0)
                    fx = x, fy = y, ft = t;
            }
        if (n)
            selftest_fail("the %s's map at the loop: %d pixels not the map's, the first %d,%d (tag %d)",
                          k == c ? "screen" : "front", n, fx, fy, ft);
    }
    s_st_tags++;
}

/* The map as the window shows it (world_compose.h), from the front's pixels and tags. At the game's own
 * view (zoom 0, nothing sliding) it is the game's screen, pixel for pixel, but at the edges. Through a camera off the
 * game's view, a menu's or popup's pixels are the game's, where they are, and the map's own pixels the
 * world's (nothing the game drew over its map then: those go through the camera). */
static void selftest_frame(bool at_game)
{
    const Canvas *f = canvas_front();
    int mx, my, mw, mh;
    world_view_map_rect(&mx, &my, &mw, &mh);
    if (!f || !f->tag || mx + mw > f->w || my + mh > f->h || mw <= 0 || mh <= 0)
        return;
    uint32_t pal[256]; /* (the palette's index itself, read back) */
    for (int i = 0; i < 256; i++)
        pal[i] = 0xff000000u | (uint32_t)i;
    int x0 = (g_view_x0 - g_map_scr_x) * TILE + (at_game ? 0 : 37),
        y0 = (g_view_y0 - g_map_scr_y) * TILE + (at_game ? 0 : 23);
    size_t n_px = (size_t)mw * mh;
    std::vector<uint32_t> out(n_px), a(n_px), b(n_px);
    std::vector<uint8_t> known(n_px);
    world_compose(f->px, f->tag, f->w, mx, my, mw, mh, pal, x0, y0, out.data(), known.data());
    int ww, wh, qx = -1, qy = -1, n = 0, fx = 0, fy = 0;
    unsigned gen;
    const uint8_t *pic = world_view_picture(&ww, &wh, &gen);
    uint8_t bpx[TILE * TILE], bmask[TILE * TILE];
    if (!world_blink(&qx, &qy, bpx, bmask))
        qx = qy = -1;
    WorldLayerBox ib, tb;
    world_layers(f->px, f->tag, f->w, mx, my, mw, mh, pal, a.data(), b.data(), &ib, &tb);
    bool effects = tb.n != 0;
    if (!at_game && (effects || s_slide.on))
        return;
    for (int y = 0; y < mh; y++)
        for (int x = 0; x < mw; x++) {
            size_t i = (size_t)y * mw + x;
            uint8_t p = f->px[(size_t)(my + y) * f->w + mx + x];
            uint32_t want;
            if (at_game) {
                /* (the edges aside: a colony's name from a square above or beside the game's view
                 * reaches into it, which the world draws and the game, drawing its view alone, not) */
                if (!known[i] || y < TILE || x < 3 * TILE || x >= mw - 3 * TILE)
                    continue;
                want = pal[p];
            } else if (world_show(f->tag[(size_t)(my + y) * f->w + mx + x]) == SHOW_IN_PLACE)
                want = pal[p];
            else {
                int wx = x0 + x, wy = y0 + y;
                if (!pic || wx < 0 || wy < 0 || wx >= ww || wy >= wh || (wx / TILE == qx && wy / TILE == qy))
                    continue;
                want = pal[pic[(size_t)wy * ww + wx]];
            }
            if (out[i] != want && n++ == 0)
                fx = mx + x, fy = my + y;
        }
    s_st_frames++;
    if (n)
        selftest_fail("%s, the window's map shows %d pixels it should not, the first %d,%d (tag %d)",
                      at_game ? "at the game's own view"
                              : "through a camera off the game's view, a popup open",
                      n, fx, fy, f->tag[(size_t)fy * f->w + fx]);
}

/* a copy to the front with a menu or popup open: the window's map through a camera off the game's view */
static void selftest_front(void)
{
    static int open_was, count;
    int open = canvas_open_under();
    if (s_busy || !s_drawn || !open || !wanted() || (open == open_was && ++count % 64 != 0)) {
        open_was = open;
        return;
    }
    open_was = open;
    selftest_frame(false);
}

/* how far along its way the sliding picture is: now, or however long the step lasts; -1 when none shows */
static double slide_way(bool far)
{
    double x, y;
    const uint8_t *px, *mask;
    s_st_far = far;
    bool shown = world_view_slide_sprite(&x, &y, &px, &mask);
    s_st_far = false;
    if (!shown)
        return -1;
    int dx = s_slide.x2 - s_slide.x1, dy = s_slide.y2 - s_slide.y1;
    return dx ? (x / TILE - s_slide.x1) / dx : dy ? (y / TILE - s_slide.y1) / dy : 0;
}

/* a slide's picture against the game's own slide (slide_icon's loop: its step i draws the unit i
 * steps of n along): it shows, not behind the game's step, never ahead of the game's next whatever
 * the time, never back */
static void selftest_slide(void)
{
    double f = slide_way(false), far = slide_way(true);
    if (f < 0) {
        selftest_fail("unit %d's slide shows no picture at the game's step %d", s_slide.u, s_st_i);
        return;
    }
    double lo = s_st_i < 0 ? 0 : (double)s_st_i / s_st_n, hi = s_st_i < 0 ? 0 : (s_st_i + 1.0) / s_st_n;
    if (f < lo - 1e-9 || far > hi + 1e-9 || f < s_st_f - 1e-9)
        selftest_fail(
            "unit %d's slide %d,%d -> %d,%d at %.3f of its way (%.3f at the step's end) at the game's "
            "step %d of %d: it should be between %.3f and %.3f, and past %.3f",
            s_slide.u, s_slide.x1, s_slide.y1, s_slide.x2, s_slide.y2, f, far, s_st_i, s_st_n, lo, hi,
            s_st_f);
    s_st_f = f;
}

void world_view_point(void)
{
    if (s_hidden_on) {
        if (!hidden_ready()) {
            hidden_abort();
        } else {
            /* The H frames' dissolve plays in world_view_frame. The game's input is back: keep
             * the pointer and the map's controls on the world's camera while it finishes. */
            s_live = backend_now_us();
            return;
        }
    }
    if (!wanted()) {
        s_live = 0;
        return;
    }
    if (s_busy)
        return;
    s_busy = true;
    if (selftest()) { /* (every time, no camera, no safety: the keys alone) */
        s_live = backend_now_us();
        unsigned gen = s_gen;
        update(false);
        selftest_compare(gen != s_gen);
        selftest_tags();
        if (g_zoom == 0 && !s_slide.on)
            selftest_frame(true);
        s_busy = false;
        return;
    }
    uint64_t now = backend_now_us();
    bool back = now - s_live > AWAY_US; /* (a safety: anything the keys do not see) */
    s_live = now;
    if (!s_placed || !s_drawn) {
        game_camera(&s_cx, &s_cy, &s_z);
        s_glide = false;
        s_placed = true;
        s_seen = view_key();
        s_seen_x = g_cursor_x, s_seen_y = g_cursor_y, s_seen_unit = active_unit();
        if (square_on_map(s_seen_x, s_seen_y) && !in_sight(s_seen_x, s_seen_y)) /* (on the cursor) */
            s_cx = square_mid(s_seen_x), s_cy = square_mid(s_seen_y);
    } else
        camera_follows();
    if (!s_glide && s_drawn)
        game_follows();
    if (!s_drawn || back || now >= s_check_next) {
        s_check_next = now + CHECK_US;
        update(!s_drawn || back);
    }
    s_busy = false;
}

void world_view_frame(void)
{
    if (s_hidden_on && !hidden_ready()) /* (the view was put away or is being placed again) */
        hidden_abort();
    if (s_busy || !s_drawn || !s_placed || !wanted())
        return;
    s_busy = true;
    if (s_hidden_on) { /* Show Hidden Terrain: the camera stays where it is */
        hidden_frame();
        s_busy = false;
        return;
    }
    camera_follows();
    uint64_t now = backend_now_us();
    if (now >= s_check_next) {
        s_check_next = now + CHECK_US;
        update(false);
    }
    s_busy = false;
}

/* ---------------------------------------------------------------- a unit sliding */

/* the squares around the slide's two drawn again: with the unit, or without it */
static void slide_region(void)
{
    int x0 = s_slide.x1 < s_slide.x2 ? s_slide.x1 : s_slide.x2, x1 = s_slide.x1 ^ s_slide.x2 ^ x0;
    int y0 = s_slide.y1 < s_slide.y2 ? s_slide.y1 : s_slide.y2, y1 = s_slide.y1 ^ s_slide.y2 ^ y0;
    render(false, x0, y0, x1, y1);
    data_keys(s_keys, &s_global_key);
}

WorldSlide::WorldSlide(int u, int flags, int x1, int y1, int x2, int y2)
{
    if (s_slide.on || s_busy || !s_drawn || !wanted() || u < 0 || u >= g_game.unit_count)
        return;
    /* its picture at zoom 0, as the slide draws it (piece_draw), over 0 and over 255 */
    uint8_t on[2][TILE * TILE];
    bool ok = true;
    for (int k = 0; k < 2 && ok; k++) {
        memset(on[k], k ? 255 : 0, sizeof on[k]);
        DosPort pic;
        memset(&pic, 0, sizeof pic);
        ok = canvas_wrap(&pic, on[k], TILE, TILE);
        if (ok) {
            static uint8_t ds[DS_GLOBALS];
            memcpy(ds, g_dgroup, DS_GLOBALS);
            {
                PURE_DRAW("world_view slide");
                g_screen_port = pic;
                g_zoom = 0;
                g_tile_w = g_tile_h = TILE;
                g_map_scale = 100;
                piece_draw((int16_t)u, (int16_t)flags, 0, 0, TILE, 100);
            }
            canvas_unwrap(pic);
            memcpy(g_dgroup, ds, DS_GLOBALS);
        }
    }
    if (!ok)
        return;
    for (int i = 0; i < TILE * TILE; i++) {
        s_slide.px[i] = on[0][i];
        s_slide.mask[i] = on[0][i] != on[1][i];
    }
    int opaque = 0;
    for (int i = 0; i < TILE * TILE; i++)
        opaque += !s_slide.mask[i];
    if (selftest() && opaque == 0)
        selftest_fail("unit %d's slide has an empty picture", u);
    s_busy = true;
    s_slide.on = true;
    s_slide.u = u, s_slide.x1 = x1, s_slide.y1 = y1, s_slide.x2 = x2, s_slide.y2 = y2;
    s_slide.step = -1, s_slide.steps = TILE >> g_zoom; /* (on its square until the first step) */
    s_slide.t_step = backend_now_us(), s_slide.dur = 10000;
    slide_region();
    s_st_f = 0, s_st_i = -1, s_st_n = 1;
    if (selftest())
        selftest_slide();
    s_busy = false;
    active = true;
    s_st_slides += selftest();
    if (debug_env(ENV_OPENCOL_WORLD_LOG)) {
        fprintf(stderr, "world: %.2fs a slide: unit %d, %d,%d -> %d,%d, flags %x, its picture %d pixels\n",
                backend_now_us() / 1e6, u, x1, y1, x2, y2, flags, opaque);
    }
}

WorldSlide::~WorldSlide()
{
    if (!active)
        return;
    s_slide.on = false;
    s_slide_until = backend_now_us() + LIVE_US;
    if (debug_env(ENV_OPENCOL_WORLD_LOG))
        fprintf(stderr, "world: %.2fs the slide ends, %d steps\n", backend_now_us() / 1e6, s_slide.steps);
    if (!s_busy && wanted()) {
        s_busy = true;
        slide_region();
        s_busy = false;
    }
}

void world_view_slide_step(int step, int steps)
{
    if (!s_slide.on)
        return;
    if (selftest()) /* (where the last frames of the step before showed it) */
        selftest_slide();
    uint64_t now = backend_now_us();
    if (s_slide.step >= 0 && step > s_slide.step && now > s_slide.t_step)
        s_slide.dur = (now - s_slide.t_step) / (uint64_t)(step - s_slide.step);
    s_slide.step = step;
    s_slide.steps = steps > 0 ? steps : 1;
    s_slide.t_step = now;
    if (selftest()) {
        s_st_steps++;
        s_st_i = step, s_st_n = steps > 0 ? steps : 1;
        selftest_slide();
        return;
    }
    camera_follows(); /* (the slide may have moved the game's view first: possibly_center) */
}

bool world_view_slide_sprite(double *x, double *y, const uint8_t **px, const uint8_t **mask)
{
    if (!s_slide.on || !world_view_shown())
        return false;
    uint64_t now = s_st_far ? s_slide.t_step + 1000000000ull : backend_now_us();
    double f =
        now > s_slide.t_step ? (double)(now - s_slide.t_step) / (double)(s_slide.dur ? s_slide.dur : 1) : 0;
    f = s_slide.step < 0 ? 0 : (s_slide.step + (f > 1 ? 1 : f)) / s_slide.steps;
    f = f > 1 ? 1 : f;
    *x = (s_slide.x1 + (s_slide.x2 - s_slide.x1) * f) * TILE;
    *y = (s_slide.y1 + (s_slide.y2 - s_slide.y1) * f) * TILE;
    *px = s_slide.px;
    *mask = s_slide.mask;
    if (debug_env(ENV_OPENCOL_WORLD_LOG) && atoi(debug_env(ENV_OPENCOL_WORLD_LOG)) > 1)
        fprintf(stderr, "world: %.3fs the slide at %.1f,%.1f (step %d), the camera at %.1f,%.1f\n", now / 1e6,
                *x, *y, s_slide.step, s_cx, s_cy);
    return true;
}

/* ---------------------------------------------------------------- the window's side */

bool world_view_animating(void)
{
    return s_drawn && wanted()
        && (s_slide.on || (backend_now_us() - s_live >= LIVE_US && backend_now_us() < s_slide_until));
}

bool world_view_live(void)
{
    return s_drawn && wanted() && backend_now_us() - s_live < LIVE_US;
}

bool world_view_shown(void)
{
    return s_drawn && wanted();
}

int world_view_cursor(int *x, int *y)
{
    if (s_hidden_on || !world_view_live() || g_cursor_x < 0 || g_cursor_y < 0 || g_cursor_x >= g_map_size.w
        || g_cursor_y >= g_map_size.h)
        return WORLD_CURSOR_NONE;
    *x = g_cursor_x;
    *y = g_cursor_y;
    if (g_game.view_mode == VIEWMODE_UNIT) /* (GenerateActiveUnit(!g_cursor_visible): the unit's off phase) */
        return g_unit_blinking != 0 && g_cursor_visible ? WORLD_CURSOR_BARE : WORLD_CURSOR_NONE;
    return g_cursor_visible && s_cursor_drawn ? WORLD_CURSOR_FRAME : WORLD_CURSOR_NONE;
}

const uint8_t *world_view_background(void)
{
    /* (from its first row: UpdateTerrain copies it to the screen 8 rows down, under the menu bar) */
    return s_bg.empty() ? nullptr : s_bg.data();
}

const uint8_t *world_view_cursor_icon(const uint8_t **mask)
{
    *mask = s_cursor_mask;
    return s_cursor_drawn ? s_cursor_px : nullptr;
}

void world_view_map_rect(int *x, int *y, int *w, int *h)
{
    *x = 0;
    *y = 8;
    *w = g_view_pw;
    *h = g_view_ph;
}

const uint8_t *world_view_picture(int *w, int *h, unsigned *gen)
{
    *w = s_w;
    *h = s_h;
    *gen = s_gen;
    return s_px.empty() ? nullptr : s_px.data() + (size_t)8 * s_w;
}

const uint8_t *world_view_wood_tile(int *w, int *h)
{
    *w = s_wood_w;
    *h = s_wood_h;
    return s_wood_px.empty() ? nullptr : s_wood_px.data();
}

void world_view_game_rect(double *x, double *y, double *w, double *h)
{
    double z = (double)(TILE >> g_zoom) / TILE;
    *x = (g_view_x0 - g_map_scr_x) * TILE;
    *y = (g_view_y0 - g_map_scr_y) * TILE;
    *w = g_view_pw / z;
    *h = g_view_ph / z;
}

void world_view_camera(double *x, double *y, double *z)
{
    *x = s_cx;
    *y = s_cy;
    *z = s_z;
}

void world_view_pan(double dx, double dy)
{
    s_glide = false;
    s_cx += dx;
    s_cy += dy;
    clamp_camera();
}

void world_view_zoom_at(double factor, double ax, double ay)
{
    double z = s_z * factor;
    z = z < Z_MIN ? Z_MIN : z > Z_MAX ? Z_MAX : z;
    s_glide = false;
    s_cx = ax - (ax - s_cx) * s_z / z;
    s_cy = ay - (ay - s_cy) * s_z / z;
    s_z = z;
    clamp_camera();
}

bool world_view_tick(double dt)
{
    if (!s_glide)
        return false;
    double k = 1 - exp(-dt * 14);
    s_cx += (s_tx - s_cx) * k;
    s_cy += (s_ty - s_cy) * k;
    s_z += (s_tz - s_z) * k;
    if (fabs(s_tx - s_cx) < 0.25 && fabs(s_ty - s_cy) < 0.25 && fabs(s_tz - s_z) < 0.002) {
        s_cx = s_tx;
        s_cy = s_ty;
        s_z = s_tz;
        s_glide = false;
    }
    return true;
}

bool world_view_left_pans(double ax, double ay)
{
    if (!settings_left_drag() || !world_view_live())
        return false;
    int16_t a = active_unit();
    if (a < 0)
        return true;
    const Unit &u = g_units[a];
    return (int)floor(ax / TILE) != u.x || (int)floor(ay / TILE) != u.y;
}

bool world_view_to_game(double fx, double fy, int *gx, int *gy)
{
    int mx, my, mw, mh;
    world_view_map_rect(&mx, &my, &mw, &mh);
    if (fx < mx || fy < my || fx >= mx + mw || fy >= my + mh)
        return false;
    double wx = s_cx + (fx - (mx + mw / 2.0)) / s_z, wy = s_cy + (fy - (my + mh / 2.0)) / s_z;
    int tile = TILE >> g_zoom;
    double sx = floor(wx / TILE), sy = floor(wy / TILE);
    long x = mx + (long)((sx - g_view_x0 + g_map_scr_x) * tile + (wx / TILE - sx) * tile);
    long y = my + (long)((sy - g_view_y0 + g_map_scr_y) * tile + (wy / TILE - sy) * tile);
    *gx = (int)(x < mx ? mx : x > mx + mw - 1 ? mx + mw - 1 : x);
    *gy = (int)(y < my ? my : y > my + mh - 1 ? my + mh - 1 : y);
    return true;
}
