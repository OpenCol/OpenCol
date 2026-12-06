/* mem.h -- the original's memory, and the pointers stored in it.
 *
 * The port runs on a copy of the 16-bit machine's memory. g_mem is DOS's address space (1 MB,
 * and the 64 KB past it that real mode reaches with A20 on). The port keeps every byte the
 * original kept, at the same address: the data segment, the blocks it allocated, the screen.
 * g_dgroup is DS:0. So a state of the original loads with one copy, a comparison is byte for
 * byte, and the records keep their 1994 layout and size.
 *
 * Code holds native pointers into g_mem. Data holds what the original stored there:
 *   far_ptr<T>   4 bytes: offset, then segment;
 *   near_ptr<T>  2 bytes: an offset into the data segment;
 *   code_ptr<F>  4 bytes: a far code address (src/port/code_table.cpp maps it to the port's function).
 * Each converts to and from T* implicitly, so `it = sub->items; sub->items = it->next;` reads as
 * it did. A native pointer becomes a far one with the segment the original would have given it:
 * the data segment's inside DGROUP, the block's inside an allocated block (offsets grow from 0
 * as the original's did), the screen's inside A000.
 *
 * Arithmetic on a stored pointer (p->next++, p->next += n) moves the offset only, as Microsoft
 * C's far arithmetic does.
 */
#ifndef PORT_MEM_H
#define PORT_MEM_H
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>

#define MEM_SIZE 0x110000
extern "C" {
extern uint8_t g_mem[MEM_SIZE];
void mem_callers(FILE *f, int skip, int n); /* the callers' names, for the logs */
extern uint8_t *g_dgroup;                   /* DS:0 */
extern uint16_t g_ds;                       /* DS */
void mem_set_ds(uint16_t seg);
uint32_t mem_far_of(const void *p);  /* a native pointer -> segment << 16 | offset; NULL -> 0 */
uint16_t mem_near_of(const void *p); /* a native pointer -> its offset in DGROUP; NULL -> 0 */
/* the seg:off a native pointer reads as, without storing it: a native local (the original's
 * locals were on its stack, in DGROUP) reads as DS and the low bits of its address */
uint32_t mem_far_peek(const void *p);
/* A string literal of the game's code, as the original had it: its bytes in the original's data
 * segment (writable, and reachable by a near pointer), found by content in the data segment as
 * loaded; a literal it does not hold is copied into DGROUP once. The code writes LIT("..."). */
char *mem_literal(const char *lit);
/* The same at the copy the original's code used, where the data segment holds several
 * (tools/literals.py writes LIT_AT("...", offset)); fails if those bytes are not the literal. */
char *mem_literal_at(const char *lit, uint16_t off);
void mem_snapshot_initial(void); /* the data segment as loaded (load.cpp) */
/* p, normalized as Microsoft C's huge pointers are (segment += offset >> 4, offset &= 15): the
 * same byte; a far pointer stored at or past it, within 64 KB and its DOS block, is given its
 * segment from now on, as the original's arithmetic from it kept that segment. The record of
 * a block is forgotten when DOS frees it (mem_forget). */
void *mem_normalized(void *p);
/* p, whose far form has segment seg (a pointer handed out from an arena keeps the arena's): a
 * far pointer stored at or past it, within 64 KB and its DOS block, takes that segment, until a
 * later form point above it. */
void *mem_formed(void *p, uint16_t seg);
void mem_forget(uint32_t lin_lo, uint32_t lin_hi);
/* a copy of a string in DGROUP (the original's stack area): its offset */
uint16_t mem_copy_string(const char *s);
void *mem_code(uint32_t v);           /* a far code address -> the port's function */
uint32_t mem_code_of(const void *fn); /* the port's function -> its far code address */
void mem_bad_int(long v);             /* an integer other than 0 stored as a pointer */
}

/* Native regions (docs/limits-plan.md): memory of the port's own that the game reaches by a far
 * pointer, such as a bigger map's planes. A pointer into region n is stored
 * as segment REGION_SEG + n, offset into the region: a segment the original never forms (the
 * BIOS's last paragraphs; FFFF is the canvases'). Each region is at most 64 KB, so a far pointer's
 * arithmetic, which moves its offset only, stays inside it as the original's did inside a
 * segment. */
enum { REGION_SEG = 0xfff0, REGION_COUNT = 15 };
extern "C" uint8_t *g_regions[REGION_COUNT];
/* The original's game never reaches what only a raised limit needs (docs/limits-plan.md): an
 * entry of a split table past the original's, a wide count's high byte, a tagged near pointer, a
 * native region, a bigger map, the OpenCol part of a saved game. Each such path calls
 * classic_check first; with OPENCOL_CLASSIC_CHECK set (the corpus replays) the run stops there,
 * naming it, so the classic game is proven to stay on the original's paths. Only the cold
 * branches call it: the original's paths do not pay for it. */
extern "C" bool g_classic_check;                        /* the switch, read once at load (mem.cpp) */
extern "C" void classic_check_failed(const char *what); /* stops the run, naming the path */
static inline void classic_check(const char *what)
{
    if (g_classic_check)
        classic_check_failed(what);
}
/* the region's number for base, which must be at most 64 KB: its far pointers are REGION_SEG + n */
extern "C" int mem_region(void *base, uint32_t size);
/* base no longer a region (its memory is going): its slot free again */
extern "C" void mem_region_drop(void *base);
/* the same as mem_region, for the native rows of a projection (a map's plane the original's memory
 * holds, src/port/projection.h): seg_byte reaches them by the region's tag, but a pointer into
 * them is stored as the projection's 1994 address, not the tag */
extern "C" int mem_region_projected(void *base, uint32_t size);
/* region n's size in bytes (0 for a free slot) */
extern "C" uint32_t mem_region_size(int n);
/* Native memory for what a raised limit makes larger than the original's DOS memory holds (a big
 * map's planes): a region of its own, 64 KB, zeroed, so that a far pointer's offset arithmetic
 * stays inside it as the original's stayed inside its segment. Its far pointer (offset 0), or 0
 * when no region is left. mem_native_free gives it back. */
extern "C" uint32_t mem_native_alloc(void);
extern "C" void mem_native_free(uint32_t far);
/* h, FNV-1a, continued over every native block's bytes (port_native_state, tables.h) */
extern "C" uint64_t mem_native_hash(uint64_t h);
/* the same bytes kept and given back (port_native_keep): mem_native_size of them, the regions in
 * order; a pure draw allocates none, so the regions are the same at both ends */
extern "C" size_t mem_native_size(void);
extern "C" void mem_native_keep(uint8_t *kept);
extern "C" void mem_native_give_back(const uint8_t *kept);

/* The address map (docs/memory-plan.md, src/port/projection.h). A table moved out of the
 * original's memory keeps a projection there, its 1994 entries at their 1994 address; a stored
 * address inside it reaches the table's own rows, which are the truth. g_projected_lo and
 * g_projected_span: the linear bytes every projection covers (from the first to the end of the
 * last), so an address outside them pays one comparison; projection_native_at finds the row. */
extern "C" uint32_t g_projected_lo, g_projected_span;
extern "C" uint8_t *projection_native_at(uint32_t lin);
/* the byte offset bytes (below 0) from a projection's first, as the address map reads it: a
 * native table's entry below 0 (NativeTable, dgroup.h), out of line to keep its [] small */
extern "C" void *projection_before(const void *first, long offset);
/* The map's planes (docs/memory-plan.md, step 8): for a map the original's memory holds, the four
 * DOS blocks the game allocated are the projection of native planes (src/port/projection.h).
 * g_planes_lo and g_planes_span: the linear bytes from the first block to the end of the last (0
 * when no planes are projected), a window of their own, far above the data segment's tables;
 * planes_native_at finds the plane (the bytes between two blocks stay the 1 MB's). */
extern "C" uint32_t g_planes_lo, g_planes_span;
extern "C" uint8_t *planes_native_at(uint32_t lin);
static inline uint8_t *mem_lin(uint32_t lin)
{
    if (lin - g_projected_lo < g_projected_span)
        return projection_native_at(lin);
    if (lin - g_planes_lo < g_planes_span)
        return planes_native_at(lin);
    return g_mem + lin;
}
/* a pointer into the original's memory as the address map reads it: a projected byte's row */
static inline uint8_t *mem_mapped(uint8_t *p)
{
    return mem_lin((uint32_t)(p - g_mem));
}

/* the byte at seg:off: the original's memory (a moved table's row, for a projected byte), or a
 * native region's */
static inline uint8_t *mem_at(uint16_t seg, uint16_t off)
{
    if (seg >= REGION_SEG && seg < REGION_SEG + REGION_COUNT)
        return g_regions[seg - REGION_SEG] + off;
    return mem_lin(((uint32_t)seg << 4) + off);
}

static inline void *mem_far(uint32_t v)
{
    return v ? mem_at((uint16_t)(v >> 16), (uint16_t)v) : nullptr;
}

static inline void *mem_near(uint16_t off)
{
    return off ? mem_mapped(g_dgroup + off) : nullptr;
}

/* DGROUP's segment relative to the load segment; a far data segment's address, given relative
 * to the load segment as the link map gives it */
enum { DGROUP_SEG = 0x1b5a };
static inline uint8_t *mem_load_rel(uint16_t seg, uint16_t off)
{
    return g_mem + ((uint32_t)(uint16_t)(g_ds - DGROUP_SEG + seg) << 4) + off;
}

/* the byte at seg:off, for the code ported from assembly: its offsets are 16-bit and wrap
 * inside their segment (a native region's too). That code is the drawing's inner loops, on
 * pictures, tiles and ports in DOS blocks, a byte at a time: it reads the 1 MB itself, outside
 * the address map, whose comparison there cost a fifth of a turn's time (docs/memory-plan.md).
 * A moved table reached this way would read its projection, which the projection trap shows. The
 * map's planes are reached this way by the generator's port operations (fill_rect, frame_rect on
 * g_plane0_port..g_plane3_port): those take their segment through mem_planes_redirect once per
 * call, so that a projected plane's bytes are its native region's. */
static inline uint8_t &seg_byte(uint16_t seg, uint16_t off)
{
    if (seg >= REGION_SEG && seg < REGION_SEG + REGION_COUNT)
        return g_regions[seg - REGION_SEG][off];
    return g_mem[((uint32_t)seg << 4) + off];
}

/* seg:off, where it lies in a projected plane (above): the plane's native region and the byte's
 * offset in it, which seg_byte reaches; any other address unchanged. Once per port operation. The
 * slow path takes and gives values, not the caller's variables: a pointer to them passed out of
 * line would keep the drawing's loop counters in memory, reloaded at every byte seg_byte stores. */
extern "C" uint32_t planes_redirect(uint16_t seg, uint16_t off); /* seg << 16 | off */
static inline void mem_planes_redirect(uint16_t *seg, uint16_t *off)
{
    if (*seg < REGION_SEG && ((uint32_t)*seg << 4) + *off - g_planes_lo < g_planes_span) {
        uint32_t v = planes_redirect(*seg, *off);
        *seg = (uint16_t)(v >> 16);
        *off = (uint16_t)v;
    }
}

#pragma pack(push, 2)

// clang-format off: one line per conversion, a table to read across

/* The pointer types have no constructors (a record's anonymous struct may hold them, which GCC
 * allows only for a type without one): a value comes in by assignment. */
template <class T> struct far_ptr {
    uint16_t off, seg;

    far_ptr &operator=(T *p) { set(p); return *this; }
    far_ptr &operator=(const volatile void *p) { set((const void *)p); return *this; }   /* C: void * converts to any */
    far_ptr &operator=(decltype(nullptr)) { off = seg = 0; return *this; }
    far_ptr &operator=(short v) { off = (uint16_t)v; seg = 0; return *this; }       /* C stores an integer's bytes */
    far_ptr &operator=(int v) { off = (uint16_t)v; seg = (uint16_t)((unsigned)v >> 16); return *this; }   /* int32_t: seg:off */
    far_ptr &operator=(long v) { off = (uint16_t)v; seg = (uint16_t)((unsigned long)v >> 16); return *this; }
    far_ptr &operator=(long long v) { off = (uint16_t)v; seg = (uint16_t)((unsigned long long)v >> 16); return *this; }   /* (MinGW's NULL) */

    uint32_t value() const { return (uint32_t)seg << 16 | off; }
    void set(const void *p) { uint32_t v = mem_far_of(p); off = (uint16_t)v; seg = (uint16_t)(v >> 16); }
    T *get() const { return (T *)mem_far(value()); }

    operator T *() const { return get(); }
    /* a member through it: 0:0 too is an address (the interrupt table), as the original read */
    T *operator->() const { return (T *)mem_at(seg, off); }
    template <class U> explicit operator U *() const { return (U *)get(); }
    explicit operator uint32_t() const { return value(); }
    explicit operator int32_t() const { return (int32_t)value(); }
    explicit operator uint16_t() const { return off; }
    explicit operator int16_t() const { return (int16_t)off; }

    far_ptr &operator+=(long n) { off = (uint16_t)(off + n * (long)sizeof(T)); return *this; }
    far_ptr &operator-=(long n) { off = (uint16_t)(off - n * (long)sizeof(T)); return *this; }
    far_ptr &operator++() { return *this += 1; }
    far_ptr &operator--() { return *this -= 1; }
    far_ptr operator++(int) { far_ptr r = *this; *this += 1; return r; }
    far_ptr operator--(int) { far_ptr r = *this; *this -= 1; return r; }
    /* arithmetic on a far pointer moves its 16-bit offset only, which wraps inside the segment,
     * as Microsoft C's did (a plane read off the map reads its own segment) */
    /* (the index a ptrdiff_t, as the built-in pointer arithmetic's: with the conversion to T * the
     * built-in one is a candidate too, and on a 32-bit target, where ptrdiff_t is int, a long here
     * would tie with it) */
    far_ptr operator+(ptrdiff_t n) const { far_ptr r = *this; r += n; return r; }
    far_ptr operator-(ptrdiff_t n) const { far_ptr r = *this; r -= n; return r; }
    T &operator[](ptrdiff_t i) const { return *(T *)mem_at(seg, (uint16_t)(off + i * (long)sizeof(T))); }
};

/* void far *: a void * (C's conversion to any other pointer is a cast in the port) */
template <> struct far_ptr<void> {
    uint16_t off, seg;

    far_ptr &operator=(const volatile void *p) { set((const void *)p); return *this; }
    far_ptr &operator=(decltype(nullptr)) { off = seg = 0; return *this; }
    far_ptr &operator=(short v) { off = (uint16_t)v; seg = 0; return *this; }       /* C stores an integer's bytes */
    far_ptr &operator=(int v) { off = (uint16_t)v; seg = (uint16_t)((unsigned)v >> 16); return *this; }   /* int32_t: seg:off */
    far_ptr &operator=(long v) { off = (uint16_t)v; seg = (uint16_t)((unsigned long)v >> 16); return *this; }
    far_ptr &operator=(long long v) { off = (uint16_t)v; seg = (uint16_t)((unsigned long long)v >> 16); return *this; }   /* (MinGW's NULL) */
    template <class U> far_ptr &operator=(const far_ptr<U> &p) { off = p.off; seg = p.seg; return *this; }

    uint32_t value() const { return (uint32_t)seg << 16 | off; }
    void set(const void *p) { uint32_t v = mem_far_of(p); off = (uint16_t)v; seg = (uint16_t)(v >> 16); }
    void *get() const { return mem_far(value()); }

    operator void *() const { return get(); }
    template <class U> explicit operator U *() const { return (U *)get(); }
    explicit operator uint32_t() const { return value(); }
    explicit operator int32_t() const { return (int32_t)value(); }
    explicit operator uint16_t() const { return off; }
    explicit operator int16_t() const { return (int16_t)off; }

    far_ptr &operator+=(long n) { off = (uint16_t)(off + n); return *this; }
    far_ptr &operator-=(long n) { off = (uint16_t)(off - n); return *this; }
};

template <class T> struct near_ptr {
    uint16_t off;

    near_ptr &operator=(T *p) { off = mem_near_of(p); return *this; }
    near_ptr &operator=(const volatile void *p) { off = mem_near_of((const void *)p); return *this; }
    near_ptr &operator=(decltype(nullptr)) { off = 0; return *this; }
    near_ptr &operator=(int v) { off = (uint16_t)v; return *this; }   /* C stores an integer's bytes */
    near_ptr &operator=(long v) { off = (uint16_t)v; return *this; }
    near_ptr &operator=(long long v) { off = (uint16_t)v; return *this; }   /* (MinGW's NULL) */

    T *get() const { return (T *)mem_near(off); }
    operator T *() const { return get(); }
    /* a member through it: DS:0000 too is an address, as the original read */
    T *operator->() const { return (T *)mem_mapped(g_dgroup + off); }
    template <class U> explicit operator U *() const { return (U *)get(); }
    explicit operator uint16_t() const { return off; }
    explicit operator int16_t() const { return (int16_t)off; }
    explicit operator uint32_t() const { return off; }
    explicit operator int32_t() const { return off; }

    near_ptr &operator+=(long n) { off = (uint16_t)(off + n * (long)sizeof(T)); return *this; }
    near_ptr &operator-=(long n) { off = (uint16_t)(off - n * (long)sizeof(T)); return *this; }
    near_ptr &operator++() { return *this += 1; }
    near_ptr &operator--() { return *this -= 1; }
    near_ptr operator++(int) { near_ptr r = *this; *this += 1; return r; }
    near_ptr operator--(int) { near_ptr r = *this; *this -= 1; return r; }
};

template <> struct near_ptr<void> {
    uint16_t off;

    near_ptr &operator=(const volatile void *p) { off = mem_near_of((const void *)p); return *this; }
    near_ptr &operator=(decltype(nullptr)) { off = 0; return *this; }
    near_ptr &operator=(int v) { off = (uint16_t)v; return *this; }   /* C stores an integer's bytes */
    near_ptr &operator=(long v) { off = (uint16_t)v; return *this; }
    near_ptr &operator=(long long v) { off = (uint16_t)v; return *this; }   /* (MinGW's NULL) */

    void *get() const { return mem_near(off); }
    operator void *() const { return get(); }
    template <class U> explicit operator U *() const { return (U *)get(); }
    explicit operator uint16_t() const { return off; }
    explicit operator int16_t() const { return (int16_t)off; }
};

/* A far code address: the original's segment:offset of a function (for an overlaid one, its
 * thunk's), called through the port's function it names. F is the function type. */
template <class F> struct code_ptr {
    uint16_t off, seg;

    code_ptr &operator=(decltype(nullptr)) { off = seg = 0; return *this; }
    code_ptr &operator=(short v) { off = (uint16_t)v; seg = 0; return *this; }
    code_ptr &operator=(int v) { off = (uint16_t)v; seg = (uint16_t)((unsigned)v >> 16); return *this; }
    code_ptr &operator=(long v) { off = (uint16_t)v; seg = (uint16_t)((unsigned long)v >> 16); return *this; }
    template <class G> code_ptr &operator=(G *fn) {
        uint32_t v = mem_code_of((const void *)fn); off = (uint16_t)v; seg = (uint16_t)(v >> 16); return *this;
    }

    uint32_t value() const { return (uint32_t)seg << 16 | off; }
    F *get() const { return (F *)mem_code(value()); }
    operator F *() const { return get(); }
    template <class G> explicit operator G *() const { return (G *)get(); }
    explicit operator uint32_t() const { return value(); }
};

// clang-format on
#pragma pack(pop)

static_assert(sizeof(far_ptr<int>) == 4, "a far pointer is 4 bytes");
static_assert(sizeof(near_ptr<int>) == 2, "a near pointer is 2 bytes");
static_assert(sizeof(code_ptr<void()>) == 4, "a far code address is 4 bytes");

/* <dos.h>'s pointer macros, on native pointers into g_mem */
#define LIT(s)         mem_literal(s)
#define LIT_AT(s, off) mem_literal_at(s, off)

/* A local the original kept on its stack, in DGROUP, whose address the code takes: the port
 * keeps it on a stack of its own in the same place (the original's stack area, from the top),
 * so a pointer to it can be stored as the original stored it. Zeroed, as the tests' original
 * zeroes its frames. DOS_LOCAL(char, buf, [80]); DOS_LOCAL(SheetHeader, hd, ); */
struct MemStackFrame {
    void *p;
    uint16_t size;
    explicit MemStackFrame(size_t n);
    ~MemStackFrame();
};
#define DOS_LOCAL(T, name, dims)                                                                             \
    MemStackFrame name##_frame_(sizeof(T dims));                                                             \
    using name##_type_ = T dims;                                                                             \
    name##_type_ &name = *(name##_type_ *)name##_frame_.p
#define FP_SEG(p)   ((uint16_t)(mem_far_peek((const void *)(p)) >> 16))
#define FP_OFF(p)   ((uint16_t)mem_far_peek((const void *)(p)))
#define MK_FP(s, o) ((void *)mem_far((uint32_t)(uint16_t)(s) << 16 | (uint16_t)(o)))
#endif
