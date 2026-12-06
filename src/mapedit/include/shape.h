/* shape.h -- opencol: a map's size, chosen for a new map and changed for the map being edited
 * (editor/shape.c; options.h, map_size).
 *
 * A side is MAP_SIDE_MIN to MAP_SIDE_ROOM squares (the game's, map_limits.h): what the player's
 * program opens and plays. A new empty map asks for its width and height with MAPEDIT.TXT's own
 * XS and YS sections, which the 1994 editor had and never showed; Generate random map offers the
 * sizes the game's generator is proven at. Map > Resize Map... gives the map another size, the old
 * map placed in the new one by its edges or centred, the new squares ocean; Undo takes it back. */
#ifndef MAPEDIT_SHAPE_H
#define MAPEDIT_SHAPE_H

/* the sizes Generate random map offers: the New World's 58 x 72 first */
#define SHAPE_PRESETS 5
extern const i16 shape_preset[SHAPE_PRESETS][2];

/* a map of w x h squares can be made (1) or not (0) */
i16 shape_valid(i16 w, i16 h);
/* asks for a new map's width and height (XS, YS), *w and *h offered first; a size that cannot be
 * made says why and asks again. 0 with the size in *w, *h, or 1 when cancelled */
i16 shape_ask_size(i16 *w, i16 *h);
/* the map at w x h, the old map's top left at (dx, dy) in it (either may be negative: cut off),
 * the new squares ocean; the layers moved with it, what falls off dropped. 0, or 1 when the size
 * cannot be made or memory runs out (nothing changed) */
i16 shape_resize(i16 w, i16 h, i16 dx, i16 dy);
/* Map > Resize Map...: asks for the size and where the map stays, takes an undo step, resizes */
void shape_resize_command(void);
/* after the map's size changed (a resize, an undo across one): the cursor and the view on the map,
 * the minimap made again, the screen redrawn */
void shape_changed(void);

#endif
