/* view/icon_rows.cpp -- rows of icons.
 *
 * From decomp/src/root_0097. */
#include "port.h"
#include "view/view.h"
#include "gfx/gfx.h"
#include "ui/ui.h"

int16_t compute_icon_row(int16_t pic, int16_t n, int16_t m, int16_t *px, int16_t y, int16_t span_a,
                         int16_t span_b, int16_t *a, int16_t *b, int16_t flags)
{
    int16_t w;
    int16_t total;
    int16_t len;
    int16_t gap;
    int16_t step;
    int16_t room;

    step = 0;
    if (n == 0 || m == 0)
        return step;
    *b = 0;
    w = g_icons__far_IconSheet__v1->rec[pic].w;
    if (flags & 2)
        w += 2;
    room = span_a - w;
    if (n > 1) {
        step = max(min(room / ((int16_t)(n - 1)), (int16_t)(w + 1)), 1);
    } else
        step = 1;
    total = (n - 1) * step;
    len = total + w;
    while ((total >> *b) > room) {
        (*b)++;
        len = (total >> *b) + w;
    }
    if ((int16_t)(span_b - 1) > len)
        gap = span_b - len;
    else
        gap = span_a - len;
    if (a)
        *a = gap;
    if (span_b)
        *px += gap >> 1;
    return step;
}

void icon_count_label(int16_t n, int16_t x, int16_t y, int16_t color, int16_t boxed)
{
    int16_t w;
    DOS_LOCAL(char, buf, [20]);

    if (n > 0) {
        y += 2;
        itoa(n, buf, 10);
        w = text_width(0, g_font__far_void, buf) - 1;
        if (boxed)
            fill_rect(x, y, w + 2, g_screen_port, 7, 0);
        text_colors(-1, color, color, color);
        draw_text(&g_screen_port, x + 1, y + 1, (uint8_t *)(g_font__far_void), buf, 0);
    }
}

void draw_icon_row(int16_t pic, int16_t n, int16_t m, int16_t x, int16_t y, int16_t span_a, int16_t span_b,
                   int16_t a, int16_t flags)
{
    int16_t show;
    DOS_LOCAL(int16_t, gap, );
    DOS_LOCAL(int16_t, lbl9, );
    int16_t q5;
    int16_t acc;
    int16_t sel;
    int16_t x0;
    int16_t mcntl;
    int16_t i;
    int16_t marked;
    DOS_LOCAL(int16_t, shift, );
    int16_t step;
    int16_t cnt;

    marked = 0;
    step = compute_icon_row(pic, n, m, &x, y, span_a, span_b, &gap, &shift, flags);
    if (step == 0)
        return;
    acc = 0;
    sel = a;
    lbl9 = cnt = m - a;
    a >>= shift;
    cnt >>= shift;
    q5 = n >> shift;
    mcntl = m >> shift;
    if (shift && (sel & lbl9 & 1))
        lbl9++;
    x0 = x;
    for (i = 0; i < mcntl; i++) {
        if (flags & 2)
            piece_icon_draw(pic, x, y + 1, 3);
        else
            draw_icon(pic, (IconSheet__v2 *)(g_icons__far_IconSheet__v1), &g_screen_port, x, y + 1);
        if (cnt == i)
            marked = x;
        if (cnt <= i)
            draw_icon(56, (IconSheet__v2 *)(g_icons__far_IconSheet__v1), &g_screen_port, x, y + 1);
        x += step;
        if (flags & 1) {
            acc += gap;
            while (acc >= q5) {
                acc -= q5;
                x++;
            }
        }
    }
    show = g_draw_labels;
    if (step == 1 && m > 1)
        show = 1;
    if (show) {
        icon_count_label(lbl9, x0 + 2, y, 15, 1);
        icon_count_label(sel, marked + 2, y, 12, 1);
    }
}

int16_t in_icon_row(int16_t pic, int16_t n, int16_t m, int16_t x, int16_t y, int16_t span_a, int16_t span_b,
                    int16_t flags)
{
    int16_t i;
    int16_t w3;
    DOS_LOCAL(int16_t, shift, );
    int16_t h4;
    int16_t step;
    int16_t hit;

    hit = -1;
    step = compute_icon_row(pic, n, m, &x, y, span_a, span_b, 0, &shift, flags);
    if (step == 0)
        return hit;
    w3 = g_icons__far_IconSheet__v1->rec[pic].w;
    if (flags & 2)
        w3 += 2;
    h4 = g_icons__far_IconSheet__v1->rec[pic].h;
    x += (int16_t)((m - 1) * step);
    i = m - 1;
    while (hit < 0) {
        if (i < 0)
            break;
        if (mouse_in_box(x, y + 1, (x + w3) - 1, y + h4))
            hit = i;
        x -= step;
        i--;
    }
    return hit;
}

void draw_multi_icon_row(int16_t x, int16_t y, int16_t avail, int16_t gap)
{
    int16_t stackxj;
    int16_t n21;
    int16_t space;
    int16_t show;
    int16_t slack;
    int16_t shrink;
    int16_t widths5;
    int16_t extra;
    int16_t first;
    int16_t shift;
    int16_t n1j;
    int16_t xsplit5;
    int16_t i;
    DOS_LOCAL(int16_t, icon, );
    int16_t step;
    int16_t groupsl;
    int16_t dx;

    step = 0;
    shift = 0;
    groupsl = 0;
    extra = 0;
    for (i = 0; i < g_multi_count; i++) {
        if (g_multi_a[i] > 1) {
            groupsl++;
            extra += (int16_t)(g_multi_a[i] - 1);
        }
    }
    widths5 = 0;
    for (i = 0; i < g_multi_count; i++)
        widths5 += g_icons__far_IconSheet__v1->rec[g_multi_pic[i] & 0xfff].w;
    shrink = 0;
    do {
        slack = max((int16_t)(widths5 - g_multi_count * shrink), 0);
        space = (avail - slack) - (g_multi_count - 1) * gap;
        if (space < groupsl) {
            if (gap > 0)
                gap--;
            else if (slack > 0)
                shrink++;
            else
                space = groupsl;
        }
    } while (space < groupsl);
    if (extra != 0) {
        step = space / extra;
        if (step == 0) {
            do
                shift++;
            while (extra >> shift > space);
        }
    }
    for (i = 0; i < g_multi_count; i++) {
        if (step != 0) {
            dx = g_icons__far_IconSheet__v1->rec[g_multi_pic[i] & 0xfff].w + 1;
            dx = min(dx, step);
        } else
            dx = 1;
        n1j = g_multi_a[i] - g_multi_b[i];
        first = n1j >> shift;
        stackxj = x;
        xsplit5 = -1;
        for (icon = 0; g_multi_a[i] >> shift > icon; icon++) {
            if (icon == first)
                xsplit5 = x;
            if ((g_multi_pic[i] & 0x4000) && icon < first)
                draw_icon(58, (IconSheet__v2 *)(g_icons__far_IconSheet__v1), &g_screen_port, x, y);
            else {
                draw_icon(g_multi_pic[i] & 0xfff, (IconSheet__v2 *)(g_icons__far_IconSheet__v1),
                          &g_screen_port, x, y);
                if ((g_multi_pic[i] & 0x8000) || (icon >= first && !(g_multi_pic[i] & 0x4000)))
                    draw_icon(56, (IconSheet__v2 *)(g_icons__far_IconSheet__v1), &g_screen_port, x, y);
            }
            if ((int16_t)((g_multi_a[i] >> shift) - 1) > icon)
                x += dx;
        }
        show = g_draw_labels;
        if (dx == 1 && g_multi_a[i] > 1)
            show = 1;
        if (show) {
            n21 = g_multi_b[i];
            if (g_multi_pic[i] & 0x4000) {
                n1j += n21;
                n21 = 0;
            }
            icon_count_label(n1j, stackxj + 2, y, (g_multi_pic[i] & 0x8000) ? 12 : 15, 1);
            icon_count_label(n21, xsplit5 + 2, y, (g_multi_pic[i] & 0x4000) ? 15 : 12, 1);
        }
        x += (int16_t)((g_icons__far_IconSheet__v1->rec[g_multi_pic[i] & 0xfff].w - shrink) + gap);
    }
}

void reset_multi_icon(void)
{
    g_multi_count = 0;
}

void add_multi_icon(int16_t pic, int16_t a, int16_t b)
{
    if (a || b) {
        g_multi_pic[g_multi_count] = pic;
        g_multi_a[g_multi_count] = a;
        g_multi_b[g_multi_count] = b;
        g_multi_count++;
    }
}
