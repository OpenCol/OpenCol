/* path_preview.cpp -- opencol's go-to route on the map (docs/proposals/path-preview.md): the squares
 * a unit's goto will step through, drawn in green over the map while the player drags the unit
 * (the original's drag: the left button held on the map in unit mode, let go on the target), and
 * for a unit already on its way when the pointer rests on it. The last square of each turn carries
 * the turn's number.
 *
 * The route is the game's own: perform_orders_move_to's move_to, step after step, on the unit as
 * it stands, inside a pure draw (draw_check.h) that gives every change back. So the preview shows
 * the route the goto takes now; other units moving later can change it, as they change the goto's.
 * The turns follow move_unit's costs (move.cpp); a step that needs more moves than are left is
 * counted in the next turn, though the game's roll may let it through.
 *
 * The game's planner knows the whole map; the player does not. Where the goto's route and its target
 * are all on squares the player's nation has seen (plane 3's nation bit; the rest is what the map
 * draws as fog), that route is drawn. Where it reaches the fog, it is drawn as far as it is seen,
 * and on from there the route the player would plan (plan_known): over seen squares by their real
 * costs, around what other nations have on them, through the fog at a move a square with nothing in
 * the way; grey on the fog's squares, without turn numbers past the fog, a "?" on the target. With
 * no way at all through what is known, a dashed straight line to the "?". The seen part is the
 * goto's, so the unit moves as drawn; its shape is the game's planner's, which knows the map.
 *
 * Nothing here writes the game: the squares are kept in this file and the window draws them over
 * the frame (path_overlay_draw, called by sdl.cpp as it draws the cursor), so the game's screen and
 * memory are the original's. Only opencol computes it (settings_path_preview); the tests' program
 * does when OPENCOL_PATH_PREVIEW is set, to prove with OPENCOL_DRAW_CHECK that it changes nothing. */
#define MSC_IMPL /* the native C library, not the game's */
#include <algorithm>
#include <vector>
#include "port.h"
#include "debug_env.h"
#include "map/map.h"
#include "units/units.h"
#include "action_cursor.h"

enum {
    MAX_STEPS = 255,      /* a longer route is cut there */
    LIVE_US = 150000,     /* the route is shown while human_input's loop came by this recently */
    ROUTE_DRAG = 1,       /* the unit dragged to the pointer's square */
    ROUTE_ON_ITS_WAY = 2, /* a unit with a goto (or a trade route's next stop) under the pointer */
    ROUTE_WOKEN = 3,      /* the active unit's goto, which the click that woke it ended */
};

struct Step {
    int16_t x, y;
    uint8_t turn; /* 1: this turn */
    bool roll;    /* more moves than were left: the game's roll may let it through a turn sooner */
    bool known;   /* the player's nation has seen the square */
    bool action;  /* something happens there: the unit boards or leaves a ship, or meets a rumour */
};

/* which route is drawn (see above) */
enum Shown { SHOW_GAME, SHOW_FOG, SHOW_DASH };

static struct {
    int kind;
    Shown shown;
    int16_t unit, from_x, from_y, to_x, to_y;
    uint8_t moves_used;
    std::vector<Step> steps;
    bool arrives, meets; /* the goto gets there; it ends beside the target, at what stands there */
    bool target_known;   /* the player's nation has seen the target */
    uint64_t live;       /* when human_input's loop last came by */
} s_route;

/* the goto a click woke (orders_activate): shown on the active unit until it moves */
static struct {
    int16_t unit = -1, x, y, dest_x, dest_y;
} s_woken;

static bool enabled(void)
{
    static int env = -1;
    if (env < 0)
        env = debug_env_on(ENV_OPENCOL_PATH_PREVIEW);
    return env || (settings_offered() && settings_path_preview());
}

/* move_unit's cost of the step from x, y to nx, ny, in thirds of a move (move.cpp) */
static int step_cost(int16_t x, int16_t y, int16_t nx, int16_t ny)
{
    int cost = g_terrain_rows[terrain_at(nx, ny)].movement * 3;
    if (road_at(x, y) && road_at(nx, ny))
        cost = 1;
    if ((map_get(x, y) & MAP0_RIVER) && (map_get(nx, ny) & MAP0_RIVER) && (nx == x || ny == y))
        cost = 1;
    if (is_city(nx, ny) >= 0 && cost > 3)
        cost = 3;
    return cost;
}

enum Entry { ENTERS, REFUSED, MEETS }; /* MEETS: the goto ends there in something happening */

/* a ship of the nation's on x, y (a land unit boards it there) */
static bool own_ship_at(uint8_t nation, int16_t x, int16_t y)
{
    for (int16_t v = top_unit_in_square(x, y); v >= 0; v = next_unit(v))
        if (unit_nation(v) == nation && unit_is_ship(v))
            return true;
    return false;
}

/* what unit u's step onto x, y does: it enters (a land unit on land or on its nation's ship, a ship
 * at sea or in its nation's colony), the move refuses it, or it meets what another nation has there
 * (an attack, a visit, a parley: the goto ends) */
static Entry entry(int16_t u, int16_t x, int16_t y)
{
    uint8_t nation = unit_nation(u);
    int16_t owner = is_anything(x, y);
    if (owner >= 0 && owner != nation)
        return MEETS;
    bool ship = unit_is_ship(u) != 0, sea = terrain_is_ocean(x, y) != 0;
    if (ship) { /* ashore only into its colony, or a landfall: its passengers go ashore (the goto ends) */
        if (sea || is_colony(x, y) == nation)
            return ENTERS;
        return action_cursor_classify(unit_num(u), x, y) == ACTION_CURSOR_LANDFALL ? MEETS : REFUSED;
    }
    if (!sea)
        return ENTERS;
    return own_ship_at(nation, x, y) ? ENTERS : REFUSED;
}

/* the DOS_LOCAL frames below the current one, which move_to's calls write and leave as the dead
 * frames the game's next calls would find: given back too, as a 1994 read past a frame may see them */
struct DeadFrames {
    enum { SIZE = 0x800 };
    MemStackFrame top{2};
    uint8_t *at, kept[SIZE];
    DeadFrames()
    {
        at = (uint8_t *)top.p - SIZE;
        if (at < g_dgroup + DS_GLOBALS)
            at = g_dgroup + DS_GLOBALS;
        memcpy(kept, at, (size_t)((uint8_t *)top.p - at));
    }
    ~DeadFrames() { memcpy(at, kept, (size_t)((uint8_t *)top.p - at)); }
};

/* the player's nation has seen x, y: no fog there (draw_square's test; all seen when revealed) */
static bool known(int16_t x, int16_t y)
{
    return g_game.reveal_all != 0 || (site_get(x, y) & MAP3_NATION_BIT(g_game.view_nation)) != 0;
}

/* unit u's step from x, y to nx, ny does something the player can see coming: a land unit boards
 * a ship or lands from one (out of a colony's square: the move's sea-and-land rule), or the square
 * holds a Lost City Rumour. Only what the player's nation has seen counts. */
static bool action_step(int16_t u, int16_t x, int16_t y, int16_t nx, int16_t ny)
{
    if (!known(nx, ny))
        return false;
    if (!unit_is_ship(u) && known(x, y) && terrain_is_ocean(x, y) != terrain_is_ocean(nx, ny)
        && is_colony(x, y) < 0 && is_colony(nx, ny) < 0)
        return true;
    return lost_city_at(nx, ny) != 0;
}

/* the turns of steps from x, y on, as simulate counts them (move_unit's costs; a step needing more
 * moves than are left is the next turn's); a step into or out of the fog costs a move */
static void count_turns(int16_t u, int16_t x, int16_t y, std::vector<Step> &steps)
{
    int rate = move_rate(u), used = g_units[u].moves_used;
    uint8_t turn = 1;
    if (used >= rate)
        turn = 2, used = 0;
    for (Step &st : steps) {
        int cost = known(x, y) && st.known ? step_cost(x, y, st.x, st.y) : 3;
        st.roll = used > 0 && rate - used < cost;
        if (st.roll)
            turn++, used = 0;
        used += cost;
        if (known(x, y) && st.known && terrain_is_ocean(x, y) != terrain_is_ocean(st.x, st.y)
            && is_colony(x, y) < 0 && is_colony(st.x, st.y) < 0)
            used = rate; /* (move_unit: stepping between land and sea ends the turn) */
        st.turn = turn;
        if (used >= rate)
            turn++, used = 0;
        st.action = action_step(u, x, y, st.x, st.y);
        x = st.x;
        y = st.y;
    }
}

/* unit u's route from sx, sy to tx, ty as the player would plan it, knowing what its nation has seen:
 * the cheapest way by the seen squares' real costs, around seen water (land units) or land (ships,
 * but their nation's colonies), around what other nations have on seen squares (units, colonies,
 * villages: walls, as the game's goto has them; the target aside), through the fog at a move a
 * square with nothing in the way. False when there is no way. */
static bool plan_known(int16_t u, int16_t sx, int16_t sy, int16_t tx, int16_t ty, std::vector<Step> &out)
{
    out.clear();
    int w = g_map_size.w, h = g_map_size.h;
    uint8_t nation = unit_nation(u);
    bool ship = unit_is_ship(u);
    auto open = [&](int16_t x, int16_t y) {
        if (!on_map(x, y))
            return false;
        if (!known(x, y))
            return true;
        bool sea = terrain_is_ocean(x, y) != 0;
        int16_t colony = is_colony(x, y);
        if (ship ? !sea && colony != nation : sea)
            return !ship && x == tx && y == ty && own_ship_at(nation, x, y); /* (boarding) */
        if (x == tx && y == ty)
            return true;
        int16_t owner = is_anything(x, y);
        return owner < 0 || owner == nation;
    };
    std::vector<int> dist((size_t)w * h, -1), from((size_t)w * h, -1);
    std::vector<std::pair<int, int>> heap; /* (-cost, square), a max-heap on -cost */
    int start = sy * w + sx, goal = ty * w + tx;
    dist[start] = 0;
    heap.push_back({0, start});
    while (!heap.empty()) {
        std::pop_heap(heap.begin(), heap.end());
        auto [neg, at] = heap.back();
        heap.pop_back();
        if (-neg != dist[at])
            continue;
        if (at == goal)
            break;
        int16_t x = (int16_t)(at % w), y = (int16_t)(at / w);
        for (int d = 0; d < 8; d++) {
            int16_t nx = (int16_t)(x + g_dir_dx[d]), ny = (int16_t)(y + g_dir_dy[d]);
            if (!open(nx, ny))
                continue;
            int cost = known(x, y) && known(nx, ny) ? step_cost(x, y, nx, ny) : 3;
            int next = ny * w + nx, nd = dist[at] + cost;
            if (dist[next] < 0 || nd < dist[next]) {
                dist[next] = nd;
                from[next] = at;
                heap.push_back({-nd, next});
                std::push_heap(heap.begin(), heap.end());
            }
        }
    }
    if (dist[goal] < 0)
        return false;
    for (int at = goal; at != start; at = from[at])
        out.push_back({(int16_t)(at % w), (int16_t)(at / w), 0, false,
                       known((int16_t)(at % w), (int16_t)(at / w)), false});
    std::reverse(out.begin(), out.end());
    if (out.size() > MAX_STEPS)
        out.resize(MAX_STEPS);
    return true;
}

/* unit u's goto to tx, ty, as perform_orders_move_to would step it this turn and the next: the
 * squares into s_route, the game's state given back */
static void simulate(int16_t u, int16_t tx, int16_t ty)
{
    s_route.steps.clear();
    s_route.arrives = s_route.meets = false;
    s_route.target_known = known(tx, ty);
    DeadFrames frames; /* (before the pure draw: given back after it) */
    PURE_DRAW("path_preview");
    Unit &un = g_units[u];
    int rate = move_rate(u), used = un.moves_used;
    uint8_t turn = 1;
    if (used >= rate)
        turn = 2, used = 0;
    un.orders = ORDERS_GOTO;
    un.dest_x = (uint8_t)tx;
    un.dest_y = (uint8_t)ty;
    g_moving_nation = unit_nation(u);
    static uint8_t seen[256][256];
    memset(seen, 0, sizeof seen);
    while ((int)s_route.steps.size() < MAX_STEPS) {
        int16_t x = un.x, y = un.y;
        if (x == tx && y == ty) {
            s_route.arrives = true;
            break;
        }
        int16_t dir = move_to(u);
        if (dir < 0 || dir >= 8)
            break; /* no way on: the goto ends here */
        int16_t nx = (int16_t)(x + g_dir_dx[dir]), ny = (int16_t)(y + g_dir_dy[dir]);
        if (!on_map(nx, ny) || ++seen[(uint8_t)nx][(uint8_t)ny] > 2)
            break;                  /* back and forth: the goto would bounce here */
        Entry e = entry(u, nx, ny); /* (move_to steps onto a next-square target unchecked) */
        if (e != ENTERS) {
            s_route.meets = e == MEETS;
            break;
        }
        int cost = step_cost(x, y, nx, ny);
        bool roll = used > 0 && rate - used < cost;
        if (roll)
            turn++, used = 0; /* (counted as the next turn's) */
        used += cost;
        if (terrain_is_ocean(nx, ny) != terrain_is_ocean(x, y) && is_colony(x, y) < 0
            && is_colony(nx, ny) < 0)
            used = rate;
        s_route.steps.push_back({nx, ny, turn, roll, known(nx, ny), action_step(u, x, y, nx, ny)});
        unit_set_xy(u, (uint8_t)nx, (uint8_t)ny);
        if (used >= rate)
            turn++, used = 0;
    }
}

static void work_out(int16_t u, int16_t tx, int16_t ty);

/* the route of kind for unit u to tx, ty, worked out again only when something it depends on moved */
static void want(int kind, int16_t u, int16_t tx, int16_t ty, bool fresh)
{
    const Unit *un = &g_units[u];
    if (!fresh && s_route.kind == kind && s_route.unit == u && s_route.to_x == tx && s_route.to_y == ty
        && s_route.from_x == un->x && s_route.from_y == un->y && s_route.moves_used == un->moves_used)
        return;
    s_route.kind = kind;
    s_route.unit = u;
    s_route.to_x = tx;
    s_route.to_y = ty;
    s_route.from_x = un->x;
    s_route.from_y = un->y;
    s_route.moves_used = un->moves_used;
    work_out(u, tx, ty);
}

/* unit u's route to tx, ty: the game's (simulate) and the player's (plan_known), and which is shown */
static void work_out(int16_t u, int16_t tx, int16_t ty)
{
    simulate(u, tx, ty);
    std::vector<Step> &st = s_route.steps;
    size_t seen = 0;
    while (seen < st.size() && st[seen].known)
        seen++;
    if (s_route.target_known && seen == st.size()) {
        s_route.shown = SHOW_GAME; /* the goto's route, all on seen squares */
        return;
    }
    /* the fog: the goto's route as far as it is seen, then the player's plan on from there */
    st.resize(seen);
    int16_t sx = seen ? st[seen - 1].x : g_units[u].x, sy = seen ? st[seen - 1].y : g_units[u].y;
    std::vector<Step> rest;
    bool way;
    {
        DeadFrames frames; /* (reads only; given back all the same) */
        PURE_DRAW("path_preview_known");
        way = plan_known(u, sx, sy, tx, ty, rest);
    }
    st.insert(st.end(), rest.begin(), rest.end());
    s_route.shown = way || seen ? SHOW_FOG : SHOW_DASH;
    count_turns(u, g_units[u].x, g_units[u].y, st);
}

/* the square under the pointer, or false off the map's view */
static bool pointer_square(int16_t *x, int16_t *y)
{
    int t = 16 >> g_zoom;
    if (g_mouse_x < 0 || g_mouse_y < 8 || g_mouse_x >= g_view_pw || g_mouse_y >= g_view_ph + 8)
        return false;
    *x = (int16_t)(g_mouse_x / t - g_map_scr_x + g_view_x0);
    *y = (int16_t)((g_mouse_y - 8) / t - g_map_scr_y + g_view_y0);
    return on_map(*x, *y) != 0;
}

/* the player's unit on its way (a goto or a trade route) at x, y, or -1 */
static int16_t on_its_way_at(int16_t x, int16_t y)
{
    for (int16_t u = top_unit_in_square(x, y); u >= 0; u = next_unit(u))
        if (unit_nation(u) == (uint8_t)g_game.view_nation
            && (g_units[u].orders == ORDERS_GOTO || g_units[u].orders == ORDERS_TRADE_ROUTE))
            return u;
    return -1;
}

void path_preview_point(void)
{
    if (!enabled() || g_redraw_mode)
        return;
    uint64_t now = backend_now_us();
    bool fresh = now - s_route.live > LIVE_US; /* the loop was away: the world may have moved */
    s_route.live = now;
    int16_t u = g_game.selected_unit, x, y;
    bool unit_mode = g_game.view_mode == VIEWMODE_UNIT && u >= 0;
    if (unit_mode && g_map_drag && g_mouse_held && pointer_square(&x, &y)) {
        if (x == g_units[u].x && y == g_units[u].y)
            s_route.kind = 0;
        else
            want(ROUTE_DRAG, u, x, y, fresh);
        return;
    }
    int16_t w = -1;
    if (!g_mouse_held && pointer_square(&x, &y))
        w = on_its_way_at(x, y);
    if (w < 0 && g_game.view_mode == VIEWMODE_VIEW)
        w = on_its_way_at(g_cursor_x, g_cursor_y);
    if (w >= 0) {
        want(ROUTE_ON_ITS_WAY, w, g_units[w].dest_x, g_units[w].dest_y, fresh);
        return;
    }
    if (unit_mode && s_woken.unit == u && g_units[u].x == s_woken.x && g_units[u].y == s_woken.y
        && g_units[u].orders == ORDERS_NONE) {
        want(ROUTE_WOKEN, u, s_woken.dest_x, s_woken.dest_y, fresh);
        return;
    }
    s_woken.unit = -1;
    s_route.kind = 0;
}

/* the goto ends in something happening at the target (yellow): it meets another nation's unit or
 * settlement there, or its last step boards, lands or meets a rumour */
static bool target_action(void)
{
    return s_route.meets || (s_route.arrives && !s_route.steps.empty() && s_route.steps.back().action);
}

/* the tests' call: unit u's route to tx, ty as the preview works it out, (x, y, turn, roll, known,
 * action) a step into out (max steps); the count of steps; *arrives the target's mark as drawn: 1 the
 * goto gets there (a frame in the route's colour), 2 something happens there (yellow), 0 it stops
 * short (a red cross), 3 "?" (the fog keeps the answer) */
extern "C" int port_path_preview(int16_t u, int16_t tx, int16_t ty, int16_t *out, int max, int *arrives)
{
    work_out(u, tx, ty);
    s_route.kind = 0;
    int n = 0;
    for (const Step &st : s_route.steps) {
        if (n == max)
            break;
        out[6 * n] = st.x;
        out[6 * n + 1] = st.y;
        out[6 * n + 2] = st.turn;
        out[6 * n + 3] = st.roll;
        out[6 * n + 4] = st.known;
        out[6 * n + 5] = st.action;
        n++;
    }
    *arrives = s_route.shown == SHOW_FOG || s_route.shown == SHOW_DASH ? 3
        : target_action()                                              ? 2
        : s_route.arrives                                              ? 1
                                                                       : 0;
    return n;
}

void path_preview_woken(UnitNum un)
{
    int16_t u = un.v;
    if (!enabled() || g_units[u].orders != ORDERS_GOTO)
        return;
    s_woken.unit = u;
    s_woken.x = g_units[u].x;
    s_woken.y = g_units[u].y;
    s_woken.dest_x = g_units[u].dest_x;
    s_woken.dest_y = g_units[u].dest_y;
}

/* ---------------------------------------------------------------- the overlay */

/* the colours, their alpha the route's opacity over the map: green for a goto (bright while it is
 * chosen, paler once given), brown for a trade route's leg, a dark shadow beneath */
static const uint32_t GREEN = 0xc048e048u, PALE = 0xa0a0eca0u, BROWN = 0xd8ecb878u, SHADOW = 0x70000000u,
                      LABEL = 0xb0102010u, RED = 0xd0e83c3cu, YELLOW = 0xd8f0d838u, UNKNOWN = 0xffe8e8e8u,
                      DASH = 0xd0e8e8e8u;

/* 3 x 5 digits and "?", a row a nibble's three low bits */
static const uint8_t k_digit[11][5] = {
    {7, 5, 5, 5, 7}, {2, 6, 2, 2, 7}, {7, 1, 7, 4, 7}, {7, 1, 3, 1, 7}, {5, 5, 7, 1, 1}, {7, 4, 7, 1, 7},
    {7, 4, 7, 5, 7}, {7, 1, 1, 2, 2}, {7, 5, 7, 5, 7}, {7, 5, 7, 1, 7}, {7, 1, 3, 0, 2},
};

/* the route drawn into a layer first (a pixel's last colour wins, so where lines cross nothing is
 * blended twice), then blended over the frame once by its alpha */
struct Frame {
    uint32_t *px;
    int w, h;
    int cx0, cy0, cx1, cy1; /* the map's view: drawing stays inside it */
    std::vector<uint32_t> &layer;
    std::vector<uint32_t> &touched;
    uint32_t ink = 0, fog_ink = 0; /* ink's pixels on a square under the fog in fog_ink (SHOW_FOG) */
    int t = 16;
    void put(int x, int y, uint32_t c)
    {
        if (x < cx0 || y < cy0 || x >= cx1 || y >= cy1)
            return;
        if (fog_ink && c == ink
            && !known((int16_t)(x / t - g_map_scr_x + g_view_x0),
                      (int16_t)((y - 8) / t - g_map_scr_y + g_view_y0)))
            c = fog_ink;
        size_t i = (size_t)y * w + x;
        if (!layer[i])
            touched.push_back((uint32_t)i);
        layer[i] = c;
    }
    void box(int x, int y, int bw, int bh, uint32_t c)
    {
        for (int j = 0; j < bh; j++)
            for (int i = 0; i < bw; i++)
                put(x + i, y + j, c);
    }
    void line(int x0, int y0, int x1, int y1, uint32_t c)
    {
        int dx = x1 > x0 ? x1 - x0 : x0 - x1, dy = y1 > y0 ? y1 - y0 : y0 - y1;
        int sx = x0 < x1 ? 1 : -1, sy = y0 < y1 ? 1 : -1, err = dx - dy;
        for (;;) {
            put(x0, y0, c);
            if (x0 == x1 && y0 == y1)
                break;
            int e2 = 2 * err;
            if (e2 > -dy)
                err -= dy, x0 += sx;
            if (e2 < dx)
                err += dx, y0 += sy;
        }
    }
    /* the turn's number in the game's own font where it has one (glyph), else 3 x 5 digits */
    void number(int x, int y, int n, uint32_t ink)
    {
        char s[4];
        snprintf(s, sizeof s, "%d", n > 99 ? 99 : n);
        label(x, y, s, ink);
    }
    /* digits or "?" in a box centred on x, y */
    void label(int x, int y, const char *s, uint32_t ink)
    {
        int len = (int)strlen(s);
        const uint8_t *font = (const uint8_t *)(const void *)g_font__far_void;
        if (font && font[0] > 0 && font[0] <= 12) {
            int fw = 0;
            for (int k = 0; k < len; k++)
                fw += glyph(font, s[k], -1, 0, 0);
            int fh = font[0], bx = x - (fw + 2) / 2, by = y - (fh + 2) / 2;
            box(bx, by, fw + 2, fh + 2, LABEL);
            for (int k = 0, gx = bx + 1; k < len; k++)
                gx += glyph(font, s[k], gx, by + 1, ink | 0xff000000u);
            return;
        }
        int bw = len * 4 + 1;
        box(x - bw / 2, y - 3, bw, 7, LABEL);
        for (int k = 0; k < len; k++)
            for (int r = 0; r < 5; r++)
                for (int b = 0; b < 3; b++)
                    if (k_digit[s[k] == '?' ? 10 : s[k] - '0'][r] & (4 >> b))
                        put(x - bw / 2 + 1 + k * 4 + b, y - 2 + r, ink | 0xff000000u);
    }
    /* character c of the font at (x, y) in ink (x < 0: measured only): its width. draw_text's
     * format (gfx/text.cpp), read here so that nothing is drawn in the game's memory: font[0] the
     * height, a width byte a character at font + 2 + c - 1, a glyph's offset in the font's segment
     * at font + 0x82 + 2 (c - 1), each row (width + 3) / 4 bytes of 2-bit pixels, high bits first,
     * 0 clear (the sidebar's ink 1; 2 and 3 its shades, drawn as the shadow) */
    int glyph(const uint8_t *font, char c, int x, int y, uint32_t ink)
    {
        uint32_t fp = mem_far_of(font);
        uint32_t seg = (fp >> 16) << 4;
        uint16_t off = (uint16_t)fp, i = (uint16_t)((uint8_t)c - 1);
        int w = g_mem[seg + (uint16_t)(off + 2 + i)];
        if (x < 0 || !w)
            return w;
        uint16_t at = (uint16_t)(g_mem[seg + (uint16_t)(off + 0x82 + 2 * i)]
                                 | g_mem[seg + (uint16_t)(off + 0x83 + 2 * i)] << 8);
        int per_row = (w + 3) / 4;
        for (int r = 0; r < font[0]; r++)
            for (int b = 0; b < w; b++) {
                uint8_t v = g_mem[seg + (uint16_t)(at + r * per_row + b / 4)] >> (6 - 2 * (b % 4)) & 3;
                if (v)
                    put(x + b, y + r, v == 1 ? ink : SHADOW | 0xff000000u);
            }
        return w;
    }
    void blend(void)
    {
        for (uint32_t i : touched) {
            uint32_t c = layer[i], b = px[i], a = c >> 24;
            uint32_t r = ((c >> 16 & 0xff) * a + (b >> 16 & 0xff) * (255 - a)) / 255;
            uint32_t g = ((c >> 8 & 0xff) * a + (b >> 8 & 0xff) * (255 - a)) / 255;
            uint32_t bl = ((c & 0xff) * a + (b & 0xff) * (255 - a)) / 255;
            px[i] = 0xff000000u | r << 16 | g << 8 | bl;
            layer[i] = 0;
        }
        touched.clear();
    }
};

int path_overlay_draw(uint32_t *argb, int w, int h)
{
    if (!s_route.kind || backend_now_us() - s_route.live > LIVE_US || g_game.game_in_progress == 0)
        return 0;
    const Unit *un = &g_units[s_route.unit];
    if (un->x != s_route.from_x || un->y != s_route.from_y) /* the unit moved since: not this route */
        return 0;
    static std::vector<uint32_t> layer, touched;
    if (layer.size() != (size_t)w * h)
        layer.assign((size_t)w * h, 0);
    int t = 16 >> g_zoom;
    Frame f = {argb,  w,      h, 0, 8, g_view_pw < w ? g_view_pw : w, g_view_ph + 8 < h ? g_view_ph + 8 : h,
               layer, touched};
    auto cx = [&](int x) { return (x - g_view_x0 + g_map_scr_x) * t + t / 2; };
    auto cy = [&](int y) { return (y - g_view_y0 + g_map_scr_y) * t + 8 + t / 2; };
    uint32_t ink = s_route.kind == ROUTE_DRAG                                  ? GREEN
        : s_route.kind == ROUTE_ON_ITS_WAY && un->orders == ORDERS_TRADE_ROUTE ? BROWN
                                                                               : PALE;
    const std::vector<Step> &st = s_route.steps;
    int tx = cx(s_route.to_x) - t / 2, ty = cy(s_route.to_y) - t / 2;
    if (s_route.shown == SHOW_DASH) { /* no way known: a dashed straight line, and "?" */
        int x0 = cx(s_route.from_x), y0 = cy(s_route.from_y), x1 = tx + t / 2, y1 = ty + t / 2;
        int ax = x1 > x0 ? x1 - x0 : x0 - x1, ay = y1 > y0 ? y1 - y0 : y0 - y1, n = ax > ay ? ax : ay;
        for (int k = t / 2; n > 0 && k <= n - t / 2; k++)
            if (k % 7 < 4) { /* (neutral, as the "?": nothing about the way is known) */
                int x = x0 + (x1 - x0) * k / n, y = y0 + (y1 - y0) * k / n;
                f.put(x + 1, y + 1, SHADOW);
                f.put(x, y, DASH);
            }
        if (t >= 8)
            f.label(x1, y1, "?", UNKNOWN);
        f.blend();
        return 1;
    }
    size_t shown = st.size();
    bool fog = s_route.shown == SHOW_FOG;
    size_t numbered = 0; /* (SHOW_FOG: no turn numbers from the first square under the fog on) */
    while (numbered < st.size() && (!fog || st[numbered].known))
        numbered++;
    if (fog) {
        f.ink = ink;
        f.fog_ink = DASH;
        f.t = t;
    }
    /* the line, a pixel wide, its shadow a pixel below and right, from the unit's square's edge */
    for (int pass = 0; pass < 2; pass++) {
        int px = cx(s_route.from_x), py = cy(s_route.from_y);
        for (size_t i = 0; i < shown; i++) {
            int nx = cx(st[i].x), ny = cy(st[i].y);
            int sx = i ? px : (px + nx) / 2, sy = i ? py : (py + ny) / 2;
            if (pass)
                f.line(sx, sy, nx, ny, ink);
            else
                f.line(sx + 1, sy + 1, nx + 1, ny + 1, SHADOW);
            px = nx;
            py = ny;
        }
    }
    /* a dot on each square (hollow where the roll may let the unit a turn sooner), the turn's number
     * where a turn ends */
    int dot = t >= 16 ? 3 : 2;
    for (size_t i = 0; i < shown; i++) {
        int x = cx(st[i].x), y = cy(st[i].y);
        bool ends = i + 1 == st.size() || st[i + 1].turn != st[i].turn;
        if (ends && t >= 8 && i < numbered && !(fog && i + 1 == st.size()))
            f.number(x, y, st[i].turn, ink);
        else if (st[i].action)
            f.box(x - 1, y - 1, 3, 3, YELLOW);
        else if (st[i].roll && dot > 2) {
            f.box(x - 1, y - 1, 3, 3, ink);
            f.put(x, y, SHADOW);
        } else
            f.box(x - dot / 2, y - dot / 2, dot, dot, ink);
    }
    /* the target: a frame when the goto gets there, a yellow one where something happens there (it
     * meets another nation's unit or settlement, boards, lands, finds a rumour), a red cross where
     * it cannot get there; "?" where the fog keeps the answer */
    if (fog) {
        if (t >= 8)
            f.label(tx + t / 2, ty + t / 2, "?", UNKNOWN);
    } else if (s_route.arrives || s_route.meets) {
        uint32_t c = target_action() ? YELLOW : ink;
        for (int k = 0; k < t; k++) {
            f.put(tx + k, ty, c), f.put(tx + k, ty + t - 1, c);
            f.put(tx, ty + k, c), f.put(tx + t - 1, ty + k, c);
        }
    } else {
        for (int k = 2; k < t - 2; k++) {
            f.put(tx + k, ty + k, RED);
            f.put(tx + t - 1 - k, ty + k, RED);
        }
    }
    f.blend();
    return 1;
}
