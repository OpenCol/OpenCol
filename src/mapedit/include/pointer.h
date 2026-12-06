/* pointer.h -- opencol: the mouse past the 1994 editor's two buttons (editor/pointer.c; options.h:
 * wheel_zoom, middle_drag, edge_scroll, click_paint).
 *
 * The wheel zooms the view, the square under the pointer kept under it; the middle button held
 * drags the map, a square for each square the pointer moves, and a middle click (no drag) centres
 * the view there; the pointer resting at the window's edge scrolls it, a square at a time. The
 * view moves as a click on the minimap moves it (set_center). With Paint Without Shift (Map menu)
 * a click paints and a right click picks up, as Shift with a click does. */
#ifndef MAPEDIT_POINTER_H
#define MAPEDIT_POINTER_H

/* each pass of the editor's loop, with no key and no menu: the wheel, the middle button and the
 * edge. 1 when it moved or zoomed the view */
i16 pointer_point(void);
/* the wheel turned n notches (positive away from the player: zoom in), the pointer at the
 * screen's (x, y) */
void pointer_zoom(i16 n, i16 x, i16 y);
/* a stroke on the map paints as with Shift held */
i16 pointer_paints(void);
/* Map > Paint Without Shift: on or off, the panel redrawn */
void pointer_toggle_paint(void);
/* a panel's "Shift-..." words as the mouse has them: without "Shift-" while a click paints */
const char *pointer_words(const char *s);

#endif
