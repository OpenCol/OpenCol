/* dcl.cpp -- the game's decompressor: the hand-written assembly module at frame 10a5 of
 * VICEROY.EXE (file offsets 0x12e56..0x1340e), the three "explode" routines ff_setup installs
 * as g_ff_explode_b / g_ff_explode_to_mem / g_ff_explode_mem.
 *
 * The format ("FA" streams, the packed members of MADSPACK files):
 *   word 0x4146 ("FA"), byte 0x42 ("B"), byte B = the window bits (10..13), then a token stream.
 *   Control bits come LSB first out of 16-bit words that sit in the byte stream between the
 *   literal/offset bytes; the next control word is fetched only when the 16th bit of the current
 *   one is taken (so its place in the stream is fixed by that moment). Tokens:
 *     1                 a literal byte follows;
 *     0 0 b b           a match of length 2 + bb, distance 1..256: one byte d, offset 0xff00|d;
 *     0 1               a word w follows: offset = the high B-8 bits of w's high byte (they sit
 *                       at its top) above w's low byte, sign-extended (-(1 << B)..-1); length =
 *                       2 + the low 16-B bits of the high byte. When those are 0, a byte c
 *                       follows: 0 = the end, 1 = a sync point (the to-memory routines
 *                       renormalize their far pointers there), else length c + 1.
 *
 * The three routines are far pascal, so their arguments are pushed left to right: the last one
 * is at [bp+6]. Each is ported register for register: 16-bit offsets wrap, the far pointers
 * move as segment:offset pairs, and the reads and writes of the work area happen at the same
 * offsets and in the same order, since the callbacks see that memory.
 *
 * What the port does not reproduce: the caller's BP the routines park at work[0] (a stack
 * address of the original; nothing reads it after the call), and the reader/writer far code
 * pointers dos_181f_3014 parks at work[0x0c]/[0x10] (the port's callbacks are native functions,
 * and not all of them have a far address in the code table). dos_181f_300a and dos_181f_3000
 * keep their reader pointer and their B-derived parameters in the code segment (cs:0x250,
 * cs:0x458..0x45f); here those are locals. Everything else they write is written. */
#include <string.h>
#include "port.h"

static inline uint16_t get16(const uint8_t *p)
{
    return (uint16_t)(p[0] | p[1] << 8);
}
static inline void put16(uint8_t *p, uint16_t v)
{
    p[0] = (uint8_t)v;
    p[1] = (uint8_t)(v >> 8);
}

/* the parameters the header sets: [4] = 16-B, [5] = (1 << (16-B)) - 1, [6] = 0xff << (B-8),
 * [8] = 1 << B (the window), [0xa] = 1 << (B-4) (the window in paragraphs) */
struct Params {
    uint8_t shift, lenmask, hibits;
    uint16_t window, window_paras;
};

static void set_params(Params &p, uint8_t ah)
{
    uint8_t cl = (uint8_t)(16 - ah);
    p.shift = cl;
    p.lenmask = (uint8_t)((1u << cl) - 1);
    cl = ah;
    p.window = (uint16_t)(1u << cl);
    cl -= 4;
    p.window_paras = (uint16_t)(1u << cl);
    cl -= 4;
    p.hibits = (uint8_t)(0xffu << cl);
}

/* The decoder, common to the three routines; IO supplies the stream (word(), byte()), the output
 * (fetch(bx): the byte at es:[bx+di]; store(al)), the sync point and the parameters. Returns
 * 0 at the end code, 0x16 for a bad header. */
template <class IO> static int16_t explode(IO &io)
{
    uint16_t ax = io.word();
    if (ax != 0x4146)
        return 0x16;
    ax = io.word();
    uint8_t ah = (uint8_t)(ax >> 8);
    if ((uint8_t)ax != 0x42 || ah < 10 || ah > 13)
        return 0x16;
    io.set_params(ah);

    uint16_t bp = io.word();
    uint16_t dx = 16;
    /* one control bit: the rcr bp,1 / reload sequence */
    auto bit = [&]() -> uint16_t {
        if (--dx == 0) {
            uint16_t w = io.word();
            dx = 16;
            uint16_t cf = bp & 1; /* shr bp,1; mov bp,ax; rcl bp,1; rcr bp,1 */
            bp = w;
            return cf;
        }
        uint16_t cf = bp & 1;
        bp >>= 1; /* (the rotated-in bit is never consumed) */
        return cf;
    };

    for (;;) {
        if (bit()) { /* a literal */
            uint8_t al = io.byte();
            io.store(al);
            continue;
        }
        uint16_t cx = 0, bx;
        if (!bit()) { /* a short match */
            cx = bit();
            cx = (uint16_t)(cx << 1 | bit());
            cx += 2;
            uint8_t al = io.byte();
            bx = (uint16_t)(0xff00 | al);
        } else { /* a long match */
            ax = io.word();
            const Params &p = io.params();
            uint8_t bh = (uint8_t)((uint8_t)(ax >> 8) >> p.shift);
            bh |= p.hibits;
            bx = (uint16_t)(bh << 8 | (uint8_t)ax);
            ah = (uint8_t)((ax >> 8) & p.lenmask);
            if (ah != 0) {
                cx = (uint16_t)(ah + 2);
            } else {
                uint8_t al = io.byte();
                if (al == 0)
                    return io.finish();
                if (al == 1) {
                    io.sync();
                    continue;
                }
                cx = (uint16_t)(al + 1);
            }
        }
        do { /* the byte is read before store() may flush */
            uint8_t al = io.fetch(bx);
            io.store(al);
        } while (--cx);
    }
}

/* ---- dos_181f_3014: callback to callback, through buffers in the work area ----
 * work segment W (work rounded up to a paragraph):
 *   [0] caller's BP, [2] caller's DS, [4..0xb] the parameters, [0xc] rd, [0x10] wr,
 *   [0x14] the count passed to the callbacks, [0x16] the bytes written (dword),
 *   [0x1c..0x81b] the input buffer (0x800), [0x81c..0x281b] the window's history,
 *   [0x281c..0x381b] the output buffer (0x1000). */
struct StreamIO {
    uint8_t *W;
    FFIO rd, wr;
    uint16_t si, di;
    Params p;

    void refill() /* 01c3 */
    {
        uint8_t al = W[si];
        si -= 0x800;
        W[si] = al;
        put16(W + 0x14, 0x800);
        rd(W + 0x1c, (uint16_t *)(W + 0x14)); /* the count it returns is not looked at */
    }
    void flush() /* 01f7 */
    {
        di -= 0x281c;
        put16(W + 0x14, di);
        uint32_t total = (uint32_t)get16(W + 0x16) | (uint32_t)get16(W + 0x18) << 16;
        total += di;
        put16(W + 0x16, (uint16_t)total);
        put16(W + 0x18, (uint16_t)(total >> 16));
        wr(W + 0x281c, (uint16_t *)(W + 0x14));
        if (get16(W + 0x14) == 0x1000) { /* keep the window: move its last [8] bytes down */
            uint16_t cx = get16(W + 8);
            uint16_t s = (uint16_t)(0x381c - cx);
            di = (uint16_t)(0x281c - cx);
            for (cx >>= 1; cx; cx--) {
                W[di] = W[s];
                W[(uint16_t)(di + 1)] = W[(uint16_t)(s + 1)];
                di += 2;
                s += 2;
            }
        }
    }
    uint16_t word()
    {
        if (si >= 0x81b)
            refill();
        uint16_t v = (uint16_t)(W[si] | W[(uint16_t)(si + 1)] << 8);
        si += 2;
        return v;
    }
    uint8_t byte()
    {
        if (si > 0x81b)
            refill();
        return W[si++];
    }
    uint8_t fetch(uint16_t bx) { return W[(uint16_t)(bx + di)]; }
    void store(uint8_t al)
    {
        if (di > 0x381b)
            flush();
        W[di++] = al;
    }
    void set_params(uint8_t ah)
    {
        ::set_params(p, ah);
        W[4] = p.shift;
        W[5] = p.lenmask;
        put16(W + 8, p.window);
        put16(W + 0xa, p.window_paras);
        W[6] = p.hibits;
    }
    const Params &params() const { return p; }
    void sync() {}
    int16_t finish() { return 0; } /* the caller does the rest */
};

extern "C" int16_t dos_181f_3014(FFIO rd, FFIO wr, void *work)
{
    uint32_t fp = mem_far_of(work);
    uint16_t seg = (uint16_t)((fp >> 16) + ((uint16_t)((uint16_t)fp + 15) >> 4));
    if (seg == 0)
        return 0x382c; /* no work area: the size it needs */
    StreamIO io;
    io.W = g_mem + ((uint32_t)seg << 4);
    io.rd = rd;
    io.wr = wr;
    put16(io.W + 2, g_ds);
    put16(io.W + 0x16, 0);
    put16(io.W + 0x18, 0);
    io.si = 0x1c + 0x800; /* empty: the first read refills */
    io.di = 0x281c;
    int16_t r = explode(io);
    if (r != 0)
        return r;
    io.flush();                   /* the rest, possibly 0 bytes */
    memcpy(work, io.W + 0x16, 4); /* the byte count, at the caller's work pointer */
    return 0;
}

/* ---- dos_181f_300a: a callback into memory ----
 * work segment W: [0] caller's BP, [2] caller's DS, [4..0xb] the parameters, [0xc] the count
 * passed to the reader, [0x10..0x80f] the input buffer (0x800). */
struct ToMemIO {
    uint8_t *W;
    FFIO rd;
    uint16_t si, es, di;
    Params p;

    void refill() /* 0424 */
    {
        uint8_t al = W[si];
        si -= 0x800;
        W[si] = al;
        put16(W + 0xc, 0x800);
        rd(W + 0x10, (uint16_t *)(W + 0xc));
    }
    uint16_t word()
    {
        if (si >= 0x80f)
            refill();
        uint16_t v = (uint16_t)(W[si] | W[(uint16_t)(si + 1)] << 8);
        si += 2;
        return v;
    }
    uint8_t byte()
    {
        if (si > 0x80f)
            refill();
        return W[si++];
    }
    uint8_t fetch(uint16_t bx) { return g_mem[((uint32_t)es << 4) + (uint16_t)(bx + di)]; }
    void store(uint8_t al)
    {
        g_mem[((uint32_t)es << 4) + di] = al;
        di++;
    }
    void set_params(uint8_t ah)
    {
        ::set_params(p, ah);
        W[4] = p.shift;
        W[5] = p.lenmask;
        put16(W + 8, p.window);
        put16(W + 0xa, p.window_paras);
        W[6] = p.hibits;
    }
    const Params &params() const { return p; }
    void sync() /* es:di -> the same address, di = (di & 15) + window */
    {
        uint16_t bx = di;
        di = (uint16_t)((di & 0xf) + get16(W + 8));
        es = (uint16_t)(es + (bx >> 4) - get16(W + 0xa));
    }
    int16_t finish() { return 0; }
};

/* the linear address of seg:off, as the routines compute it (dx:ax = seg >> 12 : seg << 4 + off) */
static inline uint32_t linear(uint16_t seg, uint16_t off)
{
    return ((uint32_t)seg << 4) + off;
}

extern "C" int16_t dos_181f_300a(FFIO rd, void *dst, void *work)
{
    uint32_t fp = mem_far_of(work);
    uint16_t seg = (uint16_t)((fp >> 16) + ((uint16_t)((uint16_t)fp + 15) >> 4));
    if (seg == 0)
        return 0x820; /* no work area: the size it needs */
    ToMemIO io;
    io.W = g_mem + ((uint32_t)seg << 4);
    io.rd = rd;
    put16(io.W + 2, g_ds);
    io.si = 0x10 + 0x800;
    uint32_t d = mem_far_of(dst);
    io.es = (uint16_t)(d >> 16);
    io.di = (uint16_t)d;
    int16_t r = explode(io);
    if (r != 0)
        return r;
    uint32_t n = linear(io.es, io.di) - linear((uint16_t)(d >> 16), (uint16_t)d);
    uint8_t *w = (uint8_t *)work; /* the byte count, at the caller's work pointer */
    put16(w, (uint16_t)n);
    put16(w + 2, (uint16_t)(n >> 16));
    return 0;
}

/* ---- dos_181f_3000: memory into memory; the work area only receives the byte count ---- */
struct MemIO {
    uint16_t ds, si, es, di;
    Params p;

    uint16_t word()
    {
        uint32_t b = (uint32_t)ds << 4;
        uint16_t v = (uint16_t)(g_mem[b + si] | g_mem[b + (uint16_t)(si + 1)] << 8);
        si += 2;
        return v;
    }
    uint8_t byte()
    {
        uint8_t v = g_mem[((uint32_t)ds << 4) + si];
        si++;
        return v;
    }
    uint8_t fetch(uint16_t bx) { return g_mem[((uint32_t)es << 4) + (uint16_t)(bx + di)]; }
    void store(uint8_t al)
    {
        g_mem[((uint32_t)es << 4) + di] = al;
        di++;
    }
    void set_params(uint8_t ah) { ::set_params(p, ah); }
    const Params &params() const { return p; }
    void sync() /* renormalize both: es:di as 300a, ds:si to si < 16 */
    {
        uint16_t bx = di;
        di = (uint16_t)((di & 0xf) + p.window);
        es = (uint16_t)(es + (bx >> 4) - p.window_paras);
        bx = si;
        si &= 0xf;
        ds = (uint16_t)(ds + (bx >> 4));
    }
    int16_t finish() { return 0; }
};

extern "C" int16_t dos_181f_3000(void *src, void *dst, void *work)
{
    if (mem_far_of(work) == 0)
        return 4; /* no work area: the size it needs */
    MemIO io;
    uint32_t s = mem_far_of(src), d = mem_far_of(dst);
    io.ds = (uint16_t)(s >> 16);
    io.si = (uint16_t)s;
    io.es = (uint16_t)(d >> 16);
    io.di = (uint16_t)d;
    int16_t r = explode(io);
    if (r != 0)
        return r;
    uint32_t n = linear(io.es, io.di) - linear((uint16_t)(d >> 16), (uint16_t)d);
    uint8_t *w = (uint8_t *)work;
    put16(w, (uint16_t)n);
    put16(w + 2, (uint16_t)(n >> 16));
    return 0;
}
