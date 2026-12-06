/* test_window.cpp -- opencol's window (src/platform/sdl_window.h) for the editor's tests
 * (tests/editor): no window, no events, the original's 320 x 200 screen. The library the tests
 * load (mapedit_test, CMakeLists.txt) links the editor's code and the game's with this in place
 * of the player's window, so the tests call the editor's functions as they call the game's. */
#include "sdl_window.h"

extern "C" int sdl_window_poll(SDL_Event *)
{
    return 0;
}

extern "C" void sdl_window_screen(int *w, int *h)
{
    *w = 320;
    *h = 200;
}

extern "C" void sdl_window_show(const uint32_t *, int, int) {}

extern "C" void sdl_window_point(int wx, int wy, int *x, int *y)
{
    *x = wx;
    *y = wy;
}

extern "C" void sdl_window_warp(int, int) {}

/* the wheel, the middle button and the pointer's edge, as a test sets them */
extern "C" int test_window_wheel, test_window_middle, test_window_edge_dx, test_window_edge_dy;
int test_window_wheel, test_window_middle, test_window_edge_dx, test_window_edge_dy;

extern "C" int sdl_window_wheel(void)
{
    int n = test_window_wheel > 0 ? 1 : test_window_wheel < 0 ? -1 : 0;
    test_window_wheel -= n;
    return n;
}

extern "C" int sdl_window_middle(void)
{
    return test_window_middle;
}

extern "C" int sdl_window_pointer_edge(int *dx, int *dy)
{
    *dx = test_window_edge_dx;
    *dy = test_window_edge_dy;
    return *dx || *dy;
}

extern "C" void sdl_window_wait(uint32_t ms)
{
    SDL_Delay(ms);
}
