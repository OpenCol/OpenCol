/* start/game.cpp -- beginning a game; loading and saving one.
 *
 * From decomp/src/ovl26_73270. */
#include <string> /* (before port.h) */
#include <vector>
#include "port.h"
#include "svx.h" /* opencol: the slot's .SVX around the stream */
#include "map_layers.h"
#include "mpx.h" /* opencol: MPX_SET_* */
#include "village_notes.h"
#include "start/start.h"
#include "data/data.h"
#include "europe/europe.h"
#include "gfx/gfx.h"
#include "lib/lib.h"
#include "map/map.h"
#include "natives/natives.h"
#include "politics/politics.h"
#include "screens/screens.h"
#include "sound/sound.h"
#include "turn/turn.h"
#include "ui/ui.h"
#include "units/units.h"
#include "view/view.h"
#include "canvas.h"
#include "scroll_list.h" /* opencol: the files in a popup they scroll in */

/* opencol: choose_file's files in one popup they scroll in (popup_scroll), not pages of 10 with
 * "(More)" items: the one chosen, from 0, its name in out; or -1 */
static int16_t choose_file_scroll(char *file, char *key, char *pattern, char *out)
{
    DOS_LOCAL(struct find_t, ft, );
    std::vector<std::string> names;
    if (_dos_findfirst(pattern, 0, &ft) == 0) {
        do
            names.push_back(ft.name);
        while (_dos_findnext(&ft) == 0);
    }
    if (names.empty())
        return -1;
    void *p = text_dialog_plain(file, key, 0);
    if (p == 0)
        return -1;
    int ans = popup_scroll((DosPopup *)(p), names, 11, 1);
    Popup_dtor(p);
    if (ans <= 0)
        return -1;
    strcpy(out, names[(size_t)(ans - 1)].c_str());
    return (int16_t)(ans - 1);
}

int16_t choose_file(char *file, char *key, char *pattern, char *out)
{
    if (settings_offered()) /* opencol: the files scroll */
        return choose_file_scroll(file, key, pattern, out);
    DOS_LOCAL(char, names, [10][13]);
    DOS_LOCAL(struct find_t, ft, );
    void *p;
    int16_t pages;
    int16_t result;
    int16_t page;
    int16_t first;
    DOS_LOCAL(int16_t, n, );
    int16_t last;
    DOS_LOCAL(int16_t, i, );
    int16_t j;
    int16_t more;
    int16_t count;

    result = -1;
    p = 0;
    page = 0;
    count = 0;
    if (_dos_findfirst(pattern, 0, &ft) == 0) {
        do
            count++;
        while (_dos_findnext(&ft) == 0);
    }
    if (count == 0)
        return result;
    pages = ((int16_t)(count + 9)) / 10;
    do {
        i = -1;
        n = 0;
        first = page * 10;
        last = (page * 10) + 9;
        if (_dos_findfirst(pattern, 0, &ft) == 0) {
            do {
                i++;
                if (i >= first && i <= last)
                    strcpy(names[n++], ft.name);
            } while (_dos_findnext(&ft) == 0 && n < 10);
        }
        if (n == 0)
            more = 0;
        else {
            p = text_dialog_plain(file, key, 0);
            if (p == 0)
                return result;
            if (page)
                Popup_item((DosPopup *)(p), LIT("(More)"), 98);
            for (j = 0; j < n; j++)
                Popup_item((DosPopup *)(p), names[j], j + 1);
            if (page < (int16_t)(pages - 1))
                Popup_item((DosPopup *)(p), LIT("(More)"), 99);
            more = 0;
            result = Popup_exec((DosPopup *)(p)) - 1;
            if (result == 97) {
                page--;
                more = 1;
            } else if (result == 98) {
                page++;
                more = 1;
            }
            Popup_dtor(p);
            p = 0;
        }
    } while (more);
    if (result >= 0)
        strcpy(out, names[result]);
    return result;
}

void popup_colours_game(void)
{
    g_popup_text_shadow = g_colour_table[3];
    g_popup_1f52 = g_colour_table[4];
    g_popup_text_color = g_colour_table[0];
    g_popup_text_alt = g_colour_table[1];
    g_popup_text_hi = g_colour_table[2];
    g_popup_col2 = g_popup_col3 = g_colour_table[5];
    g_popup_col4 = g_colour_table[7];
    g_popup_edge_tr = g_colour_table[8];
    g_popup_edge_bl = g_colour_table[9];
    g_popup_tile = (int16_t)mem_near_of(&g_woodtile_port);
    g_popup_palette = 1;
}

void popup_colours_plain(void)
{
    g_popup_text_color = 254;
    g_popup_text_alt = 252;
    g_popup_text_hi = 8;
    g_popup_col4 = 46;
    g_popup_edge_tr = g_popup_text_shadow = 253;
    g_popup_edge_bl = g_popup_col2 = g_popup_col3 = 55;
    g_popup_tile = (int16_t)mem_near_of(&g_opentile_port);
    g_popup_palette = g_popup_1f52 = 0;
}

/* A native table (dgroup.h), as many entries as the game has: the original's write of its table
 * (one record of count * size bytes) for the original's numbers, then the entries past them, which
 * a raised limit allows, in the same records (docs/limits-plan.md). Nonzero when written. */
template <class Table> static int16_t write_table(Table t, FILE *fp, int16_t count)
{
    const uint16_t size = sizeof t[0];
    int16_t classic = count < Table::CLASSIC ? count : (int16_t)Table::CLASSIC;
    uint16_t more = (uint16_t)(count - classic);

    if (fwrite(&t[0], classic * size, 1, fp) == 0)
        return 0;
    return more == 0 || fwrite(&t[Table::CLASSIC], size, more, fp) == more;
}

/* write_table's reading: the records into the table's rows, the original's numbers and past them */
template <class Table> static int16_t read_table(Table t, FILE *save, int16_t count)
{
    const uint16_t size = sizeof t[0];
    int16_t classic = count < Table::CLASSIC ? count : (int16_t)Table::CLASSIC;
    uint16_t more = (uint16_t)(count - classic);

    if (count > Table::MAX)
        return 0;
    if (fread(&t[0], classic * size, 1, save) == 0)
        return 0;
    return more == 0 || fread(&t[Table::CLASSIC], size, more, save) == more;
}

/* Counts the original kept in bytes, native (Count, dgroup.h): the original's write of the array,
 * each value's low 8 bits (the high bytes go into the OpenCol part, opencol_part_write). Nonzero when
 * written. */
template <class Counts> static int16_t write_counts(Counts c, FILE *fp)
{
    uint8_t bytes[Counts::LEN];
    for (long i = 0; i < Counts::LEN; i++)
        bytes[i] = c.low(i);
    return fwrite(bytes, Counts::LEN, 1, fp);
}

/* write_counts' reading: the bytes into the values' low 8 bits, their high bytes kept until the
 * OpenCol part's (opencol_part_read); as many as the file holds, as the original's read */
template <class Counts> static int16_t read_counts(Counts c, FILE *save)
{
    uint8_t bytes[Counts::LEN];
    for (long i = 0; i < Counts::LEN; i++)
        bytes[i] = c.low(i);
    int16_t r = fread(bytes, Counts::LEN, 1, save);
    for (long i = 0; i < Counts::LEN; i++)
        c.set_low(i, bytes[i]);
    return r;
}

/* The trade routes: the original's record of all 12 (888 bytes, whatever their number), then the
 * routes past them, which a raised limit allows, in the same records: one block of the native
 * table's rows (docs/memory-plan.md). Nonzero when written. */
static int16_t write_routes(FILE *fp)
{
    int32_t n = g_game.trade_route_count > RouteTable::CLASSIC ? (int32_t)g_game.trade_route_count
                                                               : (int32_t)RouteTable::CLASSIC;

    if (n > RouteTable::CLASSIC)
        classic_check("the routes past the original's, saved");
    return far_fwrite((char *)RouteTable::rows(), (int32_t)sizeof(RouteRec), n, fp) == n;
}

/* write_routes' reading */
static int16_t read_routes(FILE *save)
{
    int32_t n = g_game.trade_route_count > RouteTable::CLASSIC ? (int32_t)g_game.trade_route_count
                                                               : (int32_t)RouteTable::CLASSIC;

    if (n > RouteTable::MAX)
        return 0;
    if (n > RouteTable::CLASSIC)
        classic_check("the routes past the original's, loaded");
    return far_fread((char *)RouteTable::rows(), (int32_t)sizeof(RouteRec), n, save) == n;
}

/* A bigger map's saved game (docs/map-size-plan.md): a map past 60 x 72 has its own blocks
 * (BlockGrid, dgroup.h), and its stream its own version. That stream is only ever the one an .SVX
 * is cut from (svx.h): a .SAV of that version is refused, as the original refuses it ("not a valid
 * save file"). OpenCol reads a bigger map's within the map's limits (game_limits.h). The
 * original's own saves of a map taller than 72 (it loads such maps) keep its 270 bytes of blocks,
 * which the port builds again for the map. */
enum { SAVE_VERSION_BIG = 0x0100 };
static int16_t map_is_big(const MapSize &s)
{
    return s.w > BLOCKS_W * 4 || s.h > BLOCKS_H * 4;
}
/* 0 when a save of this version and map is one to read (the version past the original's checked) */
static int16_t big_save_refused(int16_t ver, const MapSize &s)
{
    if (ver != SAVE_VERSION_BIG)
        return 0;
    return !svx_streaming() || !map_is_big(s) || (int32_t)s.w * s.h > g_limits.map_cells
        || s.w > MAP_SIDE_ROOM || s.h > MAP_SIDE_ROOM;
}

/* opencol: a map the game cannot play, told before its new game begins -- the original finds
 * it after the King's speech, and its error ends the program: a file too short for its header,
 * a version other than 4 (load_map_planes), a size past what a map can be (map_check,
 * game_limits.h), planes cut short. 0 for any map it plays, and for a file that does not open
 * (the game's own error then). */
static int16_t map_refused(const char *name)
{
    char path[DOS_NAME_MAX + 4], text[200]; /* opencol: a long name (dos_list) */
    MapSize s = {0, 0};
    int16_t ver = 0;
    FILE *fh;
    int32_t len;
    int ok;

    snprintf(path, sizeof path, "%s", name);
    CHANGE_EXTENSION(path, path, g_map_ext);
    fh = file_open(path, LIT("rb"));
    if (fh == 0) {
        const char *why = map_mpx_refusal(path); /* an .MPX the port could not serve as NAME.MP */
        if (!why)
            return 0;
        snprintf(text, sizeof text, "%sX cannot be opened: %s.", path, why);
        settings_tell(text);
        return 1;
    }
    ok = fread(&s, 4, 1, fh) == 1 && fread(&ver, 2, 1, fh) == 1;
    fseek(fh, 0, SEEK_END);
    len = ftell(fh);
    fclose(fh);
    int32_t cells = (int32_t)s.w * s.h;
    if (!ok)
        snprintf(text, sizeof text, "%s is not a map: it is too short to say its size (%d bytes).", path,
                 (int)len);
    else if (ver != 4)
        snprintf(text, sizeof text, "%s is not a map the game plays: its version is %d, where a map's is 4.",
                 path, ver);
    else if (s.w < MAP_SIDE_MIN || s.h < MAP_SIDE_MIN)
        snprintf(text, sizeof text, "%s is not a map: it says it is %d x %d squares.", path, s.w, s.h);
    else if (cells > g_limits.map_cells
             || (cells > g_limits_original.map_cells && (s.w > MAP_SIDE_ROOM || s.h > MAP_SIDE_ROOM)))
        snprintf(text, sizeof text, "%s is %d x %d squares. OpenCol plays maps of up to %d squares a side.",
                 path, s.w, s.h, (int)MAP_SIDE_ROOM);
    else if (len < 6 + 3 * cells)
        snprintf(text, sizeof text, "%s is cut short: a %d x %d map needs %d bytes, and the file has %d.",
                 path, s.w, s.h, (int)(6 + 3 * cells), (int)len);
    else
        return 0;
    settings_tell(text);
    return 1;
}

/* Writes the saved game into fp, its magic string first: 0 at the first write that fails, 1
 * when every one succeeded. */
static int16_t write_save(FILE *fp, int16_t &ver, int32_t &p)
{
    save_string(g_save_magic, fp);
    ver = map_is_big(g_map_size) ? (int16_t)SAVE_VERSION_BIG : g_save_version;
    if (ver == SAVE_VERSION_BIG)
        classic_check("a bigger map's saved game");
    if (fwrite(&ver, 2, 1, fp) == 0)
        return 0;
    if (fwrite(&g_map_size, 4, 1, fp) == 0)
        return 0;
    if (fwrite(&g_game, 142, 1, fp) == 0)
        return 0;
    if (fwrite(g_nation_text, 208, 1, fp) == 0)
        return 0;
    if (fwrite(g_nation_views, 24, 1, fp) == 0)
        return 0;
    if (g_game.colony_count != 0 && write_table(g_colonies, fp, g_game.colony_count) == 0)
        return 0;
    if (g_game.unit_count != 0 && write_table(g_units, fp, g_game.unit_count) == 0)
        return 0;
    if (fwrite(g_nations, 1264, 1, fp) == 0)
        return 0;
    if (g_game.settlement_count != 0 && write_table(g_settlements, fp, g_game.settlement_count) == 0)
        return 0;
    if (fwrite(g_tribes, 624, 1, fp) == 0)
        return 0;
    if (fwrite(g_leader_traits__DosLeaderFace, 12, 1, fp) == 0)
        return 0;
    if (write_counts(g_nation_unit_count, fp) == 0)
        return 0;
    if (write_counts(g_nation_colony_count, fp) == 0)
        return 0;
    if (write_counts(g_nation_free_colonists, fp) == 0)
        return 0;
    if (fwrite(g_pop_by_nation, 4, 1, fp) == 0)
        return 0;
    if (fwrite(g_nation_population, 4, 1, fp) == 0)
        return 0;
    if (fwrite(g_nation_land_strength, 4, 1, fp) == 0)
        return 0;
    if (fwrite(g_nation_cargo_capacity, 4, 1, fp) == 0)
        return 0;
    if (write_counts(g_nation_ship_count, fp) == 0)
        return 0;
    if (fwrite(g_military_power, 8, 1, fp) == 0)
        return 0;
    if (write_counts(g_nation_armed_ships, fp) == 0)
        return 0;
    if (fwrite(g_ai_military_target, 4, 1, fp) == 0)
        return 0;
    if (fwrite(g_nation_strength, 4, 1, fp) == 0)
        return 0;
    if (write_counts(g_unit_tally, fp) == 0)
        return 0;
    if (write_counts(g_region_settlements, fp) == 0)
        return 0;
    if (fwrite(g_region_flags, 16, 1, fp) == 0)
        return 0;
    if (write_counts(g_region_unit_count, fp) == 0)
        return 0;
    if (write_counts(g_region_colony_count, fp) == 0)
        return 0;
    if (fwrite(g_nation_region_strength, 64, 1, fp) == 0)
        return 0;
    if (fwrite(g_region_population, 64, 1, fp) == 0)
        return 0;
    if (fwrite(g_nation_region, 64, 1, fp) == 0)
        return 0;
    if (fwrite(g_region_attack, 64, 1, fp) == 0)
        return 0;
    if (fwrite(g_avg_colony_size, 8, 1, fp) == 0)
        return 0;
    if (fwrite(&g_show_icon_counts, 1, 1, fp) == 0)
        return 0;
    if (fwrite(g_tribe_strength, 8, 1, fp) == 0)
        return 0;
    if (fwrite(g_tribe_pop, 8, 1, fp) == 0)
        return 0;
    if (write_counts(g_tribe_settlement_count, fp) == 0)
        return 0;
    if (fwrite(g_tribe_region, 128, 1, fp) == 0)
        return 0;
    if (fwrite(&g_cursor_x, 2, 1, fp) == 0)
        return 0;
    if (fwrite(&g_cursor_y, 2, 1, fp) == 0)
        return 0;
    if (fwrite(&g_zoom, 2, 1, fp) == 0)
        return 0;
    if (fwrite(&g_map_center_x, 2, 1, fp) == 0)
        return 0;
    if (fwrite(&g_map_center_y, 2, 1, fp) == 0)
        return 0;
    if (far_fwrite((char *)(g_plane0), g_map_bytes, 1L, fp) == 0)
        return 0;
    if (far_fwrite((char *)(g_plane1), g_map_bytes, 1L, fp) == 0)
        return 0;
    if (far_fwrite((char *)(g_plane2), g_map_bytes, 1L, fp) == 0)
        return 0;
    if (far_fwrite((char *)(g_plane3), g_map_bytes, 1L, fp) == 0)
        return 0;
    if (far_fwrite((char *)g_coarse_grid_sea.bytes(), (int32_t)g_coarse_grid_sea.size(), 1L, fp) == 0)
        return 0;
    if (far_fwrite((char *)g_coarse_grid_land.bytes(), (int32_t)g_coarse_grid_land.size(), 1L, fp) == 0)
        return 0;
    if (far_fwrite((char *)g_region_farmland__u8, 32L, 1L, fp) == 0)
        return 0;
    if (far_fwrite((char *)g_region_size, 32L, 1L, fp) == 0)
        return 0;
    random_activate(g_random_seed);
    if (far_fwrite((char *)&p, 4L, 1L, fp) == 0)
        return 0;
    if (far_fwrite((char *)&g_seed_base, 4L, 1L, fp) == 0)
        return 0;
    if (far_fwrite((char *)&g_scenery_seed, 2L, 1L, fp) == 0)
        return 0;
    if (write_routes(fp) == 0)
        return 0;
    return opencol_part_write(fp); /* what the original's records cannot hold, if anything */
}

int16_t save_game(char *name)
{
    int16_t err;
    FILE *fp;
    DOS_LOCAL(int16_t, ver, );
    DOS_LOCAL(int32_t, p, );

    err = 1;
    if (g_map_oversize)
        err = 2;
    /* opencol: the stream into a scratch file, then cut into the slot's .SVX (svx.h). A save that
     * fails leaves the slot's previous one, where the original removed it. */
    fp = fopen(svx_save_begin(name), LIT("wb"));
    if (fp) {
        if (write_save(fp, ver, p))
            err = 0;
        fclose(fp);
        if (svx_save_end(name, err == 0) && err == 0)
            err = 1;
    }
    return err;
}

/* Reads a saved game's header from fp into the caller's buffers: 0 when it is one this game can
 * load, else read_save_header's error (fail when a read fails). */
static int16_t read_header(FILE *fp, char *buf, MapSize &size, int16_t &ver, GameState *game,
                           NationText *text, int16_t fail)
{
    int32_t area;

    if (load_string(buf, fp) == 0)
        return fail;
    if (strcmp(g_save_magic, buf))
        return 2;
    if (fread(&ver, 2, 1, fp) == 0)
        return fail;
    if (ver > g_save_version && ver != SAVE_VERSION_BIG)
        return 2;
    if (ver < g_save_version)
        return 3;
    if (fread(&size, 4, 1, fp) == 0)
        return fail;
    if (big_save_refused(ver, size))
        return 2;
    area = (int32_t)size.h * size.w;
    if (g_map_bytes != 0 && g_map_bytes != (uint32_t)area)
        return 4;
    if (fread(game, 142, 1, fp) == 0)
        return fail;
    if (text != 0 && fread(text, 208, 1, fp) == 0)
        return fail;
    return 0;
}

int16_t read_save_header(char *name, GameState *game, NationText *text)
{
    int16_t err;
    FILE *fp;
    DOS_LOCAL(char, buf, [80]);
    DOS_LOCAL(MapSize, size, );
    DOS_LOCAL(int16_t, ver, );

    err = 1;
    if (g_map_oversize)
        err = 5;
    fp = fopen(svx_load_begin(name), LIT("rb")); /* opencol: the slot's .SVX, else its .SAV (svx.h) */
    if (fp) {
        err = read_header(fp, buf, size, ver, game, text, err);
        fclose(fp);
    }
    svx_load_end();
    return err;
}

/* Reads the saved game's records after its header from save: 0 at the first read that fails, 1
 * when every one succeeded. */
static int16_t read_save_records(FILE *save, int32_t &lval, int16_t ver)
{
    /* the blocks: a bigger map's own, or the original's 270 bytes (big_save_refused) */
    int32_t blocks = ver == SAVE_VERSION_BIG ? (int32_t)g_coarse_grid_sea.size() : 270L;

    if (fread(&g_game, 142, 1, save) == 0)
        return 0;
    if (fread(g_nation_text, 208, 1, save) == 0)
        return 0;
    if (fread(g_nation_views, 24, 1, save) == 0)
        return 0;
    if (g_game.colony_count != 0 && read_table(g_colonies, save, g_game.colony_count) == 0)
        return 0;
    if (g_game.unit_count != 0 && read_table(g_units, save, g_game.unit_count) == 0)
        return 0;
    units_moved();
    if (fread(g_nations, 1264, 1, save) == 0)
        return 0;
    if (g_game.settlement_count != 0 && read_table(g_settlements, save, g_game.settlement_count) == 0)
        return 0;
    if (fread(g_tribes, 624, 1, save) == 0)
        return 0;
    if (fread(g_leader_traits__DosLeaderFace, 12, 1, save) == 0)
        return 0;
    if (read_counts(g_nation_unit_count, save) == 0)
        return 0;
    if (read_counts(g_nation_colony_count, save) == 0)
        return 0;
    if (read_counts(g_nation_free_colonists, save) == 0)
        return 0;
    if (fread(g_pop_by_nation, 4, 1, save) == 0)
        return 0;
    if (fread(g_nation_population, 4, 1, save) == 0)
        return 0;
    if (fread(g_nation_land_strength, 4, 1, save) == 0)
        return 0;
    if (fread(g_nation_cargo_capacity, 4, 1, save) == 0)
        return 0;
    if (read_counts(g_nation_ship_count, save) == 0)
        return 0;
    if (fread(g_military_power, 8, 1, save) == 0)
        return 0;
    if (read_counts(g_nation_armed_ships, save) == 0)
        return 0;
    if (fread(g_ai_military_target, 4, 1, save) == 0)
        return 0;
    if (fread(g_nation_strength, 4, 1, save) == 0)
        return 0;
    if (read_counts(g_unit_tally, save) == 0)
        return 0;
    if (read_counts(g_region_settlements, save) == 0)
        return 0;
    if (fread(g_region_flags, 16, 1, save) == 0)
        return 0;
    if (read_counts(g_region_unit_count, save) == 0)
        return 0;
    if (read_counts(g_region_colony_count, save) == 0)
        return 0;
    if (fread(g_nation_region_strength, 64, 1, save) == 0)
        return 0;
    if (fread(g_region_population, 64, 1, save) == 0)
        return 0;
    if (fread(g_nation_region, 64, 1, save) == 0)
        return 0;
    if (fread(g_region_attack, 64, 1, save) == 0)
        return 0;
    if (fread(g_avg_colony_size, 8, 1, save) == 0)
        return 0;
    if (fread(&g_show_icon_counts, 1, 1, save) == 0)
        return 0;
    if (fread(g_tribe_strength, 8, 1, save) == 0)
        return 0;
    if (fread(g_tribe_pop, 8, 1, save) == 0)
        return 0;
    if (read_counts(g_tribe_settlement_count, save) == 0)
        return 0;
    if (fread(g_tribe_region, 128, 1, save) == 0)
        return 0;
    if (fread(&g_cursor_x, 2, 1, save) == 0)
        return 0;
    if (fread(&g_cursor_y, 2, 1, save) == 0)
        return 0;
    if (fread(&g_zoom, 2, 1, save) == 0)
        return 0;
    if (fread(&g_map_center_x, 2, 1, save) == 0)
        return 0;
    if (fread(&g_map_center_y, 2, 1, save) == 0)
        return 0;
    if (far_fread((char *)(g_plane0), g_map_bytes, 1L, save) == 0)
        return 0;
    if (far_fread((char *)(g_plane1), g_map_bytes, 1L, save) == 0)
        return 0;
    if (far_fread((char *)(g_plane2), g_map_bytes, 1L, save) == 0)
        return 0;
    if (far_fread((char *)(g_plane3), g_map_bytes, 1L, save) == 0)
        return 0;
    if (far_fread((char *)g_coarse_grid_sea.bytes(), blocks, 1L, save) == 0)
        return 0;
    if (far_fread((char *)g_coarse_grid_land.bytes(), blocks, 1L, save) == 0)
        return 0;
    if (far_fread((char *)g_region_farmland__u8, 32L, 1L, save) == 0)
        return 0;
    if (far_fread((char *)g_region_size, 32L, 1L, save) == 0)
        return 0;
    if (far_fread((char *)&lval, 4L, 1L, save) == 0)
        return 0;
    if (far_fread((char *)&g_seed_base, 4L, 1L, save) == 0)
        return 0;
    if (far_fread((char *)&g_scenery_seed, 2L, 1L, save) == 0)
        return 0;
    if (read_routes(save) == 0)
        return 0;
    if (C4203_STAND_IN) {
        if (fread(&g_cursor_x, 2, 1, save) == 0)
            return 0;
        if (fread(&g_cursor_x, 2, 1, save) == 0)
            return 0;
        if (fread(&g_cursor_x, 2, 1, save) == 0)
            return 0;
        if (fread(&g_cursor_x, 2, 1, save) == 0)
            return 0;
        if (fread(&g_cursor_x, 2, 1, save) == 0)
            return 0;
        if (fread(&g_cursor_x, 2, 1, save) == 0)
            return 0;
        if (fread(&g_cursor_x, 2, 1, save) == 0)
            return 0;
        if (fread(&g_cursor_x, 2, 1, save) == 0)
            return 0;
        if (fread(&g_cursor_x, 2, 1, save) == 0)
            return 0;
        if (fread(&g_cursor_x, 2, 1, save) == 0)
            return 0;
        if (fread(&g_cursor_x, 2, 1, save) == 0)
            return 0;
        if (fread(&g_cursor_x, 2, 1, save) == 0)
            return 0;
        if (fread(&g_cursor_x, 2, 1, save) == 0)
            return 0;
    }
    opencol_part_read(save, svx_streaming()); /* what the original's records cannot hold (svx.h) */
    if (ver != SAVE_VERSION_BIG && map_is_big(g_map_size))
        compute_moves(); /* the original's save of a taller map: its blocks built again for the map */
    return 1;
}

/* Loads the saved game from save after fopen: 0 when it is loaded, else load_game_file's error
 * (fail when a read fails); owned is 1 once it has allocated the map's planes. */
static int16_t load_save(FILE *save, char *magic, int16_t &ver, MapSize &dims, int32_t &lval, int16_t &owned,
                         int16_t fail)
{
    int32_t area;

    if (load_string(magic, save) == 0)
        return fail;
    if (strcmp(g_save_magic, magic))
        return 2;
    if (fread(&ver, 2, 1, save) == 0)
        return fail;
    if (ver > g_save_version && ver != SAVE_VERSION_BIG)
        return 2;
    if (ver < g_save_version)
        return 3;
    if (fread(&dims, 4, 1, save) == 0)
        return fail;
    if (big_save_refused(ver, dims))
        return 2;
    area = (int32_t)dims.h * dims.w;
    if (g_map_bytes != 0) {
        if (g_map_bytes != (uint32_t)area)
            return 4;
    } else {
        memcpy(&g_map_size, &dims, 4);
        if (allocate_map_memory(0))
            return 1;
        owned = 1;
    }
    memcpy(&g_map_size, &dims, 4);
    if (read_save_records(save, lval, ver) == 0)
        return fail;
    g_sound_music = g_game.hint_flags & 2;
    g_sound_event_music = g_game.hint_flags & 4;
    g_sound_effects = g_game.hint_flags & 8;
    settings_loaded_game(); /* opencol: the player's sound, not the save's (settings.cpp) */
    if (g_sound_event_music == 0 || g_sound_music == 0 || g_sound_effects == 0)
        sound_control(1);
    random_activate(g_random_seed);
    if (g_game.game_flags & 1)
        revolution_setup();
    else
        anti_revolution();
    if (g_menu)
        menu_hide_item((Menu *)(g_menu), MENU_CHEAT, (g_game.game_flags & 0x2000) == 0);
    return 0;
}

int16_t load_game_file(char *name)
{
    DOS_LOCAL(char, magic, [80]);
    DOS_LOCAL(int16_t, err, );
    DOS_LOCAL(int16_t, ver, );
    int16_t owned;
    DOS_LOCAL(MapSize, dims, );
    FILE *save;
    DOS_LOCAL(int32_t, lval, );

    err = 1;
    save = 0;
    owned = 0;
    if (g_map_oversize)
        err = 5;
    save = fopen(svx_load_begin(name), LIT("rb")); /* opencol: the slot's .SVX, else its .SAV (svx.h) */
    if (save) {
        err = load_save(save, magic, ver, dims, lval, owned, err);
        fclose(save);
    }
    svx_load_end();
    if (owned && err) {
        Popup_dtor(g_plane0);
        Popup_dtor(g_plane1);
        Popup_dtor(g_plane2);
        g_map_bytes = 0;
    }
    return err;
}

int16_t get_game_options(void)
{
    int16_t result;
    int16_t fancy;
    int16_t saved;
    int16_t humans;
    DOS_LOCAL(char, name, [80]);
    void *p;
    int16_t i;

    result = 1;
    if (g_debug_mode == 0) {
        if (set_difficulty())
            return result;
    } else
        g_game.difficulty = DIFFICULTY_CONQUISTADOR;
    if (g_game.difficulty == DIFFICULTY_DISCOVERER)
        g_game.game_flags |= 0x80;
    if (g_debug_mode == 0) {
        if (set_nation())
            return result;
    } else
        g_game.player_nation = rand_range(0, 3);
    saved = g_game.player_nation;
    if (g_game.player_nation > 3)
        g_game.player_nation = NATION_ENGLAND;
    if (g_debug_mode == 0) {
        fancy = load_picture(LIT_AT("WOODPANL", 0x2189), g_europe_port, 0) == 0;
        if (fancy) {
            popup_next_bare();
            port_blit(0, 0, 320, g_europe_port, g_screen_port, 200);
            screen_update(0, 0, 0, 0, 320, 200);
        }
        if (popup_ask(g_popup_game_txt, LIT("LEADERNAME"), g_nation_text[g_game.player_nation].leader, 23))
            return result;
        strcpy(name, g_popup_input);
        _fstrcpy(g_nation_text[g_game.player_nation].leader, name);
        strcpy(name, LIT("NATION0A"));
        name[6] += (char)g_game.player_nation;
        if (fancy) {
            popup_next_bare();
            port_blit(0, 0, 320, g_europe_port, g_screen_port, 200);
            screen_update(0, 0, 0, 0, 320, 200);
        }
        show_text_dialog(name);
        name[7]++;
        if (fancy) {
            popup_next_bare();
            port_blit(0, 0, 320, g_europe_port, g_screen_port, 200);
            screen_update(0, 0, 0, 0, 320, 200);
        }
        show_text_dialog(name);
    }
    for (i = 0; i < 4; i++) {
        g_nation_text[i].control = CONTROL_AI;
        g_nations[i].gold = 0;
        g_nation_text[i].once_flags = 0;
    }
    if (saved == SET_NATION_MULTI) {
        p = text_dialog_plain(g_popup_game_txt, LIT_AT("MULTI", 0x21a6), 0);
        if (p == 0)
            return result;
        for (i = 0; i < 4; i++)
            Popup_check((DosPopup *)(p), strings(get_true_name(i)), i + 1, 1);
        Popup_exec((DosPopup *)(p));
        Popup_dtor(p);
        /* the original counted the human players in `saved` */
        humans = 0;
        for (i = 0; i < 4; i++) {
            if ((&g_check_mask)[0] & ((int16_t)(1 << i))) {
                humans++;
                g_game.player_nation = i;
                g_nation_text[i].control = CONTROL_HUMAN;
            }
        }
        if (humans == 0) {
            g_game.player_nation = NATION_ENGLAND;
            g_nation_text[NATION_ENGLAND].control = CONTROL_HUMAN;
        }
        if (humans > 1)
            g_game.tutorial_flags |= 0x8000;
    } else
        g_nation_text[saved].control = CONTROL_HUMAN;
    result = 0;
    return result;
}

void load_terrain(int16_t row)
{
    int16_t i;

    text_get();
    g_terrain_rows[row].name = text_item_string();
    g_terrain_rows[row].movement = text_item_number();
    g_terrain_rows[row].defence = text_item_number();
    g_terrain_rows[row].work_turns = text_item_number();
    g_terrain_rows[row].value = text_item_number();
    for (i = 0; i < 9; i++)
        g_terrain_rows[row].yield[i] = text_item_number();
}

void setup_building(int16_t i, int16_t prev_level, int16_t prereq2, int16_t next_level, int16_t family)
{
    g_buildings[i].prev_level = prev_level;
    g_buildings[i].prereq2 = prereq2;
    g_buildings[i].next_level = next_level;
    g_buildings[i].family = family;
    g_site_kind[family] = g_buildings[i].kind;
}

void setup_purchase(int16_t a, int16_t type, int16_t price, int16_t amount, int16_t d, int16_t i)
{
    g_recruit[i].f0 = a;
    g_recruit[i].type = type;
    g_recruit[i].tax_cut = amount;
    g_recruit[i].price = price;
    g_recruit[i].f3 = d;
}

void init_data(void)
{
    setup_building(0, -1, -1, 1, 0);
    setup_building(1, 0, -1, 2, 0);
    setup_building(2, 1, -1, -1, 0);
    setup_building(3, -1, -1, 4, 1);
    setup_building(4, 3, -1, 5, 1);
    setup_building(5, 4, -1, -1, 1);
    setup_building(6, -1, -1, 7, 2);
    setup_building(7, 6, -1, 8, 2);
    setup_building(8, 7, -1, -1, 2);
    setup_building(9, -1, -1, -1, 3);
    setup_building(10, 9, -1, 11, 3);
    setup_building(11, 10, -1, -1, 3);
    setup_building(30, 11, -1, 31, 3);
    setup_building(31, 30, -1, -1, 3);
    setup_building(12, -1, -1, 13, 4);
    setup_building(13, 12, -1, 14, 4);
    setup_building(14, 13, -1, -1, 4);
    setup_building(15, -1, -1, 16, 5);
    setup_building(16, 15, -1, -1, 5);
    setup_building(17, -1, -1, -1, 5);
    setup_building(18, -1, -1, -1, 6);
    setup_building(19, -1, -1, 20, 7);
    setup_building(20, 19, -1, -1, 7);
    setup_building(21, -1, -1, 22, 8);
    setup_building(22, 21, -1, 23, 8);
    setup_building(23, 22, -1, -1, 8);
    setup_building(24, -1, -1, 25, 9);
    setup_building(25, 24, -1, 26, 9);
    setup_building(26, 25, -1, -1, 9);
    setup_building(27, -1, -1, 28, 10);
    setup_building(28, 27, -1, 29, 10);
    setup_building(29, 28, -1, -1, 10);
    setup_building(32, -1, -1, 33, 11);
    setup_building(33, 32, -1, 34, 11);
    setup_building(34, 33, -1, -1, 11);
    setup_building(35, -1, -1, 36, 12);
    setup_building(36, 35, -1, -1, 12);
    setup_building(37, -1, -1, 38, 13);
    setup_building(38, 37, -1, -1, 13);
    setup_building(39, -1, -1, 40, 14);
    setup_building(40, 39, -1, 41, 14);
    setup_building(41, 40, -1, -1, 14);
    setup_purchase(0, 11, 500, 2, -1, 0);
    setup_purchase(0, 13, 1000, 2, -1, 1);
    setup_purchase(0, 14, 2000, 4, -1, 2);
    setup_purchase(0, 15, 3000, 6, -1, 3);
    setup_purchase(0, 16, 2000, 3, -1, 4);
    setup_purchase(0, 17, 5000, 8, -1, 5);
}

void load_data(void)
{
    int16_t country;
    int16_t jj;
    int16_t val;
    int16_t idx;
    int16_t max;
    char *key;

    strings_init(6700L); /* 0x1a2c bytes: a size, not "EUROPE" at DS:0x1a2c */
    text_open(g_names_txt, LIT("SEASONS"));
    for (idx = 0; idx < 2; idx++) {
        text_get();
        g_season_word[idx] = text_item_string();
    }
    text_open(0, LIT("UNFORESTED"));
    for (idx = 0; idx < 8; idx++)
        load_terrain(idx);
    text_open(0, LIT("FORESTED"));
    for (idx = 0; idx < 8; idx++) {
        load_terrain(idx + 8);
        g_terrain_rows[idx + 16] = g_terrain_rows[idx + 8];
    }
    text_open(0, LIT("OTHER"));
    for (idx = 0; idx < 5; idx++)
        load_terrain(idx + 24);
    text_open(0, LIT("OTHER_NAMES"));
    for (idx = 0; idx < 5; idx++) {
        text_get();
        g_feature_words[idx] = text_item_string();
    }
    text_open(0, LIT("RESOURCE"));
    for (idx = 0; idx < 14; idx++) {
        text_get();
        g_resource_name[idx] = text_item_string();
        g_resource_value[idx] = text_item_number();
    }
    text_open(0, LIT_AT("COUNTRY", 0x21e3));
    for (idx = 0; idx < 4; idx++) {
        text_get();
        g_nation_name[idx] = text_item_string();
        g_nation_colour[idx] = text_item_number();
    }
    text_open(0, LIT("NATIONALITY"));
    for (idx = 0; idx < 4; idx++)
        g_nation_adjective[idx] = text_string();
    text_open(0, LIT("NATIONABBREV"));
    for (idx = 0; idx < 4; idx++)
        g_nation_abbrev[idx] = text_string();
    text_open(0, LIT("HOMEPORT"));
    for (idx = 0; idx < 4; idx++)
        g_nation_name_word[idx] = text_string();
    text_open(0, LIT("COLONYNAME"));
    for (idx = 0; idx < 4; idx++)
        _fstrcpy(g_nation_text[idx].country, text_get());
    text_open(0, LIT_AT("LEADERNAME", 0x2218));
    for (idx = 0; idx < 4; idx++) {
        text_get();
        _fstrcpy(g_nation_text[idx].leader, text_item_get());
        g_leader_traits__DosLeaderFace[idx].a = text_item_number();
        g_leader_traits__DosLeaderFace[idx].b = text_item_number();
        g_leader_traits__DosLeaderFace[idx].c = text_item_number();
    }
    text_open(0, LIT("MISSION"));
    for (idx = 0; idx < 4; idx++)
        g_mission_word[idx] = text_string();
    text_open(0, LIT_AT("DIFFICULTY", 0x222b));
    for (idx = 0; idx < 5; idx++)
        g_difficulty_words[idx] = text_string();
    text_open(0, LIT("CLASS"));
    for (idx = 0; idx < 8; idx++) {
        text_get();
        g_class[idx].name = text_item_string();
        g_class[idx].transport_cost = text_item_number();
    }
    text_open(0, LIT_AT("BUILDING", 0x223c));
    for (idx = 0; idx < 42; idx++) {
        text_get();
        g_buildings[idx].name = text_item_string();
        g_buildings[idx].hammers = text_item_number();
        g_buildings[idx].tools = text_item_number();
        g_buildings[idx].kind = text_item_number();
        g_buildings[idx].min_pop = text_item_number();
        g_buildings[idx].upkeep = text_item_number();
    }
    text_open(0, LIT("SCENARIO"));
    text_get();
    text_item_get();
    for (country = 0; country < 4; country++) {
        g_nations[country].start_x = text_item_number();
        g_nations[country].start_y = text_item_number();
    }
    text_open(0, LIT("JOB"));
    for (idx = 0; idx < 28; idx++) {
        text_get();
        g_spec_recs[idx].name = text_item_string();
        g_spec_recs[idx].expert = text_item_string();
        g_spec_recs[idx].school = (uint8_t)text_item_number();
        g_spec_recs[idx].price = text_item_number();
    }
    text_open(0, LIT_AT("CARGO", 0x2252));
    for (idx = 0; idx < 20; idx++) {
        text_get();
        g_goods_name_word[idx] = text_item_string();
        if (idx < 16) {
            g_goods[idx].start_lo = text_item_number();
            g_goods[idx].start_hi = text_item_number();
            g_goods[idx].price_min = text_item_number();
            g_goods[idx].price_max = text_item_number();
            g_goods[idx].spread = text_item_number();
            g_goods[idx].up = text_item_number();
            g_goods[idx].down = text_item_number();
            g_goods[idx].drift = text_item_number();
            g_goods[idx].shift = text_item_number();
        }
    }
    for (idx = 0; idx < 29; idx++) {
        max = 0;
        for (jj = 1; jj < 9; jj++) {
            val = g_goods[jj].start_hi * g_terrain_rows[idx].yield[jj];
            if (val > max)
                max = val;
        }
        g_terrain_rows[idx].best_goods_value = max;
    }
    text_open(0, LIT_AT("UNIT", 0x2258));
    for (idx = 0; idx < 23; idx++) {
        text_get();
        g_unit_types[idx].name = text_item_string();
        g_unit_types[idx].icon = text_item_number();
        g_unit_types[idx].moves = (uint8_t)text_item_number() * 3;
        g_unit_types[idx].attack = text_item_number();
        g_unit_types[idx].defence = text_item_number();
        g_unit_types[idx].holds = text_item_number();
        g_unit_types[idx].size = text_item_number();
        g_unit_types[idx].hammers = text_item_number();
        g_unit_types[idx].tools = text_item_number();
        g_unit_types[idx].guns = text_item_number();
        g_unit_types[idx].hull = text_item_number();
        g_unit_types[idx].bits = text_item_binary();
    }
    text_open(g_names_txt, LIT("ORDERS"));
    for (idx = 0; idx < 13; idx++) {
        text_get();
        g_order_word[idx] = text_item_string();
        key = text_item_get();
        while (*key != 0 && *key == ' ')
            key++;
        g_order_letter[idx] = *key;
    }
    text_open(0, LIT("ACTIONS"));
    for (idx = 0; idx < 10; idx++)
        g_action_word[idx] = text_string();
    text_open(0, LIT("VALUES"));
    for (idx = 0; idx < 4; idx++)
        g_value_word[idx] = text_string();
    text_open(0, LIT("ATTITUDE"));
    for (idx = 0; idx < 5; idx++)
        g_attitude_word[idx] = text_string();
    text_open(0, LIT("ATTITUDINAL"));
    for (idx = 0; idx < 5; idx++)
        g_attitudinal_word[idx] = text_string();
    text_open(0, LIT("LEVELS"));
    for (idx = 0; idx < 5; idx++) {
        text_get();
        g_level[idx].name = text_item_string();
        g_level[idx].settlement = text_item_string();
        g_level[idx].settlements = text_item_string();
    }
    text_open(0, LIT_AT("TRIBES", 0x228f));
    for (idx = 0; idx < 8; idx++) {
        text_get();
        g_tribe[idx].name = text_item_string();
        g_tribe[idx].adjective = text_item_string();
        g_tribe[idx].treasure = text_item_string();
        text_item_number();
        g_tribe_colour[idx] = text_item_number();
    }
    text_open(0, LIT("FOUNDING"));
    for (idx = 0; idx < 6; idx++)
        g_founding_word[idx] = text_string();
    text_open(0, LIT("FATHERS"));
    for (idx = 0; idx < 25; idx++) {
        text_get();
        g_fathers[idx].name = text_item_string();
        g_fathers[idx].cat = text_item_number();
        g_fathers[idx].weight[0] = text_item_number();
        g_fathers[idx].weight[1] = text_item_number();
        g_fathers[idx].weight[2] = text_item_number();
    }
    if (text_open(0, LIT("COLORS")) == 0) {
        text_get();
        g_colour_table[0] = text_item_number();
        g_colour_table[1] = text_item_number();
        g_colour_table[2] = text_item_number();
        g_colour_table[3] = text_item_number();
        g_colour_table[4] = text_item_number();
        g_colour_table[5] = text_item_number();
        g_colour_table[7] = text_item_number();
        g_colour_table[8] = text_item_number();
        g_colour_table[9] = text_item_number();
    }
    text_open(g_labels_txt, LIT("INFO"));
    for (idx = 0; idx < 4; idx++)
        g_info_label[idx] = text_string();
    text_open(0, LIT_AT("MISC", 0x22b3));
    for (idx = 0; idx < 221; idx++)
        g_misc_words[idx] = text_string();
    text_open(0, LIT("ROUTE"));
    for (idx = 0; idx < 9; idx++)
        g_route_label[idx] = text_string();
    text_open(0, LIT("CMISC"));
    for (idx = 0; idx < 3; idx++)
        g_cmisc_word[idx] = text_string();
    text_open(0, LIT("CTITLE"));
    for (idx = 0; idx < 10; idx++)
        g_ctitle_word[idx] = text_string();
    text_open(0, LIT("CMESSAGE"));
    for (idx = 0; idx < 19; idx++)
        g_colony_message_words[idx] = text_string();
    text_open(0, LIT("EUROLABEL"));
    for (idx = 0; idx < 3; idx++)
        g_eurolabel_word[idx] = text_string();
    text_open(LIT_AT("PEDIA", 0x22ec), LIT("MISCELLANEOUS"));
    text_get();
    g_pedia_count = atoi(g_text_buf);
    for (idx = 0; idx < g_pedia_count; idx++)
        g_pedia_word[idx] = text_string();
}

/* The throne room scene of KingRoom, the king saying msg: nothing when its picture is missing.
 * font is the king's font once loaded, for KingRoom to free. */
static void king_room_scene(int16_t scene, int16_t mode, char *msg, char *pal, char *name, DosFont__v1 *&font)
{
    int16_t c3;
    DosAnim *anim;
    int16_t c1;
    int16_t c2;

    strcpy(name, LIT("KINGLSS"));
    say_number(name, scene);
    if (pic_load_181f_044e(name, g_europe_port, 0, (void *)pal))
        return;
    switch (g_game.player_nation) {
    case NATION_ENGLAND:
        strcpy(name, LIT("ENGLND"));
        break;
    case NATION_FRANCE:
        strcpy(name, LIT("FRANCE"));
        break;
    case NATION_SPAIN:
        strcpy(name, LIT("SPAIN"));
        break;
    case NATION_NETHERLANDS:
        strcpy(name, LIT_AT("DUTCH", 0x230e));
        break;
    }
    say_number(name, scene);
    pool_reset();
    anim = (DosAnim *)(pool_load(name, 0));
    if (anim)
        draw_icon_scaled(1, (IconSheet__v2 *)(anim), &g_europe_port, anim->x, anim->y, 100);
    if (scene == 1) {
        if (mode == 1) {
            strcpy(name, LIT("KING1"));
            force_music(SOUND_MEETKING);
        } else
            strcpy(name, LIT_AT("KINGLOSE", 0x231a));
    } else
        strcpy(name, LIT_AT("KINGWIN", 0x2323));
    pool_reset();
    anim = (DosAnim *)(pool_load(name, 0));
    if (anim)
        draw_icon_scaled(1, (IconSheet__v2 *)(anim), &g_europe_port, anim->x, anim->y, 100);
    clear_screen();
    set_palette((uint8_t *)((void *)pal));
    port_blit(0, 0, 320, g_europe_port, g_screen_port, 200);
    screen_update(0, 0, 0, 0, 320, 200);
    font = (DosFont__v1 *)(ff_load(LIT("FONTKING")));
    g_popup_cur_font__far_DosFont__v1 = font ? font : (DosFont__v1 *)g_font__far_DosFont__v1;
    c1 = g_popup_text_color;
    c2 = g_popup_text_shadow;
    c3 = g_popup_1f52;
    g_popup_text_color = 242;
    g_popup_text_shadow = 47;
    g_popup_1f52 = 0;
    g_popup_flags |= 0x18;
    show_text_dialog(msg);
    g_popup_text_color = c1;
    g_popup_text_shadow = c2;
    g_popup_1f52 = c3;
    clear_screen();
    set_palette((uint8_t *)((void *)mem_far(0xa000fc00)));
}

void KingRoom(int16_t scene, int16_t mode, char *msg)
{
    /* opencol: the wide view: this screen is a page (canvas.h). On the map, g_europe_port is a
     * canvas outside DOS memory, and the throne room's picture loaded into it broke the memory
     * chain (the war's end: won or lost) */
    PageScope page;
    DOS_LOCAL(char, pal, [0x300]);
    DOS_LOCAL(char, name, [20]);
    DosFont__v1 *font;
    int16_t saved;

    font = 0;
    saved = g_water_cycling;
    g_popup_palette = g_water_cycling = 0;
    king_room_scene(scene, mode, msg, pal, name, font);
    if (font)
        Popup_dtor(font);
    g_popup_cur_font__far_DosFont__v1 = g_popup_font__far_DosFont__v1;
    g_popup_palette = 1;
    g_water_cycling = saved;
}

void KingHowdy(void)
{
    DOS_LOCAL(char, buf, [20]);

    strcpy(buf, LIT("VICEROY"));
    if (g_game.player_nation == NATION_NETHERLANDS)
        say_number(buf, 2);
    KingRoom(1, 1, buf);
}

/* opencol: a scenario map's roads and plowed squares (map_layers.h, docs/proposals/mpx-scenario.md)
 * into the feature plane the new world was built with */
static void place_improvements(void)
{
    const uint8_t *im = map_layer_improvements();
    int16_t x, y;

    if (!im)
        return;
    for (y = 0; y < g_map_size.h; y++)
        for (x = 0; x < g_map_size.w; x++)
            *feature_loc(x, y) |= im[(int32_t)y * g_map_size.w + x] & (MAP1_ROAD | MAP1_PLOWED);
}

/* opencol: a scenario map's start year, and each European nation's gold, tax and Founding Fathers
 * where it sets them (map_layers.h, docs/proposals/mpx-scenario.md, step 9). A father it gives is in
 * the nation's Congress from the start, as set_father and give_me_liberty count it; what a father
 * does once when he joins (a frigate, stockades, the natives calmed) has nothing to act on yet. */
static void scenario_start(void)
{
    int16_t nation, f, tax;
    int32_t gold;
    uint32_t fathers;

    if (map_layer_year() > 0)
        g_game.year = (int16_t)map_layer_year();
    for (nation = 0; nation < NATION_EUROPEAN_COUNT; nation++) {
        int set = map_layer_nation(nation, &tax, &gold, &fathers);
        if (!set || g_nation_text[nation].control == CONTROL_DEFEATED)
            continue;
        if (set & MPX_SET_GOLD)
            g_nations[nation].gold = gold;
        if (set & MPX_SET_TAX)
            g_nations[nation].tax = (int8_t)tax;
        if (set & MPX_SET_FATHERS)
            for (f = 0; f < 25; f++)
                if ((fathers >> f) & 1 && !has_father(nation, f)) {
                    set_father(nation, f, 1);
                    g_nations[nation].fathers++;
                    if (g_game.father_owner[f] < 0)
                        g_game.father_owner[f] = (char)nation;
                }
    }
}

/* opencol: a scenario map's units, for the nations in the game, made as the game makes any
 * (create_unit), each with its job; a land unit at sea rides its nation's ship there, sentried in
 * its stack, as a unit that boards one is, while the ship has room (a hold a passenger). A unit
 * the square no longer holds is left out. */
static void place_units(void)
{
    int16_t n = (int16_t)map_layer_units(), i, nation, type, spec, x, y, u;

    for (int pass = 0; pass < 2; pass++) /* the ships first, then who boards them */
        for (i = 0; i < n; i++) {
            map_layer_unit(i, &nation, &type, &spec, &x, &y);
            bool ship = type >= UNIT_SHIP_FIRST && type <= UNIT_SHIP_LAST;
            if (ship != (pass == 0) || g_nation_text[nation].control == CONTROL_DEFEATED || !on_map(x, y))
                continue;
            bool water = terrain_at(x, y) == TERRAIN_OCEAN || terrain_at(x, y) == TERRAIN_SEA_LANE;
            int16_t room = 0, carrier = -1;
            if (ship && !water)
                continue;
            if (water && !ship) { /* the room aboard the nation's ships there: a hold a passenger */
                for (int16_t k = 0; k < g_game.unit_count; k++)
                    if (g_units[k].x == x && g_units[k].y == y && unit_nation(k) == nation) {
                        if (unit_is_ship(k))
                            room += unit_type_of(k).holds, carrier = k;
                        else
                            room--;
                    }
                if (carrier < 0 || room <= 0)
                    continue;
            }
            u = create_unit(type, nation, x, y);
            if (u < 0)
                return;
            if (spec != 0xff)
                g_units[u].spec = (uint8_t)spec;
            if (carrier >= 0)
                g_units[u].orders = ORDERS_SENTRY;
        }
}

int16_t start_new_game(int16_t america)
{
    int16_t r;
    int16_t i;
    int16_t human;
    int16_t nation;
    int16_t id;

    strcpy(g_map_file_name, port_map_file()); /* opencol: its whole name (platform.h) */
    map_layers_clear();     /* opencol: a map's own layers come with its .MPX, below (map_layers.h) */
    side_tables_new_game(); /* opencol: OpenCol's own rows and state, a new game's (tables.h) */
    rules_new_game();       /* opencol: the rule options OPENCOL.INI chose, kept to the end (rules.h) */
    village_notes_clear();  /* opencol: a new game's nations were told nothing yet */
    g_game.america_map = america;
    g_game.game_flags = 0xc600;
    g_game.hint_flags = 0xe;
    r = 1;
    g_sound_music = 1;
    g_sound_event_music = 1;
    g_sound_effects = 1;
    settings_new_game(); /* opencol: the options chosen in the main menu (settings.cpp) */
    g_game.view_override = -1;
    g_game.mother_country_idx = -1;
    g_game.intervention_nation = -1;
    g_game.merc_nation = -1;
    g_game.turn_nation = NATION_ENGLAND;
    g_game.view_nation = NATION_ENGLAND;
    g_game.trade_route_count = 0;
    g_game.reveal_all = 0;
    g_game.tutorial_flags = 0;
    g_game.rebel_sentiment = 0;
    g_game.rebel_step = 0;
    for (i = 0; i < 4; i++)
        g_game.war_started[i] = -1;
    for (i = 0; i < 16; i++)
        g_game.base_sales[i] = rand_range(600, 1000);
    for (i = 0; i < 4; i++) {
        g_game.royal_forces[i] = 0;
        g_game.force[i] = 0;
    }
    memset(g_game.woodcuts_seen, 0, 4);
    if (get_game_options()) {
        if (g_debug_mode == 0 && g_mouse_on)
            mouse_show();
        return r;
    }
    g_game.royal_forces[ROYAL_REGULARS] = (g_game.difficulty << 3) + 15;
    g_game.royal_forces[ROYAL_CAVALRY] = g_game.difficulty * 5 + 5;
    g_game.royal_forces[ROYAL_ARTILLERY] = g_game.difficulty * 6 + 2;
    g_game.royal_forces[ROYAL_MAN_O_WAR] = g_game.difficulty * 3 + 2;
    if (g_debug_mode == 0)
        KingHowdy();
    mouse_hide();
    sound_play(SOUND_MUSIC_HORNPIPE);
    build_check();
    r = 2;
    if (america == 0) {
        g_no_map_file = 1;
        g_map_size.w = g_limits.map_w; /* the original's 58 x 72 (game_limits.h) */
        g_map_size.h = g_limits.map_h;
        g_map_cells = (int32_t)g_map_size.w * g_map_size.h;
    }
    if (map_startup(0)) {
        if (g_debug_mode == 0 && g_mouse_on)
            mouse_show();
        return r;
    }
    build_check();
    if (america != 0) {
        if (load_map_file()) {
            g_exit_value = g_map_load_error;
            if (g_debug_mode == 0 && g_mouse_on)
                mouse_show();
            return r;
        }
        fill_rect(0, 0, g_map_size.w, g_plane0_port, 1, 24);
        fill_rect(0, g_map_size.h - 1, g_map_size.w, g_plane0_port, 1, 24);
        map_layers_load(g_map_file_name); /* opencol: before build_map, which reads the resources */
    }
    build_check();
    random_activate(g_random_seed);
    build_map(america);
    build_check();
    map_init();
    place_improvements(); /* opencol: the map's roads and plowing (map_layers.h) */
    europe_init();
    compute_moves();
    map_analysis();
    build_check();
    memset(g_game.father_owner, -1, 25);
    g_game.year_hi = 0;
    g_game.year_lo = rand_range(1, 8);
    g_game.year = 1492;
    g_game.turn_counter = 0;
    g_game.season = 0;
    g_game.turn_nation = g_game.player_nation;
    g_game.view_nation = g_game.player_nation;
    if (g_game.view_override >= 0)
        g_game.view_nation = g_game.view_override;
    random_activate(g_random_seed);
    for (nation = 0; nation < 4; nation++) {
        if (g_nation_text[nation].control == CONTROL_DEFEATED)
            continue;
        human = nation < 4 && nation_is_human(nation) ? 1 : 0;
        for (i = 0; i < 12; i++)
            g_nations[nation].rel[i] = 0;
        if (map_layer_units_instead(nation)) { /* opencol: the map's units replace these (map_layers.h) */
            g_cursor_x = g_map_center_x = g_nations[nation].start_x;
            g_cursor_y = g_map_center_y = g_nations[nation].start_y;
            g_nation_text[nation].colony_names_used = 0;
            continue;
        }
        id = create_unit(UNIT_CARAVEL, nation, nation - 28, nation - 28);
        g_units[id].orders = ORDERS_NONE;
        g_units[id].dest_x = g_nations[nation].start_x;
        g_units[id].dest_y = g_nations[nation].start_y;
        if (nation == NATION_NETHERLANDS)
            g_units[id].type = UNIT_MERCHANTMAN;
        id = create_unit(UNIT_PIONEERS, nation, nation - 28, nation - 28);
        g_units[id].orders = ORDERS_SENTRY;
        g_units[id].dest_x = g_nations[nation].start_x;
        g_units[id].dest_y = g_nations[nation].start_y;
        if (nation == NATION_FRANCE)
            g_units[id].spec = JOB_PIONEER;
        id = create_unit(UNIT_SOLDIERS, nation, nation - 28, nation - 28);
        g_units[id].orders = ORDERS_SENTRY;
        g_units[id].dest_x = g_nations[nation].start_x;
        g_units[id].dest_y = g_nations[nation].start_y;
        if ((human && g_game.difficulty <= 1) || nation == NATION_SPAIN)
            g_units[id].spec = JOB_SOLDIER;
        g_cursor_x = g_map_center_x = g_nations[nation].start_x;
        g_cursor_y = g_map_center_y = g_nations[nation].start_y;
        g_nation_text[nation].colony_names_used = 0;
    }
    place_units();    /* opencol: the map's own (map_layers.h), before the villages, which keep off them */
    scenario_start(); /* opencol: the map's year and the nations' gold, tax and fathers (map_layers.h) */
    start_indians();
    while (build_check() == 0)
        ;
    pool_setup();
    blank_screen();
    set_palette((uint8_t *)((void *)mem_far(0xa000fc00)));
    if (g_debug_mode == 0 && g_mouse_on)
        mouse_show();
    force_music(SOUND_MUSIC_JINE_THE_CAVALRY);
    r = 0;
    if (g_debug_mode == 0 && g_mouse_on)
        mouse_show();
    return r;
}

void enter_game_screen(void)
{
    clear_screen();
    set_palette((uint8_t *)((void *)mem_far(0xa000fc00)));
    popup_colours_game();
}

void enter_plain_screen(void)
{
    clear_screen();
    popup_colours_plain();
}

/* opencol: its main menu, on BEGINMENU's popup -- New Game (a page of the original's three kinds,
 * Custom Scenario and Back), Load Game, Settings, Map Editor, Hall of Fame, Exit -- answering as
 * the original's menu would: 1-3 a new game, 4 Load, 5 Hall of Fame, 6 the map editor, 7
 * Settings, 0 Exit; and 10 Custom Scenario */
static int16_t begin_menu(char *key)
{
    int16_t sel;

    for (;;) {
        set_version_slots();
        begin_menu_page(1);
        sel = show_text_dialog(key);
        if (sel != BEGIN_NEW_WORLD)
            break;
        set_version_slots();
        begin_menu_page(2);
        sel = show_text_dialog(key);
        if ((sel >= 1 && sel <= 3) || sel == BEGIN_CUSTOM_SCENARIO)
            break;
    }
    begin_menu_page(0);
    return sel == BEGIN_EXIT ? 0 : sel;
}

/* The opening of begin_game: the game the independence won, the debug demo's, or the one the
 * player starts or loads from the menu. 0 when a game is ready, 1 when there is none. */
static int16_t begin_game_choose(GameState &head, char *fn, char *pal)
{
    int16_t sel;
    int16_t retry;
    DosPort scr;
    int16_t pretty;
    int16_t rv;
    int16_t loaded;
    int16_t j;
    int16_t played;            /* opencol: the map editor's Play This Map chose the map, into fn */
    static char stock_map[14]; /* opencol: the America map's name, as the game started with it */

    if (!stock_map[0])
        strcpy(stock_map, g_map_file);
    retry = 1;
    scr.h = 200;
    scr.w = 320;
    scr.bits = (void *)mem_far(0xa0000000);
    begin_game_nop();
    if (g_independence_won) {
        set_mood(MOOD_INDEPENDENCE);
        save_name(fn, 10);
        if (load_game_file(fn) == 0) {
            if (g_mouse_on)
                mouse_show();
            g_game_loaded = 1;
            return 0;
        }
    }
    if (g_debug_mode) {
        save_name(fn, 5);
        if (read_save_header(fn, &head, 0) == 0 && head.year < 1700 && load_game_file(fn) == 0) {
            g_game_loaded = 1;
            return 0;
        }
        if (start_new_game(0))
            return 1;
        j = NATION_ENGLAND;
        do
            g_nation_text[j].control = CONTROL_AI;
        while (++j < 4);
        return 0;
    }
    if (pic_load_181f_044e(LIT("OPENMENU"), g_europe_port, 0, (void *)pal)) {
        port_fill(0, g_europe_port);
        enter_game_screen();
        _fmemcpy((void *)pal, (void *)mem_far(0xa000fc00), 768);
        loaded = 1;
    } else {
        if (g_from_opening)
            port_blit(0, 0, 320, scr, g_europe_port, 176);
        else
            set_palette((uint8_t *)((void *)pal));
        replace_colour(0, 0, 320, g_europe_port, 200, 7, 6);
        replace_colour(0, 0, 320, g_europe_port, 200, 8, 9);
        replace_colour(0, 0, 320, g_europe_port, 200, 15, 14);
        port_blit(0, 0, 320, g_europe_port, g_screen_port, 200);
        screen_update(0, 0, 0, 0, 320, 200);
        set_palette((uint8_t *)((void *)pal));
        loaded = 0;
    }
    sound_control(51);
    set_version_slots();
    if (g_debug_mode == 0 && g_mouse_on)
        mouse_show();
    do {
        if (loaded == 0)
            popup_colours_plain();
        set_version_slots();
        retry = 0;
        /* opencol: Return to Map Editor (human_input.cpp) ran the program again: the editor at
         * once, on the map the game was played on; leaving it shows the main menu */
        played = 0;
        sel = -1;
        if (settings_offered() && port_return_to_editor_wanted() && port_editor_map()) {
            char again[DOS_NAME_MAX];
            snprintf(again, sizeof again, "%s", port_editor_map());
            if (mapedit_open_map(again, fn)) {
                sel = BEGIN_AMERICA;
                played = 1;
            }
        }
        if (sel < 0) {
            if (settings_offered()) /* opencol: its main menu (above); the tests' program has the original's */
                sel = begin_menu(LIT("BEGINMENU"));
            else
                sel = show_text_dialog(LIT("BEGINMENU"));
        }
        /* opencol: the map editor (begin_menu, mapedit_offered). Its Play This Map starts a game
         * in America on the map it saved, as choosing that map there would */
        if (sel == BEGIN_MAP_EDITOR && mapedit_open(fn)) {
            sel = BEGIN_AMERICA;
            played = 1;
        }
        /* opencol: a game from the editor remembers it (Return to Map Editor), any other not */
        if (settings_offered() && sel >= 1 && sel != BEGIN_MAP_EDITOR && sel != BEGIN_SETTINGS)
            port_editor_map_set(played ? fn : nullptr);
        /* opencol: Custom Scenario's map, as the original's America would take one (played) */
        if (sel == BEGIN_CUSTOM_SCENARIO) {
            if (settings_choose_map(fn)) {
                sel = BEGIN_AMERICA;
                played = 1;
            } else
                retry = 1;
        }
        /* opencol: its America is the America map at once, not the original's question (AMERICA) */
        if (settings_offered() && sel == BEGIN_AMERICA && !played) {
            port_map_file_set(stock_map);
            g_custom_map = 0; /* (its villages TRIBE.TXT's, as the original's America) */
            strcpy(fn, stock_map);
            played = 1;
        }
        switch (sel) {
        case BEGIN_NEW_WORLD:
        case BEGIN_AMERICA:
        case BEGIN_CUSTOMIZE:
            for (j = 0; j < 5; j++) {
                if (sel == BEGIN_CUSTOMIZE)
                    g_custom_choice[j] = 1;
                else
                    g_custom_choice[j] = rand_range(0, 3);
            }
            if (sel == BEGIN_CUSTOMIZE && customize())
                retry = 1;
            enter_game_screen();
            if (played) {
                if (strcmp(fn, port_map_file())) {
                    g_custom_map = 1;
                    port_map_file_set(fn); /* opencol: a long name too (platform.h) */
                }
            } else if (sel == BEGIN_AMERICA) {
                rv = show_text_dialog(LIT("AMERICA"));
                if (rv < 1)
                    retry = 1;
                else if (rv > 1) {
                    rv = choose_file(LIT("GAME"), LIT("MAPTOLOAD"), LIT("*.MP"), fn);
                    if (rv < 0)
                        retry = 1;
                    else if (strcmp(fn, port_map_file())) {
                        g_custom_map = 1;
                        port_map_file_set(fn);
                    }
                }
            }
            if (retry == 0 && settings_offered() && sel == BEGIN_AMERICA && map_refused(port_map_file()))
                retry = 1; /* opencol: told, and the main menu again (map_refused) */
            if (retry == 0) {
                rv = start_new_game(sel == BEGIN_AMERICA ? 1 : 0);
                if (rv == 1)
                    retry = 1;
                if (rv > 1)
                    return 1;
            }
            break;
        case BEGIN_LOAD:
            enter_game_screen();
            pretty = load_picture(LIT_AT("WOODPANL", 0x236b), g_europe_port, 0) == 0;
            if (pretty) {
                popup_next_bare();
                port_blit(0, 0, 320, g_europe_port, g_screen_port, 200);
                screen_update(0, 0, 0, 0, 320, 200);
            }
            rv = load_game_dialog();
            if (rv == 0) {
                g_game_loaded = 1;
                if (g_game.game_flags & 1)
                    force_mood(MOOD_INDEPENDENCE);
                else {
                    force_mood(1);
                    set_next_mood(2);
                }
            }
            if (rv == 1)
                retry = 1;
            if (rv > 1)
                return 1;
            break;
        case BEGIN_HALL_OF_FAME:
            retry = 1;
            enter_game_screen();
            HallOfFame(0);
            break;
        case BEGIN_MAP_EDITOR: /* opencol: back from the map editor (above) */
            retry = 1;
            break;
        case BEGIN_SETTINGS: /* opencol: Settings (popups.cpp, settings_offered) */
            retry = 1;
            settings_menu(0);
            break;
        case BEGIN_CUSTOM_SCENARIO: /* opencol: Custom Scenario's list left without a map: back to the menu */
            retry = 1;
            break;
        default:
            return 1;
        }
        if (retry) {
            if (pic_load_181f_044e(LIT("OPENMENU"), g_europe_port, 0, (void *)pal)) {
                port_fill(0, g_europe_port);
                enter_game_screen();
                _fmemcpy((void *)pal, (void *)mem_far(0xa000fc00), 768);
            } else {
                enter_plain_screen();
                set_palette((uint8_t *)((void *)pal));
                replace_colour(0, 0, 320, g_europe_port, 200, 7, 6);
                replace_colour(0, 0, 320, g_europe_port, 200, 8, 9);
                replace_colour(0, 0, 320, g_europe_port, 200, 15, 14);
                port_blit(0, 0, 320, g_europe_port, g_screen_port, 200);
                screen_update(0, 0, 0, 0, 320, 200);
            }
        }
    } while (retry);
    return 0;
}

int16_t begin_game(void)
{
    DOS_LOCAL(GameState, head, );
    DOS_LOCAL(char, fn, [80]);
    int16_t rc;
    DOS_LOCAL(char, pal, [0x300]);

    rc = begin_game_choose(head, fn, pal);
    enter_game_screen();
    return rc;
}

void palette_refresh(void)
{
    DOS_LOCAL(char, pal, [0x300]);

    read_palette((char *)((void *)pal));
    palette_fade_out(0, (char *)((void *)pal));
}

/* game_main between setting the video mode and restoring it: the game's data, fonts, tiles and
 * sound loaded, then the game played. A file or a port that cannot be had sets g_exit_value. */
static void game_run(void)
{
    void *spr;
    void *pic;

    if (load_palette_file(LIT("viceroy.pal"), (void *)mem_far(0xa000fc00))) {
        g_exit_value = EXIT_NO_PALETTE;
        return;
    }
    port_create(&g_slide_port, 32, 32);
    if (g_slide_port.bits == 0) {
        g_exit_value = EXIT_NO_SCREEN_MEMORY;
        return;
    }
    port_create(&g_screen_port, 320, 200);
    if (g_screen_port.bits == 0) {
        g_exit_value = EXIT_NO_SCREEN_MEMORY;
        return;
    }
    port_create(&g_europe_port, 320, 200);
    if (g_europe_port.bits == 0) {
        g_exit_value = EXIT_NO_SCREEN_MEMORY;
        return;
    }
    wide_ports_created(); /* the wide view's canvases (canvas.h) */
    mouse_screen_init();
    port_fill(0, g_screen_port);
    if ((g_popup_font__far_DosFont__v1 = ff_load(LIT("fontintr"))) == 0) {
        g_exit_value = EXIT_NO_FONTINTR;
        return;
    }
    if ((g_font__far_DosFont__v1 = ff_load(LIT("fonttiny"))) == 0) {
        g_exit_value = EXIT_NO_FONTTINY;
        return;
    }
    load_data();
    init_data();
    g_menu_sel_col = g_menu_title_col = g_colour_table[5];
    g_menu_drop_color = g_menu_bar_color = g_colour_table[0];
    g_menu_drop_hi = g_menu_bar_hi = g_colour_table[2];
    g_menu_drop_alt = g_menu_bar_alt = g_colour_table[1];
    popup_font((DosFont *)(g_popup_font__far_DosFont__v1), 4096);
    if (load_terrain_tiles())
        return;
    if ((g_cursor_sprite = sheet_load(LIT("cursor"), 16384)) == 0) {
        g_exit_value = EXIT_NO_CURSOR;
        return;
    }
    if (pool_init()) {
        g_exit_value = EXIT_NO_POOL_MEMORY;
        return;
    }
    if (pool_setup()) {
        g_exit_value = EXIT_NO_POOL_SHEETS;
        return;
    }
    port_create(&g_woodtile_port, 32, 24);
    if (g_woodtile_port.bits == 0) {
        g_exit_value = EXIT_NO_WOODTILE_PORT;
        return;
    }
    port_create(&g_parch_port, 32, 24);
    if (g_woodtile_port.bits == 0) {
        g_exit_value = EXIT_NO_PARCH_PORT;
        return;
    }
    if ((pic = sheet_load(LIT("woodtile"), 16384)) == 0) {
        g_exit_value = EXIT_NO_WOODTILE;
        return;
    }
    draw_icon(1, (IconSheet__v2 *)(pic), &g_woodtile_port, 0, 0);
    Popup_dtor(pic);
    if ((spr = sheet_load(LIT("parch"), 16384)) == 0) {
        g_exit_value = EXIT_NO_PARCH;
        return;
    }
    draw_icon(1, (IconSheet__v2 *)(spr), &g_parch_port, 0, 0);
    Popup_dtor(spr);
    if ((spr = sheet_load(LIT("opentile"), 16384)) == 0) {
        g_exit_value = EXIT_NO_OPENTILE;
        return;
    }
    g_opentile_port.w = 32;
    g_opentile_port.h = 24;
    g_opentile_port.bits = g_slide_port.bits;
    draw_icon(1, (IconSheet__v2 *)(spr), &g_opentile_port, 0, 0);
    Popup_dtor(spr);
    g_popup_tile = (int16_t)mem_near_of(&g_woodtile_port); /* the three hold its DGROUP offset */
    g_menu_tile = &g_woodtile_port;
    g_wood_tile__i16 = g_popup_tile;
    g_parch_tile = (int16_t)mem_near_of(&g_parch_port);
    init_terrain_colours();
    sound_load(LIT("#SOUND.COL"), g_sound_letter, g_snd_260a, g_sound_device, g_snd_260e, g_snd_2610,
               g_snd_2612, g_snd_2614, g_snd_2616);
    if (begin_game() == 0) {
        set_palette((uint8_t *)((void *)mem_far(0xa000fc00)));
        g_game.game_in_progress = 1;
        load_color_cycle();
        cycle_start((g_game.game_flags & 0x100) == 0);
        cycle_install();
        game_loop();
    }
}

void game_main(void)
{
    int16_t saved;
    int16_t mode;

    mode = 0x13;
    dac_calibrate();
    timer_install();
    g_random_seed = random_seed_zero();
    random_seed_now();
    g_event_seed = random_seed_zero();
    random_seed_now();
    g_music_seed = random_seed_zero();
    random_seed_now();
    {
        int32_t t = bios_ticks();
        if (platform_seed() >= 0) /* a pinned seed replaces the low word only, as the tests' original does */
            *(uint16_t *)&g_seed_base = (uint16_t)platform_seed();
        else
            g_seed_base = t;
    }
    set_equip_video(mode);
    if (g_from_opening == 0)
        video_set_mode(mode, mode != 3 ? 1 : 0);
    else
        g_video_mode = mode;
    mouse_init(1, mode);
    game_run();
    sound_shutdown();
    mouse_hide();
    saved = g_video_mode;
    mouse_init(0, 3);
    video_set_mode(3, saved != 3 ? 1 : 0);
    timer_remove();
}
