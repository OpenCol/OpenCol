/* lib/debug.cpp -- debugging output.
 *
 * From decomp/src/root_1088, decomp/src/ovl30_78068. */
#include "port.h"
#include "lib/lib.h"
#include "gfx/gfx.h"
#include "map/map.h"
#include "ui/ui.h"

void show_line(int16_t kind, char *text)
{
    int16_t len;

    len = _fstrlen(text);
    {
        /* int 21h 40h: len bytes of text to handle 1 (standard output); then, unless kind
         * is 0, int 21h 02h twice: LF then CR (02h writes DL to standard output). */
        uint16_t done;
        dos_write(1, text, (uint16_t)len, &done);
        if (kind != 0) {
            char c = 0x0a;
            dos_write(1, &c, 1, &done);
            c = 0x0d;
            dos_write(1, &c, 1, &done);
        }
    }
}

void map_number(int16_t x, int16_t y, int16_t n, int16_t color)
{
    DOS_LOCAL(char, text, [80]);
    int16_t px;
    int16_t py;
    int16_t box_w;

    if (!on_screen(x, y))
        return;
    px = (g_map_scr_x - g_view_x0 + x) * g_tile_w;
    py = (g_map_scr_y - g_view_y0 + y) * g_tile_h + 8;
    text[0] = 0;
    say_number(text, n);
    box_w = text_width(0, g_font, text) + 1;
    px += 7 >> g_zoom;
    py += 6 >> g_zoom;
    if (g_zoom == 0)
        fill_rect(px - 1, py - 1, box_w, g_screen, 7, 0);
    text_colors(-1, color, color, color);
    draw_text(&g_screen, px, py, (uint8_t *)(g_font), text, 0);
}

void bad_defense(char *msg, int16_t a, int16_t b, int16_t c)
{
    set_name_slot(0, msg);
    g_text_args[0] = a;
    g_text_args[1] = b;
    g_text_args[2] = c;
    ask_text_resource(LIT("DEBUG"), LIT("DANGER"), 0);
}

void debug_log(int16_t a, int16_t b, int16_t c, char *msg)
{
    FILE *fp;

    fp = 0;
    if (!g_log_opened)
        fp = fopen(LIT("VICEROY.LOG"), LIT("wt"));
    else
        fp = fopen(LIT("VICEROY.LOG"), LIT("at"));
    if (fp != NULL) {
        g_log_opened = 1;
        fprintf(fp, LIT("(%d, %d, %d) %s\n"), a, b, c, msg);
    }
    if (fp != NULL)
        fclose(fp);
}
