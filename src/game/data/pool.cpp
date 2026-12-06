/* data/pool.cpp -- the loading pool.
 *
 * From decomp/src/ovl27_764d0. */
#include "port.h"
#include "data/data.h"
#include "lib/lib.h"

void pool_reset(void)
{
    g_pool_count = 0;
    g_pool_ptr = g_work_buf;
    g_pool_left = 0x13880L;
}

int16_t pool_init(void)
{
    int16_t err;

    err = 1;
    g_work_buf = far_alloc(0x13880L);
    if (g_work_buf != 0) {
        pool_reset();
        err = 0;
    }
    return err;
}

char *pool_load(char *name, uint16_t size)
{
    char *sheet;

    g_load_dest = g_pool_ptr;
    g_load_room = g_pool_left;
    sheet = (char *)(sheet_load(name, size));
    if (sheet != 0 && g_load_size <= g_pool_left) {
        g_pool_count++;
        g_pool_ptr += (uint16_t)g_load_size;
        g_pool_left -= g_load_size;
    }
    g_load_dest = 0;
    return sheet;
}

int16_t pool_setup(void)
{
    int16_t err;

    err = 1;
    pool_reset();
    g_map_icons__far_char = pool_load(LIT("phys0"), 0x4000);
    if (g_map_icons__far_char == 0)
        return err;
    if (g_map_icons2 == 0)
        g_map_icons2 = g_map_icons__far_char;
    g_icons__far_char = pool_load(LIT("icons"), 0x4000);
    if (g_icons__far_char == 0)
        return err;
    g_building_icons__far_char = pool_load(LIT("building"), 0x4000);
    if (g_building_icons__far_char == 0)
        return err;
    if (g_pool_count < 3)
        fatal_error(-82, 2, 0x2a, g_pool_left, g_load_size);
    else
        err = 0;
    return err;
}
