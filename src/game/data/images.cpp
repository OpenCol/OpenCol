/* data/images.cpp -- loading icon sheets and pictures.
 *
 * From decomp/src/ovl27_76642, decomp/src/ovl27_76aec, decomp/src/ovl27_76b9e,
 * decomp/src/ovl27_76c70. */
#include "port.h"
#include "data/data.h"
#include "gfx/gfx.h"
#include "lib/lib.h"

/* sheet_load's reading once the file is open: the sheet, or 0 at the first failure with
 * g_load_error set (the caller frees what was allocated and closes the file) */
static Sheet *sheet_read(int16_t flags, char *tag, fpos_t &fpos, SheetHeader &hd, FileIO &fh, int32_t &len,
                         Sheet *&sheet, SheetEntry *&offsets, void *&buf)
{
    int16_t tabsize;
    int16_t e;
    char *paldst;
    char *dst;
    int32_t alloc;
    int32_t headsize;
    char *body;
    int16_t toread;
    int16_t i;

    g_load_error = -2;
    toread = 0x98;
    if (ff_read((int32_t)toread, &hd, 1L, &fh) == 0)
        return 0;
    tabsize = hd.count << 4;
    len = alloc = headsize = (int16_t)((hd.count * 12) + 0x42);
    if (!(flags & 2) && hd.packed == 0)
        len += hd.data_size;
    if (g_load_dest != 0 && len <= g_load_room)
        sheet = (Sheet *)mem_formed(g_load_dest, g_load_dest.seg); /* stored on in g_load_dest's form */
    g_load_size = len;
    if (sheet == 0)
        sheet = (Sheet *)(far_alloc_tagged(len, tag));
    if (sheet == 0) {
        g_load_error = -4;
        return 0;
    }
    offsets = (SheetEntry *)(far_alloc((int32_t)tabsize));
    if (offsets == 0) {
        g_load_error = -4;
        return 0;
    }
    sheet->x3a = sheet->x32 = sheet->x2e = sheet->x36 = sheet->x3e = 0;
    if (ff_read((int32_t)tabsize, offsets, 1L, &fh) == 0) {
        g_load_error = -2;
        return 0;
    }
    if (hd.x6[3] == 0) {
        fatal_error(-7, 2, 0x0d, 0L, 0L);
        return 0;
    }
    if (g_palette_dest != 0) {
        paldst = g_palette_dest;
        buf = 0;
        if (ff_read(0x300L, paldst, 1L, &fh) == 0)
            return 0;
    } else {
        fgetpos(fh.fp, &fpos);
        e = fh.next++;
        fseek(fh.fp, fpos + fh.ent[e].packed, 0);
    }
    sheet->packed = hd.packed;
    if (hd.x2 != 0 && hd.x4 < 4)
        sheet->x0 = 1;
    else
        sheet->x0 = 0;
    sheet->x2 = hd.x4;
    sheet->count = hd.count;
    sheet->x28 = hd.x90;
    sheet->x2a = hd.x92;
    for (i = 0; i < 16; i++)
        sheet->x8[i] = hd.x6[i];
    dst = body = (char *)mem_normalized(PTR_NORMALIZE((char *)sheet + headsize)); /* stored normalized */
    for (i = 0; i < sheet->count; i++) {
        sheet->spr[i].x4 = offsets[i].x8;
        sheet->spr[i].x6 = offsets[i].xa;
        sheet->spr[i].w = offsets[i].w;
        sheet->spr[i].h = offsets[i].h;
        if (!(flags & 2) && hd.packed == 0) {
            sheet->spr[i].bits = dst;
            dst = (char *)mem_normalized(PTR_NORMALIZE(dst + offsets[i].size));
        } else
            sheet->spr[i].bits = 0;
    }
    if (!(flags & 2) && hd.packed == 0) {
        if (ff_read(hd.data_size, body, 1L, &fh) == 0)
            return 0;
    }
    return sheet;
}

Sheet *sheet_load(char *name, int16_t flags)
{
    DOS_LOCAL(char, fullname, [80]);
    DOS_LOCAL(fpos_t, fpos, );
    Sheet *sheet;
    SheetEntry *offsets;
    DOS_LOCAL(SheetHeader, hd, );
    void *buf;
    DOS_LOCAL(char, tag, [20]);
    char *pn;
    DOS_LOCAL(FileIO, fh, );
    DOS_LOCAL(int32_t, len, );
    Sheet *result;

    offsets = 0;
    sheet = 0;
    result = 0;
    buf = 0;
    g_io_module = 0x0d;
    fh.open = 0;
    strcpy(fullname, name);
    if (strchr(fullname, '.') == 0)
        strcat(fullname, LIT(".SS"));
    strcpy(tag, LIT("S$"));
    pn = fullname;
    strupr(pn);
    if (fullname[0] == '*')
        pn = &fullname[1];
    if (pn[0] == 'R' && pn[1] == 'M')
        pn += 2;
/* the name's first six characters: GCC's -Wstringop-truncation takes the cut for a mistake */
#if defined(__GNUC__) && !defined(__clang__)
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wstringop-truncation"
#endif
    strncat(tag, pn, 6);
#if defined(__GNUC__) && !defined(__clang__)
#pragma GCC diagnostic pop
#endif
    if (ff_open(LIT_AT("rb", 0x23ed), 1, &fh, fullname) != 0)
        g_load_error = -1;
    else
        result = sheet_read(flags, tag, fpos, hd, fh, len, sheet, offsets, buf);
    if (fh.open)
        ff_close(&fh);
    if (buf != 0)
        POPUP_DTOR(buf);
    if (offsets != 0)
        POPUP_DTOR(offsets);
    if (sheet != 0 && (char *)sheet != g_load_dest && result == 0)
        POPUP_DTOR(sheet);
    return result;
}

int16_t load_picture(char *name, DosPort port, int16_t flags)
{
    DOS_LOCAL(FileIO, fh, );
    DOS_LOCAL(char, path, [80]);
    DOS_LOCAL(int16_t, hdr, [4]);
    void *dst;
    int16_t err;

    err = 1;
    strcpy(path, name);
    ADD_EXTENSION(path, LIT("PIK"));
    if (ff_open(LIT("rb"), 0, &fh, path) == 0) {
        if (ff_read(8L, hdr, 1L, &fh) != 0) {
            dst = port.bits;
            if (flags)
                dst = port_pixel(&port, 0, port.h - hdr[0]);
            if (ff_read((int32_t)hdr[1] * hdr[0], dst, 1L, &fh) != 0) {
                ff_close(&fh);
                err = 0;
            }
        }
    }
    return err;
}

int16_t pic_load_181f_044e(char *name, DosPort port, int16_t flags, void *pal)
{
    DOS_LOCAL(FileIO, fh, );
    DOS_LOCAL(char, path, [80]);
    DOS_LOCAL(int16_t, hdr, [4]);
    void *dst;
    int16_t err;

    err = 1;
    strcpy(path, name);
    ADD_EXTENSION(path, LIT("PIK"));
    if (ff_open(LIT("rb"), 0, &fh, path) == 0) {
        if (ff_read(8L, hdr, 1L, &fh) != 0) {
            dst = port.bits;
            if (flags)
                dst = port_pixel(&port, 0, port.h - hdr[0]);
            if (ff_read((int32_t)hdr[1] * hdr[0], dst, 1L, &fh) != 0) {
                if (ff_read(0x300L, pal, 1L, &fh) != 0) {
                    ff_close(&fh);
                    err = 0;
                }
            }
        }
    }
    return err;
}

void *ff_load(char *name)
{
    DOS_LOCAL(FileIO__v1, fh, );
    DOS_LOCAL(char, path, [80]);
    DOS_LOCAL(char, tag, [20]);
    void *result;
    int32_t size;
    void *buf;
    char *p;

    buf = 0;
    result = 0;
    g_io_module = 0x0f;
    fh.open = 0;
    strcpy(path, name);
    if (strchr(path, '.') == 0)
        strcat(path, LIT(".FF"));
    p = path;
    if (*p == '*')
        p = path + 1;
    strncpy(tag, p, 8);
    if (ff_open(LIT_AT("rb", 0x2686), -1, (FileIO *)(&fh), path) == 0) {
        size = fh.size;
        buf = far_alloc_tagged(size, tag);
        if (buf != 0) {
            if (ff_read(size, buf, 1L, (FileIO *)(&fh)) != 0)
                result = buf;
        }
    }
    if (buf != 0 && result == 0)
        POPUP_DTOR(buf);
    if (fh.open)
        ff_close((FileIO *)(&fh));
    return result;
}
