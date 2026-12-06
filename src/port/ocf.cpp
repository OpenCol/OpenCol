/* ocf.cpp -- OpenCol's file container (ocf.h, docs/proposals/svx-mpx.md). */
#include "ocf.h"
#include <stdlib.h>
#include <string.h>

static const uint8_t GUARD[4] = {0x0d, 0x0a, 0x1a, 0x0a};
static const char END_ID[4] = {'E', 'N', 'D', ' '};

static uint16_t get_u16(const uint8_t *p)
{
    return (uint16_t)(p[0] | p[1] << 8);
}

static uint32_t get_u32(const uint8_t *p)
{
    return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24;
}

static void set_u32(uint8_t *p, uint32_t v)
{
    p[0] = (uint8_t)v;
    p[1] = (uint8_t)(v >> 8);
    p[2] = (uint8_t)(v >> 16);
    p[3] = (uint8_t)(v >> 24);
}

struct CrcTable {
    uint32_t t[256];
    CrcTable()
    {
        for (uint32_t n = 0; n < 256; n++) {
            uint32_t c = n;
            for (int k = 0; k < 8; k++)
                c = c & 1 ? 0xedb88320u ^ (c >> 1) : c >> 1;
            t[n] = c;
        }
    }
};

extern "C" uint32_t ocf_crc32(uint32_t crc, const void *data, uint32_t len)
{
    static const CrcTable table;
    const uint8_t *p = (const uint8_t *)data;
    crc = ~crc;
    while (len--)
        crc = table.t[(crc ^ *p++) & 0xff] ^ (crc >> 8);
    return ~crc;
}

extern "C" const char *ocf_error(int err)
{
    switch (err) {
    case OCF_OK:
        return "ok";
    case OCF_E_MAGIC:
        return "not this kind of file";
    case OCF_E_GUARD:
        return "damaged in a text-mode copy or a transfer";
    case OCF_E_NEWER:
        return "made by a newer OpenCol";
    case OCF_E_SHORT:
        return "cut short";
    case OCF_E_CRC:
        return "damaged";
    case OCF_E_TRAILING:
        return "bytes after its end";
    case OCF_E_REQUIRED:
        return "needs something this OpenCol does not know";
    case OCF_E_FULL:
        return "too large";
    case OCF_E_USAGE:
        return "written out of order";
    }
    return "unknown error";
}

/* ---- writing ---- */

/* room for n more bytes; 0 (and the error set) when there is none */
static int grow(OcfWriter *w, uint32_t n)
{
    if (w->err)
        return 0;
    if (n > UINT32_MAX - w->len) {
        w->err = OCF_E_FULL;
        return 0;
    }
    if (w->len + n <= w->cap)
        return 1;
    uint32_t cap = w->cap ? w->cap : 4096;
    while (cap < w->len + n)
        cap = cap > UINT32_MAX / 2 ? UINT32_MAX : cap * 2;
    uint8_t *data = (uint8_t *)realloc(w->data, cap);
    if (!data) {
        w->err = OCF_E_FULL;
        return 0;
    }
    w->data = data;
    w->cap = cap;
    return 1;
}

static void put(OcfWriter *w, const void *data, uint32_t len)
{
    if (len && grow(w, len)) {
        memcpy(w->data + w->len, data, len);
        w->len += len;
    }
}

static void put_u16(OcfWriter *w, uint16_t v)
{
    uint8_t b[2] = {(uint8_t)v, (uint8_t)(v >> 8)};
    put(w, b, 2);
}

static void put_u32(OcfWriter *w, uint32_t v)
{
    uint8_t b[4];
    set_u32(b, v);
    put(w, b, 4);
}

/* 1 when a chunk is open, as ocf_put needs */
static int in_chunk(OcfWriter *w)
{
    if (!w->err && w->open_at == 0)
        w->err = OCF_E_USAGE;
    return !w->err;
}

extern "C" void ocf_begin(OcfWriter *w, const char magic[4])
{
    if (!w->err && w->len != 0)
        w->err = OCF_E_USAGE;
    put(w, magic, 4);
    put(w, GUARD, 4);
    put_u16(w, OCF_MAJOR);
    put_u16(w, OCF_MINOR);
}

extern "C" void ocf_put(OcfWriter *w, const void *data, uint32_t len)
{
    if (in_chunk(w))
        put(w, data, len);
}

extern "C" void ocf_put_u16(OcfWriter *w, uint16_t v)
{
    if (in_chunk(w))
        put_u16(w, v);
}

extern "C" void ocf_put_u32(OcfWriter *w, uint32_t v)
{
    if (in_chunk(w))
        put_u32(w, v);
}

extern "C" void ocf_open(OcfWriter *w, const char id[4], uint16_t version, uint16_t flags)
{
    if (w->err)
        return;
    if (w->open_at != 0 || w->len < OCF_HEADER) {
        w->err = OCF_E_USAGE;
        return;
    }
    w->open_at = w->len;
    put(w, id, 4);
    put_u32(w, 0); /* the length, set by ocf_close */
    put_u16(w, version);
    put_u16(w, flags);
}

extern "C" void ocf_close(OcfWriter *w)
{
    if (w->err)
        return;
    if (w->open_at == 0) {
        w->err = OCF_E_USAGE;
        return;
    }
    uint32_t at = w->open_at;
    set_u32(w->data + at + 4, w->len - at - OCF_CHUNK_HEAD);
    w->open_at = 0;
    put_u32(w, ocf_crc32(0, w->data + at, w->len - at));
}

extern "C" void ocf_chunk(OcfWriter *w, const char id[4], uint16_t version, uint16_t flags, const void *data,
                          uint32_t len)
{
    ocf_open(w, id, version, flags);
    put(w, data, len);
    ocf_close(w);
}

extern "C" int ocf_end(OcfWriter *w)
{
    if (!w->err && w->open_at != 0)
        w->err = OCF_E_USAGE;
    ocf_chunk(w, END_ID, 0, 0, nullptr, 0);
    return w->err;
}

extern "C" void ocf_free(OcfWriter *w)
{
    free(w->data);
    memset(w, 0, sizeof *w);
}

/* ---- reading ---- */

static int fail(OcfReader *r, int err)
{
    r->err = err;
    return err;
}

/* ocf_next's refusal: -1, the reason in r->err */
static int refuse(OcfReader *r, int err)
{
    r->err = err;
    return -1;
}

extern "C" int ocf_read(OcfReader *r, const void *data, uint32_t len, const char magic[4])
{
    memset(r, 0, sizeof *r);
    r->data = (const uint8_t *)data;
    r->len = len;
    if (len < 4 || memcmp(r->data, magic, 4) != 0)
        return fail(r, OCF_E_MAGIC);
    if (len < OCF_HEADER)
        return fail(r, OCF_E_SHORT);
    if (memcmp(r->data + 4, GUARD, 4) != 0)
        return fail(r, OCF_E_GUARD);
    r->major = get_u16(r->data + 8);
    r->minor = get_u16(r->data + 10);
    if (r->major > OCF_MAJOR)
        return fail(r, OCF_E_NEWER);
    r->pos = OCF_HEADER;
    return OCF_OK;
}

extern "C" int ocf_next(OcfReader *r, OcfChunk *c)
{
    if (r->err)
        return -1;
    uint32_t left = r->len - r->pos;
    if (left < OCF_CHUNK_HEAD + OCF_CHUNK_TAIL)
        return refuse(r, OCF_E_SHORT);
    const uint8_t *p = r->data + r->pos;
    uint32_t len = get_u32(p + 4);
    if (len > left - OCF_CHUNK_HEAD - OCF_CHUNK_TAIL)
        return refuse(r, OCF_E_SHORT);
    if (ocf_crc32(0, p, OCF_CHUNK_HEAD + len) != get_u32(p + OCF_CHUNK_HEAD + len))
        return refuse(r, OCF_E_CRC);
    memcpy(c->id, p, 4);
    c->version = get_u16(p + 8);
    c->flags = get_u16(p + 10);
    c->data = p + OCF_CHUNK_HEAD;
    c->len = len;
    if (c->flags & ~OCF_FLAGS_KNOWN)
        return refuse(r, OCF_E_NEWER);
    r->pos += OCF_CHUNK_HEAD + len + OCF_CHUNK_TAIL;
    if (memcmp(c->id, END_ID, 4) == 0) {
        if (len != 0 || r->pos != r->len)
            return refuse(r, OCF_E_TRAILING);
        return 0;
    }
    return 1;
}

extern "C" int ocf_unknown(OcfReader *r, const OcfChunk *c)
{
    if (c->flags & OCF_REQUIRED)
        return fail(r, OCF_E_REQUIRED);
    return OCF_OK;
}

extern "C" int ocf_is(const OcfChunk *c, const char id[4])
{
    return memcmp(c->id, id, 4) == 0;
}

/* ---- a chunk's fields ---- */

extern "C" void ocf_fields(OcfField *f, const OcfChunk *c)
{
    f->data = c->data;
    f->len = c->len;
    f->pos = 0;
    f->short_ = 0;
}

extern "C" const uint8_t *ocf_get(OcfField *f, uint32_t n)
{
    if (f->short_ || n > f->len - f->pos) {
        f->short_ = 1;
        return nullptr;
    }
    const uint8_t *p = f->data + f->pos;
    f->pos += n;
    return p;
}

extern "C" uint16_t ocf_get_u16(OcfField *f)
{
    const uint8_t *p = ocf_get(f, 2);
    return p ? get_u16(p) : 0;
}

extern "C" uint32_t ocf_get_u32(OcfField *f)
{
    const uint8_t *p = ocf_get(f, 4);
    return p ? get_u32(p) : 0;
}
