/* map/continents.cpp -- numbering the continents.
 *
 * From decomp/src/ovl20_63880. */
#include "port.h"
#include "map/map.h"
#include "data/data.h"
#include "gfx/gfx.h"
#include "ui/ui.h"

/* The numbering works on a size per provisional number and a label per square. The original's
 * are in g_work_buf: 16-bit sizes (32 KB), then the labels, room for 23,616 squares. A bigger
 * map's (docs/map-size-plan.md) are the port's, its sizes 32-bit: an ocean may pass 32,767
 * squares. */
enum { CONTINENT_IDS = 16384 };
static int32_t s_big_sizes[CONTINENT_IDS + 4];
static uint16_t s_big_labels[MAP_CELLS_ROOM + 2 * MAP_SIDE_ROOM];

/* a region's size as g_region_size holds it: past 32,767 squares (only a bigger map's), 32,767 */
static int16_t region_size_of(int32_t n)
{
    return n > 32767 ? (int16_t)32767 : (int16_t)n;
}

template <class S> static int16_t find_continents(S *sizes, uint16_t *lab)
{
    uint16_t *lp2;
    int16_t y3;
    int16_t k8;
    int16_t lo;
    int16_t i1;
    int16_t x1;
    int16_t hi;
    int16_t d2;
    DOS_LOCAL(int16_t, cid, );
    int16_t overflow;
    int16_t placed;
    int16_t reg;
    int16_t j6;
    DOS_LOCAL(int16_t, pass, );
    DOS_LOCAL(int16_t, next_id4, );
    uint8_t *dst;

    overflow = 0;
    port_fill(0, g_plane2_port);
    for (pass = 1; pass >= 0; pass--) {
        _fmemset(sizes, 0, CONTINENT_IDS * sizeof(S));
        _fmemset(lab, 0, g_map_size.h * g_map_size.w * 2);
        next_id4 = 0;
        cid = 0;
        placed = 0;
        for (y3 = 1; (int16_t)(g_map_size.h - 1) > y3; y3++) {
            for (x1 = g_map_size.w - 2; x1 >= 1; x1--) {
                if (on_map(x1, y3) == 0 || terrain_is_ocean(x1, y3) != pass) {
                    placed = 0;
                    cid = 0;
                    continue;
                }
                for (d2 = -1; d2 <= 1; d2++) {
                    reg = lab[(int32_t)(y3 - 1) * g_map_size.w + x1 + d2];
                    if (reg != 0) {
                        lo = reg;
                        if (cid != 0 && cid != reg) {
                            lo = min(reg, cid);
                            hi = max(reg, cid);
                            sizes[lo] += sizes[hi];
                            sizes[hi] = 0;
                            for (k8 = 1; k8 <= y3; k8++)
                                for (j6 = 1; j6 <= g_map_size.w; j6++) {
                                    lp2 = lab + k8 * g_map_size.w + j6;
                                    if ((uint16_t)(*lp2) == (uint16_t)(hi))
                                        *lp2 = lo;
                                }
                        }
                        cid = reg = lo;
                    }
                }
                if (cid == 0) {
                    if (placed == 0) {
                        next_id4 = 0;
                        if ((y3 == 1 || (int16_t)(g_map_size.h - 2) == y3) && pass == 0)
                            next_id4 = 16;
                        while (sizes[++next_id4] != 0 && next_id4 < 16386)
                            ;
                        if (next_id4 >= 16384) {
                            next_id4 = 16383;
                            printf(LIT("Bachunga\n"));
                            key_get();
                        }
                    }
                    cid = next_id4;
                }
                lp2 = lab + y3 * g_map_size.w + x1;
                *lp2 = cid;
                sizes[cid]++;
                placed = 1;
            }
            build_check();
        }
        lp2 = lab;
        dst = g_plane2;
        for (y3 = 0; y3 < g_map_size.h; y3++) {
            for (x1 = 0; x1 < g_map_size.w; x1++) {
                if ((uint16_t)(*lp2) != 0) {
                    if ((uint16_t)(*lp2) > 15) {
                        if (sizes[*lp2] <= 0) {
                            *lp2 = sizes[*lp2] > 0 ? sizes[*lp2] : (S)(~sizes[*lp2] + 1);
                        } else {
                            next_id4 = 0;
                            while (sizes[++next_id4] != 0)
                                ;
                            if (next_id4 <= 15) {
                                sizes[next_id4] = sizes[*lp2];
                                sizes[*lp2] = -next_id4;
                                *lp2 = next_id4;
                            } else {
                                overflow |= (int16_t)(1 << pass);
                                *lp2 = 15;
                            }
                        }
                    }
                    *dst = (uint8_t)*lp2;
                }
                lp2++;
                dst++;
            }
            build_check();
        }
    }
    for (i1 = 0; i1 < 16; i1++)
        g_region_size[i1] = region_size_of(sizes[i1]);
    pool_setup();
    return overflow;
}

int16_t map_find_continents(void)
{
    if (blocks_big()) /* a map past 60 x 72: the port's (BlockGrid, dgroup.h) */
        return find_continents(s_big_sizes, s_big_labels + MAP_SIDE_ROOM);
    int16_t *sizes = g_work_buf__far_i16;
    return find_continents(sizes, (uint16_t *)(sizes + CONTINENT_IDS));
}
