/* draw_check.cpp -- OPENCOL_DRAW_CHECK (draw_check.h, docs/render-plan.md). */
#include <set>
#include <vector>
#include <string>
#define MSC_IMPL
#include "port.h"
#include "draw_check.h"
#include "side_tables.h"
#include "projection.h"
#include "debug_env.h"
#include "crash.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int draw_check_mode(void)
{
    const char *v = debug_env(ENV_OPENCOL_DRAW_CHECK);
    if (!v || !*v || strcmp(v, "0") == 0)
        return 0;
    return strcmp(v, "report") == 0 ? 2 : 1;
}
int g_draw_check = draw_check_mode();
int g_draw_pure;

enum { DS_GAME = DS_GLOBALS };

/* the display's own globals: written by drawing, read by drawing and input alone (their places
 * in the data segment, taken from their addresses once) */
struct Span {
    uint16_t off, len;
};
#define DISPLAY(g)                                                                                           \
    Span                                                                                                     \
    {                                                                                                        \
        (uint16_t)((const uint8_t *)&(g) - g_dgroup), (uint16_t)sizeof(g)                                    \
    }
static const std::set<std::pair<uint16_t, uint16_t>> &display_spans(void)
{
    static std::set<std::pair<uint16_t, uint16_t>> spans;
    if (spans.empty()) {
        for (Span d :
             {DISPLAY(g_view_x0), DISPLAY(g_view_y0), DISPLAY(g_view_x1), DISPLAY(g_view_y1),
              DISPLAY(g_view_cols), DISPLAY(g_view_rows), DISPLAY(g_tile_w), DISPLAY(g_tile_h),
              DISPLAY(g_map_scr_x), DISPLAY(g_map_scr_y), DISPLAY(g_map_scale), DISPLAY(g_scroll_step),
              DISPLAY(g_gen_x), DISPLAY(g_gen_y), DISPLAY(g_gen_w), DISPLAY(g_gen_h), DISPLAY(g_view_pw),
              DISPLAY(g_view_ph), DISPLAY(g_redraw_mode), DISPLAY(g_cur_p0), DISPLAY(g_cur_p1),
              DISPLAY(g_cur_p3), DISPLAY(g_cur_px), DISPLAY(g_cur_py), DISPLAY(g_cur_x), DISPLAY(g_cur_y),
              DISPLAY(g_coast_mask), DISPLAY(g_coast_count), DISPLAY(g_corner), DISPLAY(g_parity),
              DISPLAY(g_icon_dx), DISPLAY(g_icon_dy), DISPLAY(g_vis_mask), DISPLAY(g_range_lo),
              DISPLAY(g_range_hi), DISPLAY(g_mini_x), DISPLAY(g_mini_y), DISPLAY(g_cursor_visible),
              DISPLAY(g_end_turn_y), DISPLAY(g_swap_slot), DISPLAY(g_swap_used), DISPLAY(g_draw_labels),
              DISPLAY(g_terrain_colour), DISPLAY(g_fast_ticks), DISPLAY(g_screen_port),
              DISPLAY(g_europe_port), DISPLAY(g_sq_feat), DISPLAY(g_sq_site), DISPLAY(g_sq_terr),
              DISPLAY(g_sq_class), DISPLAY(g_multi_a), DISPLAY(g_multi_count), DISPLAY(g_multi_b),
              DISPLAY(g_multi_pic), DISPLAY(g_cycle_rgb), DISPLAY(g_cycle_delay), DISPLAY(g_cycle_colors),
              DISPLAY(g_cycle_due), DISPLAY(g_cycle_wait), DISPLAY(g_palette_busy),
              /* the text's colours, the music, the mouse's last place, the files opened, the
                        * colony screen's blinking panel */
              DISPLAY(g_text_color), DISPLAY(g_cur_track), DISPLAY(g_mouse_prev_x), DISPLAY(g_mouse_prev_y),
              DISPLAY(g_ff_opens), DISPLAY(g_panel_toggle), DISPLAY(g_colony_blink_time),
              /* the machine's clock and input, the music's mood, the files' loader, the memory
                        * asked for, the message window's width, the colony screen's hint */
              DISPLAY(g_timer_ticks), DISPLAY(g_input_tick), DISPLAY(g_prev_group), DISPLAY(g_ff_name),
              DISPLAY(g_ff_dst), DISPLAY(g_ff_src), DISPLAY(g_ff_work), DISPLAY(g_ff_out_left),
              DISPLAY(g_mem_request), DISPLAY(g_load_size), DISPLAY(g_msg_w), DISPLAY(g_msg_h),
              DISPLAY(g_colony_hint_time)})
            spans.insert({d.off, d.len});
        /* the machine's and the C library's, as tests/oracle/mask.txt has them; the mouse handler's */
        for (Span m :
             {Span{0x0376, 0x0586 - 0x0376}, Span{0x0586, 0x05cc - 0x0586},
              /* the software cursor's cells (tests/oracle/mask_wide.txt) */ Span{0x06b0, 0x06d2 - 0x06b0},
              Span{0x0802, 6}, Span{0x2656, 0x10}, Span{0x26a2, 0x26c4 - 0x26a2},
              Span{0x2772, 0x2784 - 0x2772}, Span{0x2790, 0x28ee - 0x2790}, Span{0x28f2, 0x2cc6 - 0x28f2},
              Span{0x8338, 4}, Span{0x92f0, 2}})
            spans.insert({m.off, m.len});
    }
    return spans;
}
#undef DISPLAY

/* the data segment's globals that are the display's own, a byte each (display_spans) */
static const uint8_t *display_mask(void)
{
    static std::vector<uint8_t> mask;
    if (mask.empty()) {
        mask.assign(DS_GAME, 0);
        for (auto &d : display_spans())
            for (uint32_t i = d.first; i < (uint32_t)d.first + d.second && i < DS_GAME; i++)
                mask[i] = 1;
    }
    return mask.data();
}

/* ---------------------------------------------------------------- the state given back */

extern uint32_t g_rand_calls; /* run.cpp */

namespace { /* (each file's own Kept: passengers.cpp has another, and their constructors met at link) */
struct Kept {
    uint8_t ds[DS_GAME];
    std::vector<uint8_t> planes;
    uint32_t plane_bytes;
    std::vector<uint8_t> native;
    std::vector<uint8_t> moved; /* the moved tables' original entries (projection.h) */
    std::vector<uint8_t> side;  /* OpenCol's side tables (side_tables.h) */
    uint32_t rand_calls;
};
} // namespace

static far_ptr<uint8_t> plane(int p)
{
    return p == 0 ? g_plane0 : p == 1 ? g_plane1 : p == 2 ? g_plane2 : g_plane3;
}

static uint32_t plane_bytes(void);

void *game_state_keep(void)
{
    Kept *k = new Kept;
    memcpy(k->ds, g_dgroup, DS_GAME);
    k->plane_bytes = plane_bytes();
    k->planes.resize(4 * (size_t)k->plane_bytes);
    for (int p = 0; p < 4 && k->plane_bytes; p++)
        memcpy(k->planes.data() + p * (size_t)k->plane_bytes, (uint8_t *)plane(p), k->plane_bytes);
    k->native.resize(port_native_size());
    port_native_keep(k->native.data());
    k->moved.resize(projection_keep_size());
    projection_keep(k->moved.data());
    side_tables_keep(k->side);
    k->rand_calls = g_rand_calls;
    return k;
}

void game_state_give_back(void *kept)
{
    Kept *k = (Kept *)kept;
    const uint8_t *display = display_mask();
    bool moved = false;
    for (uint32_t i = 0; i < DS_GAME; i++)
        if (!display[i])
            g_dgroup[i] = k->ds[i];
    if (k->plane_bytes == plane_bytes())
        for (int p = 0; p < 4 && k->plane_bytes; p++)
            memcpy((uint8_t *)plane(p), k->planes.data() + p * (size_t)k->plane_bytes, k->plane_bytes);
    if (k->native.size() != port_native_size()) /* a region made or freed: no draw does that */
        fprintf(stderr, "pure draw: the port's own memory changed its size; not given back\n");
    else if (port_native_give_back(k->native.data()))
        moved = true;
    projection_give_back(k->moved.data()); /* the units' first 301 changed: their square index told */
    side_tables_give_back(k->side);
    g_rand_calls = k->rand_calls;
    if (moved)
        units_moved(); /* the square index (tables.h) */
    delete k;
}

struct Snapshot {
    uint8_t ds[DS_GAME];
    uint8_t *planes;
    uint32_t plane_bytes;
    uint64_t native; /* port_native_state */
    uint64_t moved;  /* projection_hash */
    uint64_t side;   /* side_tables_hash */
    uint32_t rand_calls;
};

static uint32_t plane_bytes(void)
{
    return g_plane0 && g_map_bytes__i32 > 0 ? (uint32_t)g_map_bytes__i32 : 0;
}

void *draw_check_begin(void)
{
    Snapshot *s = new Snapshot;
    memcpy(s->ds, g_dgroup, DS_GAME);
    s->plane_bytes = plane_bytes();
    s->planes = s->plane_bytes ? new uint8_t[4 * s->plane_bytes] : nullptr;
    for (int p = 0; p < 4 && s->planes; p++)
        memcpy(s->planes + p * s->plane_bytes, (uint8_t *)plane(p), s->plane_bytes);
    s->native = port_native_state();
    s->moved = projection_hash(1469598103934665603ULL);
    s->side = side_tables_hash();
    s->rand_calls = g_rand_calls;
    return s;
}

static bool display(uint16_t off)
{
    return display_mask()[off] != 0;
}

void draw_check_end(const char *name, void *snapshot)
{
    Snapshot *s = (Snapshot *)snapshot;
    std::string what; /* every changed run of bytes: DS:start-end, then the planes */
    int runs = 0;
    for (uint16_t i = 0; i < DS_GAME; i++) {
        if (s->ds[i] == g_dgroup[i] || display(i))
            continue;
        uint16_t j = i;
        while (j + 1 < DS_GAME && s->ds[j + 1] != g_dgroup[j + 1] && !display(j + 1))
            j++;
        if (runs++ < 24) {
            char run[24];
            snprintf(run, sizeof run, "%sDS:%04x-%04x", what.empty() ? "" : " ", i, j + 1);
            what += run;
        }
        i = j;
    }
    for (int p = 0; p < 4 && s->planes && s->plane_bytes == plane_bytes(); p++) {
        const uint8_t *now = (uint8_t *)plane(p);
        for (uint32_t i = 0; i < s->plane_bytes; i++)
            if (s->planes[p * s->plane_bytes + i] != now[i]) {
                char run[32];
                snprintf(run, sizeof run, "%splane%d:%u", what.empty() ? "" : " ", p, (unsigned)i);
                what += run;
                break;
            }
    }
    if (s->native != port_native_state())
        what += what.empty() ? "the port's own memory" : " the port's own memory";
    if (s->moved != projection_hash(1469598103934665603ULL))
        what += what.empty() ? "a moved table's rows" : " a moved table's rows";
    if (s->side != side_tables_hash())
        what += what.empty() ? "the side tables" : " the side tables";
    if (s->rand_calls != g_rand_calls)
        what += what.empty() ? "rand()'s calls" : " rand()'s calls";
    delete[] s->planes;
    delete s;
    if (what.empty())
        return;
    static std::set<std::string> told;
    if (!told.insert(std::string(name) + " " + what).second)
        return;
    if (g_draw_check == 1)
        port_fatal("draw check: %s changed %s", name, what.c_str());
    fprintf(stderr, "draw check: %s changed %s\n", name, what.c_str());
}
