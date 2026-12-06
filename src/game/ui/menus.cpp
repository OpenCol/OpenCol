/* ui/menus.cpp -- the menu bar.
 *
 * From decomp/src/ovl10_44540. */
#include "port.h"
#include "ui/ui.h"
#include "data/data.h"
#include "gfx/gfx.h"
#include "lib/lib.h"
#include "sound/sound.h"

int16_t menu_font_height(DosFont *f)
{
    int16_t r;

    r = f->height;
    if (r == 6)
        r--;
    return r;
}

void menu_style_init(MenuStyle *st, DosFont *font, int16_t spacing, int16_t color, int16_t hi, int16_t alt)
{
    st->spacing = spacing;
    st->color = color;
    st->hi = hi;
    st->alt = alt;
    st->font = font;
}

void menu_fill_rect(int16_t x, int16_t y, int16_t w, DosPort port, int16_t h, int16_t a, int16_t b, int16_t c,
                    char color, char color2, int16_t d, int16_t e)
{
    if (g_menu_tile != 0 && color == 7) {
        fill_rect_tiled(port, *g_menu_tile, x, y, w, h, a, b);
        return;
    }
    fill_rect(x, y, w, port, h, color);
}

int16_t menu_text_width(MenuStyle *st, char *s)
{
    DOS_LOCAL(char, buf, [0x50]);
    char *p;

    _fstrcpy(buf, s);
    p = strchr(buf, '~');
    if (p != 0)
        _fstrcpy(p, p + 1);
    return text_width(st->spacing, st->font, buf);
}

int16_t menu_draw_text(MenuStyle *st, char *s, int16_t x, int16_t y, int16_t hilite)
{
    DOS_LOCAL(char, one, [2]);
    char *p;

    if (hilite) {
        text_colors(-1, st->hi, st->hi, st->hi);
        x = draw_text(&g_screen_port, x, y, (uint8_t *)(st->font), s, st->spacing) + st->spacing;
    } else {
        one[1] = 0;
        text_colors(-1, st->color, st->color, st->color);
        for (p = s; *p != 0; p++) {
            if (*p == '~') {
                text_colors(-1, st->alt, st->alt, st->alt);
                p++;
                one[0] = *p;
                x = draw_text(&g_screen_port, x, y, (uint8_t *)(st->font), one, st->spacing) + st->spacing;
                text_colors(-1, st->color, st->color, st->color);
            } else {
                one[0] = *p;
                x = draw_text(&g_screen_port, x, y, (uint8_t *)(st->font), one, st->spacing) + st->spacing;
            }
        }
    }
    return x;
}

int16_t menu_hotkey_of(uint8_t *s)
{
    int16_t r;
    uint8_t *last;
    uint8_t *first;

    r = 0;
    last = (uint8_t *)(_fstrrchr((const char *)(s), '~'));
    first = (uint8_t *)(_fstrchr((const char *)(s), '~'));
    if (first != last && first[1] == 'F' && isdigit(last[1])) {
        r = 315;
        first += 3;
        if (*first == '0') {
            r = 340;
            if (first[2] == '0')
                r = 350;
        }
        if (last[-1] == '1')
            r += 9;
        else
            r += last[1] - '1';
    } else if (last != 0) {
        r = islower(last[1]) ? (last[1] - 32) : last[1];
    }
    return r;
}

Menu *menu_create(int16_t size, DosFont *font)
{
    Menu *result;
    Menu *m;
    Menu *dp;

    result = 0;
    m = (Menu *)(far_alloc((int32_t)((int16_t)(size + 78))));
    if (m != 0) {
        dp = m;
        arena_wrap(40, (Arena *)(m->arena), (char *)m + 78, (int32_t)size);
        m->subs = 0;
        m->n_subs = 0;
        m->title_gap = 12;
        m->item_gap = 3;
        m->item_pad = 4;
        m->gap = m->bar_h = 1;
        dp->bar_col = g_menu_bar_col;
        dp->bar_col2 = g_menu_bar_col2;
        menu_style_init(&dp->bar, font, 0, g_menu_bar_color, g_menu_bar_hi, g_menu_bar_alt);
        dp->title_col = g_menu_title_col;
        dp->title_col2 = g_menu_title_col2;
        switch (0) {
        default:
            dp->drop_col = g_menu_drop_col;
            dp->drop_col2 = g_menu_drop_col2;
            dp->sel_col = g_menu_sel_col;
            dp->sel_col2 = g_menu_sel_col2;
            dp->frame_col = g_menu_frame_col;
        }
        menu_style_init(&dp->drop, font, 0, g_menu_drop_color, g_menu_drop_hi, g_menu_drop_alt);
        result = dp;
    }
    if (m != 0 && m != result)
        Popup_dtor(m);
    return result;
}

MenuSub *menu_find_submenu(Menu *m, int16_t id)
{
    int16_t found;
    MenuSub *sub;
    MenuSub *result;

    found = 0;
    result = 0;
    sub = m->subs;
    while (found == 0) {
        if (sub == 0)
            break;
        if (sub->id == id) {
            found = 1;
            result = sub;
        } else
            sub = sub->next;
    }
    return result;
}

MenuItem *menu_find_item(Menu *m, int16_t id)
{
    int16_t found;
    MenuSub *sub;
    MenuItem *it;
    MenuItem *result;

    found = 0;
    result = 0;
    sub = m->subs;
    while (found == 0) {
        if (sub == 0)
            break;
        it = sub->items;
        while (found == 0) {
            if (it == 0)
                break;
            if (it->id == id) {
                found = 1;
                result = it;
            } else
                it = it->next;
        }
        sub = sub->next;
    }
    return result;
}

void menu_hide_item(Menu *m, int16_t id, int16_t on)
{
    MenuSub *sub;

    sub = menu_find_submenu(m, id);
    if (sub != 0) {
        if (on)
            sub->flags |= 1;
        else
            sub->flags &= ~1;
    }
}

void menu_item_disable(Menu *m, int16_t id, int16_t on)
{
    MenuItem *it;

    it = menu_find_item(m, id);
    if (on)
        it->flags |= 1;
    else
        it->flags &= ~1;
}

void menu_enable_all(Menu *m)
{
    MenuSub *sub;
    MenuItem *it;

    for (sub = m->subs; sub != 0; sub = sub->next)
        for (it = sub->items; it != 0; it = it->next)
            it->flags &= ~1;
}

void menu_item_hide(Menu *m, int16_t id, int16_t on)
{
    MenuItem *it;

    it = menu_find_item(m, id);
    if (on)
        it->flags |= 2;
    else
        it->flags &= ~2;
}

void menu_show_all(Menu *m)
{
    MenuSub *sub;
    MenuItem *it;

    for (sub = m->subs; sub != 0; sub = sub->next)
        for (it = sub->items; it != 0; it = it->next)
            it->flags &= ~2;
}

MenuSub *menu_add_submenu(Menu *m, char *name, int16_t id, int16_t right)
{
    int16_t x;
    MenuSub *s;
    MenuSub *last;

    x = 0;
    last = m->subs;
    for (s = m->subs; s != 0; s = s->next) {
        x = s->x + s->w;
        last = s;
    }
    x += m->title_gap;
    s = (MenuSub *)(heap_get(34L, (Arena *)(m->arena)));
    if (last != 0)
        last->next = s;
    else
        m->subs = s;
    s->prev = last;
    s->next = 0;
    s->items = 0;
    s->n_items = 0;
    _fstrcpy(s->name = heap_get((int32_t)(_fstrlen(name) + 1), (Arena *)(m->arena)), name);
    s->hotkey = menu_hotkey_of((uint8_t *)(name));
    s->drop_w = 10;
    s->x = x;
    s->w = menu_text_width(&m->bar, name) + (m->gap * 2);
    if (right)
        s->x = (SCREEN_W - m->title_gap) - s->w;
    s->menu = m;
    s->id = id;
    s->flags = 0;
    m->n_subs++;
    return s;
}

MenuItem *menu_add_item(Menu *m, int16_t sub_id, char *name, int16_t id)
{
    int16_t w;
    MenuItem *it;
    MenuItem *last;
    MenuSub *sub;

    it = 0;
    sub = menu_find_submenu(m, sub_id);
    if (sub != 0) {
        last = 0;
        for (it = sub->items; it != 0; it = it->next)
            last = it;
        it = (MenuItem *)(heap_get(22L, (Arena *)(m->arena)));
        if (last != 0)
            last->next = it;
        else
            sub->items = it;
        it->prev = last;
        it->next = 0;
        it->flags = 0;
        _fstrcpy(it->text = heap_get((int32_t)(_fstrlen(name) + 1), (Arena *)(m->arena)), name);
        if (*name == 0)
            it->flags |= 1;
        it->id = id;
        it->hotkey = menu_hotkey_of((uint8_t *)(name));
        w = menu_text_width(&m->drop, name);
        sub->drop_w = max((int16_t)((m->item_pad * 2) + w), sub->drop_w);
        sub->n_items++;
    }
    return it;
}

void menu_draw_bar(Menu *m, MenuSub *sel, int16_t update)
{
    int16_t x;
    int16_t h;
    MenuSub *s;

    h = (menu_font_height(m->bar.font) + m->bar_h) + 1;
    menu_fill_rect(0, 0, SCREEN_W, g_screen_port, h, 0, 0, SCREEN_W, (char)m->bar_col, (char)m->bar_col2, 0,
                   0);
    for (s = m->subs; s != 0; s = s->next) {
        if (s->flags & 1)
            continue;
        x = s->x;
        if (s == sel)
            menu_fill_rect(x, 0, s->w + (m->gap * 2), g_screen_port, h, 0, 0, SCREEN_W, (char)m->title_col,
                           (char)m->title_col2, 0, 0);
        menu_draw_text(&m->bar, s->name, x + m->gap, m->bar_h, 0);
    }
    if (update)
        screen_update(0, 0, 0, 0, SCREEN_W, h);
}

void menu_sub_rect(MenuSub *sub, int16_t *px, int16_t *py, int16_t *pw, int16_t *ph, int16_t *ix, int16_t *iy)
{
    int16_t n;
    int16_t right;
    int16_t bottom;
    MenuItem *it;
    Menu *m;

    m = sub->menu;
    *px = sub->x;
    *py = (menu_font_height(m->bar.font) + m->bar_h) + 3;
    n = 0;
    for (it = sub->items; it != 0; it = it->next)
        if ((it->flags & 2) == 0)
            n++;
    *pw = sub->drop_w + 2;
    right = (*pw + *px) - 1;
    *ph = (((menu_font_height(m->drop.font) + m->item_gap) * n) + m->item_gap) + 2;
    bottom = (*ph + *py) - 1;
    if (right >= 318)
        *px += (int16_t)(317 - right);
    if (bottom >= LAYOUT_B(198))
        *py += (int16_t)(LAYOUT_B(199) - bottom);
    *ix = *px + 1;
    *iy = (m->item_gap + *py) + 1;
    if (*px < 0 || *py < 0)
        fatal_error(-80, 2, 40, (int32_t)*px, (int32_t)*py);
}

void menu_draw_drop(MenuSub *sub, MenuItem *sel)
{
    DOS_LOCAL(int16_t, x, );
    DOS_LOCAL(int16_t, y, );
    DOS_LOCAL(int16_t, w, );
    DOS_LOCAL(int16_t, h, );
    DOS_LOCAL(int16_t, x1, );
    DOS_LOCAL(int16_t, y1, );
    int16_t w2;
    int16_t tx;
    int16_t ty;
    int16_t yy;
    Menu *m;
    MenuItem *it;

    m = sub->menu;
    menu_sub_rect(sub, &x, &y, &w, &h, &x1, &y1);
    frame_rect(x, y, (w + x) - 1, g_screen_port, (h + y) - 1, (char)m->frame_col);
    x1 = x + 1;
    y1 = y + 1;
    w2 = w - 2;
    menu_fill_rect(x1, y1, w2, g_screen_port, h - 2, x, y, w, (char)m->drop_col, (char)m->drop_col2, 0, 0);
    it = sub->items;
    tx = x1 + m->item_pad;
    ty = y1 + m->item_gap;
    for (; it != 0; it = it->next) {
        if (it->flags & 2)
            continue;
        if (it == sel)
            menu_fill_rect(x1 + 1, ty - 1, sub->drop_w - 2, g_screen_port, menu_font_height(m->drop.font) + 2,
                           x, y, w, (char)m->sel_col, (char)m->sel_col2, 0, 0);
        if (*it->text == 0) {
            yy = (menu_font_height(m->drop.font) >> 1) + ty;
            fill_rect(x1, yy, w2, g_screen_port, 1, (char)m->drop.color);
        } else
            menu_draw_text(&m->drop, it->text, tx, ty, it->flags & 1);
        ty += (int16_t)(menu_font_height(m->drop.font) + m->item_gap);
    }
    screen_update(x, y, x, y, w, h);
}

void menu_open(MenuSub *sub)
{
    DOS_LOCAL(int16_t, row_h1, );
    MenuSub *sm;
    int16_t sx;
    DOS_LOCAL(int16_t, ix, );
    Menu *m4;
    DOS_LOCAL(int16_t, running, );
    DOS_LOCAL(int16_t, y9, );
    DOS_LOCAL(int16_t, xj, );
    int16_t alt;
    DOS_LOCAL(int16_t, iy, );
    int16_t save;
    int16_t switch_sub7;
    int16_t yy;
    int16_t drag;
    int16_t xe9;
    int16_t altnav;
    MenuItem *sel;
    DOS_LOCAL(int16_t, w, );
    DOS_LOCAL(int16_t, h, );
    int16_t redraw;
    DOS_LOCAL(int16_t, found, );
    int16_t key;
    int16_t wrapped;
    DOS_LOCAL(int16_t, wrapped28, );
    DOS_LOCAL(int16_t, alt2j, );
    MenuItem *it;

    altnav = 0;
    sel = 0;
    m4 = sub->menu;
    running = 1;
    alt = *(uint8_t *)mem_far(0x00400017) & 8;
    do {
        switch_sub7 = 0;
        redraw = 1;
        if (sub->items == 0) {
            input_reset();
            menu_draw_bar(m4, 0, 1);
            return;
        }
        menu_draw_bar(m4, sub, 1);
        menu_sub_rect(sub, &xj, &y9, &w, &h, &ix, &iy);
        row_h1 = menu_font_height(m4->drop.font) + m4->item_gap;
        save = port_save_under(&g_screen_port, -8, Rect4{(int16_t)h, (int16_t)w, (int16_t)y9, (int16_t)xj});
        drag = g_dragging;
        if (drag == 0)
            sel = sub->items;
        do {
            check_music();
            poll_input(0);
            if (g_mouse_held) {
                found = 0;
                if ((int16_t)((menu_font_height(m4->bar.font) + m4->bar_h) + 1) >= g_mouse_y) {
                    sm = m4->subs;
                    while (sm != 0 && found == 0) {
                        sx = sm->x;
                        xe9 = sx + sm->w;
                        if (xe9 >= g_mouse_x && (sm->flags & 1) == 0) {
                            if (sm != sub)
                                found = 1;
                            else
                                sm = 0;
                        } else
                            sm = sm->next;
                    }
                }
                if (found) {
                    sub = sm;
                    switch_sub7 = 1;
                    altnav = 0;
                } else if (g_mouse_y < y9 || (int16_t)((y9 + h) - 1) < g_mouse_y || g_mouse_x < xj
                           || (int16_t)((xj + w) - 1) < g_mouse_x) {
                    redraw = 1;
                    sel = 0;
                    altnav = 0;
                } else {
                    it = sub->items;
                    found = 0;
                    yy = iy;
                    while (found == 0) {
                        if (it == 0)
                            break;
                        if ((it->flags & 2) == 0) {
                            if ((int16_t)(yy - 1) <= g_mouse_y && (int16_t)((row_h1 + yy) - 1) > g_mouse_y
                                && (it->flags & 1) == 0 && *it->text != 0) {
                                sel = it;
                                redraw = found = 1;
                                altnav = 0;
                            }
                            yy += row_h1;
                        }
                        it = it->next;
                    }
                }
            }
            if (key_ready() && running && !switch_sub7) {
                key = key_get();
                if (key < 0x100 && islower(key))
                    key -= 0x20;
                altnav = 0;
                switch (key) {
                case 0x148:
                case '8':
                    wrapped = wrapped28 = 0;
                    do {
                        if (sel != 0)
                            sel = sel->prev;
                        if (sel == 0) {
                            sel = sub->items;
                            while (sel->next != 0)
                                sel = sel->next;
                            if (wrapped)
                                wrapped28 = 1;
                            wrapped = 1;
                        }
                    } while (((sel->flags & 3) || *sel->text == 0) && wrapped28 == 0);
                    redraw = 1;
                    break;
                case 0x150:
                case '2':
                    wrapped = wrapped28 = 0;
                    do {
                        if (sel != 0)
                            sel = sel->next;
                        if (sel == 0) {
                            sel = sub->items;
                            if (wrapped)
                                wrapped28 = 1;
                            wrapped = 1;
                        }
                    } while (((sel->flags & 3) || *sel->text == 0) && wrapped28 == 0);
                    redraw = 1;
                    break;
                case 0x14b:
                    do {
                        sub = sub->prev;
                        if (sub == 0) {
                            sub = m4->subs;
                            while (sub->next != 0)
                                sub = sub->next;
                        }
                    } while (sub->flags & 1);
                    switch_sub7 = 1;
                    break;
                case 0x14d:
                    do {
                        sub = sub->next;
                        if (sub == 0)
                            sub = m4->subs;
                    } while (sub->flags & 1);
                    switch_sub7 = 1;
                    break;
                case 0xd:
                    running = 0;
                    break;
                case 0x1b:
                    running = 0;
                    sel = 0;
                    break;
                default:
                    found = 0;
                    it = sub->items;
                    while (found == 0) {
                        if (it == 0)
                            break;
                        if (it->hotkey == key && (it->flags & 3) == 0)
                            found = 1;
                        else
                            it = it->next;
                    }
                    if (found) {
                        sel = it;
                        running = 0;
                        redraw = 1;
                    }
                    break;
                }
            }
            alt2j = *(uint8_t *)mem_far(0x00400017) & 8;
            if (altnav && alt2j == 0) {
                if (alt == 0)
                    running = 0;
                alt = 0;
            }
            if (alt2j && !redraw && !switch_sub7)
                altnav = 1;
            else
                altnav = 0;
            if (redraw && !switch_sub7) {
                menu_draw_drop(sub, sel);
                redraw = 0;
            }
            if (g_mouse_clicked) {
                /* a click ends the menu, but not one with nothing chosen while dragging in the bar */
                if (sel != 0 || drag == 0
                    || (int16_t)((menu_font_height(m4->bar.font) + m4->bar_h) + 1) < g_mouse_y)
                    running = 0;
                drag = 0;
            }
            sync_frame(0, running);
        } while (running && !switch_sub7);
        port_restore_under(&g_screen_port, save, -1, Rect4{(int16_t)h, (int16_t)w, (int16_t)y9, (int16_t)xj});
        screen_update(xj, y9, xj, y9, w, h);
    } while (running);
    if (sel != 0)
        m4->chosen = sel->id;
    else
        m4->chosen = 0;
    input_reset();
    menu_draw_bar(m4, 0, 1);
}

int16_t menu_poll(Menu *m, int16_t mode)
{
    int16_t h;
    DOS_LOCAL(int16_t, found, );
    int16_t r;
    MenuSub *s;

    r = 0;
    m->chosen = 0;
    if (g_mouse_pressed) {
        h = (menu_font_height(m->bar.font) + m->bar_h) + 1;
        if (h >= g_mouse_y) {
            found = 0;
            s = m->subs;
            while (s != 0 && found == 0) {
                if ((int16_t)(s->x + s->w) >= g_mouse_x && (s->flags & 1) == 0)
                    found = 1;
                else
                    s = s->next;
            }
            if (found) {
                r = 1;
                if (mode)
                    menu_open(s);
            }
        }
    }
    return r;
}

int16_t menu_key(Menu *m, int16_t key)
{
    int16_t k;
    DOS_LOCAL(int16_t, found, );
    int16_t r;
    MenuSub *s;

    s = m->subs;
    r = 0;
    m->chosen = 0;
    found = 0;
    k = alt_letter(key);
    if (k != key) {
        while (s != 0 && found == 0) {
            if (s->hotkey == k && (s->flags & 1) == 0)
                found = 1;
            else
                s = s->next;
        }
    }
    if (found) {
        menu_open(s);
        r = 1;
    }
    input_reset();
    return r;
}

int16_t menu_hotkey(Menu *m, int16_t key)
{
    DOS_LOCAL(int16_t, found, );
    int16_t r;
    MenuSub *s;
    MenuItem *it;

    it = 0;
    s = m->subs;
    r = 0;
    m->chosen = 0;
    found = 0;
    for (; s != 0 && found == 0; s = s->next) {
        if (s->flags & 1)
            continue;
        it = s->items;
        while (it != 0 && found == 0) {
            if (it->hotkey == key && (it->flags & 3) == 0)
                found = 1;
            else
                it = it->next;
        }
    }
    if (found) {
        r = it->id;
        m->chosen = r;
    }
    return r;
}

void menu_load_colors(void)
{
    DOS_LOCAL(uint8_t, pix, );
    void *col;
    DOS_LOCAL(DosPort, port, );

    port.h = port.w = 1;
    port.bits = &pix;
    col = sheet_load(LIT("MENUCOLR.SS"), 0);
    if (col != 0) {
        draw_icon(1, (IconSheet__v2 *)(col), &port, 0, 0);
        g_menu_drop_col = g_menu_bar_col = pix;
        draw_icon(2, (IconSheet__v2 *)(col), &port, 0, 0);
        g_menu_drop_col2 = g_menu_bar_col2 = pix;
        draw_icon(3, (IconSheet__v2 *)(col), &port, 0, 0);
        g_menu_sel_col = g_menu_title_col = pix;
        draw_icon(4, (IconSheet__v2 *)(col), &port, 0, 0);
        g_menu_sel_col2 = g_menu_title_col2 = pix;
        draw_icon(5, (IconSheet__v2 *)(col), &port, 0, 0);
        g_menu_drop_color = g_menu_bar_color = pix;
        draw_icon(6, (IconSheet__v2 *)(col), &port, 0, 0);
        g_menu_drop_alt = g_menu_bar_alt = pix;
        draw_icon(7, (IconSheet__v2 *)(col), &port, 0, 0);
        g_menu_drop_hi = g_menu_bar_color = pix;
        Popup_dtor(col);
    }
}
