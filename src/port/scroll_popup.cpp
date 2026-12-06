/* scroll_popup.cpp -- a popup whose items scroll (scroll_list.h): laid out by the popup engine at a
 * window's size, drawn by it with its items blank and kept, then the items drawn over the kept
 * popup as popup_draw_items draws them (the wood under each, the chosen one's bar, the style's
 * text), at the list's pixel offsets, with the bar at the items' right edge. */
#define MSC_IMPL /* the native C library, not the game's */
#include <stdio.h>
#include <string.h>
#include <string>
#include <vector>
#include "port.h"
#include "scroll_list.h"
#include "gfx/gfx.h"
#include "data/data.h"
#include "lib/lib.h"
#include "sound/sound.h"
#include "ui/ui.h"

namespace {

enum { KEY_RETURN = 13, KEY_ESC = 27, KEY_F1 = 0x13b };
/* an item's flags, as the popup's: faded (Popup_grey), the other colour (Popup_hilite) */
enum { ITEM_GREY = 1, ITEM_LIT = 2 };

struct Shown {
    DosPopup *p;
    const std::vector<PopupScrollItem> *items;
    const ScrollList *list;
};

/* the left of an item's text */
int text_x(const DosPopup *p)
{
    return p->items_x + p->margin + p->list_rows;
}

void item_at(int i, int y, void *ctx)
{
    const Shown *sh = (const Shown *)ctx;
    DosPopup *p = sh->p;
    const PopupScrollItem &it = (*sh->items)[(size_t)i];
    if (i == sh->list->chosen) /* the chosen one's bar, as popup_draw_items's */
        popup_fill((int16_t)sh->list->x, (int16_t)y, (int16_t)scroll_list_text_w(sh->list), g_screen_port,
                   (int16_t)(font_height(p->style.font) + 2), p->x, p->y, p->w, (char)p->col2, (char)p->col3,
                   0, 0);
    char buf[96];
    snprintf(buf, sizeof buf, "%s", it.text.c_str());
    int16_t flags = (it.grey ? ITEM_GREY : 0) | (it.lit ? ITEM_LIT : 0);
    g_text_alt = flags & ITEM_LIT;
    style_draw_text((int16_t)text_x(p), (int16_t)(y + 1), flags, &p->style, buf);
    if (char *bar = strchr(buf, '|')) { /* what follows | at the right, short of the scroll bar */
        bar++;
        int right = sh->list->x + scroll_list_text_w(sh->list) - p->margin - p->list_rows;
        style_draw_text((int16_t)(right - style_text_width(&p->style, bar)), (int16_t)(y + 1), flags,
                        &p->style, bar);
    }
    g_text_alt = 0;
}

void draw(Shown *sh)
{
    scroll_list_draw(sh->list, item_at, sh);
    popup_show(sh->p);
}

} // namespace

int popup_scroll(DosPopup *p, const std::vector<std::string> &items, int window, int open_on)
{
    std::vector<PopupScrollItem> keyed;
    for (size_t i = 0; i < items.size(); i++)
        keyed.push_back({items[i], (int16_t)(i + 1), false, false});
    return popup_scroll_items(p, keyed, window, open_on);
}

int popup_scroll_items(DosPopup *p, const std::vector<PopupScrollItem> &items, int window, int open_key)
{
    int n = (int)items.size();
    char buf[96];
    if (n <= window) { /* it fits: the popup's own */
        for (const PopupScrollItem &it : items) {
            snprintf(buf, sizeof buf, "%s", it.text.c_str());
            Popup_item(p, buf, it.key);
            if (it.grey)
                Popup_grey(p, it.key, 1);
            else if (it.key == open_key)
                Popup_set_active(p, it.key);
            if (it.lit)
                Popup_hilite(p, it.key, 1);
        }
        int ans = Popup_exec(p);
        for (const PopupScrollItem &it : items)
            if (ans == it.key)
                return ans;
        return 0;
    }
    g_dialog_help_used = 0;
    /* window items as wide as the widest and the bar beside it: the popup's size */
    int widest = 0;
    for (const PopupScrollItem &it : items) {
        snprintf(buf, sizeof buf, "%s", it.text.c_str());
        widest = max(widest, (int)style_text_width(&p->style, buf));
    }
    std::string room = " ";
    for (;;) {
        snprintf(buf, sizeof buf, "%s", room.c_str());
        if (style_text_width(&p->style, buf) >= widest + SCROLL_BAR_W + 4)
            break;
        room += " ";
    }
    snprintf(buf, sizeof buf, "%s", room.c_str());
    for (int k = 0; k < window; k++)
        Popup_item(p, buf, (int16_t)(k + 1));
    g_popup_over_europe = 0;
    g_text_alt = 0;
    text_close();
    while (key_ready())
        key_get();
    if (popup_layout(p) != 0)
        return 0;
    int16_t saved = port_save_under(&g_screen_port, -8, Rect4{p->r_h, p->r_w, p->r_y, p->r_x});
    /* the popup with its items blank (spaces), no item chosen: kept */
    p->sel_item = nullptr;
    for (DosItem *it = p->items; it; it = it->next)
        it->text[1] = 0;
    popup_draw(p);
    ScrollList list;
    int band_x = p->items_x + p->margin - 1, band_w = p->item_w - 2 * p->margin + 2;
    scroll_list_init(&list, n, window, band_x, p->items_y, band_w, font_height(p->style.font) + p->row_gap);
    list.colour = list.light = p->style.color; /* the text's colour; an arrow that cannot move: the */
    list.dim = p->col2;                        /* chosen item's bar */
    scroll_list_keep(&list);
    list.chosen = 0;
    for (int i = 0; i < n; i++)
        if (items[(size_t)i].key == open_key && !items[(size_t)i].grey)
            list.chosen = i;
    list.target = list.pos = max(0, min(list.chosen * list.row_h, (n - window) * list.row_h));
    Shown sh = {p, &items, &list};
    input_reset();
    backend_wheel_amount(); /* a turn of the wheel before the popup opened is not its */
    draw(&sh);
    int result = 0;
    for (;;) {
        check_music();
        poll_input(0);
        int key = key_ready() ? key_get() : 0;
        if (key == KEY_ESC)
            break;
        if (key == KEY_F1 && g_popup_help) { /* help on the chosen item */
            g_dialog_help_used = 1;
            result = items[(size_t)list.chosen].key;
            break;
        }
        if ((key == KEY_RETURN || key == ' ') && !items[(size_t)list.chosen].grey) {
            result = items[(size_t)list.chosen].key;
            break;
        }
        int did = scroll_list_input(&list, key);
        bool redraw = (did & SCROLL_MOVED) != 0;
        if (!(did & SCROLL_MOUSE)) {
            int at = scroll_list_row_at(&list, g_mouse_x, g_mouse_y);
            if (g_mouse_buttons && at >= 0 && at != list.chosen) /* held: the item under it */
                list.chosen = at, redraw = true;
            if (g_mouse_clicked && at >= 0 && g_mouse_right && g_popup_help) { /* help on it */
                g_dialog_help_used = 1;
                result = items[(size_t)at].key;
                break;
            }
            if (g_mouse_clicked && at >= 0 && !items[(size_t)at].grey) {
                result = items[(size_t)at].key;
                break;
            }
            bool outside = g_mouse_x < p->r_x || g_mouse_x >= p->r_x + p->r_w || g_mouse_y < p->r_y
                || g_mouse_y >= p->r_y + p->r_h;
            if (g_mouse_clicked && outside && (p->flags & 1)) /* flag 1: a click outside closes it */
                break;
        }
        if (redraw)
            draw(&sh);
        if (!scroll_list_moving(&list))
            sync_frame(0, 1);
    }
    port_restore_under(&g_screen_port, saved, -1, Rect4{p->r_h, p->r_w, p->r_y, p->r_x});
    popup_show(p);
    g_popup_nation = g_popup_dude = g_popup_tribe = -1;
    g_popup_help = g_popup_over_europe = 0;
    input_reset();
    flush_keys();
    return result;
}
