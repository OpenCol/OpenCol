/* layers.h -- opencol: what a map places beyond its terrain, and the editor's Place menu
 * (editor/layers.c; docs/proposals/mpx-editor.md; the .MPX's RSRC, RUMR, STRT and VILL chunks,
 * src/port/mpx.h).
 *
 * The map is painted in one layer at a time: Terrain (the editor's own painting), Resources,
 * Rumours, Villages and Start Squares. The terrain is always drawn; the current layer's marks
 * over it, or every layer's with Show All Layers. Shift-Left places, Shift-Right takes away. */
#ifndef MAPEDIT_LAYERS_H
#define MAPEDIT_LAYERS_H

enum { MXL_TERRAIN, MXL_RESOURCES, MXL_RUMOURS, MXL_VILLAGES, MXL_STARTS, MXL_ROADS, MXL_UNITS, MXL_LAYERS };
/* (Roads and Units: the scenario's, editor/scenario.c) */

extern i16 mxl_layer;    /* the layer being painted */
extern i16 mxl_show_all; /* every layer's marks, not only the current one's: 1 at first */
extern i16 mxl_tribe;    /* the tribe the Villages layer places, 0-7 */
extern i16 mxl_nation;   /* the nation the Start Squares layer places, 0-3 */

/* a new map, or one loaded: no layers (then mxl_load gives the loaded map's) */
void mxl_reset(void);
/* the loaded map's layers: an .MPX's (as mpx_read_layers gives them, or 0), and the villages'
 * .MPP text (or 0), which is shown as villages until the Villages layer is first edited */
void mxl_load(const void *layers, const char *mpp, u32 mpp_len);
/* the layers to save, as an MpxLayers (src/port/mpx.h) whose buffers stay the editor's; *mpp_text
 * is the .MPP's text to keep, or 0 when the villages are saved exactly */
void mxl_for_save(void *layers, char **mpp_text, u32 *mpp_len);

/* a placed village on the square (1) or not; a European nation's name, as NAMES.TXT has it */
i16 mxl_village_here(i16 x, i16 y);
const char *mxl_nation_name(i16 nation);

/* the square's placed resource or rumour: 0 or 1, or -1 when that layer is not shown (or the map
 * has none) */
i16 mxl_shown(i16 layer, i16 x, i16 y);
/* the layer's plane (map_file.w * map_file.h bytes, 1 placed) when it is shown, else 0: what the
 * game's renderer draws (src/port/map_api.h) */
const u8 *mxl_plane_shown(i16 layer);
/* the villages' and starts' marks on a square, drawn into scr_orig at its centre column and
 * bottom row, clipped to the square (the icons are wider than a square; the next square's
 * terrain covered them when each square was drawn with its marks) */
void mxl_draw_square(i16 x, i16 y, i16 cx, i16 by);

/* the current layer at (x, y): place (remove 0) or take away (remove 1). Returns 1 when the map
 * changed (redrawn), 0 when not, -1 when the square refuses it (mxl_refusal says why) */
i16 mxl_place(i16 x, i16 y, i16 remove);
/* why the last mxl_place refused, for the panel, or "" */
extern char mxl_refusal[64];
/* the layer that paints across squares in one stroke (Resources, Rumours), not one per click */
i16 mxl_strokes(void);

/* the Place menu's commands: a layer chosen (0-4), From a Seed..., Clear Layer..., Show All
 * Layers, the next tribe or nation (step +1 or -1: the keys + and -); each redraws what it changed */
void mxl_choose(i16 layer);
void mxl_from_seed(void);
/* From a Seed's layers, without its popup: the resources and rumours the game places from `seed`
 * on this map */
void mxl_seed(i16 seed);
void mxl_clear(void);
void mxl_toggle_all(void);
void mxl_step(i16 step);
/* a click on the info window's list at row y (the screen's): the tribe or nation there. 1 when it
 * chose one */
i16 mxl_click_panel(i16 y);
/* the info window's lines for the current layer, from (x, *y), when it is not Terrain */
void mxl_info(i16 x, i16 *y);

/* the map was resized from ow x oh to map_file's size, its old top left at (dx, dy) (shape.h): the
 * layers move with it, what falls off the map dropped */
void mxl_resize(i16 ow, i16 oh, i16 dx, i16 dy);

/* the undo history's copy of the layers: its size, taking it, putting it back, comparing */
u32 mxl_snapshot_size(void);
void mxl_snapshot(u8 *buf);
void mxl_restore(const u8 *buf);
i16 mxl_same(const u8 *buf);

/* the checks before saving: each problem as a line (at most n of 64 characters); their number */
i16 mxl_checks(char lines[][64], i16 n);

#endif
