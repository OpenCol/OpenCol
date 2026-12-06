/* draw_check.h -- drawing that changes nothing (docs/render-plan.md).
 *
 * The original's drawing changes the game here and there (the sidebar sorts the stack under the
 * cursor, the colony screen computes the colony's yields, an icon clamps a village's anger): its
 * updates, each marked where the original made it. A pure draw -- PURE_DRAW("name") first: a
 * redraw the game did not ask for, the wide view's, a renderer's, the editor's -- runs the same
 * drawing, its updates too, so that it draws what the original would draw; then it gives back
 * the game's state as it found it (GiveBack: the data segment's globals but the display's own,
 * the map's planes, the port's own memory, the count of rand()'s calls). An update that asks the
 * player (a popup) cannot be given back: `if (draw_may_ask())` runs it only in the original's
 * drawing. The original's calls give nothing back, so the original's game is unchanged.
 *
 * OPENCOL_DRAW_CHECK: around a pure draw the game's state (the data segment less the display's
 * own globals and the machine's, and the map's planes) is copied and compared: "1" stops the run
 * at one that changed it (the lockstep and golden replays set it), "report" prints each draw
 * that did and what it changed, once, DRAW_SURVEY("name") draws too (a survey of the original's
 * drawing). Without it, one test of a flag read at load. */
#ifndef PORT_DRAW_CHECK_H
#define PORT_DRAW_CHECK_H

enum {
    DS_GLOBALS = 0xa8b0
}; /* the data segment's globals; the stack area and the C library's buffers above */
extern "C" int g_draw_check; /* 0 off, 1 stop, 2 report (the switch, read once) */
extern "C" int g_draw_pure;  /* inside a pure draw: it asks the player nothing */
static inline bool draw_may_ask(void)
{
    return g_draw_pure == 0;
}
void *draw_check_begin(void);
void draw_check_end(const char *name, void *snapshot);

struct DrawCheck {
    const char *name;
    void *snapshot;
    explicit DrawCheck(const char *n, bool survey = false)
        : name(n), snapshot(g_draw_check == 2 || (g_draw_check && !survey) ? draw_check_begin() : nullptr)
    {
    }
    ~DrawCheck()
    {
        if (snapshot)
            draw_check_end(name, snapshot);
    }
    DrawCheck(const DrawCheck &) = delete;
    DrawCheck &operator=(const DrawCheck &) = delete;
};
#define DRAW_SURVEY(name) DrawCheck draw_check_guard_(name, true)

/* The "current" records (the current colony, tribe, settlement, nation) are how the original's
 * code hands a record to the next function: the drawing sets them as it goes. A pure draw that
 * borrows them gives them back (docs/render-plan.md). */
struct BorrowedRecords {
    uint8_t bytes[64];
    int n = 0;
    template <class T> void keep(T &field)
    {
        memcpy(bytes + n, &field, sizeof field);
        n += (int)sizeof field;
    }
    template <class T> int give(T &field, int at)
    {
        memcpy(&field, bytes + at, sizeof field);
        return at + (int)sizeof field;
    }
#define BORROWED(f)                                                                                          \
    f(cur_colony_slot()), f(g_cur_colony_idx), f(g_cur_colony_is_players), f(g_abandon_flag),                \
        f(g_grid_marks_done), f(g_cur_tribe), f(g_cur_tribe_nation), f(g_cur_tribe_rec),                     \
        f(g_cur_settlement), f(cur_settlement_slot()), f(g_cur_nation), f(g_cur_nation_rec),                 \
        f(g_tile_first_unit), f(g_map_center_x), f(g_map_center_y), f(g_zoom)
    BorrowedRecords()
    {
#define KEEP(x) keep(x)
        BORROWED(KEEP);
#undef KEEP
    }
    ~BorrowedRecords()
    {
        int at = 0;
#define GIVE(x) (at = give(x, at))
        BORROWED(GIVE);
#undef GIVE
    }
#undef BORROWED
    BorrowedRecords(const BorrowedRecords &) = delete;
    BorrowedRecords &operator=(const BorrowedRecords &) = delete;
};

/* The game's state, kept at a pure draw's start and given back at its end: the data segment's
 * globals but the display's own (draw_check.cpp), the map's planes, the port's own memory
 * (port_native_keep, tables.h), OpenCol's side tables (side_tables.h), the count of rand()'s calls; the square index built again when
 * the units moved. */
void *game_state_keep(void);
void game_state_give_back(void *kept);

struct GiveBack {
    void *kept;
    GiveBack() : kept(game_state_keep()) {}
    ~GiveBack() { game_state_give_back(kept); }
    GiveBack(const GiveBack &) = delete;
    GiveBack &operator=(const GiveBack &) = delete;
};

/* a pure draw's scope: the state kept, the current records given back, nothing asked of the
 * player, the check around it */
struct PureDraw {
    DrawCheck check; /* constructed first, so it compares after the state is given back */
    GiveBack state;
    BorrowedRecords records;
    struct Off {
        Off() { g_draw_pure++; }
        ~Off() { g_draw_pure--; }
    } off;
    explicit PureDraw(const char *name) : check(name) {}
};
#define PURE_DRAW(name) PureDraw pure_draw_scope_(name)
#endif
