/* scroll_list.cpp -- OpenCol's scrolling list and its bar (scroll_list.h). The bar, at the rows'
 * right edge: an arrow box at each end, the track between them, the thumb as long as the share of
 * the rows shown (never under 8 pixels), placed as the view is. Drawn with frame_rect and fill_rect
 * in two of the screen's colours. The view is a pixel offset that glides to where it is sent. */
#define MSC_IMPL /* the native C library, not the game's */
#include <string.h>
#include <string>
#include <vector>
#include "port.h"
#include "canvas.h"
#include "scroll_list.h"
#include "gfx/gfx.h"

namespace {

enum {
    KEY_UP = 0x148,
    KEY_DOWN = 0x150,
    KEY_PGUP = 0x149,
    KEY_PGDN = 0x151,
    KEY_HOME = 0x147,
    KEY_END = 0x14f
};
const int THUMB_MIN = 8;                 /* the thumb's least length */
const uint64_t GLIDE_US = 120000;        /* a move's glide */
const uint64_t REPEAT_FIRST_US = 350000; /* a held arrow or track: the first repeat */
const uint64_t REPEAT_US = 60000;        /* a held track: the next */
const double ARROW_PX_PER_S = 160;       /* a held arrow's steady scroll */

int clampi(int v, int lo, int hi)
{
    return v < lo ? lo : v > hi ? hi : v;
}

bool has_bar(const ScrollList *s)
{
    return s->count > s->rows;
}

int view_h(const ScrollList *s)
{
    return s->rows * s->row_h;
}

int max_pos(const ScrollList *s)
{
    return max(0, s->count * s->row_h - view_h(s));
}

struct Bar {
    int x, y, h;          /* the whole bar */
    int track_y, track_h; /* between the arrows */
    int thumb_y, thumb_h;
};

bool arrows(const ScrollList *s)
{
    return s->bar_w >= SCROLL_BAR_W;
}

Bar bar_of(const ScrollList *s)
{
    Bar b;
    b.x = s->x + s->w - s->bar_w;
    b.y = s->y;
    b.h = s->clip_h - 1;
    b.track_y = b.y + (arrows(s) ? s->bar_w : 0);
    b.track_h = b.h - (arrows(s) ? 2 * s->bar_w : 0);
    b.thumb_h = has_bar(s) ? max(THUMB_MIN, b.track_h * s->rows / s->count) : b.track_h;
    int top = max_pos(s);
    b.thumb_y = b.track_y + (top > 0 ? (b.track_h - b.thumb_h) * s->pos / top : 0);
    return b;
}

/* the view sent to t: it glides there on the host's clock, or is there at once without one */
void go(ScrollList *s, int t)
{
    t = clampi(t, 0, max_pos(s));
    if (t == s->target)
        return;
    s->from = s->pos;
    s->target = t;
    s->since = backend_now_us();
    if (!backend_realtime())
        s->pos = t;
}

/* the view where its glide is now: an ease-out, fast first */
void glide(ScrollList *s)
{
    if (s->pos == s->target)
        return;
    uint64_t t = backend_now_us() - s->since;
    if (!backend_realtime() || t >= GLIDE_US) {
        s->pos = s->target;
        return;
    }
    double k = (double)t / GLIDE_US;
    k = 1 - (1 - k) * (1 - k);
    s->pos = s->from + (int)((s->target - s->from) * k);
}

/* the view sent so that the chosen row shows whole */
void follow(ScrollList *s)
{
    int top = s->chosen * s->row_h, t = s->target;
    if (top < t)
        t = top;
    if (top + s->row_h > t + view_h(s))
        t = top + s->row_h - view_h(s);
    go(s, t);
}

void choose(ScrollList *s, int chosen)
{
    s->chosen = clampi(chosen, 0, max(0, s->count - 1));
    follow(s);
}

void arrow(int cx, int y, int dir, int colour)
{
    for (int i = 0; i < 4; i++) {
        int row = dir < 0 ? y + i : y + 3 - i;
        fill_rect((int16_t)(cx - i), (int16_t)row, (int16_t)(2 * i + 1), g_screen_port, 1, (char)colour);
    }
}

void bar_draw(const ScrollList *s)
{
    if (!has_bar(s))
        return;
    Bar b = bar_of(s);
    int x1 = b.x + s->bar_w - 1, cx = b.x + s->bar_w / 2;
    /* the track's ground: the page under it, framed */
    frame_rect((int16_t)b.x, (int16_t)b.y, (int16_t)x1, g_screen_port, (int16_t)(b.y + b.h), (char)s->colour);
    if (!arrows(s)) { /* a slim bar: the thumb only, filled */
        fill_rect((int16_t)(b.x + 1), (int16_t)b.thumb_y, (int16_t)(s->bar_w - 2), g_screen_port,
                  (int16_t)b.thumb_h, (char)s->light);
        return;
    }
    /* the arrows' boxes, an arrow lit only when the view can move that way */
    frame_rect((int16_t)b.x, (int16_t)b.y, (int16_t)x1, g_screen_port, (int16_t)(b.track_y - 1),
               (char)s->colour);
    frame_rect((int16_t)b.x, (int16_t)(b.track_y + b.track_h), (int16_t)x1, g_screen_port,
               (int16_t)(b.y + b.h), (char)s->colour);
    arrow(cx, b.y + 2, -1, s->pos > 0 ? s->light : s->dim);
    arrow(cx, b.track_y + b.track_h + 2, 1, s->pos < max_pos(s) ? s->light : s->dim);
    /* the thumb: filled, its edge lit */
    fill_rect((int16_t)(b.x + 1), (int16_t)b.thumb_y, (int16_t)(s->bar_w - 2), g_screen_port,
              (int16_t)b.thumb_h, (char)s->colour);
    frame_rect((int16_t)(b.x + 2), (int16_t)(b.thumb_y + 1), (int16_t)(x1 - 2), g_screen_port,
               (int16_t)(b.thumb_y + b.thumb_h - 2), (char)s->light);
}

/* the screen port's pixels, row by row: a canvas's, or the DOS bitmap's */
uint8_t *screen_pixels(int *w, int *h)
{
    if (Canvas *c = canvas_of(g_screen_port)) {
        *w = c->w, *h = c->h;
        return c->px;
    }
    *w = g_screen_port.w, *h = g_screen_port.h;
    return (uint8_t *)g_screen_port.bits.get();
}

} // namespace

void scroll_list_init(ScrollList *s, int count, int rows, int x, int y, int w, int row_h)
{
    *s = ScrollList{};
    s->count = count;
    s->rows = rows;
    s->x = x, s->y = y, s->w = w, s->row_h = row_h;
    s->clip_h = rows * row_h;
    s->cursor = true;
    s->colour = 119;
    s->light = 146;
    s->dim = 119;
    s->bar_w = SCROLL_BAR_W;
    s->grab = -1;
}

void scroll_list_set_count(ScrollList *s, int count)
{
    s->count = count;
    s->chosen = s->pos = s->target = s->from = 0;
}

int scroll_list_text_w(const ScrollList *s)
{
    return has_bar(s) ? s->w - s->bar_w - 2 : s->w;
}

int scroll_list_first(const ScrollList *s)
{
    return s->pos / s->row_h;
}

int scroll_list_row_at(const ScrollList *s, int px, int py)
{
    if (px < s->x || px >= s->x + scroll_list_text_w(s) || py < s->y || py >= s->y + s->clip_h)
        return -1;
    int i = (py - s->y + s->pos) / s->row_h;
    return i < s->count ? i : -1;
}

bool scroll_list_moving(const ScrollList *s)
{
    return s->pos != s->target;
}

void scroll_list_keep(ScrollList *s)
{
    int w, h;
    uint8_t *px = screen_pixels(&w, &h);
    s->page.assign(px, px + (size_t)w * h);
}

void scroll_list_draw(const ScrollList *s, void (*row)(int i, int y, void *ctx), void *ctx)
{
    int w, h;
    uint8_t *px = screen_pixels(&w, &h);
    bool kept = s->page.size() == (size_t)w * h;
    if (kept)
        memcpy(px, s->page.data(), s->page.size());
    for (int i = scroll_list_first(s); i < s->count && i * s->row_h - s->pos < s->clip_h; i++)
        row(i, s->y + i * s->row_h - s->pos, ctx);
    if (kept) { /* the page back over what the rows spilled above and below their area */
        int top = clampi(s->y, 0, h), bottom = clampi(s->y + s->clip_h, 0, h);
        memcpy(px, s->page.data(), (size_t)w * top);
        memcpy(px + (size_t)w * bottom, s->page.data() + (size_t)w * bottom, (size_t)w * (h - bottom));
        if (has_bar(s)) { /* and under the bar: its track shows the page, not the rows */
            int bx = clampi(s->x + s->w - s->bar_w, 0, w), bw = clampi(s->bar_w, 0, w - bx);
            for (int y = top; y < bottom; y++)
                memcpy(px + (size_t)w * y + bx, s->page.data() + (size_t)w * y + bx, (size_t)bw);
        }
    }
    bar_draw(s);
}

bool scroll_list_wheel(ScrollList *s)
{
    /* the wheel, and a trackpad: the view by pixels (the fractions kept), the choice left where it is */
    float turned = backend_wheel_amount();
    if (turned == 0)
        return false;
    s->carry -= turned * settings_list_wheel();
    int px = (int)s->carry;
    s->carry -= px;
    if (px)
        go(s, s->target + px);
    return true;
}

bool scroll_list_glide(ScrollList *s)
{
    int pos = s->pos;
    glide(s);
    return s->pos != pos;
}

int scroll_list_input(ScrollList *s, int key)
{
    int pos = s->pos, chosen = s->chosen, r = 0;
    int page = view_h(s);
    switch (key) {
    case KEY_UP:
        if (s->cursor)
            choose(s, s->chosen - 1);
        else /* the row above the view's top */
            go(s, ((s->target + s->row_h - 1) / s->row_h - 1) * s->row_h);
        r |= SCROLL_KEY;
        break;
    case KEY_DOWN:
        if (s->cursor)
            choose(s, s->chosen + 1);
        else
            go(s, (s->target / s->row_h + 1) * s->row_h);
        r |= SCROLL_KEY;
        break;
    case KEY_PGUP:
        go(s, s->target - page);
        if (s->cursor)
            choose(s, s->chosen - s->rows);
        r |= SCROLL_KEY;
        break;
    case KEY_PGDN:
        go(s, s->target + page);
        if (s->cursor)
            choose(s, s->chosen + s->rows);
        r |= SCROLL_KEY;
        break;
    case KEY_HOME:
        go(s, 0);
        if (s->cursor)
            choose(s, 0);
        r |= SCROLL_KEY;
        break;
    case KEY_END:
        go(s, max_pos(s));
        if (s->cursor)
            choose(s, s->count - 1);
        r |= SCROLL_KEY;
        break;
    }
    scroll_list_wheel(s);

    if (has_bar(s)) {
        Bar b = bar_of(s);
        uint64_t now = backend_now_us();
        int px = g_mouse_x, py = g_mouse_y;
        bool in = px >= b.x && px < b.x + s->bar_w && py >= b.y && py <= b.y + b.h;
        if (g_mouse_pressed && in) {
            s->on_bar = true;
            if (py < b.track_y)
                s->held = -1;
            else if (py >= b.track_y + b.track_h)
                s->held = 1;
            else if (py < b.thumb_y)
                s->held = -2;
            else if (py >= b.thumb_y + b.thumb_h)
                s->held = 2;
            else
                s->grab = py - b.thumb_y;
            if (s->held)
                go(s, s->target + (s->held == -1 || s->held == 1 ? s->held * s->row_h : s->held / 2 * page));
            s->next = s->last = now + REPEAT_FIRST_US;
            s->carry = 0;
        } else if (g_mouse_buttons && (s->held == -1 || s->held == 1) && now >= s->next) {
            /* an arrow held: the view scrolls on steadily, a pixel at a time, from where it glided to */
            s->carry += ARROW_PX_PER_S * (double)(now - s->last) / 1e6;
            s->last = now;
            int px = (int)s->carry;
            s->carry -= px;
            if (px)
                s->pos = s->target = clampi(s->target + s->held * px, 0, max_pos(s));
        } else if (g_mouse_buttons && s->held && now >= s->next) {
            /* the track held: a window again, until the thumb reaches the pointer */
            if (s->held < 0 ? py < b.thumb_y : py >= b.thumb_y + b.thumb_h)
                go(s, s->target + s->held / 2 * page);
            s->next = now + REPEAT_US;
        }
        if (g_mouse_buttons && s->grab >= 0 && b.track_h > b.thumb_h) {
            /* the thumb dragged: the view follows the pointer at once */
            int dy = py - s->grab - b.track_y;
            s->pos = s->target = clampi(dy * max_pos(s) / (b.track_h - b.thumb_h), 0, max_pos(s));
        }
    }
    glide(s);
    if (s->on_bar)
        r |= SCROLL_MOUSE;
    if (!g_mouse_buttons)
        s->on_bar = false, s->grab = -1, s->held = 0;
    if (s->pos != pos || s->chosen != chosen)
        r |= SCROLL_MOVED;
    return r;
}
