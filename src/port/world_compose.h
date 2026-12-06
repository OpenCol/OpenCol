/* world_compose.h -- what the window shows over the map's rectangle while the world view is on
 * (world_view.h): each of the game's pixels there by what drew it (canvas.h's tags). The world shows
 * where the map drew; a menu's or popup's pixels stay where the game drew them; anything else the game
 * drew over its map (an effect) is drawn through the camera, where it is in the world. The window
 * (sdl.cpp) draws these layers with the graphics card; the self-test blends the same layers here and
 * checks them (world_view.cpp). */
#ifndef PORT_WORLD_COMPOSE_H
#define PORT_WORLD_COMPOSE_H
#include <stdint.h>

/* how the window shows a game pixel over the map, by its tag */
enum { SHOW_WORLD, SHOW_IN_PLACE, SHOW_THROUGH_CAMERA };
int world_show(uint8_t tag);

/* a layer's pixels: their count, and the rectangle [x0, x1) x [y0, y1) holding them */
struct WorldLayerBox {
    int n, x0, y0, x1, y1;
};
/* The map rectangle's (mx, my, mw, mh) pixels of the game's frame (fw wide) and their tags, as two
 * layers of mw x mh through pal: `in_place`, a menu's and a popup's pixels, drawn where they are;
 * `through`, the other pixels the game drew over its map, drawn through the camera as the game's map
 * rectangle is (world_view_game_rect); 0 elsewhere (see-through). Written only within each layer's box
 * (the window uploads that much). */
void world_layers(const uint8_t *px, const uint8_t *tag, int fw, int mx, int my, int mw, int mh,
                  const uint32_t pal[256], uint32_t *in_place, uint32_t *through, WorldLayerBox *in_place_box,
                  WorldLayerBox *through_box);

/* the square the window draws over the world for the cursor's blink (world_view_cursor): false for
 * none; square (qx, qy) of the world, 16 x 16 pixels, `mask` 1 where see-through */
bool world_blink(int *qx, int *qy, uint8_t px[256], uint8_t mask[256]);

/* The self-test's: the map rectangle as the window shows it through a camera at zoom 1 whose top left
 * is the world's pixel (x0, y0): mw x mh pixels through pal into out, from the world, the sliding
 * unit, the blink and the two layers (the route and the pointer not drawn); `known` 0 past the world's
 * edges where nothing else is drawn. */
void world_compose(const uint8_t *px, const uint8_t *tag, int fw, int mx, int my, int mw, int mh,
                   const uint32_t pal[256], int x0, int y0, uint32_t *out, uint8_t *known);

#endif
