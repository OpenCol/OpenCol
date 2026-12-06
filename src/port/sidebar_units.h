/* sidebar_units.h -- opencol: the map sidebar's units on the cursor's square as a list that scrolls
 * (scroll_list.h), not cut off at the panel's bottom with "+ More +". status_redraw draws the rows
 * the list shows; the wheel over them scrolls them, a pixel at a time (elsewhere it zooms the map,
 * map_pan.cpp); a slim bar at the panel's edge shows where the view is. Its view goes back to the
 * top when the square, its top unit or its count changes. A click on the sidebar stays the
 * original's (the view mode, the end of the turn), so the bar takes no click. */
#ifndef OPENCOL_SIDEBAR_UNITS_H
#define OPENCOL_SIDEBAR_UNITS_H

#include <stdint.h>

struct ScrollList;

/* the list for count units on square x, y (top its top unit), its rows from top to bottom at
 * left x, w wide, row_h each; kept from the last call while the square and its units are the same */
ScrollList *sidebar_units_list(int square_x, int square_y, int top, int count, int x, int y, int w,
                               int bottom, int row_h);
/* at human_input's loop (map_pan_point): the wheel over the list scrolls it, its glide goes on, the
 * sidebar is drawn again when the view moved; whether the wheel was the list's */
bool sidebar_units_point(void);

#endif
