/* data/compressed_files.cpp -- the game's compressed files: reading, writing, the decompressor's calls.
 *
 * From decomp/src/root_0b01, decomp/src/root_1066, decomp/src/root_106d, decomp/src/root_1074,
 * decomp/src/root_107c, decomp/src/root_1085, decomp/src/ovl28_76e50, decomp/src/ovl28_77100,
 * decomp/src/ovl28_772ba, decomp/src/ovl28_775ec, decomp/src/ovl28_776f4. */
#include "port.h"
#include "data/data.h"
#include "lib/lib.h"

int32_t far_fread(char *p, int32_t size, int32_t n, FILE *fp)
{
    int32_t total;
    int32_t got;
    int32_t done;
    DOS_LOCAL(uint16_t, nread, );
    DOS_LOCAL(char, buf, [256]);
    uint16_t chunk;

    got = done = 0;
    if (size == 0)
        return 0; /* size 0: the original's AX is 0, from its test of size's two words */
    total = n == 1 ? size : n * size;
    if (g_2624 == 0) {
        if (fp->_cnt > 0) {
            chunk = fp->_cnt > total ? total : fp->_cnt;
            _fmemcpy(p, fp->_ptr, chunk);
            fp->_ptr += chunk;
            fp->_cnt -= chunk;
            got = done = chunk;
            p += chunk;
        }
        if (fp->_cnt == 0 && !(fp->_flag & 4))
            setbuf(fp, 0);
        while (got < total) {
            chunk = total - done > 0xf000 ? 0xf000 : total - done;
            if (_dos_read(fp->_file, p, chunk, &nread))
                break;
            done += nread;
            p += nread;
            got += chunk;
        }
    } else {
        while (got < total) {
            chunk = total - done > 0x100 ? 0x100 : total - done;
            if (fread(buf, chunk, 1, fp) == 0)
                break;
            _fmemcpy(p, buf, chunk);
            done += chunk;
            p += chunk;
            got += chunk;
        }
    }
    if (size == done)
        return 1;
    return done / size;
}

uint16_t ff_read_mem(char *buf, uint16_t *n)
{
    uint16_t got;

    /* CX = *n. A limit whose high word is FFFF is none; a limit of 0 reads nothing (AX = 0);
     * a limit under 64K clamps CX; the limit then drops by CX (32-bit). g_ff_in grows by CX,
     * and CX bytes are copied from g_ff_src to buf, g_ff_src's offset (only) moving past them
     * -- SI wraps inside the segment. *n is not written. */
    {
        uint16_t cx = *n;
        uint16_t ax = (uint16_t)g_ff_in_left;
        uint16_t dx = (uint32_t)g_ff_in_left >> 16;
        bool none = false;
        if ((uint16_t)(dx) != 0xffff) {
            if ((ax | dx) == 0)
                none = true;
            else {
                if ((uint16_t)(dx) == 0 && (uint16_t)(cx) > (uint16_t)(ax))
                    cx = ax;
                g_ff_in_left = (int32_t)(((uint32_t)dx << 16 | ax) - cx);
            }
        }
        if (none)
            got = ax;
        else {
            g_ff_in = (int32_t)((uint32_t)g_ff_in + cx);
            got = cx;
            if ((uint16_t)(cx) != 0) {
                uint16_t ds = g_ff_src.seg;
                uint16_t si = g_ff_src.off;
                for (uint32_t k = 0; k < cx; k++)
                    buf[k] = (char)g_mem[((uint32_t)ds << 4) + si++];
                g_ff_src.off = si;
            }
        }
    }
    /* g_ff_src = PTR_NORMALIZE(g_ff_src): the stored value is the normalized one (segment +=
     * offset >> 4, offset &= 15), written as the original wrote it */
    {
        uint16_t off = g_ff_src.off;
        g_ff_src.seg = g_ff_src.seg + (off >> 4);
        g_ff_src.off = off & 15;
    }
    return got;
}

uint16_t ff_write_mem(char *buf, uint16_t *n)
{
    /* CX = *n. A limit whose high word is FFFF is none; a limit of 0 writes nothing; a limit
     * under 64K clamps CX; the limit then drops by CX (32-bit). g_ff_out grows by CX, and CX
     * bytes are copied from buf to g_ff_dst, g_ff_dst's offset (only) moving past them -- DI
     * wraps inside the segment. *n is not written. */
    {
        uint16_t cx = *n;
        uint16_t ax = (uint16_t)g_ff_out_left;
        uint16_t dx = (uint32_t)g_ff_out_left >> 16;
        bool none = false;
        if ((uint16_t)(dx) != 0xffff) {
            if ((ax | dx) == 0)
                none = true;
            else {
                if ((uint16_t)(dx) == 0 && (uint16_t)(cx) > (uint16_t)(ax))
                    cx = ax;
                g_ff_out_left = (int32_t)(((uint32_t)dx << 16 | ax) - cx);
            }
        }
        if (!none) {
            g_ff_out = (int32_t)((uint32_t)g_ff_out + cx);
            if ((uint16_t)(cx) != 0) {
                uint16_t es = g_ff_dst.seg;
                uint16_t di = g_ff_dst.off;
                for (uint32_t k = 0; k < cx; k++)
                    g_mem[((uint32_t)es << 4) + di++] = (uint8_t)buf[k];
                g_ff_dst.off = di;
            }
        }
    }
    /* g_ff_dst = PTR_NORMALIZE(g_ff_dst): the stored value is the normalized one (segment +=
     * offset >> 4, offset &= 15). The C has no return; AX is left as PTR_NORMALIZE's offset. */
    {
        uint16_t off = g_ff_dst.off;
        g_ff_dst.seg = g_ff_dst.seg + (off >> 4);
        g_ff_dst.off = off & 15;
        return g_ff_dst.off;
    }
}

uint16_t ff_read_file(char *buf, uint16_t *n)
{
    uint16_t got;

    if (g_ff_in_left >= 0)
        got = (uint16_t)min((int32_t)*n, g_ff_in_left);
    else
        got = *n;
    if ((uint16_t)(got) != 0) {
        got = (uint16_t)far_fread(buf, 1L, (int32_t)got, g_ff_src_fp);
        if (g_ff_in_left > 0)
            g_ff_in_left -= got;
        g_ff_in += got;
    }
    return got;
}

uint16_t ff_write_file(char *buf, uint16_t *n)
{
    uint16_t got;
    int32_t len;

    if (g_ff_out_left >= 0)
        got = (uint16_t)min((int32_t)*n, g_ff_out_left);
    else
        got = *n;
    if ((uint16_t)(got) != 0) {
        if (far_fwrite(buf, len = got, 1L, g_ff_dst_fp) == 0)
            got = 0;
        else {
            if (g_ff_out_left > 0)
                g_ff_out_left -= len;
            g_ff_out += len;
        }
    }
    return got;
}

void ff_setup(void)
{
    g_ff_type = 1;
    g_26c9 = -1;
    g_ff_implode_b = 0;
    g_ff_explode_b = dos_181f_3014;
    g_ff_explode_to_mem = dos_181f_300a;
    g_ff_explode_mem = dos_181f_3000;
}

/* ff_open's work after the name is copied: opens the file and reads or writes its header; 0 when
 * the file is open, 1 at the first failure (the caller closes the file) */
static int16_t ff_open_file(char *how, int16_t mode, FileIO *fh, char *name, fpos_t &pos)
{
    int16_t reading;
    int16_t i;

    if (FP_OFF(name) < 0 && FP_OFF(name) < 0)
        return 1;
    reading = strchr(strlwr(how), 'r') != 0;
    fh->kind = 0;
    fh->x8 = -1;
    if ((fh->fp = file_open(name, how)) == 0)
        return 1;
    fh->x18 = 0;
    if ((*(int16_t *)&fh->reading = reading) != 0) {
        fgetpos(fh->fp, &pos);
        if (far_fread(fh->magic, 16L, 1L, fh->fp) == 0)
            return 1;
        if (_fstrncmp(fh->magic, LIT("MADSPACK 2.0\x1a"), 12) != 0)
            return 1;
        if (far_fread((char *)(fh->ent), (int32_t)(uint16_t)(fh->count * sizeof(FFEntry)), 1L, fh->fp) == 0)
            return 1;
        pos += 0xb0;
        fsetpos(fh->fp, &pos);
        fh->total = 0;
        for (i = 0; i < fh->count; i++)
            fh->total += fh->ent[i].size;
    } else {
        fh->count = 0;
        fh->ent[0].type = (char)mode;
        _fstrcpy(fh->magic, LIT("MADSPACK 2.0\x1a"));
        if (far_fwrite(fh->magic, 0xb0L, 1L, fh->fp) == 0)
            return 1;
        fh->total = 0;
    }
    g_ff_opens++;
    fh->open = 1;
    return 0;
}

int16_t ff_open(char *how, int16_t mode, FileIO *fh, char *name)
{
    int16_t err;
    DOS_LOCAL(fpos_t, pos, );

    _fstrncpy(g_ff_name, name, 13);
    fh->open = 0;
    err = ff_open_file(how, mode, fh, name, pos);
    if (err && fh->fp)
        fclose(fh->fp);
    return err;
}

void ff_set_flag(int16_t flag, FileIO *fh)
{
    fh->ent[0].flag = (char)flag;
}

int16_t ff_close(FileIO *fh)
{
    int16_t err;

    err = 0;
    if (fh->open) {
        if (fh->kind == 1 || fh->kind == 2) {
            fh->x10 = 0x4000ffffL;
            fh->xc = 0;
        } else {
            if (fh->reading == 0) {
                rewind(fh->fp);
                err = far_fwrite(fh->magic, 0xb0L, 1L, fh->fp) == 0;
            }
            fclose(fh->fp);
        }
    }
    fh->open = 0;
    return err;
}

int32_t ff_read(int32_t size, void *dst, int32_t count, FileIO *fh)
{
    int32_t bytes;
    int32_t packed;
    int16_t method;
    int32_t total;
    int16_t done;
    char *buf;
    DOS_LOCAL(fpos_t, pos, );
    int16_t i;

    {
        far_ptr<void> fd;
        fd = dst;
        port_trace("ff_read", (int)size, (int)(size >> 16), fd.off, fd.seg, (int)count, (int)(count >> 16));
    }
    total = 0;
    buf = 0;
    done = 0;
    if (size == 0)
        return 0;
    bytes = count == 1 ? size : count * size;
    i = fh->next++;
    if (fh->kind == 1)
        ;
    else if (fh->kind == 2)
        total = 0;
    else {
        total = 0;
        g_ff_type = (uint8_t)fh->ent[i].type;
        packed = fh->ent[i].packed;
        method = g_ff_type ? 1 : 2;
        if (method == 1) {
            buf = (char *)(far_alloc(packed));
            if (buf != 0) {
                if (far_fread(buf, packed, 1L, fh->fp) != 0)
                    total = ff_decode(method, 0, 0, bytes, buf, dst);
                done = 1; /* a failed read does not decode from the file either: total stays 0 */
            }
        }
        if (!done) {
            fgetpos(fh->fp, &pos);
            total = ff_decode(method, 1, 0, bytes, (void *)fh->fp, dst);
            if (method == 1)
                fseek(fh->fp, pos + packed, 0);
        }
    }
    if (buf != 0)
        POPUP_DTOR(buf);
    if (total == size)
        return 1;
    return total / size;
}

uint16_t far_offset(void *p)
{
    /* les bx, p / mov ax, bx: the offset half */
    return FP_OFF(p);
}

void io_call_hook(void)
{
    /* call g_io_hook unless both its words are 0 */
    if (g_io_hook.value() != 0)
        g_io_hook.get()();
}

void io_set_hooks(void (*a)(void), void (*b)(void))
{
    g_io_hook_a = a;
    g_io_hook = b;
}

/* ff_decode's run of the codec once its work memory is in g_ff_work: *count is 0 on an error */
static void ff_run_codec(int16_t method, int16_t to_file, int16_t kind, int32_t *count, int32_t *left)
{
    int16_t r;

    if (method == 1 && to_file == 0) {
        r = ff_codec(method, kind);
        if (r != 0) {
            *count = 0;
            fatal_error(-28, 3, 24, (int32_t)((int16_t)((method * 1000) + kind)), (int32_t)r);
        }
    } else {
        while (*left > 0) {
            if (ff_codec(method, 0) != 0) {
                *count = 0;
                fatal_error(-28, 3, 24, (int32_t)method, (int32_t)to_file);
                break;
            }
        }
    }
}

int32_t ff_decode(int16_t method, int16_t from_file, int16_t to_file, int32_t bytes, void *src, void *dst)
{
    int32_t *count;
    int16_t kind;
    int32_t *left;

    kind = 0;
    if (from_file == 0) {
        g_ff_reader = ff_read_mem;
        g_ff_src = src;
    } else {
        g_ff_reader = ff_read_file;
        g_ff_src_fp__i16 = far_offset(src);
    }
    if (to_file != 2) {
        if (to_file == 0) {
            g_ff_writer = ff_write_mem;
            g_ff_dst = dst;
        } else {
            g_ff_writer = ff_write_file;
            g_ff_dst_fp__i16 = far_offset(dst);
        }
    }
    g_ff_in = g_ff_out = 0;
    switch (method) {
    default:
        g_ff_work_size = 0x1000;
        g_ff_out_left = g_ff_in_left = bytes;
        left = &g_ff_in_left;
        count = &g_ff_out;
        break;
    case 0:
        if (g_ff_type == 1) {
            g_ff_work_size = 0x71be;
            if (g_ff_implode_b == 0)
                fatal_error(-29, 3, 24, (int32_t)method, (int32_t)g_ff_type);
        } else {
            g_ff_work_size = 0x89b8;
            if (g_ff_implode == 0)
                fatal_error(-29, 3, 24, (int32_t)method, (int32_t)g_ff_type);
        }
        g_ff_in_left = bytes;
        g_ff_out_left = -1L;
        left = &g_ff_in_left;
        count = &g_ff_in;
        break;
    case 1:
        g_ff_in_left = -1L;
        g_ff_out_left = bytes;
        left = &g_ff_out_left;
        if (g_ff_type == 1) {
            if (from_file == 0 && to_file == 0 && g_ff_explode_mem != 0) {
                count = &bytes;
                g_ff_work_size = 4;
                kind = 2;
            } else if (to_file != 1 && to_file != 2) {
                count = &bytes;
                g_ff_work_size = 0x820;
                kind = 1;
                if (g_ff_explode_to_mem == 0)
                    fatal_error(-29, 3, 24, (int32_t)method, (int32_t)g_ff_type);
            } else {
                count = &g_ff_out;
                g_ff_work_size = 0x382c;
                kind = 0;
                if (g_ff_explode_b == 0)
                    fatal_error(-29, 3, 24, (int32_t)method, (int32_t)g_ff_type);
            }
        } else {
            count = &g_ff_out;
            g_ff_work_size = 0x311e;
            if (g_ff_explode == 0)
                fatal_error(-29, 3, 24, (int32_t)method, (int32_t)g_ff_type);
        }
        break;
    }
    g_ff_work = 0;
    if (g_io_hook_a == 0) {
        g_ff_work = far_alloc_tagged((int32_t)g_ff_work_size, LIT("$pack$"));
        if (g_ff_work == 0)
            *count = 0;
        else
            ff_run_codec(method, to_file, kind, count, left);
    } else {
        g_ff_work = (void *)g_io_hook_a;
        ff_run_codec(method, to_file, kind, count, left);
    }
    if (g_io_hook_a == 0) {
        if (g_ff_work != 0)
            POPUP_DTOR(g_ff_work);
    } else
        io_call_hook();
    return *count;
}

int32_t far_fwrite(char *p, int32_t size, int32_t n, FILE *fp)
{
    int32_t total;
    int32_t done;
    int32_t written;
    DOS_LOCAL(uint16_t, got, );
    uint16_t chunk;

    written = 0;
    done = 0;
    if (size != 0) {
        if (!(fp->_flag & 4))
            setbuf(fp, 0);
        total = n == 1 ? size : n * size;
        while (done < total) {
            chunk = (uint16_t)(total - written > 0xf000 ? 0xf000 : total - written);
            if (_dos_write(fp->_file, p, chunk, &got) != 0)
                break;
            written += got;
            p += got;
            done += chunk;
        }
        if (written == size)
            return 1;
        return written / size;
    }
    return 0; /* size 0: the original's AX is 0, from its test of size's two words */
}

int16_t ff_copy(void)
{
    DOS_LOCAL(uint16_t, n, );
    uint16_t got;
    DOS_LOCAL(int16_t, err, );

    err = 0;
    while (g_ff_in_left > 0 && err == 0) {
        n = (uint16_t)((int32_t)g_ff_work_size > g_ff_in_left ? g_ff_in_left : (int32_t)g_ff_work_size);
        got = g_ff_reader(g_ff_work, &n);
        if ((uint16_t)(got) != (uint16_t)(n))
            err = 4;
        else
            g_ff_writer(g_ff_work, &n);
    }
    return err;
}

int16_t ff_codec(int16_t method, int16_t kind)
{
    DOS_LOCAL(uint16_t, dsize, );

    switch (method) {
    default:
        return ff_copy();
    case 0:
        dsize = 0x1000;
        if (g_ff_type == 1)
            return g_ff_implode_b(g_ff_reader, g_ff_writer, g_ff_work, &g_ff_level, &dsize);
        return g_ff_implode(g_ff_reader, g_ff_writer, g_ff_work, &g_ff_level, &dsize);
    case 1:
        if (g_ff_type == 1) {
            switch (kind) {
            default:
                return g_ff_explode_b(g_ff_reader, g_ff_writer, g_ff_work);
            case 1:
                return g_ff_explode_to_mem(g_ff_reader, g_ff_dst, g_ff_work);
            case 2:
                return g_ff_explode_mem(g_ff_src, g_ff_dst, g_ff_work);
            }
        }
        return g_ff_explode(g_ff_reader, g_ff_writer, g_ff_work);
    }
}
