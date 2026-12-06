/* map/map_blocks.cpp -- the map in blocks: movement costs, save blocks.
 *
 * From decomp/src/ovl20_63bd8. */
#include "port.h"
#include "map/map.h"
#include "lib/lib.h"
#include "ui/ui.h"
#include "units/units.h"

int16_t get_valid_square_2(int16_t x0, int16_t y0, int16_t *px, int16_t *py, int16_t kind)
{
    int16_t x;
    int16_t y;
    int16_t found;
    DOS_LOCAL(int16_t, nib, );

    found = 0;
    nib = -1;
    for (x = x0; found == 0 && (int16_t)(x0 + 1) >= x; x++) {
        for (y = y0; found == 0 && (int16_t)(y0 + 1) >= y; y++) {
            if (terrain_is_ocean(x, y) == kind) {
                nib = continent_at(x, y);
                if (kind != 0 && nib != 1)
                    continue;
                *px = x;
                *py = y;
                found = 1;
            }
        }
    }
    return nib;
}

void compute_moves(void)
{
    int16_t i;
    int16_t j;
    int16_t x;
    int16_t y;
    DOS_LOCAL(int16_t, tx, );
    DOS_LOCAL(int16_t, ty, );
    DOS_LOCAL(int16_t, nx2, );
    DOS_LOCAL(int16_t, ny2, );
    int16_t found;
    int16_t v2;
    int16_t dir;
    int16_t pass;
    int16_t kind;
    int16_t bw, bh; /* the map's blocks */
    DOS_LOCAL(int16_t, steps, );
    DOS_LOCAL(int16_t, terrain, );
    int16_t n;
    DOS_LOCAL(int16_t, nx, );
    DOS_LOCAL(int16_t, ny, );
    uint8_t *grid;

    g_flat_step_cost = 1;
    bw = blocks_w(); /* 15 x 18, the original's, for a map up to 60 x 72 (BlockGrid, dgroup.h) */
    bh = blocks_h();
    for (pass = 0; pass < 2; pass++) {
        if (pass != 0) {
            grid = g_coarse_grid_sea.bytes();
            kind = 1;
        } else {
            grid = g_coarse_grid_land.bytes();
            kind = 0;
        }
        memset(grid, 0, bw * bh);
        for (i = 0; i < bw; i++) {
            for (j = 0; j < bh; j++) {
                x = (i * 4) + 1;
                y = (j * 4) + 1;
                found = get_valid_square_2(x, y, &tx, &ty, kind);
                if (found >= 0) {
                    for (dir = 0; dir < 4; dir++) {
                        nx = g_dir_dx[dir] * 4 + x;
                        ny = g_dir_dy[dir] * 4 + y;
                        if (on_map(nx, ny) == 0)
                            continue;
                        v2 = get_valid_square_2(nx, ny, &nx2, &ny2, kind);
                        if (v2 == found) {
                            steps = move_dist(tx, ty, nx2, ny2, kind, 9);
                            if (steps > 0 && steps < 8) {
                                grid[(int16_t)(i * bh) + j] |= (int16_t)(1 << dir);
                                nx = g_dir_dx[dir] + i;
                                ny = g_dir_dy[dir] + j;
                                if (nx >= 0 && ny >= 0 && nx < bw && ny < bh)
                                    grid[(int16_t)(nx * bh) + ny] |= 1 << (((int16_t)(dir + 4)) & 7);
                            }
                        }
                    }
                }
            }
            build_check();
        }
    }
    g_flat_step_cost = 0;
    for (n = 0; n < 16; n++) {
        g_region_size[n] = 0;
        g_region_farmland[n] = 0;
    }
    for (y = 0; y <= g_map_size.h; y++) {
        for (x = g_map_size.w - 1; x >= 0; x--) {
            if (on_map(x, y)) {
                terrain = terrain_at(x, y);
                n = land_region_at(x, y);
                if (n >= 0) {
                    if (terrain < 24) {
                        terrain = terrain & 7;
                        if (terrain >= 2 && terrain <= 5 && g_region_farmland[n] < 32767)
                            g_region_farmland[n]++; /* (32,767: only a bigger map's reaches it) */
                    }
                    if (g_region_size[n] < 32767)
                        g_region_size[n]++;
                }
            }
        }
        build_check();
    }
}

/* Writes the three tables: returns 1 at the first that fails, 0 when all are written. */
static int16_t write_blocks(FILE *fp)
{
    if (fwrite(g_coarse_grid_land.bytes(), g_coarse_grid_land.size(), 1, fp) == 0)
        return 1;
    if (fwrite(g_coarse_grid_sea.bytes(), g_coarse_grid_sea.size(), 1, fp) == 0)
        return 1;
    if (fwrite(g_region_farmland, 32, 1, fp) == 0)
        return 1;
    return 0;
}

int16_t save_write_blocks(void)
{
    int16_t err;
    FILE *fp;

    err = 1;
    fp = file_open(LIT("AMERICA.MOV"), LIT("wb"));
    if (fp != 0) {
        err = write_blocks(fp);
        fclose(fp);
    }
    return err;
}

/* Reads the three tables: returns 1 at the first that fails, 0 when all are read. */
static int16_t read_blocks(FILE *fp)
{
    if (fread(g_coarse_grid_land.bytes(), g_coarse_grid_land.size(), 1, fp) == 0)
        return 1;
    if (fread(g_coarse_grid_sea.bytes(), g_coarse_grid_sea.size(), 1, fp) == 0)
        return 1;
    if (fread(g_region_farmland, 32, 1, fp) == 0)
        return 1;
    return 0;
}

int16_t save_read_blocks(void)
{
    int16_t err;
    FILE *fp;

    err = 1;
    fp = file_open(LIT("AMERICA.MOV"), LIT("rb"));
    if (fp != 0) {
        err = read_blocks(fp);
        fclose(fp);
    }
    return err;
}
