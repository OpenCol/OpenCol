/* checks.c -- the checks before saving (port: options.h, save_checks).
 *
 * The game does not play a map from the editor exactly as it was drawn. When it starts a game
 * on one, it makes the two outermost columns on each side sea lane and the top and bottom rows
 * arctic, numbers the continents again and clears the feature plane. The editor's help adds
 * that rivers must be at least two squares long. Before a save, save_checks_pass runs Find
 * Continents (so the saved map has its continents numbered, as the help asks) and looks for:
 *   - a map with no land;
 *   - land in the columns next to the left and right edges, which the game makes sea lane;
 *   - a river square with no river in any of the eight squares around it.
 * What it finds is listed in one popup that asks whether to save anyway. Find Continents's own
 * warnings (more than 15 land masses or seas) are not among them: the game's New World
 * generator makes such maps as a matter of course (its lakes are seas); Map > Find Continents
 * still gives them.
 */
#include "msc.h"
#pragma pack(2)   /* records packed on 2-byte boundaries, as the 1994 compiler did */
#include "checks.h"
#include "game.h"
#include "map.h"
#include "mem.h"
#include "options.h"
#include "popup.h"
#include "terrain.h"
#include "layers.h" /* opencol: the layers' checks */
#include "../../port/i18n.h" /* opencol: its words */

/* land: anything but ocean and sea lane (hills and mountains are always land) */
static i16 is_land(u8 b)
{
    return (b & MAP0_HILLY) || (b & MAP0_TERRAIN_MASK) < TERRAIN_OCEAN;
}

static i16 has_river(i16 x, i16 y)
{
    return x >= 0 && y >= 0 && x < map_file.w && y < map_file.h && (map_get(x, y) & MAP0_RIVER);
}

i16 save_checks_pass(void)
{
    static char lines[6][0x80];
    static char layer_lines[4][0x44];
    char found[4][64];
    char *text[12];
    static char *items[] = {0, 0, 0};
    static char title[64];
    i16 n = 0, edge = 0, lone = 0, x, y;
    i32 land = 0; /* opencol: a big map's squares pass 32,767 */
    u8 b;

    if (!editor_options.save_checks)
        return 1;
    items[0] = (char *)tr("editor.check.save_anyway");
    items[1] = (char *)tr("editor.check.do_not_save");
    map_find_continents(); /* opencol: the game's own, needing no scratch block of the editor's */
    for (y = 1; y < map_file.h - 1; y++)
        for (x = 1; x < map_file.w - 1; x++) {
            b = map_get(x, y);
            if (is_land(b)) {
                land++;
                if (x == 1 || x == map_file.w - 2)
                    edge++;
            }
            if ((b & MAP0_RIVER) && !has_river(x - 1, y - 1) && !has_river(x, y - 1) && !has_river(x + 1, y - 1)
                && !has_river(x - 1, y) && !has_river(x + 1, y) && !has_river(x - 1, y + 1)
                && !has_river(x, y + 1) && !has_river(x + 1, y + 1))
                lone++;
        }
    msc_sprintf(title, "^^{%s}", tr("editor.check.title"));
    text[n++] = title;
    if (land == 0) {
        msc_sprintf(lines[n], "^%s", tr("editor.check.no_land"));
        text[n] = lines[n], n++;
    }
    if (edge) {
        lines[n][0] = '^';
        trf_n(lines[n] + 1, sizeof lines[n] - 1, "editor.check.edge_land", edge, edge);
        text[n] = lines[n], n++;
    }
    if (lone) {
        lines[n][0] = '^';
        trf_n(lines[n] + 1, sizeof lines[n] - 1, "editor.check.lone_river", lone, lone);
        text[n] = lines[n], n++;
    }
    for (x = 0, y = mxl_checks(found, 4); x < y; x++) { /* opencol: the layers (layers.h) */
        msc_sprintf(layer_lines[x], "^%s.", found[x]);
        text[n++] = layer_lines[x];
    }
    if (n == 1)
        return 1;
    text[n++] = "";
    text[n] = 0;
    return popup_lines(220, text, items, 2) == 1;
}
