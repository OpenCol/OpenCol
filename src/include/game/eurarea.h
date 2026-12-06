/* eurarea.h -- where the mouse is on the Europe screen, what it drags, and the Tab selection.
 *
 * ONE GLOBAL HOLDS AN AREA AND A DRAG. europe_mouse stores europe_mouse_area() in g_drag_mode on
 * each press; the drag starters then overwrite it with a kind no box uses: a ship in port, a ship
 * at sea, goods (europe_pick_goods). Each box is named by the rectangle europe_mouse_area tests and
 * what is drawn there -- by its label, not its drawing function's name: europe_draw_inbound draws
 * "Bound for", europe_draw_outbound "Expected soon". EAREA_NOWHERE is also written to cancel a
 * press; 6, 7, 12-14 never occur.
 *
 * ESEL_* is the Tab selection (g_selection_kind), another value space: 2 is the docks there,
 * EAREA_DOCKS is 4. The colony screen's areas are colarea.h's, different again.
 */
#ifndef EURAREA_H
#define EURAREA_H

#define EAREA_MARKET        0  /* the market strip */
#define EAREA_SHIPS         1  /* ships in port and their holds */
#define EAREA_BOUND_FOR     2  /* the "Bound for <country>" box */
#define EAREA_EXPECTED_SOON 3  /* the "Expected soon" box */
#define EAREA_DOCKS         4  /* land units on the docks */
#define EAREA_BUTTONS       5  /* the three buttons (recruit, purchase, train) */
#define EDRAG_PORT_SHIP     8  /* dragging a ship in port */
#define EDRAG_TRANSIT_SHIP  9  /* dragging a ship at sea */
#define EDRAG_GOODS         10 /* dragging goods */
#define EAREA_EXIT          11 /* the "Exit" label */
#define EAREA_NOWHERE       15 /* outside every box, or a press cancelled */

#define ESEL_MARKET    0 /* the selected market goods */
#define ESEL_SHIP      1 /* the selected ship in port */
#define ESEL_DOCK_UNIT 2 /* the selected unit on the docks */
#define ESEL_COUNT     3 /* Tab wraps here */

#endif
