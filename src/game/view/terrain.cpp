/* view/terrain.cpp -- terrain tiles and their seams.
 *
 * From decomp/src/ovl21_6787c. */
#include "port.h"
#include "view/view.h"
#include "gfx/gfx.h"
#include "map/map.h"

void ComputeViewParameters(void)
{
    int16_t x1;
    int16_t y1;

    g_view_cols = g_view_pw / (16 >> g_zoom); /* 240 / 16 = 15 << zoom (the map's pixels, canvas.h) */
    g_view_rows = g_view_ph / (16 >> g_zoom);
    if (g_redraw_mode != 0) {
        g_view_rows = g_view_cols = 5;
        g_zoom = 0;
    }
    g_tile_h = g_tile_w = 16 >> g_zoom;
    g_view_x0 = g_map_center_x - (g_view_cols >> 1);
    g_view_y0 = g_map_center_y - (g_view_rows >> 1);
    if (g_redraw_mode == 0) {
        g_view_x0 = min(max(g_view_x0, 1), (int16_t)((g_map_size.w - g_view_cols) - 1));
        g_view_y0 = min(max(g_view_y0, 1), (int16_t)((g_map_size.h - g_view_rows) - 1));
    }
    g_map_scr_y = g_map_scr_x = 0;
    if ((int16_t)(g_map_size.w - 2) < g_view_cols) {
        g_view_x0 = 1;
        g_map_scr_x = ((int16_t)((g_view_cols - g_map_size.w) + 2)) >> 1;
        g_view_cols = g_map_size.w - 2;
    }
    if ((int16_t)(g_map_size.h - 2) < g_view_rows) {
        g_view_y0 = 1;
        g_map_scr_y = ((int16_t)((g_view_rows - g_map_size.h) + 2)) >> 1;
        g_view_rows = g_map_size.h - 2;
    }
    g_gen_x = g_view_x0 - 1;
    g_gen_y = g_view_y0 - 1;
    if (g_map_oversize != 0) {
        if (g_redraw_mode == 0) {
            g_gen_w = (15 << g_zoom) + 2;
            g_gen_h = (12 << g_zoom) + 2;
        } else {
            x1 = g_gen_x + 6;
            y1 = g_gen_y + 6;
            g_gen_w = min((int16_t)(g_map_size.w - 1), x1) - (g_gen_x = max(g_gen_x, 0)) + 1;
            g_gen_h = min((int16_t)(g_map_size.h - 1), y1) - (g_gen_y = max(g_gen_y, 0)) + 1;
        }
    } else {
        g_gen_w = g_map_size.w;
        g_gen_h = g_map_size.h;
    }
    g_map_scale = 100 >> g_zoom;
    g_scroll_step = (5 << g_zoom) + 5;
    g_view_x1 = g_view_cols + g_view_x0 - 1;
    g_view_y1 = g_view_rows + g_view_y0 - 1;
}

int16_t coast_scan(void)
{
    uint8_t c;
    int16_t i;
    int16_t j;
    uint8_t ter;
    int16_t k;

    g_coast_mask = g_coast_count = 0;
    for (i = 0; i < 4; i++)
        g_corner[i] = 0;
    if (g_zoom == 0) {
        for (i = 0; i < 8; i++) {
            ter = g_cur_p0[g_dir_dx[i] + (g_dir_dy[i] < 0 ? (int16_t)(-g_gen_w) : 0)
                           + (g_dir_dy[i] > 0 ? g_gen_w : 0)]
                & 0x1f;
            if (ter < 24)
                ter &= 7;
            c = frame_terrain(ter);
            if (c == 0x19 || c == 0x1a)
                continue;
            g_coast_mask |= (int16_t)(1 << i);
            g_coast_count++;
            if (i & 1) {
                g_corner[(((int16_t)(i + 1)) & 6) >> 1] |= 2;
            } else {
                g_sq_terr = ter;
                j = i >> 1;
                k = (j + 1) & 3;
                g_corner[j] |= 4;
                g_corner[k] |= 1;
            }
        }
    }
    g_sq_class = frame_terrain(g_sq_terr);
    return g_coast_count;
}

void range_count(int16_t off, int16_t n)

{
    DOS_LOCAL(uint8_t, c, );

    c = g_cur_p0[off];
    if (c >= g_range_lo && c <= g_range_hi)
        g_coast_count += n;
}

int16_t range_scan(char lo, char hi, int16_t maxzoom)
{
    g_coast_count = 0;
    if (g_zoom > maxzoom)
        return g_coast_count;
    g_range_lo = lo;
    g_range_hi = hi;
    range_count(-g_gen_w, 8);
    range_count(g_gen_w, 4);
    range_count(-1, 2);
    range_count(1, 1);
    return g_coast_count;
}

int16_t nb_mask_p0(int16_t mask, int16_t maxzoom)
{
    int16_t n;

    n = 0;
    if (maxzoom < g_zoom)
        return n;
    if (g_cur_p0[-g_gen_w] & mask)
        n += 8;
    if (g_cur_p0[g_gen_w] & mask)
        n += 4;
    if (g_cur_p0[-1] & mask)
        n += 2;
    if (g_cur_p0[1] & mask)
        n++;
    return n;
}

int16_t nb_match_p0(int16_t val, int16_t maxzoom)
{
    int16_t n;
    DOS_LOCAL(int16_t, m, );

    n = 0;
    if (g_zoom > maxzoom)
        return n;
    m = 160;
    if ((g_cur_p0[-g_gen_w] & m) == val)
        n += 8;
    if ((g_cur_p0[g_gen_w] & m) == val)
        n += 4;
    if ((g_cur_p0[-1] & m) == val)
        n += 2;
    if ((g_cur_p0[1] & m) == val)
        n++;
    return n;
}

int16_t is_land_seam(int16_t unused, int16_t off)
{
    int16_t res;
    DOS_LOCAL(int16_t, t, );

    res = 0;
    t = g_cur_p0[off] & 0x1f;
    if (t >= 24)
        return res;
    if ((t & 7) != 1 && t > 7)
        res = 1;
    return res;
}

int16_t nb_land_seam(int16_t a, int16_t maxzoom)
{
    int16_t n;

    n = 0;
    if (g_zoom > maxzoom)
        return n;
    if (is_land_seam(a, -g_gen_w))
        n += 8;
    if (is_land_seam(a, g_gen_w))
        n += 4;
    if (is_land_seam(a, -1))
        n += 2;
    if (is_land_seam(a, 1))
        n++;
    return n;
}

int16_t nb_mask_p1(int16_t mask, int16_t maxzoom)
{
    int16_t n;

    n = 0;
    if (g_zoom > maxzoom)
        return n;
    if (g_cur_p1[-g_gen_w] & mask)
        n += 8;
    if (g_cur_p1[g_gen_w] & mask)
        n += 4;
    if (g_cur_p1[-1] & mask)
        n += 2;
    if (g_cur_p1[1] & mask)
        n++;
    return n;
}

int16_t nb8_mask_p1(int16_t mask, int16_t maxzoom)
{
    int16_t i;
    int16_t res;
    int16_t bit;

    res = 0;
    if (maxzoom < g_zoom)
        return res;
    bit = 1;
    for (i = 0; i < 8; i++) {
        if (g_cur_p1[g_dir_dx[i]
                     + (g_dir_dy[i] != 0 ? (g_dir_dy[i] < 0 ? (int16_t)(~g_gen_w + 1) : g_gen_w) : 0)]
            & mask)
            res |= bit;
        bit <<= 1;
    }
    return res;
}

void draw_map_icon(int16_t icon)
{
    void *s;

    s = g_map_icons;
    if (g_map_scale >= 100)
        draw_icon(icon, (IconSheet__v2 *)(s), &g_europe_port, g_icon_dx + g_cur_px - 8,
                  g_icon_dy + g_cur_py - 15);
    else
        draw_icon_scaled(icon, (IconSheet__v2 *)(s), &g_europe_port, g_cur_px, g_cur_py, g_map_scale);
}

void draw_map_tile(int16_t tile)
{
    void *s;

    s = g_terrain_tiles;
    if (g_zoom == 0)
        tile_draw((char *)(s), tile, &g_europe_port, g_icon_dx + g_cur_px - 8, g_icon_dy + g_cur_py - 15);
    else
        tile_draw_small((char *)(s), tile, &g_europe_port, g_cur_px, g_cur_py, g_zoom);
}

void draw_map_icon2(int16_t icon)
{
    void *s;

    s = g_map_icons;
    if (g_map_scale >= 100)
        draw_icon_under(icon, (IconSheet__v2 *)(s), &g_europe_port, g_icon_dx + g_cur_px - 8,
                        g_icon_dy + g_cur_py - 15);
    else
        draw_icon_scaled_under(icon, (IconSheet__v2 *)(s), &g_europe_port, g_cur_px, g_cur_py, g_map_scale);
}

void draw_map_tile2(int16_t tile)
{
    void *s;

    s = g_terrain_tiles;
    if (g_zoom == 0)
        tile_draw_under((char *)(s), tile, &g_europe_port, g_icon_dx + g_cur_px - 8,
                        g_icon_dy + g_cur_py - 15);
    else
        tile_draw_small_under((char *)(s), tile, &g_europe_port, g_cur_px, g_cur_py, g_zoom);
}

void draw_seams(int16_t hidden_only, int16_t no_scan, int16_t always)
{
    int16_t i_h;
    int16_t dx_e;
    int16_t out_k;
    int16_t dy_g;
    uint8_t t;
    DOS_LOCAL(int16_t, k_k, );
    DOS_LOCAL(int16_t, hid, );
    int16_t off_l;
    int16_t nx_b;
    int16_t sx_n;
    int16_t ny_c;
    uint8_t cls_i;
    DOS_LOCAL(uint8_t, site_f, );
    int16_t cc_f;
    int16_t sy;
    int16_t tt_f;
    int16_t adx_b;
    int16_t save;

    save = g_parity;
    i_h = g_parity = 0;
    for (; i_h < 4; i_h++) {
        dx_e = g_ortho_dx[i_h];
        dy_g = g_ortho_dy[i_h];
        nx_b = dx_e + g_cur_x;
        ny_c = dy_g + g_cur_y;
        out_k = !on_map(nx_b, ny_c);
        if (g_redraw_mode != 0) {
            adx_b = abs((int16_t)(nx_b - g_map_center_x));
            out_k |= !near_enough(adx_b, abs((int16_t)(ny_c - g_map_center_y)), g_redraw_mode);
        }
        off_l = dx_e;
        if (dy_g < 0)
            off_l = dx_e - g_gen_w;
        if (dy_g > 0)
            off_l += g_gen_w;
        t = g_cur_p0[off_l] & 0x1f;
        if (t >= 24)
            ;
        else
            t &= 7;
        cls_i = frame_terrain(t);
        site_f = g_cur_p3[off_l];
        hid = (g_vis_mask != 0 && !(g_vis_mask & site_f)) || out_k ? 1 : 0;
        if (hidden_only != 0 && hid != 0)
            continue;
        if ((cls_i == 25 || cls_i == 26) && no_scan == 0) {
            for (k_k = 7; (cls_i == 25 || cls_i == 26) && k_k >= 0; k_k--) {
                sx_n = g_dir_dx[k_k] + nx_b;
                sy = g_dir_dy[k_k] + ny_c;
                if ((k_k & 1) || sx_n < 0 || sy < 0)
                    continue;
                if (sx_n >= g_map_size.w || sy >= g_map_size.h)
                    continue;
                tt_f = (uint8_t)(map_get(sx_n, sy) & 0x1f);
                if (tt_f >= 24)
                    ;
                else
                    tt_f = tt_f & 7;
                cls_i = frame_terrain(tt_f);
            }
            if (cls_i == 25 || cls_i == 26)
                continue;
        }
        if ((cls_i == 25 || cls_i == 26) && always == 0 && hidden_only == 0 && hid == 0)
            continue;
        cc_f = g_sq_class & 0x1f;
        if (cc_f >= 24)
            ;
        else
            cc_f = cc_f & 7;
        cc_f = frame_terrain(cc_f);
        if ((uint8_t)cc_f == cls_i && hidden_only == 0 && hid == 0)
            continue;
        draw_map_icon(i_h + 105);
        draw_map_tile2(cls_i);
    }
    g_parity = save;
}

void draw_square(int16_t hidden)
{
    uint8_t water_n;
    uint8_t coastal_k;
    int16_t m_f;
    int16_t hide_j;
    DOS_LOCAL(int16_t, ua_o, );
    int16_t i_m;
    int16_t ub_p;
    int16_t k2_k;
    int16_t hill_p;
    int16_t n_l;
    int16_t j;
    int16_t k;
    DOS_LOCAL(int16_t, bit_n, );
    DOS_LOCAL(int16_t, count_e, );
    int16_t res_e;
    int16_t base_e;

    count_e = 0;
    g_sq_feat = *g_cur_p1;
    g_sq_terr = *g_cur_p0;
    g_sq_site = *g_cur_p3;
    g_sq_class = frame_terrain(g_sq_terr);
    hide_j = (g_vis_mask != 0 && !((&g_vis_mask)[2] & g_vis_mask)) || hidden ? 1 : 0;
    hill_p = g_sq_terr & 0xc0;
    if (hide_j != 0) {
        draw_map_icon(149);
        if (g_zoom != 0)
            return;
        draw_seams(1, g_sq_class == 25 || g_sq_class == 26 ? 1 : 0, 0);
        return;
    }
    coastal_k = 0;
    water_n = 25;
    if (g_sq_class == 25 || g_sq_class == 26) {
        water_n = g_sq_class;
        count_e = coast_scan();
        coastal_k = 1;
    }
    if (coastal_k && count_e == 0) {
        draw_map_tile(water_n);
        if (g_zoom != 0)
            return;
        res_e = resource_at(g_cur_x, g_cur_y);
        if (res_e != -1 && g_redraw_mode == 0)
            draw_map_icon(res_e + 90);
        draw_seams(0, 1, 1);
        return;
    }
    if (g_sq_class < 24)
        base_e = g_sq_class & 7;
    else
        base_e = g_sq_class;
    if (base_e != 1 || !((g_sq_class >= 8 && g_sq_class < 16) || (g_sq_class >= 16 && g_sq_class < 24)))
        draw_map_tile(base_e);
    else
        draw_map_tile(17);
    if (g_zoom == 0)
        draw_seams(0, coastal_k, 0);
    if (base_e != 1 && ((g_sq_class >= 8 && g_sq_class < 16) || (g_sq_class >= 16 && g_sq_class < 24))) {
        n_l = nb_land_seam(base_e, 3);
        draw_map_icon(n_l + 65);
    }
    if (g_sq_feat & 0x40)
        draw_map_icon(150);
    if ((g_sq_terr & 0x20) && !coastal_k) {
        n_l = nb_match_p0(g_sq_terr & 0xa0, 2);
        draw_map_icon(g_sq_terr & 0x80 ? (int16_t)(n_l + 33) : (int16_t)(n_l + 49));
    }
    if ((g_sq_terr & 0x40) && !coastal_k) {
        if (g_sq_terr & 0x80)
            k = 1;
        else
            k = 17;
        n_l = nb_mask_p0(64, 3);
        if (n_l == 0)
            n_l = 15;
        draw_map_icon(k + n_l);
    }
    if (g_zoom == 0 && g_map_frame == 0) {
        res_e = resource_at(g_cur_x, g_cur_y);
        if (res_e != -1 && g_redraw_mode == 0)
            draw_map_icon(res_e + 90);
        if (lost_city_at(g_cur_x, g_cur_y))
            draw_map_icon(104);
    }
    if ((g_sq_feat & 0xa) && !coastal_k && g_map_frame == 0) {
        n_l = nb8_mask_p1(10, 1);
        if (n_l == 0) {
            draw_map_icon(81);
        } else {
            for (bit_n = 1, j = 0; j < 8; bit_n <<= 1, j++)
                if (n_l & bit_n)
                    draw_map_icon(j + 82);
        }
    }
    if (!coastal_k)
        return;
    m_f = -1;
    if ((g_coast_mask & 0xdd) == 0xc1)
        m_f = 0;
    if ((g_coast_mask & 0x77) == 0x07)
        m_f = 1;
    if ((g_coast_mask & 0x77) == 0x70)
        m_f = 2;
    if ((g_coast_mask & 0xdd) == 0x1c)
        m_f = 3;
    if (m_f < 0) {
        for (i_m = 0; i_m < 4; i_m++) {
            k2_k = (i_m + 1) & 3;
            g_icon_dx = (k2_k >> 1) * 8;
            g_icon_dy = (i_m >> 1) * 8;
            draw_map_icon(g_corner[i_m] * 4 + i_m + 109);
        }
        g_icon_dx = g_icon_dy = 0;
    } else {
        g_icon_dx = g_icon_dy = 0;
        draw_map_icon(m_f + 151);
    }
    draw_map_tile2(water_n);
    if (hill_p) {
        k2_k = hill_p & 0x80 ? 141 : 145;
        for (i_m = 0; i_m < 4; i_m++) {
            ub_p = g_cur_p0[g_ortho_dx[i_m] + (g_ortho_dy[i_m] < 0 ? (int16_t)(-g_gen_w) : 0)
                            + (g_ortho_dy[i_m] > 0 ? g_gen_w : 0)];
            if ((ub_p & 0x40) && (ua_o = frame_terrain(ub_p)) != 25 && ua_o != 26)
                draw_map_icon(k2_k + i_m);
        }
    }
    if (g_zoom == 0 && g_redraw_mode == 0) {
        res_e = resource_at(g_cur_x, g_cur_y);
        if (res_e != -1)
            draw_map_icon(res_e + 90);
    }
}

void GenerateTerrainMapRegion(int16_t x, int16_t y, int16_t w, int16_t h, int16_t nation)
{
    uint8_t *p1_p;
    int16_t adx_d;
    int16_t ex_e;
    uint8_t *p0_c;
    int16_t hid_o;
    DOS_LOCAL(int16_t, ey_g, );
    DOS_LOCAL(int16_t, xx_f, );
    DOS_LOCAL(int16_t, yy_e, );
    int16_t stride_m;
    int16_t off_n;
    int16_t rx_p;
    int16_t x1_b;
    int16_t dist_h;
    int16_t ry_b;
    /* nine block-scope pads: they move y1_d's symbol position (mod 17) without moving its
     * slot, so `min(g_view_y1, y1_d)` loads the global first; 10 would do as well */
    int16_t y1_d;
    uint8_t *p3_l;

    dist_h = 0;

    if (nation >= 0)
        g_vis_mask = 1 << ((int16_t)(nation + 4));
    else
        g_vis_mask = 0;
    ComputeViewParameters();
    if (g_view_x1 < x)
        return;
    if (g_view_y1 < y)
        return;
    x1_b = (w + x) - 1;
    y1_d = (h + y) - 1;
    /* The Windows order. Each clamp sinks to its next reader: x and x1_b to the dead
     * `w = ..` (dropped after scheduling), y and y1_d to h -- which is how shipped keeps the
     * clamped x in cx across the y clamps and stores rx_p/ry_b after h. */
    x = max(x, g_view_x0);
    y = max(y, g_view_y0);
    x1_b = min(x1_b, g_view_x1);
    y1_d = min(g_view_y1, y1_d);
    w = (x1_b - x) + 1;
    h = (y1_d - y) + 1;
    rx_p = x - g_view_x0;
    ry_b = y - g_view_y0;
    if (g_map_oversize != 0) {
        off_n = rx_p + (ry_b + 1) * g_gen_w + 1;
        p0_c = g_plane0 + off_n;
        p1_p = g_plane1 + off_n;
        p3_l = g_plane3 + off_n;
        stride_m = g_gen_w;
    } else {
        xx_f = max(x, 1);
        yy_e = max(y, 1);
        p0_c = map_loc(xx_f, yy_e);
        p1_p = feature_loc(xx_f, yy_e);
        p3_l = site_loc(xx_f, yy_e);
        stride_m = g_map_size.w;
    }
    g_cur_py = (g_map_scr_y + ry_b + 1) * g_tile_h - 1;
    for (yy_e = y; yy_e <= y1_d; yy_e++) {
        g_cur_y = yy_e;
        g_cur_p0 = p0_c;
        g_cur_p1 = p1_p;
        g_cur_p3 = p3_l;
        ey_g = yy_e > 0 && yy_e < (int16_t)(g_map_size.h - 1) ? 1 : 0;
        if (g_redraw_mode != 0)
            dist_h = abs((int16_t)(yy_e - g_map_center_y));
        g_parity = 0;
        g_cur_px = (g_tile_w >> 1) + (g_map_scr_x + rx_p) * g_tile_w;
        for (xx_f = x; xx_f <= x1_b; xx_f++) {
            g_cur_x = xx_f;
            ex_e = xx_f > 0 && xx_f < (int16_t)(g_map_size.w - 1) ? 1 : 0;
            hid_o = !ex_e || !ey_g ? 1 : 0;
            if (g_redraw_mode != 0) {
                adx_d = abs((int16_t)(xx_f - g_map_center_x));
                hid_o |= !near_enough(adx_d, dist_h, g_redraw_mode);
            }
            draw_square(hid_o);
            g_cur_px += g_tile_w;
            if (ex_e && ey_g) {
                g_cur_p0++;
                g_cur_p1++;
                g_cur_p3++;
            }
            g_parity ^= 1;
        }
        g_cur_py += g_tile_h;
        if (ey_g) {
            p0_c += stride_m;
            p1_p += stride_m;
            p3_l += stride_m;
        }
    }
}

void map_draw_view(int16_t nation)
{
    ComputeViewParameters();
    if (g_map_scr_x != 0 || g_map_scr_y != 0 || wide_view_has_margin()) {
        if (g_wood_tile != 0)
            fill_rect_tiled(g_europe_port, *g_wood_tile, 0, 0, g_europe_port.w, g_europe_port.h, 0, -8);
        else
            port_fill(0, g_europe_port);
    }
    GenerateTerrainMapRegion(g_view_x0, g_view_y0, g_view_cols, g_view_rows, nation);
}

void redraw_map_in_mode(int16_t nation, int16_t mode)
{
    g_redraw_mode = mode;
    map_draw_view(nation);
    g_redraw_mode = 0;
}

void map_init(void)
{
    int16_t x;
    int16_t y;

    for (y = 0; y < g_map_size.h; y++)
        for (x = 0; g_map_size.w > x; x++)
            owner_set(x, y, -1);
}
