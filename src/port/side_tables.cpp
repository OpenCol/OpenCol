/* side_tables.cpp -- the side tables' registry, their hooks, their records in a saved game, and
 * the first tables: the entities' ids (side_tables.h). */
#define MSC_IMPL
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <vector>
#include "port.h"
#include "side_tables.h"
#include "debug_env.h"
#include "crash.h"
#include "log.h"

static std::vector<SideTable *> &registry(void)
{
    static std::vector<SideTable *> tables; /* (made at its first use: the tables are statics too) */
    return tables;
}

static uint16_t kind_max(int kind)
{
    switch (kind) {
    case SIDE_UNITS:
        return UNITS_MAX;
    case SIDE_COLONIES:
        return COLONIES_MAX;
    case SIDE_SETTLEMENTS:
        return SETTLEMENTS_MAX;
    }
    return 0;
}

/* the original's table's count now */
static int16_t kind_count(int kind)
{
    switch (kind) {
    case SIDE_UNITS:
        return g_game.unit_count;
    case SIDE_COLONIES:
        return g_game.colony_count;
    case SIDE_SETTLEMENTS:
        return g_game.settlement_count;
    }
    return 0;
}

SideTable::SideTable(const char *n, uint16_t v, uint16_t f, SideKind k, uint16_t size, uint16_t state_bytes,
                     void (*made_fn)(SideTable *, int16_t), void (*fresh_fn)(SideTable *), uint16_t max,
                     void *storage)
    : version(v), flags(f), kind((uint8_t)k), row_size(size), rows_max(k == SIDE_GAME ? max : kind_max(k)),
      state_size(state_bytes), made(made_fn), fresh(fresh_fn), length(0)
{
    memset(name, 0, sizeof name);
    strncpy(name, n, 8);
    rows.n = (size_t)rows_max * row_size;
    if (!storage) {
        rows.own.assign(rows.n, 0);
        storage = rows.own.data();
    }
    rows.p = (uint8_t *)storage;
    memset(rows.p, 0, rows.n);
    state.assign(state_size, 0);
    if (kind == SIDE_GAME)
        length = (int16_t)rows_max;
    registry().push_back(this);
}

SideTable **side_tables(int *n)
{
    *n = (int)registry().size();
    return registry().data();
}

SideTable *side_table_find(const char *name)
{
    for (SideTable *t : registry())
        if (!strncmp(t->name, name, 8))
            return t;
    return nullptr;
}

/* zeroed, then its defaults: a new game, or a loaded game the table was not saved with */
static void table_fresh(SideTable *t)
{
    memset(t->rows.data(), 0, t->rows.size());
    memset(t->state.data(), 0, t->state.size());
    t->length = t->kind == SIDE_GAME ? (int16_t)t->rows_max : kind_count(t->kind);
    if (t->fresh)
        t->fresh(t);
}

/* ---------------------------------------------------------------- the hooks (tables.h) */

static void mismatch(SideTable *t, const char *what, int16_t i)
{
    static int told;
    if (told++ < 8)
        fprintf(stderr, "side table %s: %s at %d with %d rows (the original's count %d)\n", t->name, what, i,
                t->length, kind_count(t->kind));
}

extern "C" void side_tables_created(int16_t kind, int16_t i)
{
    for (SideTable *t : registry()) {
        if (t->kind != kind)
            continue;
        if (i < 0 || i >= t->rows_max) {
            mismatch(t, "a row made past its end", i);
            continue;
        }
        if (i != t->length)
            mismatch(t, "a row made not at its end", i);
        memset(t->rows.data() + (size_t)i * t->row_size, 0, t->row_size);
        t->length = (int16_t)(i + 1);
        if (t->made)
            t->made(t, i);
    }
}

extern "C" void side_tables_deleted(int16_t kind, int16_t i, int16_t count_before)
{
    for (SideTable *t : registry()) {
        if (t->kind != kind)
            continue;
        if (i < 0 || count_before > t->rows_max || i >= count_before) {
            mismatch(t, "a row deleted past its end", i);
            continue;
        }
        if (count_before != t->length)
            mismatch(t, "a row deleted from another length", i);
        uint8_t *at = t->rows.data() + (size_t)i * t->row_size;
        memmove(at, at + t->row_size, (size_t)(count_before - 1 - i) * t->row_size);
        memset(t->rows.data() + (size_t)(count_before - 1) * t->row_size, 0, t->row_size);
        t->length = (int16_t)(count_before - 1);
    }
}

extern "C" void side_tables_new_game(void)
{
    for (SideTable *t : registry())
        table_fresh(t);
}

extern "C" void side_tables_check(void)
{
    static const bool on = debug_env_on(ENV_OPENCOL_TABLE_CHECK);
    if (!on)
        return;
    for (SideTable *t : registry())
        if (t->kind != SIDE_GAME && t->length != kind_count(t->kind)) {
            port_fatal("side table %s: %d rows, the original's table %d", t->name, t->length,
                       kind_count(t->kind));
        }
}

/* ---------------------------------------------------------------- kept, given back, hashed */

void side_tables_keep(std::vector<uint8_t> &out)
{
    out.clear();
    for (SideTable *t : registry()) {
        out.insert(out.end(), t->rows.begin(), t->rows.end());
        out.insert(out.end(), t->state.begin(), t->state.end());
        out.insert(out.end(), (const uint8_t *)&t->length, (const uint8_t *)&t->length + sizeof t->length);
    }
}

void side_tables_give_back(const std::vector<uint8_t> &in)
{
    const uint8_t *p = in.data();
    for (SideTable *t : registry()) {
        memcpy(t->rows.data(), p, t->rows.size());
        p += t->rows.size();
        memcpy(t->state.data(), p, t->state.size());
        p += t->state.size();
        memcpy(&t->length, p, sizeof t->length);
        p += sizeof t->length;
    }
}

uint64_t side_tables_hash(void)
{
    uint64_t h = 1469598103934665603ULL;
    auto fnv = [&h](const uint8_t *b, size_t n) {
        for (size_t i = 0; i < n; i++)
            h = (h ^ b[i]) * 1099511628211ULL;
    };
    for (SideTable *t : registry()) {
        fnv(t->rows.data(), t->rows.size());
        fnv(t->state.data(), t->state.size());
        fnv((const uint8_t *)&t->length, sizeof t->length);
    }
    return h;
}

/* ---------------------------------------------------------------- in a saved game
 *
 * A table is one record of the OpenCol part (tables.cpp, RECORD_SIDE_TABLE), an .SVX's STAT chunk:
 *   name (8 bytes)  version  flags  kind  rows  row size  state size (u16 each)  state  rows */

static bool put(MSC_FILE *fp, const void *p, size_t n)
{
    const uint8_t *b = (const uint8_t *)p;
    while (n) { /* (msc_fwrite counts in 16 bits) */
        uint16_t k = n > 0x4000 ? 0x4000 : (uint16_t)n;
        if (msc_fwrite(b, 1, k, fp) != k)
            return false;
        b += k;
        n -= k;
    }
    return true;
}

static bool get(MSC_FILE *fp, void *p, size_t n)
{
    uint8_t *b = (uint8_t *)p;
    while (n) {
        uint16_t k = n > 0x4000 ? 0x4000 : (uint16_t)n;
        if (msc_fread(b, 1, k, fp) != k)
            return false;
        b += k;
        n -= k;
    }
    return true;
}

uint32_t side_table_record_size(const SideTable *t)
{
    return 8 + 6 * 2 + t->state_size + (uint32_t)(t->length < 0 ? 0 : t->length) * t->row_size;
}

bool side_table_write(MSC_FILE *fp, const SideTable *t)
{
    uint16_t length = (uint16_t)(t->length < 0 ? 0 : t->length);
    uint16_t head[6] = {t->version, t->flags, t->kind, length, t->row_size, t->state_size};
    return put(fp, t->name, 8) && put(fp, head, sizeof head) && put(fp, t->state.data(), t->state_size)
        && put(fp, t->rows.data(), (size_t)length * t->row_size);
}

static std::vector<SideTable *> s_unread; /* a load's tables its saved game has not given yet */

void side_tables_loading(void)
{
    s_unread = registry();
}

bool side_table_read(MSC_FILE *fp, uint32_t len)
{
    char name[8];
    uint16_t head[6];
    if (len < 8 + sizeof head || !get(fp, name, 8) || !get(fp, head, sizeof head))
        return false;
    uint32_t body = len - 8 - (uint32_t)sizeof head;
    std::vector<uint8_t> bytes(body);
    if (!get(fp, bytes.data(), body))
        return false;
    SideTable *t = side_table_find(name);
    uint16_t version = head[0], kind = head[2], rows = head[3], row_size = head[4], state_size = head[5];
    if (!t || t->version != version || t->kind != kind || t->row_size != row_size
        || t->state_size != state_size || rows > t->rows_max
        || body != (uint32_t)state_size + (uint32_t)rows * row_size) {
        /* a table this build does not know, or another version of it: its defaults (a game that
         * needs it was refused before: its chunk is REQUIRED) */
        if (t)
            log_msg(LOG_WARN, "side table %.8s: version %u not this build's %u: its defaults", name, version,
                    t->version);
        return true;
    }
    memset(t->rows.data(), 0, t->rows.size());
    memcpy(t->state.data(), bytes.data(), state_size);
    memcpy(t->rows.data(), bytes.data() + state_size, (size_t)rows * row_size);
    t->length = (int16_t)rows;
    for (size_t k = 0; k < s_unread.size(); k++)
        if (s_unread[k] == t)
            s_unread.erase(s_unread.begin() + (long)k);
    return true;
}

extern "C" int side_table_known(const uint8_t *record, uint32_t len)
{
    if (len < 8 + 12)
        return 0;
    char name[9] = {0};
    memcpy(name, record, 8);
    uint16_t head[6];
    memcpy(head, record + 8, sizeof head);
    const SideTable *t = side_table_find(name);
    return t && t->version == head[0] && t->kind == head[2] && t->row_size == head[4]
        && t->state_size == head[5] && head[3] <= t->rows_max;
}

void side_table_given(SideTable *t, int16_t length)
{
    t->length = length;
    for (size_t k = 0; k < s_unread.size(); k++)
        if (s_unread[k] == t)
            s_unread.erase(s_unread.begin() + (long)k);
}

void side_tables_loaded(void)
{
    for (SideTable *t : s_unread)
        table_fresh(t);
    s_unread.clear();
}

/* ---------------------------------------------------------------- the ids
 *
 * One table per kind: a row is the entry's id (from 1), the state the next id. A new game's
 * entries, and a loaded game's that was saved without ids, are numbered in their table's order. */

struct IdState {
    uint32_t next;
};

static void id_made(SideTable *t, int16_t i)
{
    side_row<uint32_t>(t, i) = side_state<IdState>(t).next++;
}

static void id_fresh(SideTable *t)
{
    for (int16_t i = 0; i < t->length; i++)
        side_row<uint32_t>(t, i) = (uint32_t)i + 1;
    side_state<IdState>(t).next = (uint32_t)t->length + 1;
}

static SideTable s_unit_ids("UNITID", 1, 0, SIDE_UNITS, sizeof(uint32_t), sizeof(IdState), id_made, id_fresh);
static SideTable s_colony_ids("COLONYID", 1, 0, SIDE_COLONIES, sizeof(uint32_t), sizeof(IdState), id_made,
                              id_fresh);
static SideTable s_settlement_ids("SETTLID", 1, 0, SIDE_SETTLEMENTS, sizeof(uint32_t), sizeof(IdState),
                                  id_made, id_fresh);

static SideTable *id_table(SideKind kind)
{
    return kind == SIDE_UNITS      ? &s_unit_ids
        : kind == SIDE_COLONIES    ? &s_colony_ids
        : kind == SIDE_SETTLEMENTS ? &s_settlement_ids
                                   : nullptr;
}

uint32_t entity_id(SideKind kind, int16_t i)
{
    SideTable *t = id_table(kind);
    return t && i >= 0 && i < t->length ? side_row<uint32_t>(t, i) : 0;
}

int16_t entity_index(SideKind kind, uint32_t id)
{
    SideTable *t = id_table(kind);
    for (int16_t i = 0; t && id && i < t->length; i++)
        if (side_row<uint32_t>(t, i) == id)
            return i;
    return -1;
}

extern "C" uint32_t port_entity_id(int16_t kind, int16_t i) /* (the tests') */
{
    return entity_id((SideKind)kind, i);
}

extern "C" int16_t port_entity_index(int16_t kind, uint32_t id)
{
    return entity_index((SideKind)kind, id);
}
