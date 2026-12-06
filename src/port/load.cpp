/* load.cpp -- the original's memory at start: the player's VICEROY.EXE loaded as DOS loads it.
 *
 * DOS gives the program a PSP and loads the EXE's load module 16 bytes after it, adding the load
 * segment to every word the relocation table names. The data segment's initial bytes -- the
 * game's tables, its strings, Microsoft C's own data -- come from there; the port has none of
 * its own. Its code is in g_mem too, unused: the port's code is native. Then the parts of
 * Microsoft C's start-up the game's data can see: the PSP's segment and the DOS version in the
 * run-time library's data, and the program's memory block shrunk to what it needs, the rest of
 * conventional memory free for the game's allocations (dos.h). */
#define MSC_IMPL /* the native C library, not the game's */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <vector>
#include "port.h"
#include "load.h"
#include "projection.h"

static uint16_t u16(const std::vector<uint8_t> &b, size_t at)
{
    return (uint16_t)(b[at] | b[at + 1] << 8);
}

extern "C" int port_load(const char *exe_path, uint16_t psp, uint16_t top)
{
    FILE *f = fopen(exe_path, "rb");
    if (!f)
        return -1;
    std::vector<uint8_t> raw;
    uint8_t buf[65536];
    size_t n;
    while ((n = fread(buf, 1, sizeof buf, f)) > 0)
        raw.insert(raw.end(), buf, buf + n);
    fclose(f);
    if (raw.size() < 0x40 || raw[0] != 'M' || raw[1] != 'Z')
        return -2;
    uint16_t last = u16(raw, 2), pages = u16(raw, 4), nrel = u16(raw, 6), hdr = u16(raw, 8);
    uint16_t minalloc = u16(raw, 10), relo = u16(raw, 0x18);
    size_t image = (size_t)(pages - 1) * 512 + (last ? last : 512) - (size_t)hdr * 16;
    if ((size_t)hdr * 16 + image > raw.size())
        return -3;

    memset(g_mem, 0, MEM_SIZE);
    uint16_t load = (uint16_t)(psp + 0x10);
    memcpy(g_mem + ((uint32_t)load << 4), raw.data() + (size_t)hdr * 16, image);
    for (uint16_t i = 0; i < nrel; i++) {
        uint16_t off = u16(raw, relo + 4u * i), seg = u16(raw, relo + 4u * i + 2);
        uint8_t *w = g_mem + ((uint32_t)(load + seg) << 4) + off;
        uint16_t v = (uint16_t)(w[0] | w[1] << 8);
        v = (uint16_t)(v + load);
        w[0] = (uint8_t)v;
        w[1] = (uint8_t)(v >> 8);
    }

    /* the PSP: int 20h, the memory top, an empty command tail */
    uint8_t *p = g_mem + ((uint32_t)psp << 4);
    p[0] = 0xcd;
    p[1] = 0x20;
    p[2] = (uint8_t)top;
    p[3] = (uint8_t)(top >> 8);
    p[0x80] = 0;
    p[0x81] = 0x0d;

    mem_set_ds((uint16_t)(load + DGROUP_SEG));
    *(uint16_t *)(g_dgroup + 0x27b2) = psp; /* _psp */
    g_dgroup[0x27b4] = 5;                   /* _osmajor, _osminor: DOS 5.0 */
    g_dgroup[0x27b5] = 0;
    mem_snapshot_initial();
    projection_read(); /* a sync point (projection.h): the moved tables' first bytes are the EXE's */

    /* the program's block, as Microsoft C's start-up leaves it: DGROUP up to the end of the
     * near heap it sets up past the stack, DS:ECF0 (measured: the game's first DOS block lands
     * right after) */
    (void)minalloc;
    uint16_t paras = (uint16_t)(g_ds + 0xecf - psp);
    dos_mem_init(psp, paras, top);
    return 0;
}
