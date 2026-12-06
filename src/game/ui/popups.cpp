/* ui/popups.cpp -- popups: messages, questions, lists.
 *
 * From decomp/src/ovl23_6be50. */
#include "port.h"
#include "i18n.h" /* opencol: its own words */
#include "ui/ui.h"
#include "data/data.h"
#include "gfx/gfx.h"
#include "lib/lib.h"
#include "natives/natives.h"
#include "politics/politics.h"
#include "sound/sound.h"
#include "view/view.h"
#include "log.h"          /* opencol: the log */
#include "colony_names.h" /* opencol: the founding name box's die */

void popup_set_dude_name(char *name, DosPopup *p)
{
    p->dude_name = heap_get((int32_t)(strlen(name) + 1), (Arena *)(p->arena));
    _fstrcpy(p->dude_name, name);
}

void popup_dude_tribe(DosPopup *p)
{
    int16_t mood;
    DOS_LOCAL(char, name, [20]);

    if (g_popup_tribe > 7) {
        strcpy(name, LIT("KING"));
        g_king_frame = g_king_anim = 1;
        g_king_next_frame = get_ticks() + 240;
    } else {
        mood = piss_factor(pissed(g_popup_tribe, g_game.player_nation));
        strcpy(name, LIT("IND0A0"));
        name[3] += g_popup_tribe;
        name[5] += mood;
    }
    popup_set_dude_name(name, p);
}

void popup_dude_ms(DosPopup *p)
{
    DOS_LOCAL(char, name, [20]);

    strcpy(name, LIT("MSS0"));
    name[3] += g_popup_dude;
    popup_set_dude_name(name, p);
}

void popup_dude_myr(DosPopup *p)
{
    DOS_LOCAL(char, name, [20]);

    strcpy(name, LIT("MYR0"));
    name[3] += g_popup_nation;
    popup_set_dude_name(name, p);
}

void popup_load_dude(DosPopup *p)
{
    DosSprite *second;
    DosSprite *dd;
    int16_t old;
    int16_t king;
    DOS_LOCAL(char, colors, [0x30]);
    DOS_LOCAL(char, fname, [0x50]);

    if (p->dude_name == 0)
        return;
    king = g_popup_tribe > 7 ? 1 : 0;
    p->dude = heap_get(20L, (Arena *)(p->arena));
    dd = p->dude;
    dd->next = 0;
    if (king) {
        second = (DosSprite *)(heap_get(20L, (Arena *)(p->arena)));
        dd->next = second;
    }
    _fstrcpy(fname, p->dude_name);
    old = g_water_cycling;
    g_water_cycling = 0;
    vram_stash(1);
    _fmemcpy(colors, (char *)mem_far(0xa000fc00), 48);
    g_palette_dest = (char *)mem_far(0xa000fc00);
    dd->sheet = sheet_load(fname, 0);
    if (dd->sheet == 0) {
        pool_reset();
        g_dude_anim = 1;
        dd->sheet = pool_load(fname, 0);
    }
    _fmemcpy((char *)mem_far(0xa000fc00), colors, 48);
    g_palette_dest = 0;
    if (dd->sheet == 0) {
        p->dude = 0;
    } else {
        if (king) {
            strcat(fname, LIT("2"));
            if (g_dude_anim == 0)
                second->sheet = sheet_load(fname, 0);
            if (second->sheet == 0 && g_dude_anim == 0) {
                g_dude_anim = 2;
                pool_reset();
            }
            if (g_dude_anim != 0)
                second->sheet = pool_load(fname, 0);
        }
        vram_stash(0);
        if (king && second->sheet == 0) {
            if (g_dude_anim != 1)
                Popup_dtor(dd->sheet);
            p->dude = 0;
        }
        set_palette((uint8_t *)((char *)mem_far(0xa000fc00)));
    }
    g_palette_dest = 0;
    g_water_cycling = old;
}

void popup_fill(int16_t x, int16_t y, int16_t w, DosPort port, int16_t h, int16_t sx, int16_t sy, int16_t c,
                char color, char color2, int16_t d, int16_t e)
{
    if (g_popup_tile__near_DosPort != 0 && color == 7) {
        if (g_popup_over_europe != 0) {
            port_blit(x, y, w, g_europe_port, port, h);
            return;
        }
        fill_rect_tiled(port, *g_popup_tile__near_DosPort, x, y, w, h, sx, sy);
        return;
    }
    fill_rect(x, y, w, port, h, color);
}

void set_name_slot(int16_t slot, char *s)
{
    _fstrcpy(g_name_slots[slot], s);
}

void popup_say(int16_t slot, int16_t word)
{
    set_name_slot(slot, strings(word));
}

void popup_country(int16_t slot, int16_t flag, int16_t nation)
{
    DOS_LOCAL(char, buf, [0x50]);

    buf[0] = 0;
    say_country(nation, flag, buf);
    set_name_slot(slot, buf);
}

void set_text_arg_l(int16_t slot, int32_t v)
{
    g_text_args[slot] = v;
}

void style_init(TextStyle *st, DosFont *font, int16_t spacing, int16_t color, int16_t hi_color,
                int16_t alt_color, int16_t shadow, int16_t ca)
{
    st->spacing = spacing;
    st->color = color;
    st->hi_color = hi_color;
    st->alt_color = alt_color;
    st->shadow = shadow;
    st->ca = ca;
    st->font = font;
}

int16_t style_text_width(TextStyle *st, char *s)
{
    DOS_LOCAL(char, tmp, [0x50]);
    uint8_t *s2;
    int16_t w;

    _fstrcpy(tmp, s);
    for (s2 = (uint8_t *)(tmp); *s2 != 0;) {
        if (strchr(LIT("~{}|"), *s2) != 0)
            strcpy((char *)(s2), (const char *)(s2 + 1));
        else
            s2++;
    }
    w = text_width(st->spacing, st->font, tmp);
    return w;
}

void style_color(int16_t hi, int16_t alt, TextStyle *st)
{
    if (hi)
        text_colors(-1, st->hi_color, st->shadow, st->ca);
    else if (alt)
        text_colors(-1, st->alt_color, st->shadow, st->ca);
    else
        text_colors(-1, st->color, st->shadow, st->ca);
}

int16_t style_draw_text(int16_t x, int16_t y, int16_t flags, TextStyle *st, char *s)
{
    DOS_LOCAL(char, one, [2]);
    int16_t hl;
    char *s2;

    hl = flags & 1;
    one[1] = 0;
    style_color(hl, g_text_alt, st);
    for (s2 = s; *s2 != 0;) {
        switch (*s2) {
        case '~':
            style_color(hl, g_text_alt == 0, st);
            s2++;
            one[0] = *s2;
            x = draw_text(&g_screen_port, x, y, (uint8_t *)(st->font), one, st->spacing) + st->spacing;
            style_color(hl, g_text_alt, st);
            break;
        default:
            one[0] = *s2;
            x = draw_text(&g_screen_port, x, y, (uint8_t *)(st->font), one, st->spacing) + st->spacing;
            break;
        case '{':
            g_text_alt = 1;
            style_color(hl, g_text_alt, st);
            break;
        case '}':
            g_text_alt = 0;
            style_color(hl, g_text_alt, st);
            break;
        case '|':
            return x;
        }
        s2++;
    }
    return x;
}

int16_t hotkey_of(uint8_t *s)
{
    int16_t r;
    uint8_t *last;
    uint8_t *first;

    r = 0;
    last = (uint8_t *)(_fstrrchr((const char *)(s), '~'));
    first = (uint8_t *)(_fstrchr((const char *)(s), '~'));
    if (first != last && first[1] == 'F' && isdigit(last[1]))
        r = last[1] + 266;
    else if (last != 0) {
        r = islower(last[1]) ? _toupper(last[1]) : last[1];
    }
    return r;
}

DosPopup *popup_create(int16_t size, DosFont *font)
{
    DosPopup *result;
    void *m;
    DosPopup *dp;
    void *a;
    void *e;

    result = 0;
    g_king_anim = 0;
    g_dude_anim = 0;
    m = far_alloc((uint16_t)(size + 150));
    if (m == 0)
        return result;
    {
        dp = (DosPopup *)m;
        e = (char *)m + 150;
        a = dp->arena;
        arena_wrap(41, (Arena *)(a), (char *)(e), (int32_t)size);
        dp->sel_item = 0;
        dp->first_sprite = 0;
        (*(int16_t *)&dp->flags) = g_popup_flags;
        dp->pos_x = g_popup_x;
        dp->pos_y = g_popup_y;
        g_popup_y = g_popup_x = -1;
        dp->width = 80;
        dp->f32 = dp->list_rows = 4;
        dp->col0 = g_popup_col0;
        dp->col1 = g_popup_col1;
        dp->col2 = g_popup_col2;
        dp->col3 = g_popup_col3;
        dp->col4 = g_popup_col4;
        dp->row_gap = (dp->flags & 0x10) ? 0 : 3;
        dp->margin = (dp->flags & 0x10) ? 0 : 2;
        dp->items = 0;
        dp->lines = 0;
        dp->sprites = 0;
        dp->edits = 0;
        dp->last_item = 0;
        dp->attach = 0;
        dp->dude = 0;
        dp->dude_name = 0;
        dp->result = 0;
        dp->n_items = 0;
        dp->n_lines = 0;
        dp->n_sprites = 0;
        dp->n_edits = 0;
        g_popup_flags = 0;
        dp->item_w = 0;
        dp->items_x = 0;
        dp->items_y = 0;
        dp->text_x = 0;
        dp->text_y = 0;
        dp->spr_h = 0;
        dp->spr_lw = 0;
        dp->edit_w = 0;
        dp->f36 = 0;
        dp->f38 = 0;
        dp->f4a = 0;
        style_init(&dp->style, font, 0, g_popup_text_color, g_popup_text_hi, g_popup_text_alt,
                   g_popup_text_shadow, g_popup_1f52);
        if (g_mouse_on == 0)
            dp->flags |= 0x80;
        result = dp;
    }
    if (m != 0 && (DosPopup *)m != result)
        Popup_dtor((void *)m);
    return result;
}

DosItem *Popup_find_item(int16_t key, DosPopup *p)
{
    int16_t found;
    DosItem *it;
    DosItem *result;

    found = 0;
    result = 0;
    it = p->items;
    while (found == 0) {
        if (it == 0)
            break;
        if (it->key == key) {
            found = 1;
            result = it;
        } else
            it = it->next;
    }
    return result;
}

void Popup_grey(DosPopup *p, int16_t key, int16_t on)
{
    DosItem *it;

    it = Popup_find_item(key, p);
    if (on)
        it->flags |= 1;
    else
        it->flags &= ~1;
}

void Popup_hilite(DosPopup *p, int16_t key, int16_t on)
{
    DosItem *it;

    it = Popup_find_item(key, p);
    if (on)
        it->flags |= 2;
    else
        it->flags &= ~2;
}

void popup_ungrey_all(DosPopup *p)
{
    DosItem *it;

    it = p->items;
    while (it != 0) {
        it->flags &= ~1;
        it = it->next;
    }
}

int16_t Popup_get_value(DosPopup *p, int16_t key)
{
    int16_t r;
    DosItem *it;

    r = 0;
    it = Popup_find_item(key, p);
    if (it != 0)
        r = it->value;
    return r;
}

void Popup_set_value(DosPopup *p, int16_t key, int16_t v)
{
    DosItem *it;

    it = Popup_find_item(key, p);
    if (it != 0)
        it->value = v;
}

void Popup_set_active(DosPopup *p, int16_t key)
{
    p->sel_item = Popup_find_item(key, p);
}

DosItem *Popup_item(DosPopup *p, char *s, int16_t key)
{
    DosItem *item;
    DosItem *prev;
    int16_t mark;
    DOS_LOCAL(char, box, [0x14]);
    int16_t w;

    item = p->items;
    prev = 0;
    while (item != 0) {
        prev = item;
        item = item->next;
    }
    item = (DosItem *)(heap_get(24L, (Arena *)(p->arena)));
    if (prev != 0) {
        prev->next = item;
        item->prev = prev;
    } else {
        p->sel_item = p->items = item;
        item->prev = 0;
    }
    p->last_item = item;
    if (p->flags & 4) {
        mark = 3;
        strcpy(box, LIT("~[ "));
    } else {
        mark = 0;
        box[0] = 0;
    }
    item->next = 0;
    item->flags = 0;
    item->value = 0;
    item->text = heap_get((uint32_t)(_fstrlen(s) + mark + 1), (Arena *)(p->arena));
    _fstrcpy(item->text, box);
    _fstrcat(item->text, s);
    if (*s == 0)
        item->flags |= 1;
    item->key = key;
    item->hotkey = hotkey_of((uint8_t *)(s));
    w = style_text_width(&p->style, item->text);
    w += (int16_t)((p->margin * 2) + p->list_rows);
    if (_fstrchr(item->text, '|') != 0)
        w += p->list_rows;
    p->item_w = max(p->item_w, w);
    p->n_items++;
    return item;
}

DosItem *Popup_check(DosPopup *p, char *s, int16_t key, int16_t on)
{
    DosItem *it;

    p->flags |= 5;
    it = Popup_item(p, s, key);
    if (it != 0)
        it->value = on;
    return it;
}

void Popup_set_width(DosPopup *p, int16_t w)
{
    p->width = w;
}

DosLine *Popup_string(DosPopup *p, char *s)
{
    DosLine *prev;
    DosLine *item;

    item = p->lines;
    prev = 0;
    while (item != 0) {
        prev = item;
        item = item->next;
    }
    item = (DosLine *)(heap_get(10L, (Arena *)(p->arena)));
    if (prev != 0)
        prev->next = item;
    else
        p->lines = item;
    item->next = 0;
    item->flags = 0;
    if (*s == '^') {
        s++;
        if (*s == '^') {
            item->flags = 1;
            s++;
        } else
            item->flags |= 2;
    }
    item->text = heap_get((uint32_t)(_fstrlen(s) + 1), (Arena *)(p->arena));
    _fstrcpy(item->text, s);
    p->n_lines++;
    return item;
}

DosEdit *Popup_edit(DosPopup *p, char *label, char *init, int16_t len)
{
    DosEdit *ed;
    DosEdit *prev;

    ed = p->edits;
    prev = 0;
    while (ed != 0) {
        prev = ed;
        ed = ed->next;
    }
    ed = (DosEdit *)(heap_get(20L, (Arena *)(p->arena)));
    if (prev != 0)
        prev->next = ed;
    else
        p->edits = ed;
    ed->next = 0;
    ed->flags = 0;
    ed->label = heap_get((uint32_t)(_fstrlen(label) + 2), (Arena *)(p->arena));
    _fstrcpy(ed->label, label);
    _fstrcat(ed->label, LIT(" "));
    ed->label_w = style_text_width(&p->style, ed->label);
    ed->label_w += colony_name_die_room(font_height(p->style.font) + 5); /* opencol: the die's room */
    ed->len = len;
    ed->buf = heap_get((int32_t)((int16_t)(len + 1)), (Arena *)(p->arena));
    ed->field_w = style_text_width(&p->style, LIT("W")) * len;
    p->edit_w = max((int16_t)((ed->label_w + ed->field_w) + 10), p->edit_w);
    if (init == 0)
        ed->buf[0] = 0;
    else {
        _fstrncpy(ed->buf, init, len);
        ed->buf[len] = 0;
        if (_fstrlen(ed->buf) != 0)
            ed->flags |= 0x80;
    }
    p->n_edits++;
    return ed;
}

int16_t font_height(DosFont *c)
{
    int16_t r;

    r = c->height;
    if (r == 6 && g_popup_over_europe == 0)
        r = 5;
    return r;
}

DosSprite *Popup_sprite(DosPopup *p, IconSheet *sheet, int16_t idx, char *label, int16_t key)
{
    int16_t a;
    DosSprite *last;
    DosSprite *spr;
    int16_t h;
    int16_t x1;
    int16_t len;

    spr = p->sprites;
    last = 0;
    while (spr != 0) {
        last = spr;
        spr = spr->next;
    }
    spr = (DosSprite *)(heap_get(20L, (Arena *)(p->arena)));
    if (last != 0) {
        last->next = spr;
        spr->x = last->x2;
    } else {
        p->first_sprite = p->sprites = spr;
        spr->x = p->row_gap + p->f4a;
    }
    spr->next = 0;
    spr->sheet = sheet;
    spr->idx = idx;
    spr->key = key;
    if (label != 0) {
        if (p->items == 0)
            p->width = 0;
        spr->label = heap_get((uint32_t)(_fstrlen(label) + 1), (Arena *)(p->arena));
        _fstrcpy(spr->label, label);
        len = (style_text_width(&p->style, label) + p->row_gap) + p->f32;
        h = font_height(p->style.font);
    } else {
        spr->label = 0;
        len = 0;
        h = 0;
    }
    if (p->flags & 2)
        x1 = a = 16;
    else {
        a = sheet->icon[idx].w;
        x1 = sheet->icon[idx].h;
    }
    spr->x2 = max(x1, h) + p->row_gap + spr->x;
    p->spr_h = max(p->spr_h, a);
    p->spr_lw = max(p->spr_lw, len);
    p->n_sprites++;
    return spr;
}

DosAttach *popup_attach(DosPopup *p, void *a, int16_t b)
{
    p->attach = heap_get(20L, (Arena *)(p->arena));
    p->attach->a = a;
    p->attach->b = b;
    return p->attach;
}

int16_t popup_draw_line(int16_t x, int16_t y, DosPopup *p, char *s)
{

    return style_draw_text(x + (p->margin + p->text_x), y, 0, &p->style, s);
}

int16_t popup_wrap_lines(int16_t draw, DosPopup *p)
{
    char *s;
    int16_t curws;
    int16_t maxwx;
    DOS_LOCAL(char, bufx, [0x100]);
    DosLine *line;
    int16_t y;
    char *sp9;
    DOS_LOCAL(char, word, [0x50]);
    int16_t xv;
    int16_t hv;
    int16_t ww;
    int16_t len;

    line = p->lines;
    maxwx = p->width - (p->margin * 2);
    y = p->text_y;
    bufx[0] = 0;
    curws = hv = 0;
    while (line != 0) {
        s = line->text;
        if (line->flags & 3) {
            if (bufx[0] != 0) {
                if (draw)
                    popup_draw_line(0, y, p, bufx);
                hv += (int16_t)(font_height(p->style.font) + 1);
                y += (int16_t)(font_height(p->style.font) + 1);
                bufx[0] = 0;
                curws = 0;
            }
            if (draw) {
                if (line->flags & 1)
                    xv = (maxwx >> 1) - (style_text_width(&p->style, s) >> 1);
                else
                    xv = 0;
                popup_draw_line(xv, y, p, s);
            }
            while (*s != 0)
                s++;
            hv += (int16_t)(font_height(p->style.font) + 1);
            y += (int16_t)(font_height(p->style.font) + 1);
        }
        while (_fstrlen(s) != 0) {
            while (*s == ' ')
                s++;
            sp9 = _fstrchr(s, ' ');
            if (sp9 != 0)
                *sp9 = 0;
            len = _fstrlen(s);
            word[0] = 0;
            if (bufx[0] != 0)
                strcat(word, LIT(" "));
            _fstrcat(word, s);
            ww = style_text_width(&p->style, word);
            if ((int16_t)((p->style.spacing + ww) + curws) > maxwx) {
                if (draw)
                    popup_draw_line(0, y, p, bufx);
                hv += (int16_t)(font_height(p->style.font) + 1);
                y += (int16_t)(font_height(p->style.font) + 1);
                while (word[0] == ' ')
                    strcpy(word, word + 1);
                bufx[0] = 0;
                curws = 0;
            }
            _fstrcat(bufx, word);
            curws += (int16_t)(p->style.spacing + ww);
            if (sp9 != 0)
                *sp9 = ' ';
            s += len;
        }
        line = line->next;
    }
    if (bufx[0] != 0) {
        if (draw)
            popup_draw_line(0, y, p, bufx);
        hv += (int16_t)(font_height(p->style.font) + 1);
        y += (int16_t)(font_height(p->style.font) + 1);
        bufx[0] = 0;
    }
    return hv;
}

/* popup_layout with a speaker's picture (a dude's or a nation's): the picture beside the text, and
 * the popup's rectangle around both; a popup too tall for its picture gets flag 0x40 instead */
static void popup_place_picture(DosPopup *p, DosSprite *spr, int16_t right)
{
    int16_t a14;
    int16_t a12v;
    int16_t a10x;
    int16_t u3s;
    int16_t nhv;
    int16_t tw1;
    int16_t dh;
    int16_t dw1;

    dw1 = ((DosAnim *)spr->sheet)->w;
    dh = ((DosAnim *)spr->sheet)->h;
    a10x = ((DosAnim *)spr->sheet)->f10;
    a12v = ((DosAnim *)spr->sheet)->f12;
    a14 = ((DosAnim *)spr->sheet)->f14;
    nhv = dh - min(a10x, dh) + p->h;
    if (nhv >= 200) {
        p->flags |= 0x40;
        return;
    }
    spr->x = LAYOUT_CY(100) - (nhv >> 1);
    p->r_y = spr->x;
    p->r_h = max(nhv, dh);
    p->y = (spr->x - a10x) + dh;
    switch (a12v) {
    case 0:
        tw1 = (p->w - a14) + dw1;
        if (tw1 > 320) {
            a14 += (int16_t)(tw1 - 320);
            tw1 = 320;
        }
        spr->idx = LAYOUT_CX(160) - (tw1 >> 1);
        p->r_x = spr->idx;
        p->r_w = tw1;
        p->x = (spr->idx - a14) + dw1;
        break;
    case 1:
        u3s = p->x;
        spr->idx = LAYOUT_CX(160) - (dw1 >> 1);
        p->r_x = min(u3s, spr->idx);
        right = max((int16_t)((spr->idx + dw1) - 1), right);
        p->r_w = (right - p->r_x) + 1;
        break;
    case 2:
        tw1 = (p->w - a14) + dw1;
        if (tw1 > 320) {
            a14 += (int16_t)(tw1 - 320);
            tw1 = 320;
        }
        p->r_x = p->x = LAYOUT_CX(160) - (tw1 >> 1);
        p->r_w = tw1;
        spr->idx = (p->x + p->w) - a14;
        break;
    }
}

int16_t popup_layout(DosPopup *p)
{
    int16_t u1;
    int16_t sx;
    int16_t ih9;
    DosSprite *spr;
    int16_t tots;
    int16_t ok;
    int16_t off;
    int16_t th;
    int16_t tw1;
    /* Block-scope externs: symbols with no frame slot. 11 here put dh (and everything
     * after) where `max(nhv, dh)` loads dh first; 8 more put eh_ where `eh_ + ih9 + th`
     * starts from eh_. See the module header. */
    int16_t dh;
    int16_t left;
    int16_t bottom7;
    int16_t dw1;
    int16_t eh_;
    int16_t right;

    ok = 1;
    eh_ = ih9 = th = 0;
    if (p->n_edits != 0 && p->n_items != 0) {
        p->n_edits = 0;
        p->edits = 0;
    }
    /* a position given (by the text's @X/@Y, or the caller) is the original screen's: in the
     * wide view's map, the same place in a 320 x 200 frame at the screen's centre (canvas.h) */
    p->x = p->pos_x == -1 ? -1 : LAYOUT_CX(p->pos_x);
    p->y = p->pos_y == -1 ? -1 : LAYOUT_CY(p->pos_y);
    p->w = 0;
    p->h = (p->f4a * 2) + p->row_gap;
    p->text_x = (p->flags & 0x10) ? 0 : 3;
    p->text_y = p->text_x + p->row_gap;
    p->items_x = p->text_x;
    p->items_y = p->text_y;
    p->item_w = p->edit_w = p->width = max(max(p->width, p->item_w), p->edit_w);
    if ((int16_t)(((p->n_items + p->n_lines) + p->n_sprites) + p->n_edits) == 0)
        return ok;
    {
        sx = 0;
        if (p->sprites != 0) {
            u1 = ((p->margin + p->spr_h) + p->spr_lw) + p->f32;
            p->w += u1;
            p->text_x += u1;
            p->items_x += u1;
            p->f36 += u1;
            spr = p->sprites;
            while (spr != 0) {
                sx = spr->x2;
                spr = spr->next;
            }
        }
        if (p->lines != 0) {
            th = popup_wrap_lines(0, p);
            p->items_y += (int16_t)(p->row_gap + th);
            p->f38 += (int16_t)(p->row_gap + th);
        }
        if (p->items != 0)
            ih9 = (font_height(p->style.font) + p->row_gap) * p->n_items;
        if (p->edits != 0)
            eh_ = ((font_height(p->style.font) + p->row_gap) + 5) * p->n_edits;
        tots = (eh_ + ih9) + th;
        if (tots != 0)
            tots += p->row_gap;
        p->h += max(sx, tots) + ((p->flags & 0x10) ? 0 : 3) * 2;
        p->w += p->item_w + ((p->flags & 0x10) ? 0 : 3) * 2;
        if (g_popup_help) {
            if (p->style.font == g_font)
                p->h += 6;
            else
                p->h += 3;
        }
        if (p->x == -1)
            p->x = LAYOUT_CX(160) - (p->w >> 1);
        if (p->y == -1)
            p->y = LAYOUT_CY(100) - (p->h >> 1);
        bottom7 = p->h + p->y;
        right = p->w + p->x;
        if (right > SCREEN_W)
            p->x += (int16_t)(SCREEN_W - right);
        if (bottom7 > SCREEN_H)
            p->y += (int16_t)(SCREEN_H - bottom7);
        if (p->x < 0 || p->y < 0)
            fatal_error(-81, 2, 41, (int32_t)p->x, (int32_t)p->y);
        p->r_x = p->x;
        p->r_y = p->y;
        p->r_w = p->w;
        p->r_h = p->h;
        if (p->dude != 0) {
            spr = p->dude;
            if (g_popup_tribe >= 0) {
                dh = ((DosAnim *)spr->sheet)->h + 3;
                off = -3;
                dw1 = ((DosAnim *)spr->sheet)->w + 3;
                tw1 = (p->w + dw1) + 3;
                if (tw1 > 320) {
                    off = tw1 - 323;
                    tw1 = 320;
                }
                if (g_popup_tribe == TRIBE_INCAS || g_popup_tribe == TRIBE_IROQUOIS
                    || g_popup_tribe == TRIBE_APACHE || g_popup_tribe == TRIBE_TUPI || g_popup_tribe == 8)
                    left = 1;
                else
                    left = 0;
                p->r_w = tw1;
                if (left) {
                    p->r_x = LAYOUT_CX(160) - (tw1 >> 1);
                    spr->idx = p->r_x;
                    p->x = (p->r_x - off) + dw1;
                } else {
                    p->x = p->r_x = LAYOUT_CX(160) - (tw1 >> 1);
                    spr->idx = (p->x + p->w) - off;
                }
                spr->x = LAYOUT_CY(100) - (dh >> 1);
                p->r_y = min(spr->x, p->y);
                p->r_h = max((int16_t)((spr->x + dh) - 1), bottom7) - p->r_y + 1;
            }
            if (g_popup_dude >= 0 || g_popup_nation >= 0)
                popup_place_picture(p, spr, right);
        }
        p->items_x += p->x;
        p->items_y += p->y;
        p->text_x += p->x;
        p->text_y += p->y;
        p->f36 += p->x;
        p->f38 += p->y;
        ok = 0;
    }
    return ok;
}

void popup_show(DosPopup *p)
{
    if (g_popup_defer_show == 0 || (p->flags & 0x20) == 0)
        screen_update(p->r_x, p->r_y, p->r_x, p->r_y, p->r_w, p->r_h);
}

void popup_draw_help(DosPopup *p)
{
    int16_t x;
    int16_t yv;
    DOS_LOCAL(char, buf, [0x50]);

    if (g_popup_help) {
        x = (p->w + p->x) - 2;
        yv = (p->h + p->y) - 7;
        if (p->style.font == g_font)
            yv -= 2;
        buf[0] = 0;
        say_string(buf, g_misc_words[MISC_F1_FOR_HELP]);
        draw_string_right(buf, x, yv, g_colour_table[1]);
    }
}

void popup_draw_dude(DosPopup *p)
{
    DosSprite *d;
    int16_t king;
    uint16_t vx;
    int16_t wx;

    king = g_popup_tribe > 7 ? 1 : 0;
    if (p->dude != 0 && (p->flags & 0x40) == 0) {
        d = p->dude;
        draw_icon(vx = 1, (IconSheet__v2 *)(d->sheet), &g_screen_port, d->idx, d->x);
        if (king && g_king_anim && g_king_frame > 0)
            draw_icon(wx = g_king_frame, (IconSheet__v2 *)(d->next->sheet), &g_screen_port, d->idx, d->x);
    }
}

void popup_draw_items(int16_t full, DosPopup *p)
{
    int16_t bwx;
    char *bar;
    int16_t x;
    int16_t y;
    int16_t cy;
    DosItem *it;

    x = (p->items_x + p->margin) + p->list_rows;
    y = p->items_y;
    it = p->items;
    if (full)
        popup_fill((x - p->list_rows) - 1, y, ((1 - p->margin) * 2) + p->item_w, g_screen_port,
                   (font_height(p->style.font) + p->row_gap) * p->n_items, p->x, p->y, p->w, (char)p->col0,
                   (char)p->col1, 0, 0);
    while (it != 0) {
        g_text_alt = it->flags & 2;
        if (it == p->sel_item)
            popup_fill((x - p->list_rows) - 1, y, ((1 - p->margin) * 2) + p->item_w, g_screen_port,
                       font_height(p->style.font) + 2, p->x, p->y, p->w, (char)p->col2, (char)p->col3, 0, 0);
        if (*it->text == 0) {
            cy = (font_height(p->style.font) >> 1) + y;
            fill_rect(x - p->list_rows, cy, p->item_w - (p->margin * 2), g_screen_port, 1,
                      (char)p->style.color);
        } else {
            if (p->flags & 4)
                it->text[1] = it->value == 0 ? '[' : ']';
            style_draw_text(x, y + 1, it->flags, &p->style, it->text);
            bar = _fstrchr(it->text, '|');
            if (bar != 0) {
                bar++;
                bwx = style_text_width(&p->style, bar);
                style_draw_text(((p->item_w - ((p->margin + p->list_rows) * 2)) - bwx) + x, y + 1, it->flags,
                                &p->style, bar);
            }
        }
        y += (int16_t)(font_height(p->style.font) + p->row_gap);
        it = it->next;
    }
    if (full) {
        if (g_popup_tribe < 0)
            popup_draw_dude(p);
        popup_draw_help(p);
        popup_show(p);
    }
}

void popup_draw_edits(int16_t full, DosPopup *p)
{
    int16_t fxs;
    int16_t ix;
    int16_t fys;
    int16_t iy;
    DosEdit *ed;
    DOS_LOCAL(char, buf, [0x50]);
    int16_t iwn;
    int16_t ty;
    int16_t yv;
    int16_t x7;
    int16_t fh;
    int16_t ihn;
    int16_t fw2;

    g_text_alt = 0;
    x7 = p->items_x + p->margin;
    yv = p->items_y;
    ed = p->edits;
    while (ed != 0) {
        _fstrcpy(buf, ed->buf);
        if ((int16_t)strlen(buf) < ed->len)
            strcat(buf, LIT("_"));
        ty = yv + 3;
        style_draw_text(x7, ty, 0, &p->style, ed->label);
        fxs = ed->label_w + x7;
        fys = yv;
        fw2 = ed->field_w + 6;
        fh = font_height(p->style.font) + 5;
        /* opencol: the die, after the label (colony_names.h) */
        colony_name_die_draw(x7 + style_text_width(&p->style, ed->label), yv, fh, p->style.color);
        frame_rect(fxs, yv, (fw2 + fxs) - 1, g_screen_port, (fh + yv) - 1, (char)p->style.color);
        ix = fxs + 2;
        iwn = fw2 - 4;
        iy = yv + 2;
        ihn = fh - 4;
        popup_fill(ix, iy, iwn, g_screen_port, ihn, p->x, p->y, p->w, (char)p->col0, (char)p->col1, 0, 0);
        if (ed->flags & 0x80) {
            iwn = style_text_width(&p->style, ed->buf) + 2;
            popup_fill(ix, iy, iwn, g_screen_port, ihn, p->x, p->y, p->w, (char)p->col2, (char)p->col3, 0, 0);
        }
        style_draw_text(fxs + 3, fys + 3, 0, &p->style, buf);
        ed = ed->next;
    }
    if (full) {
        popup_draw_help(p);
        popup_show(p);
    }
}

void popup_draw_sprites(int16_t labels, int16_t full, int16_t hilite, DosPopup *p)
{
    int16_t oyn;
    int16_t ub;
    int16_t ox;
    int16_t uc;
    int16_t lx4;
    DosSprite *sprs;
    int16_t ud;
    int16_t ihx;
    int16_t lastx;

    g_text_alt = 0;
    if (p->sprites == 0)
        return;
    sprs = p->sprites;
    while (sprs->next != 0)
        sprs = sprs->next;
    lastx = sprs->x2;
    sprs = p->sprites;
    ub = ((p->flags & 0x10) ? 0 : 3) + p->x;
    oyn = ((p->flags & 0x10) ? 0 : 3) + p->y;
    ox = ub + p->margin;
    if (p->flags & 2)
        ihx = 16;
    else
        ihx = sprs->sheet->icon[sprs->idx].w;
    uc = (lastx - sprs->x) + 1;
    if (full)
        popup_fill(ox - 1, (sprs->x + oyn) - 1, ihx + 2, g_screen_port, uc + 2, p->x, p->y, p->w,
                   (char)p->col0, (char)p->col1, 0, 0);
    while (sprs != 0) {
        if (p->flags & 2)
            piece_draw(sprs->idx, 0, ox, sprs->x + oyn, 16, 100);
        else
            draw_icon(sprs->idx, (IconSheet__v2 *)(sprs->sheet), &g_screen_port, ox, sprs->x + oyn);
        if (sprs == p->first_sprite && hilite && (p->flags & 0x80) && p->attach != 0)
            frame_rect(ox - 1, (sprs->x + oyn) - 1, ox + 16, g_screen_port, (sprs->x + oyn) + 16, 15);
        if (labels && sprs->label != 0) {
            lx4 = ((p->row_gap + p->spr_h) + p->f32) + ox;
            ud = (((((int16_t)(sprs->x2 - sprs->x)) >> 1) - (font_height(p->style.font) >> 1)) + sprs->x)
                + oyn;
            style_draw_text(lx4, ud, 0, &p->style, sprs->label);
        }
        sprs = sprs->next;
    }
    if (full) {
        popup_draw_help(p);
        popup_show(p);
    }
}

void popup_frame(DosPopup *p, int16_t x, int16_t y, int16_t w, int16_t h)
{
    int16_t ix;
    int16_t iy;
    int16_t iws;
    int16_t ihs;
    int16_t px;
    int16_t py;
    int16_t pw;
    int16_t havepx;

    havepx = 0;
    if (p != 0)
        havepx = 1;
    if (havepx) {
        px = p->x;
        py = p->y;
        pw = p->w;
    } else {
        px = x;
        py = y;
        pw = w;
    }
    if (p == 0 || (p->flags & 0x10) == 0) {
        frame_rect(x, y, (w + x) - 1, g_screen_port, (h + y) - 1, 0);
        frame_rect(x + 1, y + 1, (w + x) - 2, g_screen_port, (h + y) - 2, (char)g_popup_col4);
        vline(x + 2, y + 2, (h + y) - 3, g_screen_port, (char)g_popup_edge_bl);
        vline((w + x) - 3, y + 2, (h + y) - 3, g_screen_port, (char)g_popup_edge_tr);
        hline(x + 2, (w + x) - 3, y + 2, g_screen_port, (char)g_popup_edge_tr);
        hline(x + 2, (w + x) - 3, (h + y) - 3, g_screen_port, (char)g_popup_edge_bl);
    }
    ix = (havepx ? ((p->flags & 0x10) ? 0 : 3) : 3) + x;
    iy = (havepx ? ((p->flags & 0x10) ? 0 : 3) : 3) + y;
    iws = w - (havepx ? ((p->flags & 0x10) ? 0 : 3) : 3) * 2;
    ihs = h - (havepx ? ((p->flags & 0x10) ? 0 : 3) : 3) * 2;
    popup_fill(ix, iy, iws, g_screen_port, ihs, px, py, pw, (char)g_popup_col0, (char)g_popup_col1, 0, 0);
}

int16_t popup_draw(DosPopup *p)
{
    DOS_LOCAL(char, bufs, [0x54]);
    (void)bufs; /* unused: its slot on the DOS stack places the ones after it */
    int16_t r;
    int16_t x;
    int16_t y;
    int16_t ws;
    int16_t hs;

    r = 1;
    if (popup_layout(p) == 0) {
        g_text_alt = 0;
        x = p->x;
        y = p->y;
        ws = p->w;
        hs = p->h;
        if (g_popup_tribe >= 0)
            popup_draw_dude(p);
        popup_frame(p, x, y, ws, hs);
        popup_draw_sprites(1, 0, 1, p);
        g_text_alt = 0;
        popup_wrap_lines(1, p);
        popup_draw_items(0, p);
        popup_draw_edits(0, p);
        if (g_popup_tribe < 0)
            popup_draw_dude(p);
        popup_draw_help(p);
        popup_show(p);
        r = 0;
    }
    return r;
}

void popup_select_sprite(DosPopup *p, DosSprite *spr)
{
    p->first_sprite = spr;
    popup_draw_sprites(0, 1, 1, p);
}

/* Popup_exec's last steps, on every way out: the next popup starts with no speaker and no help,
 * the check boxes' values kept */
static int16_t popup_exec_end(DosPopup *p)
{
    int16_t i;

    g_popup_nation = g_popup_dude = g_popup_tribe = -1;
    g_popup_help = g_popup_over_europe = 0;
    if (p->flags & 4) {
        g_check_mask = 0;
        for (i = 0; i < p->n_items; i++)
            if (Popup_get_value(p, i + 1))
                g_check_mask |= (int16_t)(1 << i);
    }
    input_reset();
    if (g_dude_anim)
        pool_setup();
    return p->result;
}

int16_t Popup_exec(DosPopup *p)
{
    int16_t redraw;
    int16_t i;
    int16_t king;
    DosSprite *dude7 = 0;
    DOS_LOCAL(char, chn, [2]);
    int16_t saved = 0;
    DosSprite *spr;
    int16_t iy;
    int32_t t05;
    int16_t full;
    DOS_LOCAL(int16_t, runningx, );
    DOS_LOCAL(int16_t, rowh, );
    DosEdit *ed;
    int16_t key4;
    int32_t now;
    DosItem *it;
    DOS_LOCAL(int16_t, outside, );
    int16_t tries;
    int16_t ux;
    int16_t found;
    int16_t old;
    int16_t n;

    full = 1;
    king = g_popup_tribe > 7 ? 1 : 0;
    g_dialog_help_used = redraw = 0;
    if (p->flags & 0x10)
        g_popup_over_europe = 1;
    else
        g_popup_over_europe = 0;
    g_text_alt = 0;
    text_close();
    while (key_ready())
        key_get();
    if (p->flags & 4)
        for (i = 0; i < p->n_items; i++)
            Popup_set_value(p, i + 1, g_check_mask & (1 << i));
    p->result = 0;
    rowh = font_height(p->style.font) + p->row_gap;
    if (g_popup_tribe >= 0)
        popup_dude_tribe(p);
    if (g_popup_dude >= 0)
        popup_dude_ms(p);
    if (g_popup_nation >= 0)
        popup_dude_myr(p);
    popup_load_dude(p);
    if (p->dude != 0) {
        spr = p->dude;
        dude7 = spr->next;
    }
    if (popup_layout(p) != 0)
        return popup_exec_end(p);
    if (g_king_anim != 0)
        port_blit(0, 0, 320, g_screen_port, g_europe_port, 200);
    if ((p->flags & 8) == 0)
        saved = port_save_under(&g_screen_port, -8, Rect4{p->r_h, p->r_w, p->r_y, p->r_x});
    runningx = 1;
    t05 = get_ticks();
    input_reset();
    if (g_popup_palette) {
        old = g_water_cycling;
        g_water_cycling = 0;
        set_palette((uint8_t *)((char *)mem_far(0xa000fc00)));
        g_water_cycling = old;
    }
    if (p->flags & 0x20) {
        popup_draw(p);
        return popup_exec_end(p);
    }
    do {
        check_music();
        poll_input(0);
        outside = 0;
        if (g_mouse_held && g_mouse_in_bar) {
            if (p->x > g_mouse_x || p->y > g_mouse_y || (int16_t)(p->w + p->x) <= g_mouse_x
                || (int16_t)(p->h + p->y) <= g_mouse_y) {
                redraw = 1;
                p->sel_item = 0;
                popup_select_sprite(p, 0);
            } else if (p->items != 0) {
                it = p->items;
                iy = p->items_y;
                found = 0;
                do {
                    if (it == 0)
                        break;
                    if ((int16_t)(iy - 1) <= g_mouse_y && (int16_t)((rowh + iy) - 1) > g_mouse_y
                        && (it->flags & 1) == 0) {
                        p->sel_item = it;
                        redraw = found = 1;
                    }
                    iy += rowh;
                    it = it->next;
                } while (found == 0);
                if (found == 0)
                    outside = 1;
            } else if (p->sprites != 0) {
                spr = p->sprites;
                found = 0;
                do {
                    if (spr == 0)
                        break;
                    if (((p->flags & 0x10) ? 0 : 3) + p->y + spr->x <= g_mouse_y
                        && ((p->flags & 0x10) ? 0 : 3) + spr->x2 + p->y > g_mouse_y) {
                        found = 1;
                        popup_select_sprite(p, spr);
                    }
                    spr = spr->next;
                } while (found == 0);
                if (found == 0)
                    outside = 1;
            }
        }
        if (runningx && key_ready()) {
            key4 = key_get();
            if (p->edits != 0) {
                ed = p->edits;
                switch (key4) {
                case 0x13b:
                    if (g_popup_help) {
                        runningx = 0;
                        g_dialog_help_used = 1;
                    }
                    break;
                default:
                    if (key4 < 0x100 && isprint(key4)) {
                        if (ed->flags & 0x80) {
                            *ed->buf = 0;
                            ed->flags &= ~0x80;
                        }
                        chn[0] = key4;
                        chn[1] = 0;
                        if (_fstrlen(ed->buf) < (size_t)ed->len)
                            _fstrcat(ed->buf, chn);
                        popup_draw_edits(1, p);
                    }
                    break;
                case 8:
                    if (_fstrlen(ed->buf) != 0) {
                        n = _fstrlen(ed->buf);
                        ed->buf[n - 1] = 0;
                    }
                    ed->flags &= ~0x80;
                    popup_draw_edits(1, p);
                    break;
                case 0x153:
                    if (ed->flags & 0x80) {
                        *ed->buf = 0;
                        ed->flags &= ~0x80;
                        popup_draw_edits(1, p);
                    }
                    break;
                case 0xd:
                    runningx = 0;
                    break;
                case 0x1b:
                    p->result = -1;
                    runningx = 0;
                    break;
                case '\t': /* opencol: Tab rolls the die (colony_names.h) */
                    if (colony_name_die_roll(ed->buf, ed->len)) {
                        ed->flags |= 0x80;
                        popup_draw_edits(1, p);
                    }
                    break;
                }
            } else {
                if (key4 < 0x100 && islower(key4))
                    key4 -= 0x20;
                if (p->items == 0) {
                    switch (key4) {
                    case 0x150:
                        p->flags |= 0x80;
                        if (p->sprites != 0) {
                            if (p->first_sprite == 0)
                                spr = p->sprites;
                            else {
                                spr = p->first_sprite->next;
                                if (spr == 0)
                                    spr = p->sprites;
                            }
                            popup_select_sprite(p, spr);
                        }
                        break;
                    case 0x148:
                        p->flags |= 0x80;
                        if (p->sprites != 0) {
                            if (p->first_sprite == 0 || p->first_sprite == p->sprites) {
                                spr = p->sprites;
                                while (spr->next != 0)
                                    spr = spr->next;
                            } else {
                                spr = p->sprites;
                                while (spr->next != p->first_sprite)
                                    spr = spr->next;
                            }
                            popup_select_sprite(p, spr);
                        }
                        break;
                    default:
                        p->flags |= 0x80;
                        if (p->first_sprite != 0 && (p->flags & 2)
                            && g_units[ux = p->first_sprite->idx].orders != 0) {
                            g_units[ux].orders = 0;
                            popup_select_sprite(p, p->first_sprite);
                        } else
                            runningx = 0;
                        break;
                    case 0x1b:
                        p->result = -1;
                        runningx = 0;
                        break;
                    }
                } else {
                    switch (key4) {
                    case 0x1b:
                        p->result = -1;
                        runningx = 0;
                        break;
                    case 0x150:
                        tries = 0;
                        do {
                            if (p->sel_item != 0)
                                p->sel_item = p->sel_item->next;
                            if (p->sel_item == 0) {
                                p->sel_item = p->items;
                                tries++;
                            }
                            if ((p->sel_item->flags & 1) == 0)
                                break;
                        } while (tries < 2);
                        redraw = 1;
                        break;
                    case 0x148:
                        tries = 0;
                        do {
                            if (p->sel_item != 0)
                                p->sel_item = p->sel_item->prev;
                            if (p->sel_item == 0) {
                                p->sel_item = (DosItem *)p->last_item;
                                tries++;
                            }
                            if ((p->sel_item->flags & 1) == 0)
                                break;
                        } while (tries < 2);
                        redraw = 1;
                        break;
                    case ' ':
                    case 0xd:
                    case 0x13b:
                        if (p->sel_item == 0)
                            break;
                        if (p->flags & 4) {
                            if (key4 != 0xd)
                                p->sel_item->value = p->sel_item->value == 0;
                            if (key4 == 0xd)
                                runningx = 0;
                        } else {
                            if (key4 == 0x13b && g_popup_help == 0)
                                break;
                            p->result = p->sel_item->key;
                            runningx = 0;
                            if (key4 == 0x13b) {
                                g_dialog_help_used = 1;
                                break;
                            }
                            break;
                        }
                        redraw = 1;
                        break;
                    default:
                        found = 0;
                        it = p->items;
                        while (found == 0) {
                            if (it == 0)
                                break;
                            if (it->hotkey == key4)
                                found = 1;
                            else
                                it = it->next;
                        }
                        if (found == 0)
                            break;
                        p->sel_item = it;
                        redraw = 1;
                        if (p->flags & 4)
                            it->value = it->value == 0;
                        else
                            runningx = 0;
                        break;
                    }
                }
            }
        }
        if (g_king_anim && dude7 != DUDE_NAVAL && get_ticks() >= g_king_next_frame
            && *(int16_t *)(dude7->sheet->hdr + 4) > g_king_frame) {
            g_king_frame++;
            port_blit(0, 0, 320, g_europe_port, g_screen_port, 200);
            full = 1;
            g_king_next_frame = get_ticks() + 10;
        }
        if (full)
            popup_draw(p);
        else if (redraw)
            popup_draw_items(1, p);
        redraw = full = 0;
        /* opencol: a click on the die rolls it (colony_names.h), and leaves the box open */
        if (g_mouse_clicked != 0 && p->edits != 0 && colony_name_die_hit(g_mouse_x, g_mouse_y)) {
            g_mouse_clicked = 0;
            if (colony_name_die_roll(p->edits->buf, p->edits->len)) {
                p->edits->flags |= 0x80;
                popup_draw_edits(1, p);
            }
        }
        if (g_mouse_clicked != 0 && outside == 0) {
            if (p->items != 0) {
                if (p->sel_item != 0 || (p->flags & 1)) {
                    if (p->sel_item == 0)
                        runningx = 0;
                    else if (p->flags & 4) {
                        p->sel_item->value = p->sel_item->value == 0;
                        redraw = 1;
                    } else
                        runningx = 0;
                }
            } else if (p->sprites != 0 && p->first_sprite != 0 && (p->flags & 2)
                       && g_units[ux = p->first_sprite->idx].orders != 0) {
                g_units[ux].orders = 0;
                popup_select_sprite(p, p->first_sprite);
            } else
                runningx = 0;
        }
        if (g_mouse_clicked && runningx == 0 && g_popup_help && g_mouse_right)
            g_dialog_help_used = 1;
        if (runningx && g_dragging)
            n = 1;
        else
            n = 0;
        sync_frame(0, n);
        if (g_autoplay) {
            now = get_ticks();
            if (now >= t05 + 120)
                runningx = 0;
        }
    } while (runningx);
    if (p->edits != 0)
        _fstrcpy(g_popup_input, p->edits->buf);
    else if (p->result == 0) {
        if (p->sel_item != 0)
            p->result = p->sel_item->key;
        else if (p->first_sprite != 0)
            p->result = p->first_sprite->key;
    }
    if ((p->flags & 8) == 0)
        port_restore_under(&g_screen_port, saved, -1, Rect4{p->r_h, p->r_w, p->r_y, p->r_x});
    if (p->dude != 0) {
        if (g_dude_anim != 1)
            Popup_dtor(p->dude->sheet);
        if (king && g_dude_anim == 0) {
            spr = p->dude->next;
            Popup_dtor(spr->sheet);
        }
    }
    popup_show(p);
    log_popup(p); /* opencol: the log keeps what was shown (it only reads) */
    return popup_exec_end(p);
}

void popup_font(DosFont *font, int16_t size)
{
    g_popup_cur_font = font;
    g_popup_heap_size = size;
}

void expand_text_template(char *src, char *dst)
{
    DOS_LOCAL(char, tmp, [0x28]);
    int16_t i;
    char *mark;
    int16_t n;

    *dst = 0;
    do {
        mark = strchr(src, '%');
        if (mark != 0)
            *mark = 0;
        if (*src != 0)
            strcat(dst, src);
        if (mark != 0) {
            mark++;
            src = mark;
            if (strnicmp(mark, LIT("STRING"), 6) == 0) {
                n = atoi(mark + 6);
                strcat(dst, g_name_slots[n]);
                src += 7;
            } else if (strncmp(mark, LIT("NUMBER"), 6) == 0) {
                n = atoi(mark + 6);
                ltoa(g_text_args[n], tmp, 10);
                strcat(dst, tmp);
                src += 7;
            } else if (strncmp(mark, LIT("HEX"), 3) == 0) {
                n = atoi(mark + 3);
                ltoa(g_text_args[n], tmp, 16);
                for (i = 0; 4 - strlen(tmp) > (size_t)i; i++)
                    strcat(dst, LIT_AT("0", 0x1fb6));
                strcat(dst, tmp);
                src += 4;
            } else if (strncmp(mark, LIT("COUNTRY"), 7) == 0) {
                tmp[0] = 0;
                say_country(g_game.player_nation, 0, tmp);
                _fstrcat(dst, tmp);
                src += 7;
            } else if (strncmp(mark, LIT("YEAR"), 4) == 0) {
                itoa(g_game.year, tmp, 10);
                _fstrcat(dst, tmp);
                src += 4;
            } else if (*mark == '%') {
                _fstrcat(dst, LIT_AT("%", 0x1fc5));
                src++;
            }
        }
    } while (mark != 0);
}

/* opencol: the page of opencol's main menu the next BEGINMENU shows (begin_menu_page): 0 the
 * original's, 1 the main menu, 2 New Game */
static int16_t s_begin_page;

void begin_menu_page(int16_t page)
{
    s_begin_page = page;
}

/* opencol: the BEGINMENU item itemno is left out of the page: the main menu has its own items,
 * New Game the file's first three (a new game's kinds) */
static int16_t begin_menu_skips(char *key, int16_t itemno)
{
    if (s_begin_page == 0 || strcmp(key, LIT("BEGINMENU")) != 0)
        return 0;
    return s_begin_page == 1 || itemno > 3;
}

DosPopup *text_dialog_plain(char *txt, char *key, int16_t sel)
{
    int16_t w;
    int16_t modes;
    int16_t itemno;
    DOS_LOCAL(char, defbuf, [0x50]);
    DOS_LOCAL(char, buf_, [0x100]);
    int16_t checkbox5;
    int16_t titled;
    char *line;
    DosPopup *popupx;
    DosItem *it;
    char *pn;

    itemno = modes = 1;
    checkbox5 = 0;
    titled = 0;
    popupx = 0;
    strcpy(g_dialog_key, key);
    if (text_open(txt, key) != 0) {
        g_popup_nation = g_popup_tribe = g_popup_dude = -1;
        g_popup_help = 0;
        return popupx;
    }
    popupx = popup_create(g_popup_heap_size, g_popup_cur_font);
    if (popupx == 0) {
        g_popup_nation = g_popup_tribe = g_popup_dude = -1;
        g_popup_help = 0;
        return popupx;
    }
    if (g_dialog_edit != 0 && g_dialog_default != 0)
        strcpy(defbuf, g_dialog_default);
    do {
        line = text_get();
        if (strlen(line) == 0) {
            modes++;
            continue;
        }
        if (*line == '@') {
            strupr(line);
            pn = line + 1;
            if (strcmp(pn, LIT_AT("OPTIONS", 0x1fc7)) == 0 || strcmp(pn, LIT("PROMPT")) == 0)
                modes = 2;
            else if (strcmp(pn, LIT("TEXT")) == 0)
                modes = 1;
            else if (strcmp(pn, LIT("SMALLFONT")) == 0)
                popupx->style.font = g_font;
            else if (strncmp(pn, LIT("Y"), 1) == 0) {
                while (*pn != 0) {
                    if (!isdigit(*pn)) {
                        pn++;
                        continue;
                    }
                    break;
                }
                popupx->pos_y = atoi(pn);
            } else if (strncmp(pn, LIT("X"), 1) == 0) {
                while (*pn != 0) {
                    if (!isdigit(*pn)) {
                        pn++;
                        continue;
                    }
                    break;
                }
                popupx->pos_x = atoi(pn);
            } else if (strncmp(pn, LIT("WIDTH"), 5) == 0) {
                while (*pn != 0) {
                    if (!isdigit(*pn)) {
                        pn++;
                        continue;
                    }
                    break;
                }
                w = atoi(pn);
                Popup_set_width(popupx, w);
            } else if (strnicmp(pn, LIT("LENGTH"), 6) == 0) {
                while (*pn != 0) {
                    if (!isdigit(*pn)) {
                        pn++;
                        continue;
                    }
                    break;
                }
                if (g_dialog_length == 0)
                    g_dialog_length = atoi(pn);
            } else if (strncmp(pn, LIT("CHECKBOX"), 7) == 0) {
                checkbox5 = 1;
                popupx->flags |= 5;
            } else if (strncmp(pn, LIT("DEFAULT"), 7) == 0) {
                if (g_dialog_edit != 0) {
                    while (*pn != 0) {
                        if (*pn != '=') {
                            pn++;
                            continue;
                        }
                        break;
                    }
                    if (g_dialog_default == 0) {
                        if (*pn != 0)
                            pn++;
                        strcpy(defbuf, pn);
                    }
                } else {
                    while (*pn != 0) {
                        if (!isdigit(*pn)) {
                            pn++;
                            continue;
                        }
                        break;
                    }
                    if (sel == 0)
                        sel = atoi(pn);
                }
            } else
                modes = 3;
        } else {
            switch (modes) {
            case 1:
                /* opencol: its main menu's title is its own version, for the file's lines */
                if (s_begin_page != 0 && strcmp(key, LIT("BEGINMENU")) == 0) {
                    if (!titled) {
                        snprintf(buf_, 0x100, "{OpenCol} %s", opencol_version());
                        Popup_string(popupx, buf_);
                        titled = 1;
                    }
                    break;
                }
                expand_text_template(line, buf_);
                Popup_string(popupx, buf_);
                break;
            case 2:
                if (g_dialog_edit != 0) {
                    if (g_dialog_length == 0)
                        g_dialog_length = 5;
                    expand_text_template(line, buf_);
                    Popup_edit(popupx, buf_, defbuf, g_dialog_length);
                } else if (begin_menu_skips(key, itemno)) {
                    itemno++;
                } else {
                    expand_text_template(line, buf_);
                    if (s_begin_page == 2 && itemno == 2 && strcmp(key, LIT("BEGINMENU")) == 0
                        && dos_has_file("AMER2.MPX"))
                        strcat(buf_,
                               tr("mainmenu.edited")); /* opencol: America is its .MPX, saved by the editor */
                    it = Popup_item(popupx, buf_, itemno);
                    if (checkbox5)
                        it->value = 0;
                    if (itemno == sel)
                        popupx->sel_item = it;
                    itemno++;
                }
                break;
            }
        }
    } while (modes < 3);
    /* opencol: its main menu (game.cpp, begin_menu): New Game opens the page of a new game's
     * kinds; Settings (canvas.h, settings.cpp) and the map editor are opencol's */
    if (popupx != 0 && s_begin_page != 0 && strcmp(key, LIT("BEGINMENU")) == 0) {
        static const struct {
            const char *name; /* its key in OpenCol's catalogue (i18n.h) */
            int16_t key;
        } items[] = {
            {"mainmenu.new_game", 1},   {"mainmenu.load_game", 4},    {"mainmenu.settings", 7},
            {"mainmenu.map_editor", 6}, {"mainmenu.hall_of_fame", 5}, {"mainmenu.exit", 8},
        };
        if (s_begin_page == 1) {
            for (size_t i = 0; i < sizeof items / sizeof items[0]; i++) {
                if (items[i].key == 6 && !mapedit_offered())
                    continue;
                strcpy(buf_, tr(items[i].name)); /* OpenCol's words (i18n.h) */
                Popup_item(popupx, buf_, items[i].key);
            }
        } else {
            strcpy(buf_, tr("mainmenu.custom_scenario")); /* the maps and scenarios (settings_choose_map) */
            Popup_item(popupx, buf_, 10);
            strcpy(buf_, tr("menu.back"));
            Popup_item(popupx, buf_, 9);
        }
    }
    return popupx;
}

int16_t ask_text_resource(char *file, char *key, int16_t sel)
{
    int16_t r;
    DosPopup *pop;

    r = 0;
    pop = text_dialog_plain(file, key, sel);
    if (pop != 0) {
        r = Popup_exec(pop);
        Popup_dtor(pop);
    }
    return r;
}

void check_mask_reset(void)
{
    g_check_mask = 0;
}

void set_flag_bit(int16_t bit, int16_t on)
{
    bit--;
    if (on)
        g_check_mask |= (int16_t)(1 << bit);
    else
        g_check_mask &= ~((int16_t)(1 << bit));
}

int16_t test_check_mask(int16_t n)
{
    n -= 1;
    return (1 << n) & g_check_mask;
}

int16_t show_text_dialog(char *key)
{
    return ask_text_resource(g_popup_game_txt, key, 0);
}

int16_t game_text_dialog(char *key, int16_t sel)
{
    return ask_text_resource(g_popup_game_txt, key, sel);
}

int16_t popi(char *key, int16_t tribe)
{
    g_popup_tribe = tribe;
    return ask_text_resource(g_popup_game_txt, key, 0);
}

int16_t text_dialog_tribe(char *key, int16_t sel, int16_t tribe)
{
    g_popup_tribe = tribe;
    return ask_text_resource(g_popup_game_txt, key, sel);
}

int16_t popk(char *key)
{
    g_popup_tribe = 8;
    return ask_text_resource(g_popup_game_txt, key, 0);
}

int16_t popm(char *key, int16_t dude)
{
    g_popup_dude = dude;
    return ask_text_resource(g_popup_game_txt, key, 0);
}

int16_t text_dialog_dude(char *key, int16_t sel, int16_t dude)
{
    g_popup_dude = dude;
    return ask_text_resource(g_popup_game_txt, key, sel);
}

int16_t text_dialog_sel(char *key, int16_t nation)
{
    g_popup_nation = nation;
    return ask_text_resource(g_popup_game_txt, key, 0);
}

int16_t text_dialog_nation(char *key, int16_t sel, int16_t nation)
{
    g_popup_nation = nation;
    return ask_text_resource(g_popup_game_txt, key, sel);
}

void popup_next_bare(void)
{
    g_popup_flags |= 0x18;
}

int16_t popup_ask(char *txt, char *key, char *dflt, int16_t max)
{
    int16_t r;
    DosPopup *pop;

    g_dialog_edit = 1;
    g_dialog_length = max;
    g_dialog_default = dflt;
    r = 0;
    pop = text_dialog_plain(txt, key, 0);
    if (pop != 0) {
        r = Popup_exec(pop);
        Popup_dtor(pop);
    }
    g_dialog_edit = 0;
    return r;
}

int16_t popup_ask_number(char *txt, char *key, int16_t dflt)
{
    DOS_LOCAL(char, buf, [0x14]);
    int16_t result;

    itoa(dflt, buf, 10);
    result = popup_ask(txt, key, buf, 5);
    g_popup_number = atoi(g_popup_input);
    return result;
}

void popup_load_colors(void)
{
    IconSheet *col;
    DOS_LOCAL(uint8_t, pix, [2]);
    DOS_LOCAL(DosPort, port, );

    port.h = port.w = 1;
    port.bits = (void *)pix;
    col = (IconSheet *)(sheet_load(LIT("TEXTCOLR"), 0));
    if (col != 0) {
        draw_icon(1, (IconSheet__v2 *)(col), &port, 0, 0);
        g_popup_col0 = pix[0];
        draw_icon(2, (IconSheet__v2 *)(col), &port, 0, 0);
        g_popup_col1 = pix[0];
        draw_icon(3, (IconSheet__v2 *)(col), &port, 0, 0);
        g_popup_col2 = pix[0];
        draw_icon(4, (IconSheet__v2 *)(col), &port, 0, 0);
        g_popup_col3 = pix[0];
        draw_icon(5, (IconSheet__v2 *)(col), &port, 0, 0);
        g_popup_text_color = pix[0];
        draw_icon(6, (IconSheet__v2 *)(col), &port, 0, 0);
        g_popup_text_alt = pix[0];
        draw_icon(7, (IconSheet__v2 *)(col), &port, 0, 0);
        g_popup_text_hi = pix[0];
        set_palette((uint8_t *)((char *)mem_far(0xa000fc00)));
        Popup_dtor(col);
    }
}
