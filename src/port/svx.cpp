/* svx.cpp -- the .SVX saved game around the game's own save and load (svx.h). */
#include "svx.h"
#include "dos.h"
#include "dos_files.h"
#include "platform.h"
#include "crash.h"
#include "log.h"
#include "save_browser.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <string>
#include <vector>

/* The stream's records, in the order save_game writes them (start/game.cpp, write_save), each the
 * chunk it becomes. A table chunk's data starts with its count and row size (u16 each). */
enum Kind {
    RAW,    /* the record's bytes, of a fixed size */
    TABLE,  /* count rows of a fixed size; the count from the game record, or fixed */
    PLANES, /* plane count (u16), a plane's size (u32), the planes */
    BLOCKS, /* a grid's size (u32), the sea's grid and the land's */
};
enum Count { FIXED, COLONIES, UNITS, SETTLEMENTS, ROUTES };
struct Record {
    char id[5];
    Kind kind;
    uint16_t size;  /* RAW: its bytes; TABLE: a row's */
    uint16_t fixed; /* TABLE with FIXED: the rows */
    Count count;
};
static const Record RECORDS[] = {
    {"GAME", RAW, 142, 0, FIXED},        {"NTXT", TABLE, 52, 4, FIXED}, {"VIEW", TABLE, 6, 4, FIXED},
    {"COLO", TABLE, 202, 0, COLONIES},   {"UNIT", TABLE, 28, 0, UNITS}, {"NATN", TABLE, 316, 4, FIXED},
    {"SETL", TABLE, 18, 0, SETTLEMENTS}, {"TRIB", TABLE, 78, 8, FIXED}, {"LEAD", TABLE, 3, 4, FIXED},
    {"AIST", RAW, 705, 0, FIXED},        {"CURS", RAW, 10, 0, FIXED},   {"PLAN", PLANES, 0, 0, FIXED},
    {"GRID", BLOCKS, 0, 0, FIXED},       {"REGN", RAW, 64, 0, FIXED},   {"SEED", RAW, 10, 0, FIXED},
    {"ROUT", TABLE, 74, 0, ROUTES},
};
enum { NRECORDS = sizeof RECORDS / sizeof RECORDS[0] };

static const char MAGIC[10] = {'C', 'O', 'L', 'O', 'N', 'I', 'Z', 'E', 0, 0x1a};
static const char PART[8] = {'O', 'P', 'E', 'N', 'C', 'O', 'L', 0}; /* tables.cpp's OpenCol part */
enum { VERSION = 0x0049, VERSION_BIG = 0x0100, HEADER = 16, ROUTES_CLASSIC = 12 };
/* the OpenCol part's records (tables.cpp) and the chunks they become */
static const struct {
    uint16_t type;
    char id[5];
} PART_RECORDS[] = {{1, "UEXT"}, {2, "WIDE"}, {3, "RSRC"}, {4, "RUMR"},
                    {5, "STAT"}, {6, "RULE"}, {7, "VNOT"}};
enum {
    PART_SIDE_TABLE = 5,
    PART_RULES = 6,
    PART_VILLAGE_NOTES = 7,
    SIDE_CHANGES_GAME = 1
}; /* tables.cpp, side_tables.h */
extern "C" int side_table_known(const uint8_t *record, uint32_t len); /* side_tables.cpp */
/* rules.cpp (rules.h) */
extern "C" int rules_record_known(const uint8_t *record, uint32_t len);
extern "C" int rules_record_required(const uint8_t *record, uint32_t len);
extern "C" void rules_record_text(const uint8_t *record, uint32_t len, int needs, char *out, int size);

static uint16_t u16(const uint8_t *p)
{
    return (uint16_t)(p[0] | p[1] << 8);
}

static uint32_t u32(const uint8_t *p)
{
    return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24;
}

/* a map past the original's 15 x 18 blocks (dgroup.h, blocks_big) */
static bool big(int16_t w, int16_t h)
{
    return w > 15 * 4 || h > 18 * 4;
}

/* the blocks' grid size the stream holds for a w x h map (BlockGrid::size) */
static uint32_t grid_size(int16_t w, int16_t h)
{
    return big(w, h) ? (uint32_t)((w + 3) / 4) * (uint32_t)((h + 3) / 4) : 270u;
}

/* a table's rows, from the game record (GameState: settlement_count at 26, unit_count at 28,
 * colony_count at 30, trade_route_count at 32), or -1 when the count cannot be one */
static int32_t rows_of(const Record &r, const uint8_t *game)
{
    switch (r.count) {
    case FIXED:
        return r.fixed;
    case SETTLEMENTS:
        return (int16_t)u16(game + 26);
    case UNITS:
        return (int16_t)u16(game + 28);
    case COLONIES:
        return (int16_t)u16(game + 30);
    case ROUTES: { /* the original's 12 whatever their number, then the ones past them */
        int16_t n = (int16_t)u16(game + 32);
        return n < 0 ? -1 : n > ROUTES_CLASSIC ? n : (int32_t)ROUTES_CLASSIC;
    }
    }
    return -1;
}

/* svx_from_stream, with a THMB chunk's data before INFO (save_browser.h) when thumb_len > 0 */
static int from_stream(const uint8_t *s, uint32_t len, OcfWriter *w, const char *writer, const uint8_t *thumb,
                       uint32_t thumb_len)
{
    if (len < HEADER || memcmp(s, MAGIC, sizeof MAGIC) != 0)
        return SVX_E_STREAM;
    uint16_t ver = u16(s + 10);
    int16_t mw = (int16_t)u16(s + 12), mh = (int16_t)u16(s + 14);
    if (mw <= 0 || mh <= 0 || ver != (big(mw, mh) ? VERSION_BIG : VERSION))
        return SVX_E_STREAM;
    uint32_t plane = (uint32_t)mw * (uint32_t)mh, grid = grid_size(mw, mh);
    ocf_begin(w, "OCSV");
    ocf_open(w, "HEAD", 1, OCF_REQUIRED);
    ocf_put_u16(w, VERSION);
    ocf_put(w, s + 12, 4);
    ocf_close(w);
    uint32_t pos = HEADER;
    const uint8_t *game = s + pos;
    for (const Record &r : RECORDS) {
        uint32_t need, rows = 0;
        if (r.kind == RAW)
            need = r.size;
        else if (r.kind == PLANES)
            need = 4 * plane;
        else if (r.kind == BLOCKS)
            need = 2 * grid;
        else { /* GAME, the first record, is there by now */
            int32_t n = rows_of(r, game);
            if (n < 0)
                return SVX_E_STREAM;
            rows = (uint32_t)n;
            need = rows * r.size;
        }
        if (need > len - pos)
            return SVX_E_STREAM;
        ocf_open(w, r.id, 1, OCF_REQUIRED);
        if (r.kind == TABLE) {
            ocf_put_u16(w, (uint16_t)rows);
            ocf_put_u16(w, r.size);
        } else if (r.kind == PLANES) {
            ocf_put_u16(w, 4);
            ocf_put_u32(w, plane);
        } else if (r.kind == BLOCKS)
            ocf_put_u32(w, grid);
        ocf_put(w, s + pos, need);
        ocf_close(w);
        pos += need;
    }
    bool limits = false, layers = false; /* what the OpenCol part holds, for INFO's features */
    std::string rules, rules_needed;     /* the game's rule options, and those a reader needs */
    if (pos < len) {                     /* the OpenCol part: its records become chunks */
        if (len - pos < 12 || memcmp(s + pos, PART, 8) != 0 || u16(s + pos + 8) != 1)
            return SVX_E_STREAM;
        uint16_t n = u16(s + pos + 10);
        pos += 12;
        for (uint16_t i = 0; i < n; i++) {
            if (len - pos < 6)
                return SVX_E_STREAM;
            uint16_t type = u16(s + pos);
            uint32_t rlen = u32(s + pos + 2);
            pos += 6;
            if (rlen > len - pos)
                return SVX_E_STREAM;
            const char *id = nullptr;
            for (const auto &p : PART_RECORDS)
                if (p.type == type)
                    id = p.id;
            if (!id)
                return SVX_E_STREAM;
            uint16_t flags = OCF_REQUIRED;
            if (type == PART_SIDE_TABLE) { /* a side table: REQUIRED when it changes the game */
                if (rlen < 12)
                    return SVX_E_STREAM;
                flags = (u16(s + pos + 10) & SIDE_CHANGES_GAME) ? OCF_REQUIRED : 0;
            } else if (type == PART_RULES) { /* REQUIRED when an option changes the simulation */
                if (rules_record_known(s + pos, rlen) < 0)
                    return SVX_E_STREAM;
                flags = rules_record_required(s + pos, rlen) ? OCF_REQUIRED : 0;
                char text[1024];
                rules_record_text(s + pos, rlen, 0, text, sizeof text);
                rules = text;
                rules_record_text(s + pos, rlen, 1, text, sizeof text);
                rules_needed = text;
            } else if (type == PART_VILLAGE_NOTES) /* notes only: a game without them plays the same */
                flags = 0;
            else
                (type <= 2 ? limits : layers) = true;
            ocf_chunk(w, id, 1, flags, s + pos, rlen);
            pos += rlen;
        }
        if (pos != len)
            return SVX_E_STREAM;
    }
    if (thumb_len) /* the map's picture: no reader needs it, and it goes stale */
        ocf_chunk(w, "THMB", 1, 0, thumb, thumb_len);
    if (writer) { /* what wrote it, and what a reader must know: last, as it is known by now */
        std::string info = std::string("writer=") + writer + "\nfeatures=", sep;
        const struct {
            bool on;
            const char *name;
        } features[] = {{limits, "limits"}, {big(mw, mh), "map:big"}, {layers, "map:layers"}};
        for (const auto &f : features)
            if (f.on) {
                info += sep + f.name;
                sep = ",";
            }
        if (!rules_needed.empty())
            info += sep + rules_needed;
        info += "\n";
        if (!rules.empty()) /* the game's rule options, NAME:VALUE,... (rules_text) */
            info += "rules=" + rules + "\n";
        ocf_chunk(w, "INFO", 1, OCF_KEEP, info.data(), (uint32_t)info.size());
    }
    return ocf_end(w);
}

extern "C" int svx_from_stream(const uint8_t *s, uint32_t len, OcfWriter *w, const char *writer)
{
    return from_stream(s, len, w, writer, nullptr, 0);
}

/* a growing stream */
static void add(std::vector<uint8_t> &out, const void *p, uint32_t n)
{
    out.insert(out.end(), (const uint8_t *)p, (const uint8_t *)p + n);
}

static void add_u16(std::vector<uint8_t> &out, uint16_t v)
{
    uint8_t b[2] = {(uint8_t)v, (uint8_t)(v >> 8)};
    add(out, b, 2);
}

static int to_stream(const uint8_t *svx, uint32_t len, std::vector<uint8_t> &out)
{
    OcfReader rd;
    OcfChunk c;
    int err = ocf_read(&rd, svx, len, "OCSV");
    if (err)
        return err;
    /* HEAD first, then the records in their order, then OpenCol's; others are skipped or refuse */
    int next = -1; /* -1: HEAD expected; 0..NRECORDS-1: that record; NRECORDS: past them */
    int16_t mw = 0, mh = 0;
    const uint8_t *game = nullptr;
    std::vector<std::pair<uint16_t, OcfChunk>> part;
    int n;
    while ((n = ocf_next(&rd, &c)) == 1) {
        OcfField f;
        ocf_fields(&f, &c);
        if (next < 0) {
            if (!ocf_is(&c, "HEAD") || c.version != 1)
                return ocf_is(&c, "HEAD") ? (int)OCF_E_NEWER : (int)SVX_E_LAYOUT;
            uint16_t ver = ocf_get_u16(&f);
            mw = (int16_t)ocf_get_u16(&f);
            mh = (int16_t)ocf_get_u16(&f);
            if (f.short_ || f.pos != f.len || ver != VERSION || mw <= 0 || mh <= 0)
                return SVX_E_LAYOUT;
            add(out, MAGIC, sizeof MAGIC);
            add_u16(out, big(mw, mh) ? VERSION_BIG : VERSION);
            add(out, c.data + 2, 4);
            next = 0;
            continue;
        }
        if (next < NRECORDS && ocf_is(&c, RECORDS[next].id)) {
            const Record &r = RECORDS[next];
            if (c.version != 1)
                return OCF_E_NEWER;
            uint32_t want;
            if (r.kind == RAW)
                want = r.size;
            else if (r.kind == PLANES) {
                if (ocf_get_u16(&f) != 4 || ocf_get_u32(&f) != (uint32_t)mw * (uint32_t)mh)
                    return SVX_E_LAYOUT;
                want = 4 * (uint32_t)mw * (uint32_t)mh;
            } else if (r.kind == BLOCKS) {
                if (ocf_get_u32(&f) != grid_size(mw, mh))
                    return SVX_E_LAYOUT;
                want = 2 * grid_size(mw, mh);
            } else {
                uint16_t rows = ocf_get_u16(&f), size = ocf_get_u16(&f);
                if (size != r.size || (int32_t)rows != rows_of(r, game))
                    return SVX_E_LAYOUT;
                want = (uint32_t)rows * size;
            }
            const uint8_t *data = ocf_get(&f, want);
            if (!data || f.pos != f.len)
                return SVX_E_LAYOUT;
            if (next == 0)
                game = data;
            add(out, data, want);
            next++;
            continue;
        }
        bool known = false;
        for (const auto &p : PART_RECORDS)
            if (ocf_is(&c, p.id)) {
                if (next != NRECORDS)
                    return SVX_E_LAYOUT;
                if (c.version != 1)
                    return OCF_E_NEWER;
                /* a side table that changes the game, which this build does not have: the game
                 * cannot be played without it, as a REQUIRED chunk unknown is (ocf_unknown) */
                if (p.type == PART_SIDE_TABLE && (c.flags & OCF_REQUIRED) && !side_table_known(c.data, c.len))
                    return OCF_E_REQUIRED;
                /* a rule option that changes the simulation, which this build does not have: the
                 * same (rules.h, RULE_REQUIRED) */
                if (p.type == PART_RULES) {
                    int known = rules_record_known(c.data, c.len);
                    if (known < 0)
                        return SVX_E_LAYOUT;
                    if (!known)
                        return OCF_E_REQUIRED;
                }
                part.push_back({p.type, c});
                known = true;
            }
        for (const Record &r : RECORDS)
            if (ocf_is(&c, r.id))
                return SVX_E_LAYOUT; /* a record twice, or out of its place */
        if (ocf_is(&c, "HEAD"))
            return SVX_E_LAYOUT;
        if (!known && (err = ocf_unknown(&rd, &c)) != 0)
            return err;
    }
    if (n < 0)
        return rd.err;
    if (next != NRECORDS)
        return SVX_E_LAYOUT;
    if (!part.empty()) {
        add(out, PART, sizeof PART);
        add_u16(out, 1);
        add_u16(out, (uint16_t)part.size());
        for (const auto &p : part) {
            add_u16(out, p.first);
            uint8_t l[4] = {(uint8_t)p.second.len, (uint8_t)(p.second.len >> 8),
                            (uint8_t)(p.second.len >> 16), (uint8_t)(p.second.len >> 24)};
            add(out, l, 4);
            add(out, p.second.data, p.second.len);
        }
    }
    return OCF_OK;
}

extern "C" int svx_to_stream(const uint8_t *svx, uint32_t len, uint8_t **stream, uint32_t *stream_len)
{
    std::vector<uint8_t> out;
    *stream = nullptr;
    *stream_len = 0;
    int err = to_stream(svx, len, out);
    if (err)
        return err;
    *stream = (uint8_t *)malloc(out.size() ? out.size() : 1);
    if (!*stream)
        return OCF_E_FULL;
    memcpy(*stream, out.data(), out.size());
    *stream_len = (uint32_t)out.size();
    return OCF_OK;
}

/* ---- around save_game and load_game_file ---- */

static const char SCRATCH[] = "OPENCOL$.TMP"; /* the stream, in the write directory */
static int s_streaming;

/* the slot's .SVX: name with its extension .SVX */
static std::string svx_name(const char *name)
{
    std::string s = name;
    size_t slash = s.find_last_of("\\/:"), dot = s.find_last_of('.');
    if (dot == std::string::npos || (slash != std::string::npos && dot < slash))
        return s + ".SVX";
    return s.substr(0, dot) + ".SVX";
}

extern "C" const char *svx_save_begin(const char *name)
{
    (void)name;
    return SCRATCH;
}

extern "C" int svx_save_end(const char *name, int written)
{
    std::vector<uint8_t> stream;
    int err = 1;
    if (written && dos_read_whole(SCRATCH, stream)) {
        OcfWriter w;
        memset(&w, 0, sizeof w);
        std::string writer = std::string("OpenCol ") + opencol_version();
        uint8_t *thumb;
        uint32_t thumb_len = save_browser_thumb(&thumb); /* (the game in memory is the one just written) */
        if (from_stream(stream.data(), (uint32_t)stream.size(), &w, writer.c_str(), thumb, thumb_len)
            == OCF_OK)
            err = dos_replace(svx_name(name).c_str(), w.data, w.len, 1) != 0;
        free(thumb);
        ocf_free(&w);
    }
    if (!err) {
        log_msg(LOG_PORT, "saved %s", svx_name(name).c_str());
        crash_note_save(svx_name(name).c_str());
    } else
        log_msg(LOG_WARN, "the game could not be saved as %s", svx_name(name).c_str());
    dos_delete(SCRATCH);
    return err;
}

static int s_prefer_sav;

extern "C" void svx_prefer_sav(int on)
{
    s_prefer_sav = on;
}

extern "C" const char *svx_load_begin(const char *name)
{
    static std::string s_name;
    std::vector<uint8_t> svx;
    if (s_prefer_sav)
        return name;
    s_name = svx_name(name);
    log_msg(LOG_PORT, "loading %s", s_name.c_str());
    if (!dos_read_whole(s_name.c_str(), svx))
        return name; /* no .SVX: the slot's .SAV, if it has one */
    uint8_t *stream;
    uint32_t n;
    if (svx_to_stream(svx.data(), (uint32_t)svx.size(), &stream, &n) != OCF_OK)
        return s_name.c_str(); /* not one this OpenCol can read: the game refuses its bytes */
    int err = dos_replace(SCRATCH, stream, n, 0);
    free(stream);
    if (err)
        return s_name.c_str();
    s_streaming = 1;
    return SCRATCH;
}

extern "C" void svx_load_end(void)
{
    if (s_streaming)
        dos_delete(SCRATCH);
    s_streaming = 0;
}

extern "C" int svx_streaming(void)
{
    return s_streaming;
}

/* an INFO chunk's value for key, from the chunks before the first one that fails */
static std::string info_of(const std::vector<uint8_t> &svx, const char *key)
{
    OcfReader rd;
    OcfChunk c;
    if (ocf_read(&rd, svx.data(), (uint32_t)svx.size(), "OCSV") != OCF_OK)
        return "";
    while (ocf_next(&rd, &c) == 1) {
        if (!ocf_is(&c, "INFO"))
            continue;
        std::string text((const char *)c.data, c.len), k = std::string(key) + "=";
        for (size_t at = 0; at < text.size();) {
            size_t end = text.find('\n', at);
            if (end == std::string::npos)
                end = text.size();
            if (text.compare(at, k.size(), k) == 0)
                return text.substr(at + k.size(), end - at - k.size());
            at = end + 1;
        }
    }
    return "";
}

extern "C" int svx_slot(const char *name, const char **label, char *why, int size)
{
    std::vector<uint8_t> svx;
    std::string file = svx_name(name);
    *label = "";
    if (why && size)
        why[0] = 0;
    if (!dos_read_whole(file.c_str(), svx))
        return SVX_NONE;
    uint8_t *stream;
    uint32_t n;
    int err = svx_to_stream(svx.data(), (uint32_t)svx.size(), &stream, &n);
    if (err == OCF_OK) {
        free(stream);
        return SVX_OK;
    }
    std::string base = file.substr(file.find_last_of("\\/:") + 1), writer = info_of(svx, "writer"),
                needs = info_of(svx, "features");
    int verdict = err == OCF_E_MAGIC                  ? SVX_NOT_SVX
        : err == OCF_E_NEWER || err == OCF_E_REQUIRED ? SVX_NEWER
                                                      : SVX_DAMAGED;
    if (verdict == SVX_NOT_SVX) {
        *label = "(NOT A SAVED GAME)";
        if (why)
            snprintf(why, size, "%s is not a saved game.", base.c_str());
    } else if (verdict == SVX_NEWER) {
        *label = "(NEWER OPENCOL)";
        if (why && !writer.empty())
            snprintf(why, size, "%s was saved by %s%s%s%s. This OpenCol cannot load it.", base.c_str(),
                     writer.c_str(), needs.empty() ? "" : " (it needs: ", needs.c_str(),
                     needs.empty() ? "" : ")");
        else if (why)
            snprintf(why, size, "%s was saved by a newer OpenCol. This one cannot load it.", base.c_str());
    } else {
        *label = "(DAMAGED)";
        if (why)
            snprintf(why, size, "%s is damaged and cannot be loaded.", base.c_str());
    }
    return verdict;
}

extern "C" int svx_slot_is_sav(const char *name)
{
    std::vector<uint8_t> data;
    return !dos_read_whole(svx_name(name).c_str(), data) && dos_read_whole(name, data);
}
