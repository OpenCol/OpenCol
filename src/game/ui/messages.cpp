/* ui/messages.cpp -- the message line.
 *
 * From decomp/src/root_0009. */
#include "port.h"
#include "ui/ui.h"
#include "data/data.h"
#include "gfx/gfx.h"
#include "lib/lib.h"

void message_colors(int16_t kind, int16_t *fg, int16_t *bg)
{
    switch (kind) {
    default:
        *fg = 68;
        break;
    case 1:
        *fg = 149;
        break;
    case 2:
        *fg = 149;
        break;
    case 3:
        *fg = 12;
        break;
    }
    *bg = 34;
}

void message_wait(void)
{
    int32_t t;
    DOS_LOCAL(int16_t, u, );
    DOS_LOCAL(int16_t, v, );

    if (g_msg_active && !g_dragging) {
        t = get_ticks();
        t = min(t + 30, g_msg_due);
        do {
            /* wait for a key, a click or the time */
        } while ((key_ready() == 0 && mouse_read(&v, &u) == 0) != 0 && get_ticks() < t);
    }
    flush_keys();
}

void CancelMessage(int16_t redraw)
{
    int32_t t;

    message_wait();
    if (g_msg_active && redraw) {
        if (g_menu_tile == 0)
            fill_rect(g_msg_x, g_msg_y, g_msg_w, g_screen_port, g_msg_h, 34);
        else
            fill_rect_tiled(g_screen_port, *g_menu_tile, g_msg_x, g_msg_y, g_msg_w, g_msg_h, 0, 0);
        screen_update(g_msg_x, g_msg_y, g_msg_x, g_msg_y, g_msg_w, g_msg_h);
        t = get_ticks();
        while (get_ticks() == t)
            ;
    }
    g_msg_text[0] = g_msg_kind = g_msg_dragging = g_msg_active = 0;
}

void AddStringToMessage(char *s)
{
    _fstrcat(g_msg_text, s);
    _fstrcat(g_msg_text, LIT(" "));
}

void AddToMessage(int16_t word)
{
    AddStringToMessage(strings(word));
}

void AddNumberToMessage(int16_t n)
{
    DOS_LOCAL(char, buf, [20]);

    itoa(n, buf, 10);
    AddStringToMessage(buf);
}

void AddLongToMessage(int32_t n)
{
    DOS_LOCAL(char, buf, [20]);

    ltoa(n, buf, 10);
    AddStringToMessage(buf);
}

void AddBucksToMessage(int32_t n)
{
    DOS_LOCAL(char, buf, [20]);

    buf[0] = 0;
    say_bucks(buf, n);
    AddStringToMessage(buf);
}

void BackspaceMessage(void)
{
    if (strlen(g_msg_text))
        g_msg_text[strlen(g_msg_text) - 1] = 0;
}

void ActivateMessage(int16_t kind, int32_t duration)
{
    message_wait();
    g_msg_active = 1;
    g_msg_dragging = (char)g_dragging;
    g_msg_kind = (char)kind;
    g_msg_due = get_ticks() + duration;
}

int16_t message_shown(void)
{
    int16_t done = 0;

    if (g_msg_active && (!g_msg_dragging || g_mouse_held == 0)) {
        g_msg_dragging = 0;
        if (get_ticks() >= g_msg_due) {
            CancelMessage(0);
            done = 1;
        }
    }
    return done;
}

void set_message_area(int16_t x, int16_t y, int16_t w, int16_t h)
{
    g_msg_x = x;
    g_msg_y = y;
    g_msg_w = w;
    g_msg_h = h;
}

void DrawAnyMessage(int16_t update, char *s)
{
    DOS_LOCAL(char, buf, [80]);
    DOS_LOCAL(int16_t, fg, );
    DOS_LOCAL(int16_t, bg, );

    if (!g_msg_active && s == 0)
        return;
    frame_rect(g_msg_x - 1, g_msg_y - 1, g_msg_x + g_msg_w, g_screen_port, g_msg_y + g_msg_h, 0);
    message_colors(g_msg_kind, &fg, &bg);
    if (bg == 34 && g_menu_tile != 0)
        fill_rect_tiled(g_screen_port, *g_menu_tile, g_msg_x, g_msg_y, g_msg_w, g_msg_h, 0, 0);
    else
        fill_rect(g_msg_x, g_msg_y, g_msg_w, g_screen_port, g_msg_h, (char)bg);
    if (g_msg_active)
        strcpy(buf, g_msg_text);
    else
        _fstrcpy(buf, s);
    draw_centered(buf, g_msg_x, g_msg_w, g_msg_y + 1, fg);
    if (update)
        screen_update(g_msg_x, g_msg_y, g_msg_x, g_msg_y, g_msg_w, g_msg_h);
}

void ActivateAnyMessage(int16_t kind, int32_t duration)
{
    ActivateMessage(kind, duration);
    DrawAnyMessage(1, 0L);
}
