/* action_cursor.cpp -- OpenCol's action cursors (action_cursor.h, docs/proposals/cursors.md).
 *
 * The original shows "TO" (CURSOR.SS sprite 2) while a move is dragged on the map: released over
 * a square next to the selected unit, the unit moves there (map_mouse, human_input.cpp). Over
 * such a square this pointer is replaced, when it is drawn, by one that names the move's
 * result. The result is worked out here from the map's planes and the unit records: the game's
 * own checks (move_is_legal, move_unit) cannot be asked, since they restack units, set orders
 * and draw random numbers, and find_colony and top_unit_in_square open a popup when the map's
 * flags and the records disagree.
 *
 * OPENCOL_CURSOR_SELFTEST proves the copy on every move any nation makes: the classifier must
 * leave the memory as it was; move_is_legal is asked on the side (the memory put back after it)
 * whether the human could make the move; and what the move then did (tribe_village with a
 * scout, foreign_scout, move_unit_go's battle; move_is_legal's "make landfall?") must be what was
 * predicted. Its memory checks cover the 1 MB, the moved tables' rows (projection.h: the units
 * among them since docs/memory-plan.md's step 5) and the rest of the port's own game state
 * (port_native_keep, tables.h). */
#define MSC_IMPL /* the native C library, not the game's */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <string> /* (dos_files.h: before port.h's macros) */
#include <vector>
#include "port.h"
#include "map/map.h"
#include "units/units.h"
#include "politics/politics.h"
#include "natives/natives.h"
#include "debug_env.h"
#include "dos_files.h"
#include "log.h"
#include "png_read.h"
#include "projection.h"

/* ---------------------------------------------------------------- the setting */

bool action_cursors_on(void)
{
    static int env = -1;
    if (env < 0)
        env = debug_env_on(ENV_OPENCOL_ACTION_CURSORS);
    return env || (settings_offered() && settings_action_cursors());
}

/* ---------------------------------------------------------------- the pictures */

/* the built-in files (CMakeLists.txt: src/port/text/ and src/port/cursors/) */
struct EmbeddedFile {
    const char *name;
    const unsigned char *data;
    unsigned size;
};
extern "C" const EmbeddedFile opencol_files[];
extern "C" const int opencol_files_count;

/* each cursor's picture: a PNG, 16 x 16, the hotspot at (0, 0) as "TO"'s */
static const char *const k_files[ACTION_CURSOR_COUNT] = {nullptr, "cursor_talk.png", "cursor_atk.png",
                                                         "cursor_landfall.png"};

/* the map screen's colours 0-15, which the pointer is drawn in: a picture's colour becomes the
 * nearest (black, grey and white, the original pointer's, are 0, 7 and 15 exactly) */
static const uint8_t k_base[16][3] = {
    {0, 0, 0},    {0, 0, 170},     {0, 170, 0},    {0, 170, 170},   {170, 0, 0},   {170, 72, 0},
    {170, 85, 0}, {170, 170, 170}, {85, 85, 85},   {85, 85, 255},   {85, 255, 85}, {85, 255, 255},
    {255, 0, 0},  {255, 113, 0},   {255, 255, 85}, {255, 255, 255},
};

static uint8_t nearest(const uint8_t *rgb)
{
    int best = 0;
    long bestd = -1;
    for (int i = 0; i < 16; i++) {
        long dr = rgb[0] - k_base[i][0], dg = rgb[1] - k_base[i][1], db = rgb[2] - k_base[i][2];
        long d = dr * dr + dg * dg + db * db;
        if (bestd < 0 || d < bestd)
            best = i, bestd = d;
    }
    return (uint8_t)best;
}

/* a cursor's 16 x 16 indices (FFh transparent): the file beside the game's if there is one,
 * else the built-in; NULL when neither reads (the original's "TO" is shown then) */
static const uint8_t *shape_of(int a)
{
    static uint8_t shapes[ACTION_CURSOR_COUNT][256];
    static bool tried[ACTION_CURSOR_COUNT], ok[ACTION_CURSOR_COUNT];
    if (a <= ACTION_CURSOR_NONE || a >= ACTION_CURSOR_COUNT)
        return nullptr;
    if (!tried[a]) {
        tried[a] = true;
        std::vector<uint8_t> bytes;
        const char *from = "beside the game";
        if (!dos_read_whole(k_files[a], bytes)) {
            from = "built in";
            for (int i = 0; i < opencol_files_count; i++)
                if (!strcmp(opencol_files[i].name, k_files[a]))
                    bytes.assign(opencol_files[i].data, opencol_files[i].data + opencol_files[i].size);
        }
        int w = 0, h = 0;
        std::vector<uint8_t> rgba;
        const char *why = "not found";
        if (!bytes.empty() && png_read_rgba(bytes.data(), bytes.size(), &w, &h, rgba, &why)
            && (w != 16 || h != 16))
            why = "not 16 x 16";
        else if (!bytes.empty() && !rgba.empty())
            why = nullptr;
        if (why)
            log_msg(LOG_WARN, "%s (%s): %s; the original's pointer is shown in its place", k_files[a], from,
                    why);
        else {
            for (int i = 0; i < 256; i++)
                shapes[a][i] = rgba[4 * i + 3] < 128 ? 0xff : nearest(&rgba[4 * i]);
            ok[a] = true;
        }
    }
    return ok[a] ? shapes[a] : nullptr;
}

/* ---------------------------------------------------------------- the classifier */

static bool is_water(uint8_t sq)
{
    uint8_t t = (uint8_t)(sq & MAP0_TERRAIN_MASK);
    return t == TERRAIN_OCEAN || t == TERRAIN_SEA_LANE;
}

/* whether ship s carries a unit that can still move: the passenger move_is_legal looks for before
 * it asks "make landfall?". Who is aboard is stack_ship's choice (units.cpp), made here without
 * moving anyone: the units on the ship's square in their stack's order, each sentried one (or any
 * idle one at sea) while the holds have room for its size. (stack_ship sorts the stack by class
 * first, which can change who fits when the holds run short; a ship on a trade route takes no one
 * as a rule. With passengers-stay-aboard, not another ship's passengers.) */
static bool landfall_passenger(int16_t s)
{
    if (g_units[s].orders == ORDERS_TRADE_ROUTE)
        return false;
    int room = unit_type_of(s).holds - g_units[s].cargo_count;
    for (int16_t u = top_unit(s); u >= 0; u = next_unit(u)) {
        if (u == s)
            continue;
        if (rule(RULE_PASSENGERS_STAY_ABOARD) /* another ship's passenger (passengers.cpp) */
            && !passenger_of_pass(u, s, g_units[u].x, g_units[u].y, 0)
            && !passenger_of_pass(u, s, g_units[u].x, g_units[u].y, 1))
            continue;
        bool take = g_units[u].orders == ORDERS_SENTRY;
        if (!take && terrain_is_ocean(g_units[u].x, g_units[u].y))
            take = true;
        int size = unit_type_of(u).size;
        if (!take || size > room)
            continue;
        room -= size;
        if (size < 99 && move_rate(u) > g_units[u].moves_used)
            return true;
    }
    return false;
}

int action_cursor_classify(UnitNum un, int16_t x, int16_t y)
{
    int16_t u = un.v;
    if (u < 0 || u >= g_game.unit_count)
        return ACTION_CURSOR_NONE;
    int16_t nation = unit_nation(u);
    if (nation >= NATION_EUROPEAN_COUNT)
        return ACTION_CURSOR_NONE;
    int16_t type = g_units[u].type, fx = g_units[u].x, fy = g_units[u].y;
    bool ship = unit_is_ship(u);
    /* move_is_legal (move_rules.cpp): the refusals, each a message or a question first */
    if (y < 1 || (int16_t)(g_map_size.h - 1) <= y || (int16_t)(g_map_size.w - 1) <= x || x < 1)
        return ACTION_CURSOR_NONE;
    bool water = is_water(map_get(x, y)), from_water = is_water(map_get(fx, fy));
    int16_t occ = is_anything(x, y);
    if (!ship) {
        if (water) /* boarding a ship of its own, or refused: no cursor names it */
            return ACTION_CURSOR_NONE;
        if (from_water && occ >= 0 && nation != occ) /* "LANDFIRST" */
            return ACTION_CURSOR_NONE;
    } else {
        if (!water) { /* ashore only into a city (a dock or a trade); elsewhere landfall, or refused */
            if (is_city(x, y) >= 0 || (occ >= 0 && nation != occ))
                return ACTION_CURSOR_NONE;
            if ((from_water || is_colony(fx, fy) >= 0) && landfall_passenger(u))
                return ACTION_CURSOR_LANDFALL;
            return ACTION_CURSOR_NONE;
        }
        if (continent_at(x, y) != 1) /* a lake */
            return ACTION_CURSOR_NONE;
        int16_t holder = is_unit(x, y);
        if (holder >= 0 && nation != holder && (type < UNIT_PRIVATEER || type > UNIT_MAN_O_WAR))
            return ACTION_CURSOR_NONE; /* "SHIPCOMBAT" */
        if ((map_get(x, y) & MAP0_TERRAIN_MASK) == TERRAIN_SEA_LANE
            && (map_get(fx, fy) & MAP0_TERRAIN_MASK) == TERRAIN_SEA_LANE && fx < x
            && g_units[u].orders != ORDERS_GOTO && g_units[u].orders != ORDERS_TRADE_ROUTE)
            return ACTION_CURSOR_NONE; /* east on the high seas: "SAILHOME" asked */
    }
    /* move_unit_go (move.cpp), in its order: a village first (a scout's talk; any other unit's
     * menu), then another nation's city or unit */
    if (is_village(x, y) >= 0)
        return type == UNIT_SCOUTS ? ACTION_CURSOR_TALK : ACTION_CURSOR_NONE;
    int16_t tn = is_city(x, y);
    if (is_unit(x, y) >= 0)
        tn = is_unit(x, y); /* the square's units are its owner's: top_unit_in_square's nation */
    if (tn < 0 || tn == nation)
        return ACTION_CURSOR_NONE;
    if (tn < NATION_EUROPEAN_COUNT && is_colony(x, y) >= 0) { /* foreign_city (foreign_scout.cpp) */
        if (type == UNIT_SCOUTS)
            return ACTION_CURSOR_TALK;
        if (unit_type_of(u).holds != 0) /* foreign_cargo: a trade */
            return ACTION_CURSOR_NONE;
        if ((g_game.game_flags & GAMEFLAG_INDEPENDENCE) && nation_is_human(nation) && !nation_is_human(tn)
            && tn != (uint8_t)g_game.mother_country_idx)
            return ACTION_CURSOR_NONE; /* "NOWARSDURINGREV" */
    }
    /* the battle's own refusals */
    if (move_rate(u) - g_units[u].moves_used < 3 && !nation_is_human(nation))
        return ACTION_CURSOR_NONE;
    if (unit_type_of(u).attack == 0) /* "CANNOTATTACK" */
        return ACTION_CURSOR_NONE;
    if ((g_game.game_flags & GAMEFLAG_INDEPENDENCE) && g_game.mother_country_idx == nation
        && tn < NATION_EUROPEAN_COUNT && !nation_is_human(tn))
        return ACTION_CURSOR_NONE;
    /* a battle the game opens with a question is talk first: attack the natives ("WHACKINDIANS",
     * unless the tribe is furious or was attacked before), or break a treaty of peace
     * ("HAVETREATY", unless a privateer attacks or defends); the human is asked, the computer not */
    if (nation_is_human(nation)) {
        if (tn >= NATION_EUROPEAN_COUNT) {
            if (pissed(tn - NATION_EUROPEAN_COUNT, nation) < 75 && (get_treaty(nation, tn) & 4) == 0)
                return ACTION_CURSOR_TALK;
        } else {
            int16_t def = is_unit(x, y) >= 0 ? top_unit(unit_first_at(x, y)) : -1;
            if ((def < 0 || g_units[def].type != UNIT_PRIVATEER) && type != UNIT_PRIVATEER
                && (get_treaty(nation, tn) & TREATY_PEACE) != 0)
                return ACTION_CURSOR_TALK;
        }
    }
    return ACTION_CURSOR_ATTACK;
}

/* ---------------------------------------------------------------- the pointer */

static int16_t s_game_sprite = -1;

void action_cursor_game_sprite(int16_t n)
{
    s_game_sprite = n;
}

const uint8_t *action_cursor_shape(int16_t px, int16_t py)
{
    if (s_game_sprite != 2 || !action_cursors_on() || g_game.view_mode != 0)
        return nullptr;
    /* map_mouse's square under the pointer, inside mouse_area's map */
    if (px < 0 || py < 8 || px >= g_view_pw || py >= (int16_t)(g_view_ph + 8))
        return nullptr;
    int16_t side = (int16_t)(16 >> g_zoom);
    int16_t x = (int16_t)(px / side - g_map_scr_x + g_view_x0);
    int16_t y = (int16_t)((py - 8) / side - g_map_scr_y + g_view_y0);
    int16_t u = g_game.selected_unit;
    if (u < 0 || u >= g_game.unit_count || unit_nation(u) != (uint8_t)g_game.view_nation)
        return nullptr;
    int16_t dx = (int16_t)(x - g_units[u].x), dy = (int16_t)(y - g_units[u].y);
    if (dx < -1 || dx > 1 || dy < -1 || dy > 1 || (dx == 0 && dy == 0) || !on_map(x, y))
        return nullptr;
    /* only what the player can see: a square the nation has explored */
    if (!(site_get(x, y) & MAP3_NATION_BIT(unit_nation(u))) && !g_game.reveal_all)
        return nullptr;
    return shape_of(action_cursor_classify(unit_num(u), x, y));
}

/* ---------------------------------------------------------------- OPENCOL_CURSOR_SELFTEST */

namespace {
enum { SEEN_VILLAGE_MENU = ACTION_CURSOR_COUNT }; /* a village's menu, not a scout's: no cursor */
struct Move {
    int16_t u, x, y, nation, type, fx, fy;
    int predicted, seen;
    bool legal, landfall; /* move_is_legal: refused with "make landfall?" (MOVE_REASON_LANDFALL*) */
};
std::vector<Move> s_moves; /* move_unit can be entered again from inside a move */
int s_selftest = -1;
long s_count, s_mismatch, s_illegal, s_pred[ACTION_CURSOR_COUNT], s_seen[ACTION_CURSOR_COUNT + 1];
const char *const k_names[ACTION_CURSOR_COUNT + 1] = {"none", "talk", "attack", "landfall",
                                                      "a village's menu"};

void summary(void)
{
    fflush(stdout);
    fprintf(stderr,
            "action cursor selftest: %ld moves classified (%ld the human could not make); predicted talk "
            "%ld, attack %ld, landfall %ld; seen talk %ld, attack %ld, landfall %ld; mismatches %ld\n",
            s_count, s_illegal, s_pred[ACTION_CURSOR_TALK], s_pred[ACTION_CURSOR_ATTACK],
            s_pred[ACTION_CURSOR_LANDFALL], s_seen[ACTION_CURSOR_TALK], s_seen[ACTION_CURSOR_ATTACK],
            s_seen[ACTION_CURSOR_LANDFALL], s_mismatch);
    fflush(stderr);
    if (s_mismatch)
        _Exit(3); /* the run fails: tools/gate.py's "cursors" lines read the exit code */
}

bool selftest(void)
{
    if (s_selftest < 0) {
        s_selftest = debug_env_on(ENV_OPENCOL_CURSOR_SELFTEST);
        if (s_selftest)
            atexit(summary);
    }
    return s_selftest != 0;
}

/* the moved tables' rows and the port's own game state, kept (the 1 MB is kept apart) */
void keep_native(std::vector<uint8_t> &rows, std::vector<uint8_t> &native)
{
    rows.resize(projection_keep_size());
    projection_keep(rows.data());
    native.resize(port_native_size());
    port_native_keep(native.data());
}

size_t first_difference(const std::vector<uint8_t> &a)
{
    size_t i = 0;
    while (i < MEM_SIZE && a[i] == g_mem[i])
        i++;
    return i;
}
} // namespace

void action_cursor_move_begin(UnitNum un, int16_t x, int16_t y)
{
    int16_t u = un.v;
    if (!selftest())
        return;
    static std::vector<uint8_t> before(MEM_SIZE), rows, native, rows_after, native_after;
    memcpy(before.data(), g_mem, MEM_SIZE);
    keep_native(rows, native);
    int a = action_cursor_classify(un, x, y);
    if (memcmp(before.data(), g_mem, MEM_SIZE) != 0) {
        fprintf(stderr, "action cursor selftest: the classifier wrote memory at %05zx (unit %d to %d,%d)\n",
                first_difference(before), u, x, y);
        abort();
    }
    keep_native(rows_after, native_after);
    if (rows_after != rows || native_after != native) {
        fprintf(stderr,
                "action cursor selftest: the classifier wrote a native table's rows (unit %d to %d,%d)\n", u,
                x, y);
        abort();
    }
    /* whether the human could make it: move_is_legal itself, its writes (the stack picked up and put
     * down, g_move_reason) put back, so that the game goes on as if it had not been asked */
    bool legal = move_is_legal(u, x, y) != 0;
    bool landfall =
        !legal && (g_move_reason == MOVE_REASON_LANDFALL || g_move_reason == MOVE_REASON_LANDFALL_RIVER);
    memcpy(g_mem, before.data(), MEM_SIZE);
    projection_give_back(rows.data()); /* (the units' square index told, when they moved) */
    if (port_native_give_back(native.data()))
        units_moved();
    s_moves.push_back({u, x, y, unit_nation(u), g_units[u].type, g_units[u].x, g_units[u].y, a,
                       ACTION_CURSOR_NONE, legal, landfall});
}

void action_cursor_seen(int what)
{
    if (selftest() && !s_moves.empty() && s_moves.back().seen == ACTION_CURSOR_NONE)
        s_moves.back().seen = what;
}

void action_cursor_seen_question(void)
{
    if (selftest() && !s_moves.empty() && s_moves.back().seen == ACTION_CURSOR_ATTACK)
        s_moves.back().seen = ACTION_CURSOR_TALK;
}

void action_cursor_seen_village(UnitNum u)
{
    if (selftest())
        action_cursor_seen(g_units[u.v].type == UNIT_SCOUTS ? ACTION_CURSOR_TALK : (int)SEEN_VILLAGE_MENU);
}

void action_cursor_move_end(void)
{
    if (!selftest() || s_moves.empty())
        return;
    Move m = s_moves.back();
    s_moves.pop_back();
    s_count++;
    s_pred[m.predicted]++;
    if (m.landfall) /* the human is asked "make landfall?": the ship does not move there */
        m.seen = ACTION_CURSOR_LANDFALL;
    s_seen[m.seen]++;
    /* the human sees a cursor only for a move the game lets them make, or asks about; the
     * computer's moves skip move_is_legal, and what they do is compared only where the human
     * could have made them */
    int expected = m.nation >= NATION_EUROPEAN_COUNT ? ACTION_CURSOR_NONE
        : m.landfall                                 ? ACTION_CURSOR_LANDFALL
        : !m.legal || m.seen == SEEN_VILLAGE_MENU    ? ACTION_CURSOR_NONE
                                                     : m.seen;
    if (!m.legal)
        s_illegal++;
    if (m.predicted == expected)
        return;
    s_mismatch++;
    fprintf(stderr,
            "action cursor selftest: MISMATCH unit %d (nation %d, type %d) %d,%d -> %d,%d: predicted %s, the "
            "move did %s%s\n",
            m.u, m.nation, m.type, m.fx, m.fy, m.x, m.y, k_names[m.predicted], k_names[m.seen],
            m.legal ? "" : " (the human could not have made it)");
}
