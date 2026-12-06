/* map/map_memory.cpp -- the map's memory and the map files.
 *
 * From decomp/src/ovl25_70fa0. */
#include "port.h"
#include "map/map.h"
#include "data/data.h"
#include "lib/lib.h"
#include "projection.h" /* opencol: the planes' projection (planes_rebase) */

void set_plane_ports(void)
{
    g_plane0_port.w = g_plane1_port.w = g_plane2_port.w = g_plane3_port.w = g_map_size.w;
    g_plane0_port.h = g_plane1_port.h = g_plane2_port.h = g_plane3_port.h = g_map_size.h;
    g_plane0_port.bits = (char *)g_plane0;
    g_plane1_port.bits = (char *)g_plane1;
    g_plane2_port.bits = (char *)g_plane2;
    g_plane3_port.bits = (char *)g_plane3;
    planes_rebase(); /* opencol: the planes' projection follows their blocks (projection.h) */
}

/* A map past the original's 12,000 squares (a raised limit): its four planes outside the 1 MB,
 * in native regions the game reaches by its far pointers (mem_native_alloc, docs/map-size-plan.md).
 * The original's DOS memory has no room for them; its maps never come here. */
static int16_t allocate_native_planes(void)
{
    uint32_t far[4];

    for (int i = 0; i < 4; i++)
        if ((far[i] = mem_native_alloc()) == 0) {
            while (i-- > 0)
                mem_native_free(far[i]);
            return 1;
        }
    g_map_bytes__i32 = (int32_t)g_map_size.w * g_map_size.h;
    g_view_pw = LAYOUT_R(240);
    g_view_ph = LAYOUT_B(192);
    g_plane0 = (long)far[0];
    g_plane1 = (long)far[1];
    g_plane2 = (long)far[2];
    g_plane3 = (long)far[3];
    set_plane_ports();
    return 0;
}

int16_t allocate_map_memory(int16_t big)
{
    int16_t err = 1;

    if (!g_map_oversize && big == 0 && (int32_t)g_map_size.w * g_map_size.h > g_limits_original.map_cells)
        return allocate_native_planes();

    if (g_map_oversize)
        g_map_bytes__i32 = 11956L;
    else
        g_map_bytes__i32 = (int16_t)(g_map_size.w * g_map_size.h);
    if (big != 0)
        g_map_bytes__i32 = 12000L;
    g_view_pw = LAYOUT_R(240);
    g_view_ph = LAYOUT_B(192);
    g_plane0 = far_alloc(g_map_bytes__i32);
    if (g_plane0 == 0)
        return err;
    g_plane1 = far_alloc(g_map_bytes__i32);
    if (g_plane1 == 0)
        return err;
    g_plane2 = far_alloc(g_map_bytes__i32);
    if (g_plane2 == 0)
        return err;
    g_plane3 = far_alloc(g_map_bytes__i32);
    if (g_plane3 == 0)
        return err;
    set_plane_ports();
    err = 0;
    return err;
}

int16_t map_return_one(void)
{
    return 1;
}

int16_t map_check(void)
{
    int16_t r = 1;

    if (g_map_cells <= g_limits.map_cells
        && (g_map_cells <= g_limits_original.map_cells /* the original's maps, whatever their sides */
            || (g_map_size.w <= MAP_SIDE_ROOM && g_map_size.h <= MAP_SIDE_ROOM)))
        g_map_oversize = 0;
    else
        g_map_oversize = 1;
    if (g_map_oversize) {
        g_map_load_error = MAPERR_TOO_BIG;
        return r;
    }
    r = 0;
    return r;
}

/* load_map_file's reading, from the open file: returns 1 with g_map_load_error at the first
 * failure, 0 when the map is loaded. */
static int16_t load_map_planes(FILE *fh)
{
    int16_t ver;

    if (fread(&g_map_size, 4, 1, fh) == 0) {
        g_map_load_error = MAPERR_HEADER;
        return 1;
    }
    if (fread(&ver, 2, 1, fh) == 0) {
        g_map_load_error = MAPERR_HEADER;
        return 1;
    }
    if ((ver > 4 || ver < 4) && g_map_version >= 0) {
        g_map_load_error = MAPERR_VERSION;
        return 1;
    }
    g_map_version = ver;
    g_map_cells = (int32_t)g_map_size.w * g_map_size.h;
    if (map_check())
        return 1;
    if (g_map_cells > g_map_bytes__i32) {  /* opencol: a map larger than the planes had (a bigger */
        g_map_load_error = MAPERR_TOO_BIG; /* map's, which map_startup did not size them for) */
        return 1;
    }
    if (g_map_oversize == 0) {
        if (far_fread((char *)(g_plane0), g_map_cells, 1L, fh) == 0) {
            g_map_load_error = MAPERR_PLANE0;
            return 1;
        }
        if (far_fread((char *)(g_plane1), g_map_cells, 1L, fh) == 0) {
            g_map_load_error = MAPERR_PLANE1;
            return 1;
        }
        if (far_fread((char *)(g_plane2), g_map_cells, 1L, fh) == 0) {
            g_map_load_error = MAPERR_PLANE2;
            return 1;
        }
    }
    g_map_load_error = 0;
    set_plane_ports();
    return 0;
}

int16_t load_map_file(void)
{
    int16_t err = 1;
    FILE *fh;

    CHANGE_EXTENSION(g_map_file_name, g_map_file_name, g_map_ext);
    fh = file_open(g_map_file_name, LIT("rb"));
    if (fh == 0) {
        g_map_load_error = MAPERR_OPEN;
        return err;
    }
    err = load_map_planes(fh);
    fclose(fh);
    return err;
}

/* save_map_file's writing, to the open file: returns 1 with g_map_load_error at the first
 * failure, 0 when the map is written. */
static int16_t save_map_planes(FILE *fh)
{
    int16_t ver;

    if (fwrite(&g_map_size, 4, 1, fh) == 0) {
        g_map_load_error = MAPERR_HEADER;
        return 1;
    }
    ver = g_map_version;
    if (fwrite(&ver, 2, 1, fh) == 0) {
        g_map_load_error = MAPERR_HEADER;
        return 1;
    }
    g_map_cells = (int32_t)g_map_size.w * g_map_size.h;
    if (g_map_oversize == 0) {
        if (far_fwrite((char *)(g_plane0), g_map_cells, 1L, fh) == 0) {
            g_map_load_error = MAPERR_PLANE0;
            return 1;
        }
        if (far_fwrite((char *)(g_plane1), g_map_cells, 1L, fh) == 0) {
            g_map_load_error = MAPERR_PLANE1;
            return 1;
        }
        if (far_fwrite((char *)(g_plane2), g_map_cells, 1L, fh) == 0) {
            g_map_load_error = MAPERR_PLANE1;
            return 1;
        }
    }
    g_map_load_error = 0;
    return 0;
}

int16_t save_map_file(void)
{
    int16_t err = 1;
    FILE *fh;

    CHANGE_EXTENSION(g_map_file_name, g_map_file_name, g_map_ext);
    fh = file_open(g_map_file_name, LIT("wb"));
    if (fh == 0) {
        g_map_load_error = MAPERR_OPEN;
        return err;
    }
    err = save_map_planes(fh);
    fclose(fh);
    return err;
}

int16_t map_alloc(int16_t w, int16_t h)
{
    int16_t err = 1;

    g_map_size.w = w;
    g_map_size.h = h;
    g_map_cells = (int32_t)w * h;
    if (map_check() == 0) {
        if (g_map_oversize == 0) {
            _fmemset(g_plane0, 25, (uint16_t)g_map_cells);
            _fmemset(g_plane1, 0, (uint16_t)g_map_cells);
            _fmemset(g_plane2, 0, (uint16_t)g_map_cells);
        }
        g_map_load_error = err = 0;
        g_map_version = 4;
    }
    return err;
}

int16_t map_startup(int16_t big)
{
    int16_t err = 1;
    FILE *fh = 0;

    if (g_no_map_file == 0) {
        CHANGE_EXTENSION(g_map_file_name, g_map_file_name, g_map_ext);
        fh = file_open(g_map_file_name, LIT("rb"));
        g_map_size.w = 120;
        g_map_size.h = 75;
        g_map_cells = (int32_t)g_map_size.w * g_map_size.h;
        if (fh != 0) {
            if (fread(&g_map_size, 4, 1, fh) != 0)
                g_map_cells = (int32_t)g_map_size.w * g_map_size.h;
        }
    }
    if (map_check() == 0) {
        if (allocate_map_memory(big) != 0)
            g_map_load_error = MAPERR_NO_MEMORY;
        else
            err = 0;
    }
    if (fh != 0)
        fclose(fh);
    return err;
}
