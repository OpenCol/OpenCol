/* ui/drag.cpp -- dragging an icon with the mouse.
 *
 * From decomp/src/root_0b5e, decomp/src/root_0b78. */
#include "port.h"
#include "ui/ui.h"
#include "gfx/gfx.h"

void drag_stop(int16_t n, void *sheet)
{
    int16_t i;
    int16_t hx;
    int16_t hy;
    DosPort port = {{{17, 17, {}}}};
    DOS_LOCAL(uint8_t, buf, [17 * 17]);

    action_cursor_game_sprite(n); /* OpenCol: "TO" may show an action cursor */
    port.bits = buf;
    port_fill(0xff, port);
    hy = hx = 0;
    draw_icon(n, (IconSheet__v2 *)(sheet), &port, 0, 0);
    for (i = 0; i < 16; i++) {
        if (buf[(int16_t)(i * 17) + 16] != 255)
            hy = i;
        if (buf[(16 * 17) + i] != 255)
            hx = i;
    }
    if (g_hot_x == hx && g_hot_y == hy) {
        cursor_change_begin();
        port_blit(0, 0, 16, port, g_cursor_port, 16);
        cursor_change_end();
        return;
    }
    g_hot_x = hx;
    g_hot_y = hy;
    mouse_hide();
    mouse_set_hotspot(hx, hy);
    port_blit(0, 0, 16, port, g_cursor_port, 16);
    mouse_show();
}

void drag_start(int16_t icon, int16_t shadow, IconSheet__v1 *sheet)
{
    DOS_LOCAL(int16_t, h2, );
    int16_t offs;
    int16_t w23;
    DosPort port = {{{16, 16, {}}}};
    DOS_LOCAL(char, buf, [256]);

    action_cursor_game_sprite(0); /* OpenCol: an icon, never an action cursor */
    offs = 0;
    port.bits = buf;
    port_fill(0xff, port);
    if (shadow) {
        draw_icon_shadow(icon, (IconSheet__v2 *)(sheet), &port, 0, 0, 0);
        offs = 2;
    }
    draw_icon(icon, (IconSheet__v2 *)(sheet), &port, offs, 0);
    w23 = sheet->rec[icon].w >> 1;
    h2 = sheet->rec[icon].h >> 1;
    if (w23 == g_hot_x && h2 == g_hot_y) {
        cursor_change_begin();
        port_blit(0, 0, 16, port, g_cursor_port, 16);
        cursor_change_end();
        return;
    }
    g_hot_x = w23;
    g_hot_y = h2;
    mouse_hide();
    mouse_set_hotspot(w23, h2);
    port_blit(0, 0, 16, port, g_cursor_port, 16);
    mouse_show();
}
