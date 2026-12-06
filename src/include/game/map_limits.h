/* map_limits.h -- what a map can be, for the game and the map editor alike (C and C++).
 *
 * A side below the units' off-map markers (UNIT_OFF_MAP_X, 0xE4, and up: Europe, the voyages),
 * each plane 64 KB at most (docs/map-size-plan.md). The game's limits (src/port/game_limits.h)
 * keep a map within these; the editor (src/mapedit/include/map.h) sizes its work by them.
 */
#ifndef MAP_LIMITS_H
#define MAP_LIMITS_H

#define MAP_SIDE_MIN   3
#define MAP_SIDE_ROOM  228
#define MAP_CELLS_ROOM 65535L

#endif
