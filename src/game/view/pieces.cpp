/* view/pieces.cpp -- the icons of units, colonies and villages.
 *
 * From decomp/src/root_012b. */
#include "port.h"
#include "view/view.h"
#include "colony/colony.h"
#include "gfx/gfx.h"
#include "lib/lib.h"
#include "map/map.h"
#include "natives/natives.h"
#include "politics/politics.h"
#include "units/units.h"
#include "world_view.h" /* opencol: the world view */

int16_t ColonistIcon(int16_t spec)
{
    int16_t r;

    switch (spec) {
    default:
        r = spec + 82;
        break;
    case 19:
    case 28:
        r = 101;
        break;
    case 20:
        r = 59;
        break;
    case 21:
        r = 60;
        break;
    case 22:
        r = 61;
        break;
    case 24:
        r = 62;
        break;
    case 25:
        r = 107;
        break;
    case 26:
        r = 108;
        break;
    case 27:
        r = 67;
        break;
    }
    return r;
}

int16_t unit_icon(int16_t u)
{
    int16_t icon;
    int16_t type;
    DOS_LOCAL(int16_t, spec, );

    icon = unit_type_of(u).icon;
    type = g_units[u].type;
    spec = g_units[u].spec;
    if (type == UNIT_COLONISTS)
        icon = ColonistIcon(g_units[u].spec);
    if (type == UNIT_PIONEERS && spec != JOB_PIONEER)
        icon = 74;
    if (type == UNIT_SOLDIERS && spec != JOB_SOLDIER)
        icon = 75;
    if (type == UNIT_DRAGOONS && spec != JOB_SOLDIER)
        icon = 77;
    if (type == UNIT_SCOUTS && spec != JOB_SCOUT)
        icon = 76;
    if (type == UNIT_MISSIONARIES && spec != JOB_MISSIONARY)
        icon = 78;
    if (type == UNIT_ARTILLERY && (g_units[u].flags2 & 0x80))
        icon = 66;
    return icon;
}

int16_t pick_ship_in_chain(int16_t u, int16_t flag, int16_t *out)
{
    DOS_LOCAL(int16_t, unit, );
    int16_t r;

    if (flag != 0) {
        r = -1;
        for (unit = top_unit(u); r < 0 && unit >= 0; unit = next_unit(unit)) {
            if (unit_is_ship(unit))
                r = unit;
        }
        if (r < 0)
            r = u;
    } else {
        r = u;
    }
    *out = r;
    return unit_icon(r);
}

void piece_icon_draw(int16_t icon, int16_t x, int16_t y, int16_t flags)
{
    if (flags & 1)
        draw_icon_shadow(icon, (IconSheet__v2 *)(g_icons__far_void), &g_screen_port, x, y,
                         (flags & 4) ? 95 : 0);
    if (flags & 2)
        draw_icon(icon, (IconSheet__v2 *)(g_icons__far_void), &g_screen_port, x + 2, y);
}

void piece_draw(int16_t u, int16_t flags, int16_t x, int16_t y, int16_t span, int16_t scale)
{
    char ch;
    int16_t bx1;
    int16_t ix;
    int16_t by1;
    int16_t w8;
    int16_t orders;
    int16_t pic;
    int16_t cxs;
    char colour2;
    int16_t ih; /* declared here (not after damaged) for the `y + ih` addend order */
    int16_t kind;
    int16_t over;
    int16_t excess;
    int16_t lx;
    int16_t ly;
    int16_t damaged;
    int16_t stacked;
    int16_t hidden;
    char colour;
    int16_t bw;
    int16_t bh;
    int16_t iw;
    int16_t nation;
    DOS_LOCAL(int16_t, shown, );
    DOS_LOCAL(char, label, [8]);
    DOS_LOCAL(int16_t, rect, [6]);
    int16_t type;
    int16_t rl;

    hidden = 0;
    flags &= ~0x20;
    pic = pick_ship_in_chain(u, flags & 0x40, &shown);
    stacked = (flags & 0x80) && next_unit(top_unit(u)) >= 0;
    kind = 0;
    type = g_units[shown].type;
    if (unit_is_ship(shown)) {
        if (type == UNIT_GALLEON || type == UNIT_PRIVATEER || type == UNIT_FRIGATE || type == UNIT_MAN_O_WAR)
            kind = 1;
        else
            kind = 3;
    } else if (type == UNIT_MOUNTED_BRAVES || type == UNIT_MOUNTED_WARRIORS || type == UNIT_SCOUTS
               || type == UNIT_DRAGOONS || type == UNIT_CONTINENTAL_CAVALRY || type == UNIT_CAVALRY)
        kind = 3;
    else if (type == UNIT_WAGON_TRAIN || type == UNIT_TREASURE_TRAIN || type == UNIT_ARTILLERY) {
        kind = 2;
        if (type == UNIT_ARTILLERY && (g_units[shown].flags2 & 0x80))
            kind = 4;
    }
    nation = unit_nation(shown);
    orders = g_units[shown].orders;
    if (nation >= 4)
        orders = ORDERS_NONE;
    ch = g_order_letter[orders];
    if (unit_is_ship(shown) && g_game.view_nation != nation) {
        ch = g_units[shown].cargo_count + '0';
        if (type == UNIT_PRIVATEER && g_game.reveal_all == 0) {
            hidden = 1;
            ch = 'X';
        }
    }
    if (nation < 4 && (nation >= 4 || !nation_is_human(nation)) && (g_game.game_flags & GAMEFLAG_CHEAT_MENU)
        && (g_debug_flags & 8)) {
        ch = g_units[shown].mission;
        if ((uint8_t)g_units[shown].mission >= 128)
            ch = 'E';
    }
    if (nation < 4)
        colour = g_nation_colour[nation];
    else
        colour = (g_tribe_colour - 4)[nation];
    colour2 = colour;
    if (hidden != 0)
        colour2 = 0;
    damaged = (g_units[shown].flags2 & 0x80) && g_units[shown].type != UNIT_ARTILLERY;
    if (damaged != 0) {
        rl = unit_type_of(shown).defence - g_units[shown].counter;
        if (on_map(g_units[shown].x, g_units[shown].y))
            rl = ((int16_t)(rl + 1)) >> 1;
        if (rl < 10)
            ch = rl + '0';
        else
            ch = '+';
    }
    label[0] = ch;
    label[1] = 0;
    bw = text_width(0, g_font__far_char, label) + 3;
    bh = *(uint8_t *)g_font__far_char + 3;
    iw = ((IconRec *)g_icons__far_void + pic)[5].w;
    if (scale == 100) {
        w8 = bw + iw;
        ih = ((IconRec *)g_icons__far_void + pic)[5].h;
    } else {
        icon_scaled_rect(pic, x, y, g_icons__far_void, scale, rect);
        w8 = rect[4];
        ih = rect[5];
    }
    cxs = x;
    if (span > w8)
        cxs += ((int16_t)(span - w8)) >> 1;
    if (scale != 100) {
        switch (scale) {
        default:
            bx1 = x;
            by1 = y;
            bh = bw = 2;
            break;
        case 25:
            bx1 = x + 1;
            by1 = y + 1;
            bh = bw = 2;
            break;
        case 50:
            bx1 = x + 5;
            by1 = y + 5;
            bh = bw = 2;
            draw_icon_scaled(pic, (IconSheet__v2 *)(g_icons__far_void), &g_screen_port, (w8 >> 1) + cxs,
                             (y + ih) - 1, scale);
            break;
        }
        fill_rect(bx1, by1, bw, g_screen_port, bh, colour2);
        return;
    }
    if (flags & 0x20)
        bh = bw = 4;
    ix = cxs;
    bx1 = cxs + iw;
    /* `bw + iw` written out four times (no named t): the four uses make it a CSE temp at the
     * END of the frame (bp-0x46), stored once and reloaded twice in case 3. */
    if ((int16_t)(bw + iw) > 16) {
        excess = (bw + iw) - 16;
        bx1 -= excess;
    }
    switch (kind) {
    case 1:
        lx = bx1 - 2;
        by1 = y;
        ly = y + 2;
        over = 0;
        break;
    case 2:
    case 4:
        bx1 = (cxs - (bw >> 1)) + 9;
        by1 = y;
        if (kind == 4)
            by1 += 2;
        lx = bx1 - 2;
        ly = by1 + 2;
        over = 1;
        break;
    case 3:
        bx1 = cxs;
        by1 = y;
        lx = bx1 + 2;
        ly = y + 2;
        over = 1;
        ix = bx1 + bw;
        if ((int16_t)((bw + iw) + 2) > 16) {
            excess = (bw + iw) - 14;
            ix -= excess;
        }
        break;
    default:
        lx = bx1 - 2;
        by1 = (y - bh) + ih;
        ly = by1 - 2;
        over = 0;
        break;
    }
    if (over)
        piece_icon_draw(pic, ix, y, 1);
    if (stacked) {
        fill_rect(lx, ly, bw, g_screen_port, bh, 0);
        fill_rect(lx + 1, ly + 1, bw - 2, g_screen_port, bh - 2, colour2);
    }
    fill_rect(bx1, by1, bw, g_screen_port, bh, 0);
    fill_rect(bx1 + 1, by1 + 1, bw - 2, g_screen_port, bh - 2, colour2);
    if (!over)
        piece_icon_draw(pic, ix, y, 1);
    piece_icon_draw(pic, ix, y, 2);
    if (!(flags & 0x20)) {
        if (orders == ORDERS_SENTRY || orders == ORDERS_FORTIFIED) {
            if (nation < 4)
                colour -= 8;
            else
                colour = 8;
        } else
            colour = 0;
        if (hidden)
            colour = 15;
        if (damaged)
            colour = nation == NATION_SPAIN ? 12 : 15;
        text_colors(-1, (uint8_t)colour, (uint8_t)colour, (uint8_t)colour);
        draw_text(&g_screen_port, bx1 + 2, by1 + 2, (uint8_t *)(g_font__far_char), label, 0);
    }
    if (damaged && scale == 100)
        draw_icon(56, (IconSheet__v2 *)(g_icons__far_void), &g_screen_port, ix + 4, y + 4);
}

void TeepeeDraw(int16_t v, int16_t x, int16_t y, DosPort port, int16_t zoom)
{
    DRAW_SURVEY("TeepeeDraw");
    int16_t level;
    int16_t mood;
    int16_t tribe;
    int16_t tile_w;
    int16_t px;
    int16_t py;
    int16_t cx;
    int16_t cy;
    int16_t w;
    int16_t n;
    DOS_LOCAL(int16_t, count, );
    uint8_t fg;
    uint8_t bg;
    DOS_LOCAL(char, buf, [0x50]);
    int16_t nat;
    int16_t rx;
    int16_t ry;

    tribe = g_settlements[v].owner - 4;
    level = g_tribes[tribe].level;
    if (zoom < 100) {
        x -= 2 >> g_zoom;
        tile_w = g_tile_w;
    } else
        tile_w = 16;
    px = (tile_w >> 1) + x;
    py = (y + tile_w) - 1;
    draw_icon_scaled(min(level, 3) + 11, (IconSheet__v2 *)(g_icons__far_void), &port, px, py, zoom);
    fg = g_tribe_colour[tribe];
    if (zoom == 100) {
        if (level == LEVEL_SEMI_NOMADIC) {
            fill_rect(x + 3, y + 4, 1, port, 1, fg);
            fill_rect(x + 12, y + 4, 1, port, 1, fg);
            fill_rect(x + 9, y + 6, 1, port, 1, fg);
        } else if (level == LEVEL_AGRARIAN) {
            fill_rect(x + 4, y + 9, 2, port, 1, fg);
            fill_rect(x + 9, y + 11, 3, port, 1, fg);
        }
    } else if (zoom == 50) {
        if (level == LEVEL_SEMI_NOMADIC) {
            fill_rect(x + 2, y + 2, 1, port, 1, fg);
            fill_rect(x + 6, y + 2, 1, port, 1, fg);
            fill_rect(x + 5, y + 3, 1, port, 1, fg);
        } else if (level == LEVEL_AGRARIAN) {
            fill_rect(x + 2, y + 4, 1, port, 1, fg);
            fill_rect(x + 5, y + 5, 1, port, 1, fg);
        }
    }
    if (g_settlements[v].flags & 4)
        draw_icon_scaled(18, (IconSheet__v2 *)(g_icons__far_void), &port, px, py, zoom);
    if (zoom == 100) {
        cx = x + 6;
        nat = village_anger(v, &count);
        n = count;
        if (nat >= 0) {
            if (g_game.view_nation == nat) {
                mood = g_settlements[v].anger[nat] < 0 ? 0 : g_settlements[v].anger[nat];
                g_settlements[v].anger[nat] = mood; /* an update: the original clamps the anger it shows */
                mood >>= 5;
                if (mood > 3)
                    mood = 3;
                if (pissed(tribe, nat) >= 75)
                    mood = 3;
                switch (mood) {
                case 0:
                    fg = 10;
                    break;
                case 1:
                    fg = 11;
                    break;
                case 2:
                    fg = 14;
                    break;
                default:
                    fg = 12;
                    break;
                }
                bg = 0;
            } else {
                n = 1;
                bg = fg = g_nation_colour[nat];
            }
            while (n >= 0) {
                cy = y + 4;
                if (n <= 2)
                    fg -= 8;
                fill_rect(cx, cy, 3, port, 7, bg);
                fill_rect(cx + 1, cy + 1, 1, port, 5, fg);
                fill_rect(cx + 1, cy + 4, 1, port, 1, bg);
                cx += 2;
                n -= 4;
            }
            cx += 2;
        }
        if (g_settlements[v].mission >= 0) {
            nat = g_settlements[v].mission;
            fg = ((nat & 0x10) ? 0 : -8) + g_nation_colour[nat & 0xf];
            rx = cx + 1;
            ry = y + 6;
            fill_rect(rx - 1, ry - 1, 5, port, 6, 0);
            fill_rect(rx + 1, ry, 1, port, 4, fg);
            fill_rect(rx, ry + 1, 3, port, 1, fg);
        }
        if (g_debug_flags & 1) {
            itoa(g_settlements[v].anger[g_game.view_nation], buf, 10);
            w = text_width(0, g_font__far_char, buf) - 1;
            rx = x + 2;
            ry = y + 9;
            fill_rect(rx, ry, w + 2, port, *(uint8_t *)g_font__far_char + 1, 0);
            text_colors(-1, 15, 15, 15);
            draw_text(&port, rx + 1, ry + 1, (uint8_t *)(g_font__far_char), buf, 0);
        }
    }
    if (zoom <= 25)
        fill_rect(x, y, tile_w, port, tile_w, g_tribe_colour[tribe]);
}

void FortDraw(int16_t c, int16_t x, int16_t y, DosPort port, int16_t zoom, int16_t show_pop,
              int16_t show_name)
{
    DRAW_SURVEY("FortDraw");
    int16_t level;
    int16_t nation;
    int16_t pop;
    int16_t tile_w;
    int16_t px;
    int16_t py;
    int16_t ox;
    int16_t oy;
    int16_t shown;
    int16_t art;
    char colour;
    DOS_LOCAL(char, buf, [20]);

    nation = g_colonies[c].nation;
    pop = g_colonies[c].pop;
    level = 0;
    if (colony_has_building(c, 0))
        level++;
    if (colony_has_building(c, 1))
        level++;
    if (colony_has_building(c, 2))
        level++;
    if (g_game.view_nation != nation && g_game.reveal_all == 0) {
        level = g_colonies[c].hist_bld[g_game.view_nation];
        pop = g_colonies[c].hist_pop[g_game.view_nation];
        if (pop == 0) {
            pop = 1;
            g_colonies[c].hist_pop[g_game.view_nation] = 1; /* an update: it records what it showed */
        }
    }
    level = (level + 3) & 3;
    if (zoom < 100) {
        x -= 2 >> g_zoom;
        tile_w = g_tile_w;
    } else
        tile_w = 16;
    px = (tile_w >> 1) + x;
    py = (tile_w + y) - 1;
    if (zoom == 100) {
        ox = x + 6;
        oy = y + 4;
    } else {
        ox = x + 3;
        oy = y + 2;
    }
    draw_icon_scaled(level + 1, (IconSheet__v2 *)(g_icons__far_void), &port, px, py, zoom);
    shown = nation;
    if ((g_game.game_flags & 1) && g_game.mother_country_idx == nation)
        shown = g_game.player_nation;
    art = shown + 119;
    if ((g_game.game_flags & 1) && g_game.player_nation == nation) {
        art = 131;
    }
    draw_icon_scaled(art, (IconSheet__v2 *)(g_icons__far_void), &port, ox, oy, zoom);
    if (zoom == 100) {
        colour = 15;
        if (g_colonies[c].status & 4) {
            colour = 10;
            if (g_colonies[c].status & 2)
                colour = 11;
        }
        text_colors(-1, (uint8_t)colour, (uint8_t)colour, (uint8_t)colour);
        if (show_pop) {
            itoa(pop, buf, 10);
            draw_text(&port, x + 7, y + 7, (uint8_t *)(g_font__far_char), buf, 0);
        }
        if (show_name) {
            text_colors(-1, 15, 0, 0);
            draw_text(&port, x + 2, y + 16, (uint8_t *)(g_popup_font__far_void), g_colonies[c].name, 0);
        }
    }
    if (zoom <= 25)
        fill_rect(x, y, g_tile_w, port, g_tile_h, g_nation_colour[g_colonies[c].nation]);
}

void slide_icon(int16_t u, int16_t flags, int16_t other, int16_t x1, int16_t y1, int16_t x2, int16_t y2)
{
    WorldSlide world_slide(u, flags, x1, y1, x2, y2); /* opencol: the world view's slide (world_view.h) */
    CanvasLayer layer(TAG_MAP);                       /* opencol: the map's own pixels (canvas.h) */
    int16_t miny;
    int16_t sx;
    int16_t sy;
    int16_t bw;
    int16_t minx;
    int16_t bh;
    int16_t steps;
    int16_t i;
    int16_t px;
    int16_t py;
    int16_t ux;
    int16_t uy;
    int16_t dxs;
    int16_t dys;
    int16_t ox;
    int16_t oy;
    int32_t now;
    int32_t last;
    int32_t delay;

    oy = ox = 0;
    possibly_center(x1, y1, x1, y1, 1);
    minx = min(x2, x1);
    miny = min(y2, y1);
    bw = g_tile_w;
    sx = 1;
    if (x2 != x1) {
        bw *= 2;
        sx *= 2;
    }
    bh = g_tile_h;
    sy = 1;
    if (y2 != y1) {
        bh *= 2;
        sy *= 2;
    }
    steps = 16 >> g_zoom;
    UpdateTerrainRegion(minx, miny, sx, sy);
    GenerateUnitsRegion(minx, miny, sx, sy);
    if (other >= 0) {
        ox = g_units[other].x;
        oy = g_units[other].y;
        UpdateTerrainRegion(ox, oy, 1, 1);
        piece_draw(other, 0, (ox - g_view_x0 + g_map_scr_x) * g_tile_w,
                   (oy - g_view_y0 + g_map_scr_y) * g_tile_h + 8, g_tile_w, g_map_scale);
    }
    px = (minx - g_view_x0 + g_map_scr_x) * g_tile_w;
    py = (miny - g_view_y0 + g_map_scr_y) * g_tile_h + 8;
    port_blit_xy(px, py, 0, g_screen_port, g_slide_port, 0, bw, bh);
    dxs = (int16_t)(x2 - x1) > 0 ? 1 : ((int16_t)(x2 - x1) < 0 ? -1 : 0);
    dys = (int16_t)(y2 - y1) > 0 ? 1 : ((int16_t)(y2 - y1) < 0 ? -1 : 0);
    ux = (dxs < 0 ? g_tile_w : 0) + px;
    uy = (dys < 0 ? g_tile_h : 0) + py;
    g_fast_ticks = 0;
    last = now = fast_ticks();
    delay = ((g_game.game_flags & 0x1000) ? 8 : 10) << g_zoom;
    for (i = 0; i < steps; i++) {
        world_view_slide_step(i, steps); /* opencol (world_view.h) */
        port_blit_xy(0, 0, px, g_slide_port, g_screen_port, py, bw, bh);
        piece_draw(u, flags, ux, uy, g_tile_w, g_map_scale);
        screen_update(px, py, px, py, bw, bh);
        ux += dxs;
        uy += dys;
        if ((int16_t)(steps - 1) > i) {
            do
                now = fast_ticks();
            while (now - last < delay);
        }
        last = now;
    }
    if (other >= 0) {
        UpdateTerrainRegion(ox, oy, 1, 1);
        if (flags & 0x10)
            piece_draw(other, 0, (ox - g_view_x0 + g_map_scr_x) * g_tile_w,
                       (oy - g_view_y0 + g_map_scr_y) * g_tile_h + 8, g_tile_w, g_map_scale);
        UpdateTerrainRegion(x1, y1, 1, 1);
        piece_draw(u, flags, (g_map_scr_x - g_view_x0 + x1) * g_tile_w,
                   (y1 - g_view_y0 + g_map_scr_y) * g_tile_h + 8, g_tile_w, g_map_scale);
        screen_update(px, py, px, py, bw, bh);
    }
}
