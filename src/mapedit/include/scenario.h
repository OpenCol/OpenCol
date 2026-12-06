/* scenario.h -- opencol: the Place menu's scenario layers, Roads and Units (editor/scenario.c;
 * docs/proposals/mpx-scenario.md, step 8; the .MPX's IMPR and UNIT chunks, src/port/mpx.h).
 *
 * Roads paints the feature plane's own road and plowed bits (MAP1_ROAD, MAP1_PLOWED), which the
 * game's renderer already draws and the undo history already keeps; a new game keeps them (IMPR).
 * Units places the European nations' units, each with its job; each nation's placed units replace
 * its standard start or come as well. layers.c hands these two layers here. */
#ifndef MAPEDIT_SCENARIO_H
#define MAPEDIT_SCENARIO_H

extern i16 sc_road;      /* the Roads layer places a road (0) or plowing (1) */
extern i16 sc_unit_type; /* the Units layer places this type (units.h) */
extern i16 sc_unit_spec; /* with this job (jobs.h), or 0xff: as the game makes it */

void sc_reset(void);
/* the loaded map's (an MpxLayers, or 0), and the layers to save into one (its buffers the editor's) */
void sc_load(const void *layers);
void sc_for_save(void *layers);
/* the layer at (x, y): as mxl_place (1 changed, 0 not, -1 refused with mxl_refusal) */
i16 sc_place(i16 layer, i16 x, i16 y, i16 remove);
void sc_info(i16 layer, i16 x, i16 *y);
i16 sc_click_panel(i16 layer, i16 y);
void sc_step(i16 layer, i16 step);
void sc_clear(i16 layer);
/* the undo history's copy */
u32 sc_snapshot_size(void);
void sc_snapshot(u8 *buf);
void sc_restore(const u8 *buf);
void sc_resize(i16 ow, i16 oh, i16 dx, i16 dy);
i16 sc_checks(char lines[][64], i16 max);
/* the units' mark on a square, into its pixels (sq): 1 when it has one */
i16 sc_has_mark(i16 x, i16 y);
void sc_mark(i16 x, i16 y, DosPort *sq);
/* Place > Start Year... and Place > Nations... (step 9): the year the game starts in, and what each
 * European nation starts with -- its gold, its tax, the Founding Fathers in its Congress -- where
 * the scenario sets them (the rest the new game's) */
void sc_year_command(void);
void sc_nations_command(void);
/* the year (0: the game's), and a nation's: MPX_SET_* in the result (mpx.h) */
i16 sc_year(void);
i16 sc_nation(i16 nation, i16 *tax, i32 *gold, u32 *fathers);

/* placed units: how many, and on a square */
i16 sc_units(void);
i16 sc_units_at(i16 x, i16 y);

#endif
