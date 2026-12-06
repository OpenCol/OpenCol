/* colarea.h -- the colony screen's mouse areas and drags, the panel with the keyboard, and what
 * the panel beside the mode buttons shows.
 *
 * colony_mouse stores colony_mouse_area() in g_colony_drag_mode on each press; drag_colonist and
 * drag_goods overwrite it with CDRAG_*. Areas are named by their rectangle and the colony_mouse_*
 * function colony_mouse's switch sends them to. CAREA_NOWHERE is also written to cancel a press;
 * 11-19 never occur. (g_drag_moved receives the press's area too, and is tested against 0 as a
 * truth value: it has no family.)
 *
 * CPANEL_* (g_panel_mode) is the panel Tab gives the keyboard, another value space: the map is 0
 * there and 1 as an area. CMODE_* (g_colony_mode) picks what draw_miscellaneous shows;
 * possible_popup's `remember` reopens the colony in one.
 */
#ifndef COLAREA_H
#define COLAREA_H

#define CAREA_COLONISTS 0  /* the population row */
#define CAREA_MAP       1  /* the colony's radius map */
#define CAREA_BUILDINGS 2  /* the buildings */
#define CAREA_MODES     3  /* the three view-mode buttons */
#define CAREA_MISC      4  /* the panel g_colony_mode fills */
#define CAREA_MARKET    5  /* the market strip */
#define CDRAG_COLONIST  6  /* dragging a colonist: dropped on 0, 1 or 2 only */
#define CDRAG_GOODS     7  /* dragging goods: dropped on 5 or 8 only */
#define CAREA_SHIPS     8  /* ships in the colony's port */
#define CAREA_EXIT      9  /* the "Exit" label */
#define CAREA_TITLE     10 /* the title bar: rename the colony */
#define CAREA_NOWHERE   20 /* outside every area, or a press cancelled */

#define CPANEL_MAP       0 /* the map's tile cursor */
#define CPANEL_COLONISTS 1 /* the colonist row */
#define CPANEL_SHIPS     2 /* ships in port */
#define CPANEL_UNITS     3 /* units on the colony's square (the misc panel) */
#define CPANEL_MARKET    4 /* the market */
#define CPANEL_COUNT     5 /* Tab wraps here */

#define CMODE_GOODS    0 /* the goods the colony makes */
#define CMODE_UNITS    1 /* the units on the colony's square */
#define CMODE_BUILDING 2 /* the construction: hammers, buy, change */

#endif
