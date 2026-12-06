/* gfx/ports.cpp -- ports (bitmaps): creating, freeing, saving what is under them; the screen.
 *
 * From decomp/src/root_0b70, decomp/src/root_0b8b, decomp/src/ovl31_78640,
 * decomp/src/ovl31_787a2, decomp/src/ovl31_7881e. */
#include "port.h"
#include "gfx/gfx.h"
#include "lib/lib.h"

void mouse_screen_init(void)
{
    cursor_set_surface(g_screen_port.bits, g_screen_port.w);
    cursor_set_clip(0, 0, g_screen_port.w - 1, g_screen_port.h - 1);
    cursor_set_origin(0, 0);
}

void screen_update(int16_t sx, int16_t sy, int16_t dx, int16_t dy, int16_t w, int16_t h)
{
    int16_t vis;

    cursor_freeze();
    vis = cursor_into_port();
    screen_blit(&g_screen_port, sx, sy, dx, dy, w, h);
    if (vis)
        cursor_out_of_port();
    cursor_thaw();
}

void set_equip_video(int16_t mode)
{
    *(uint8_t *)mem_far(0x00400010) &= 0xcf;
    if (mode == 7)
        *(uint8_t *)mem_far(0x00400010) |= 0x30;
    else
        *(uint8_t *)mem_far(0x00400010) |= 0x20;
}

int16_t port_save_under(DosPort *port, int16_t mode, Rect4 r)
{
    int16_t t;
    int16_t res;

    res = t = -3;
    if (port_clip(port, &r.x, &r.y, &r.w, &r.h) != 0)
        return res;
    canvas_saved_under(port, r.x, r.y, r.w, r.h); /* opencol: the tags under it (canvas.h) */
    if (mode == -8) {
        port_create_named(&g_tmp_port, r.w, r.h, g_tmp_tag);
        if (g_tmp_port.bits != 0) {
            port_blit_xy(r.x, r.y, 0, *port, g_tmp_port, 0, r.w, r.h);
            res = -1;
            return res;
        }
    }
    if (mode != -2) {
        mode = swap_out_rect(port, r.x, r.y, r.w, r.h);
        if (mode >= 0) {
            res = t = -10 - mode;
            mode = res;
        } else
            mode = -3;
    } else
        mode = -3;
    return mode;
}

void port_restore_under(DosPort *port, int16_t handle, int16_t unused, Rect4 r)
{
    if (port_clip(port, &r.x, &r.y, &r.w, &r.h) != 0)
        return;
    CanvasRestore canvas_restore(port, r.x, r.y, r.w, r.h); /* opencol: the tags put back (canvas.h) */
    switch (handle) {
    default:
        return;
    case -19:
    case -18:
    case -17:
    case -16:
    case -15:
    case -14:
    case -13:
    case -12:
    case -11:
    case -10:
        swap_in_rect(port, ~(handle + 10) + 1, g_keep_under, r.x, r.y, r.w, r.h);
        break;
    case -1:
        port_blit_xy(0, 0, r.x, g_tmp_port, *port, r.y, r.w, r.h);
        if (g_keep_under == 0)
            port_free(&g_tmp_port);
        break;
    }
}

int16_t port_create(DosPort *port, uint16_t w, uint16_t h)
{
    port->bits = far_alloc((uint32_t)h * w);
    if (port->bits == 0)
        return 0;
    port->w = w;
    port->h = h;
    return -1;
}

int16_t port_create_named(DosPort *port, uint16_t w, uint16_t h, char *tag)
{
    port->bits = far_alloc_tagged((uint32_t)h * w, tag);
    if (port->bits == 0)
        return 0;
    port->w = w;
    port->h = h;
    return -1;
}

int16_t port_free(DosPort *port)
{
    int16_t freed;

    freed = 0;
    if (port->bits != 0) {
        POPUP_DTOR(port->bits);
        freed = -1;
    }
    port->bits = 0;
    port->w = 0;
    port->h = 0;
    return freed;
}
