/* continents.c -- Find Continents: the map's land and water regions numbered (1-15) into the
 * continent plane. opencol: by the game's own code (src/game/map/continents.cpp, through
 * src/port/map_api.h: docs/editor-plan.md), on the editor's planes; region_size takes the land
 * regions' squares, at most 32,767. */
#include <string.h>
#include "msc.h"
#pragma pack(2)   /* 2-byte record packing, as in 1994: the file formats depend on it */
#include "font.h"
#include "game.h"
#include "menu.h"
#include "popup.h"
#include "sprite.h"
#include "buffer.h"
#include "keys.h"
#include "loader.h"
#include "map.h"
#include "mapedit.h"
#include "units.h"
#include "records.h"
#include "../../port/map_api.h" /* opencol: the game's map code */


/* Numbers the water regions, then the land regions, into the continent plane, and copies the
 * land regions' sizes to region_size[0..15]. The whole plane is cleared first, so every owner
 * nibble becomes 0. Returns bit 0 set when there were more than 15 land masses and bit 1 when
 * there were more than 15 seas; the extra regions all get number 15.
 *
 * The labelling scan runs down the rows and, within a row, from right to left. A square joins
 * the region of the square scanned just before it and of the three squares above it
 * (diagonals connect); when two regions meet, the higher number is relabelled as the lower
 * and its size added in. A square that joins nothing opens a new region, the lowest free
 * number. Then a second scan, left to right, keeps numbers 1-15 and gives each region above
 * 15 the lowest free number.
 *
 * Quirks of the original, kept: the run carries over from the end of one row (its leftmost
 * square) to the start of the next (its rightmost), so those two squares count as touching. A
 * land region opened in the top or bottom playable row starts its number search above 16, so
 * an arctic strip touching no other land is numbered after the rest. If 16383 labels were
 * ever in use at once the scan would print "Bachunga" and wait for a key; with at most 12000
 * squares it cannot happen (opencol: nor on 228 x 228, which holds at most 114 x 114 regions
 * apart, diagonals touching). */
i16 map_find_continents(void)
{
    i16 overflow;

    /* opencol: the game's own numbering (map_api.h, docs/editor-plan.md), on the editor's planes */
    map_api_planes(map, feature, continent, site, map_file.w, map_file.h);
    overflow = map_api_find_continents(region_size);
    load_main_sprites();
    return overflow;
}

