/* sidebar_units.cpp -- opencol: the map sidebar's unit list that scrolls (sidebar_units.h). */
#define MSC_IMPL /* the native C library, not the game's */
#include <string>
#include <vector>
#include "port.h"
#include "canvas.h"
#include "scroll_list.h"
#include "sidebar_units.h"
#include "view/view.h"

namespace {

const int BAR_W = 5; /* a slim bar: the panel's text runs to its edge */

ScrollList s_list;
bool s_valid;
int s_key[4]; /* the square, its top unit, its count */

} // namespace

ScrollList *sidebar_units_list(int square_x, int square_y, int top, int count, int x, int y, int w,
                               int bottom, int row_h)
{
    int key[4] = {square_x, square_y, top, count};
    bool same = s_valid && !memcmp(key, s_key, sizeof key);
    int pos = s_list.pos, target = s_list.target, from = s_list.from;
    uint64_t since = s_list.since;
    int clip = max(row_h, bottom - y);
    scroll_list_init(&s_list, count, clip / row_h, x, y, w, row_h);
    s_list.clip_h = clip;
    s_list.cursor = false;
    s_list.bar_w = BAR_W;
    s_list.colour = s_list.dim = 0;   /* the panel's ink */
    s_list.light = g_colour_table[6]; /* the units' lines' colour */
    if (same) {                       /* the same units: the view where it was */
        int top_px = max(0, count * row_h - (clip / row_h) * row_h);
        s_list.pos = pos < top_px ? pos : top_px;
        s_list.target = target < top_px ? target : top_px;
        s_list.from = from, s_list.since = since;
    }
    memcpy(s_key, key, sizeof key);
    s_valid = true;
    return &s_list;
}

bool sidebar_units_point(void)
{
    if (!s_valid || s_list.count * s_list.row_h <= s_list.clip_h)
        return false;
    bool over = g_mouse_x >= s_list.x && g_mouse_x < s_list.x + s_list.w && g_mouse_y >= s_list.y
        && g_mouse_y < s_list.y + s_list.clip_h;
    bool turned = over && scroll_list_wheel(&s_list);
    if (scroll_list_glide(&s_list) || turned)
        status_redraw(1, 0);
    return turned;
}
