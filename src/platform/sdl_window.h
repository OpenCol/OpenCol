/* sdl_window.h -- opencol's window (sdl.cpp), lent to another program that runs in it: the map
 * editor (src/mapedit/host.cpp). While it shows its own frames the game's are not shown; the
 * window keeps its size, its scaling and its full screen (F11, Alt+Enter). */
#ifndef PLATFORM_SDL_WINDOW_H
#define PLATFORM_SDL_WINDOW_H
#include <stdint.h>
#include <SDL3/SDL.h>

extern "C" {
/* the next event for the other program, or 0; the window's own (full screen, a redraw) are
 * handled here */
int sdl_window_poll(SDL_Event *e);
/* the screen the other program should have: the game's (the wide view's canvas), else 320x200 */
void sdl_window_screen(int *w, int *h);
/* a w x h frame (0xAARRGGBB), shown as the game's are; nullptr: the game's again */
void sdl_window_show(const uint32_t *argb, int w, int h);
/* a point of the window (its event coordinates) on the last frame's screen, clamped */
void sdl_window_point(int wx, int wy, int *x, int *y);
/* the wheel's turns since the last call, a notch at a time (positive away from the player); the
 * middle button held; the pointer resting at the window's edge (its direction in *dx, *dy), as
 * the game's map scrolling has them (src/port/map_pan.cpp) */
int sdl_window_wheel(void);
int sdl_window_middle(void);
int sdl_window_pointer_edge(int *dx, int *dy);
/* the host's mouse pointer to a point of that screen */
void sdl_window_warp(int x, int y);
/* the other program waits ms: the host's loop runs meanwhile (the game's fiber yields) */
void sdl_window_wait(uint32_t ms);
}
#endif
