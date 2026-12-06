/* side_tables.h -- OpenCol's own state beside the original's tables (docs/state-plan.md).
 *
 * The original's records have no byte to spare, and its memory none either: what OpenCol keeps per
 * unit, colony or settlement (an id, a feature's field) is a side table, native memory indexed as
 * the original's table is, one row per entry. The original adds at the end and deletes by
 * shifting the rest down; the hooks (tables.h: side_tables_created, side_tables_deleted, called
 * where the game does it) make every side table do the same, so a row stays with its entry.
 * A table of kind SIDE_GAME has a fixed number of rows of its own (the random streams).
 *
 * Each table is saved as an OpenCol part record (tables.cpp), which an .SVX keeps as a STAT
 * chunk: its name, version, flags, rows and its own state (an id counter). A table that changes
 * the game (SIDE_CHANGES_GAME) is a REQUIRED chunk; the others a reader may skip, and the
 * original's .SAV, which the gate compares, never holds them (the projection rule). A game loaded
 * without a table (an original's save, an older OpenCol's) gets its defaults (`fresh`).
 *
 *     static SideTable s_exp("UNITEXP", 1, 0, SIDE_UNITS, sizeof(int16_t));
 *     side_row<int16_t>(&s_exp, u) += 1;
 *
 * Include it before port.h (its <vector> must come before the C library's names). A table registers itself when it is made (a static); the registry is the program's, the rows
 * the game's. A pure draw (draw_check.h) keeps every table and gives it back. */
#ifndef PORT_SIDE_TABLES_H
#define PORT_SIDE_TABLES_H
#include <stdint.h>
#include <string.h>
#include <vector>
#include "tables.h" /* SideKind, the hooks */

/* SIDE_CHANGES_GAME: a REQUIRED chunk. SIDE_OWN_RECORD: saved by a record of its own, not as a STAT
 * chunk (the units' native fields, tables.h: their UEXT chunk is older than the side tables). */
enum { SIDE_CHANGES_GAME = 1, SIDE_OWN_RECORD = 2 };

/* a table's rows: its own bytes, or an array the caller keeps (a table the game reaches as one) */
struct SideRows {
    uint8_t *p = nullptr;
    size_t n = 0;
    std::vector<uint8_t> own;
    uint8_t *data() { return p; }
    const uint8_t *data() const { return p; }
    size_t size() const { return n; }
    uint8_t *begin() { return p; }
    uint8_t *end() { return p + n; }
    const uint8_t *begin() const { return p; }
    const uint8_t *end() const { return p + n; }
};

struct SideTable {
    SideTable(const char *name, uint16_t version, uint16_t flags, SideKind kind, uint16_t row_size,
              uint16_t state_size = 0, void (*made)(SideTable *, int16_t) = nullptr,
              void (*fresh)(SideTable *) = nullptr, uint16_t rows_max = 0, void *storage = nullptr);
    SideTable(const SideTable &) = delete;
    SideTable &operator=(const SideTable &) = delete;

    char name[9];      /* its name in a saved game, 8 characters at most */
    uint16_t version;  /* its rows' layout: a saved table of another version gets the defaults */
    uint16_t flags;    /* SIDE_CHANGES_GAME, SIDE_OWN_RECORD */
    uint8_t kind;      /* SideKind */
    uint16_t row_size; /* bytes a row */
    uint16_t rows_max; /* SIDE_GAME: its rows; else the most its kind has (the table's _MAX) */
    uint16_t state_size;
    /* a new row's bytes, after they are zeroed (an id: the counter's next) */
    void (*made)(SideTable *t, int16_t i);
    /* a new game, or a game loaded without the table, after its rows and state are zeroed: its
     * rows (length of them, its kind's count) and state */
    void (*fresh)(SideTable *t);
    SideRows rows; /* rows_max * row_size bytes: storage when given (zeroed here), else its own */
    std::vector<uint8_t> state;
    int16_t length; /* rows in use: its kind's count (SIDE_GAME: rows_max) */
    /* whether the game being played saves it; nullptr: always. A table a rule option fills says
     * so, and a game without the option saves no chunk of it (a Classic game writes no REQUIRED
     * STAT chunk) */
    bool (*kept)(void) = nullptr;
};

template <class Row> static inline Row &side_row(SideTable *t, int16_t i)
{
    return *(Row *)(t->rows.data() + (size_t)i * t->row_size);
}
template <class State> static inline State &side_state(SideTable *t)
{
    return *(State *)t->state.data();
}

/* every table's rows and state in one buffer, and back (a pure draw's give-back) */
void side_tables_keep(std::vector<uint8_t> &out);
void side_tables_give_back(const std::vector<uint8_t> &in);
/* the tables' rows and state hashed (the draw check) */
uint64_t side_tables_hash(void);
/* the table named name, or nullptr */
SideTable *side_table_find(const char *name);
/* every registered table, n of them */
SideTable **side_tables(int *n);

/* ---- in a saved game (tables.cpp's OpenCol part: one record a table) */
struct MSC_FILE;
uint32_t side_table_record_size(const SideTable *t);
bool side_table_write(MSC_FILE *fp, const SideTable *t);
void side_tables_loading(void);                   /* before a load's records */
bool side_table_read(MSC_FILE *fp, uint32_t len); /* a record: false when the file ends early */
void side_tables_loaded(void);                    /* after them: the tables not read get their defaults */
/* a table saved by a record of its own (SIDE_OWN_RECORD) was read from it: length rows */
void side_table_given(SideTable *t, int16_t length);
/* a saved table's record (its STAT chunk's bytes) is one this build has, at that version and
 * layout: an .SVX whose REQUIRED STAT chunk is not is refused (svx.cpp), as an unknown REQUIRED
 * chunk is */
extern "C" int side_table_known(const uint8_t *record, uint32_t len);

/* ---- the ids: a unit's, a colony's, a settlement's, kept for as long as it lives and never
 * given to another in the same game (a save keeps them). 0: no entry at that index. */
uint32_t entity_id(SideKind kind, int16_t i);
/* the entry with that id now, or -1 */
int16_t entity_index(SideKind kind, uint32_t id);
#endif
