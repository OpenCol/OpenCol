/* world_compose.cpp -- what the window shows over the map's rectangle (world_compose.h). */
#define MSC_IMPL /* the native C library, not the game's */
#include <math.h>
#include <string.h>
#include <vector>
#include "port.h"
#include "canvas.h"
#include "world_compose.h"
#include "world_view.h"

enum { TILE = 16 };

int world_show(uint8_t tag)
{
    return tag == TAG_MAP ? SHOW_WORLD : tag == TAG_GAME ? SHOW_THROUGH_CAMERA : SHOW_IN_PLACE;
}

static void box_add(WorldLayerBox *b, int x, int y)
{
    if (!b->n++) {
        b->x0 = x, b->y0 = y, b->x1 = x + 1, b->y1 = y + 1;
        return;
    }
    b->x0 = x < b->x0 ? x : b->x0;
    b->x1 = x >= b->x1 ? x + 1 : b->x1;
    b->y1 = y + 1;
}

void world_layers(const uint8_t *px, const uint8_t *tag, int fw, int mx, int my, int mw, int mh,
                  const uint32_t pal[256], uint32_t *in_place, uint32_t *through, WorldLayerBox *in_place_box,
                  WorldLayerBox *through_box)
{
    WorldLayerBox a = {}, b = {};
    for (int y = 0; y < mh; y++) { /* the boxes first: most of the map is the map's own */
        const uint8_t *t = tag + (size_t)(my + y) * fw + mx;
        for (int x = 0; x < mw; x++)
            if (t[x] != TAG_MAP)
                box_add(world_show(t[x]) == SHOW_IN_PLACE ? &a : &b, x, y);
    }
    for (const WorldLayerBox *k : {&a, &b}) {
        uint32_t *out = k == &a ? in_place : through;
        int want = k == &a ? SHOW_IN_PLACE : SHOW_THROUGH_CAMERA;
        for (int y = k->y0; k->n && y < k->y1; y++) {
            const uint8_t *p = px + (size_t)(my + y) * fw + mx, *t = tag + (size_t)(my + y) * fw + mx;
            uint32_t *o = out + (size_t)y * mw;
            for (int x = k->x0; x < k->x1; x++)
                o[x] = world_show(t[x]) == want ? pal[p[x]] : 0;
        }
    }
    *in_place_box = a;
    *through_box = b;
}

bool world_blink(int *qx, int *qy, uint8_t px[256], uint8_t mask[256])
{
    int ww, wh;
    unsigned gen;
    int kind = world_view_cursor(qx, qy);
    const uint8_t *bg = world_view_background(), *imask, *icon = world_view_cursor_icon(&imask);
    world_view_picture(&ww, &wh, &gen);
    if (kind == WORLD_CURSOR_NONE || !bg || (kind == WORLD_CURSOR_FRAME && !icon) || (*qx + 1) * TILE > ww
        || (*qy + 1) * TILE > wh)
        return false;
    for (int y = 0; y < TILE; y++)
        for (int x = 0; x < TILE; x++) {
            int i = y * TILE + x;
            if (kind == WORLD_CURSOR_BARE) {
                px[i] = bg[(size_t)(*qy * TILE + y) * ww + *qx * TILE + x];
                mask[i] = 0;
            } else {
                px[i] = icon[i];
                mask[i] = imask[i];
            }
        }
    return true;
}

void world_compose(const uint8_t *px, const uint8_t *tag, int fw, int mx, int my, int mw, int mh,
                   const uint32_t pal[256], int x0, int y0, uint32_t *out, uint8_t *known)
{
    int ww, wh;
    unsigned gen;
    const uint8_t *pic = world_view_picture(&ww, &wh, &gen);
    std::vector<uint32_t> in_place((size_t)mw * mh), through((size_t)mw * mh);
    WorldLayerBox ib, tb;
    world_layers(px, tag, fw, mx, my, mw, mh, pal, in_place.data(), through.data(), &ib, &tb);
    double gx, gy, gw, gh, sx, sy;
    world_view_game_rect(&gx, &gy, &gw, &gh);
    const uint8_t *spx, *smask;
    bool slide = world_view_slide_sprite(&sx, &sy, &spx, &smask);
    int ssx = (int)floor(sx + 0.5), ssy = (int)floor(sy + 0.5), qx, qy;
    uint8_t bpx[TILE * TILE], bmask[TILE * TILE];
    bool blink = world_blink(&qx, &qy, bpx, bmask);
    for (int y = 0; y < mh; y++)
        for (int x = 0; x < mw; x++) {
            int wx = x0 + x, wy = y0 + y;
            uint32_t v = 0;
            bool k = false;
            if (pic && wx >= 0 && wy >= 0 && wx < ww && wy < wh)
                v = pal[pic[(size_t)wy * ww + wx]], k = true;
            if (slide && wx >= ssx && wy >= ssy && wx < ssx + TILE && wy < ssy + TILE
                && !smask[(wy - ssy) * TILE + wx - ssx])
                v = pal[spx[(wy - ssy) * TILE + wx - ssx]], k = true;
            if (blink && wx / TILE == qx && wy / TILE == qy && wx >= 0 && wy >= 0
                && !bmask[(wy % TILE) * TILE + wx % TILE])
                v = pal[bpx[(wy % TILE) * TILE + wx % TILE]], k = true;
            if (gw > 0 && gh > 0) { /* the game's map rectangle, through the camera */
                int ex = (int)floor((wx + 0.5 - gx) * mw / gw), ey = (int)floor((wy + 0.5 - gy) * mh / gh);
                if (ex >= 0 && ey >= 0 && ex < mw && ey < mh && through[(size_t)ey * mw + ex])
                    v = through[(size_t)ey * mw + ex], k = true;
            }
            if (in_place[(size_t)y * mw + x])
                v = in_place[(size_t)y * mw + x], k = true;
            out[(size_t)y * mw + x] = v;
            known[(size_t)y * mw + x] = k;
        }
}
