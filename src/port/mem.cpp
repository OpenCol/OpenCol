/* mem.cpp -- the original's memory (mem.h): the address space, and native pointers converted
 * to the 16-bit values the original stored. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unordered_map>
#include <map>
#include <string>
#ifndef _WIN32
#include <dlfcn.h>
#include <execinfo.h>
#endif
#include "mem.h"
#include "debug_env.h"
#include "crash.h"
#include "dos.h"
#include "projection.h"
#include "politics/politics.h"

extern "C" {
#ifndef _WIN32
alignas(0x4000) /* page-aligned HMA: canvas.cpp's trap protects it */
#endif
    uint8_t g_mem[MEM_SIZE];
uint8_t *g_dgroup = g_mem;
uint16_t g_ds;
}

/* The original's stack: SS = DS, from DS:A8B0 to DS:E946 (the EXE header's SS 25E5, SP 4096,
 * DGROUP 1B5A). The port's own stack is native, so these bytes are free: native strings that
 * the game stores as pointers are copied here, from the bottom. */
enum { STACK_LO = 0xa8b0, STACK_HI = 0xd540 }; /* above it, msc.cpp's file buffers */
static uint16_t s_pool = STACK_LO;
static std::map<uint32_t, uint16_t>
    s_normal;                    /* form points: linear address -> the segment a pointer there has */
static uint16_t s_sp = STACK_HI; /* the shadow stack (MemStackFrame): down towards the pool */

/* the names of the functions that called the caller (skip of them first), for the logs; none
 * on Windows */
void mem_callers(FILE *f, int skip, int n)
{
#ifndef _WIN32
    void *frames[64];
    int got = backtrace(frames, skip + n + 1 < 64 ? skip + n + 1 : 64);
    for (int i = skip + 1; i < got; i++) {
        Dl_info info;
        fprintf(f, " %s", dladdr(frames[i], &info) && info.dli_sname ? info.dli_sname : "?");
    }
#else
    (void)f;
    (void)skip;
    (void)n;
#endif
}
static std::unordered_map<std::string, uint16_t> s_interned; /* the pool's copies, by their text */

extern "C" void mem_set_ds(uint16_t seg)
{
    g_ds = seg;
    g_dgroup = g_mem + ((uint32_t)seg << 4);
    s_pool = STACK_LO;
    s_sp = STACK_HI;
    s_interned.clear();
    s_normal.clear();
    projection_rebase(); /* the address map, for this data segment */
}

static bool in_mem(const void *p)
{
    return (const uint8_t *)p >= g_mem && (const uint8_t *)p < g_mem + MEM_SIZE;
}

/* A native pointer outside the original's memory is one of the port's own: a string literal
 * of the game's code, which the original kept in DGROUP. It is copied into DGROUP once. A
 * pointer into the native stack (a local) cannot be: the original's locals were on its stack
 * inside DGROUP, and a stored pointer to one needs the function ported with its local there. */

MemStackFrame::MemStackFrame(size_t n)
{
    size = (uint16_t)((n + 1) & ~(size_t)1);
    if ((uint32_t)s_sp - size < s_pool) {
        port_fatal("mem: the original's stack area is full");
    }
    s_sp = (uint16_t)(s_sp - size);
    p = g_dgroup + s_sp;
    memset(p, 0, size);
}

MemStackFrame::~MemStackFrame()
{
    s_sp = (uint16_t)(s_sp + size);
}

static uint8_t s_initial[0x10000];
static std::unordered_map<const void *, char *> s_literals;

extern "C" void mem_snapshot_initial(void)
{
    memcpy(s_initial, g_dgroup, sizeof s_initial);
    s_literals.clear();
}

extern "C" char *mem_literal(const char *lit)
{
    auto it = s_literals.find(lit);
    if (it != s_literals.end())
        return it->second;
    size_t n = strlen(lit) + 1;
    long found = -1;
    for (int pass = 0; pass < 2 && found < 0; pass++) /* a whole string first, then a tail */
        for (size_t o = 1; o + n <= sizeof s_initial; o++)
            if (s_initial[o] == (uint8_t)lit[0] && (pass || s_initial[o - 1] == 0)
                && !memcmp(s_initial + o, lit, n)) {
                found = (long)o;
                break;
            }
    char *r = (char *)g_dgroup + (found >= 0 ? (uint16_t)found : mem_copy_string(lit));
    s_literals[lit] = r;
    return r;
}

extern "C" char *mem_literal_at(const char *lit, uint16_t off)
{
    size_t n = strlen(lit) + 1;
    if (off + n > sizeof s_initial || memcmp(s_initial + off, lit, n) != 0) {
        port_fatal("mem: the literal \"%s\" is not at DS:%04x", lit, off);
    }
    return (char *)g_dgroup + off;
}

extern "C" uint16_t mem_copy_string(const char *p)
{
    size_t n = strlen(p) + 1;
    if (s_pool + n > s_sp) {
        port_fatal("mem: no room left in DGROUP's stack area for \"%s\"", p);
    }
    uint16_t off = s_pool;
    memcpy(g_dgroup + off, p, n);
    s_pool = (uint16_t)(s_pool + n);
    return off;
}

/* A native string whose address the game stores is copied into the pool by its text: a copy the
 * pool holds of the same text, unaltered, serves again. Keyed by the native address, the copy
 * would go stale when the string there changes (a colony past the original's 48 renamed: its name
 * is in the port's memory, and a second rename offered the first name); by text, the pool grows
 * by each text once, however often it is stored. No recorded game, the Classic ones or the raised,
 * stores such a string (measured on the gate's every replay), so their pools are unchanged. */
static uint16_t intern(const void *p)
{
    const char *s = (const char *)p;
    char here;
    long d = (long)(s - &here);
    if (d > -(64L << 20) && d < (64L << 20)) {
        port_fatal("mem: a pointer to a native local (%p) stored in the original's memory", p);
    }
    auto it = s_interned.find(s);
    if (it != s_interned.end() && strcmp((const char *)g_dgroup + it->second, s) == 0)
        return it->second;
    size_t n = strlen(s) + 1;
    if (s_pool + n > s_sp) {
        port_fatal("mem: no room left in DGROUP's stack area for \"%s\"", (const char *)p);
    }
    uint16_t off = s_pool;
    memcpy(g_dgroup + off, p, n);
    s_pool = (uint16_t)(s_pool + n);
    s_interned[s] = off;
    return off;
}

static bool is_code(const void *p);

/* the linear address a pointer the game forms stands for: its own in the 1 MB, a projected plane's
 * native byte its 1994 address (projection.h); false for any other */
static bool formed_lin(const void *p, uint32_t *lin)
{
    if (!p)
        return false;
    if (in_mem(p)) {
        *lin = (uint32_t)((const uint8_t *)p - g_mem);
        return true;
    }
    return projection_plane_address_of(p, lin);
}

extern "C" void *mem_formed(void *p, uint16_t seg)
{
    uint32_t lin;
    if (formed_lin(p, &lin) && lin >= ((uint32_t)seg << 4) && lin - ((uint32_t)seg << 4) < 0x10000)
        s_normal[lin] = seg;
    return p;
}

extern "C" void *mem_normalized(void *p)
{
    uint32_t lin;
    if (formed_lin(p, &lin))
        return mem_formed(p, (uint16_t)(lin >> 4));
    return p;
}

extern "C" void mem_forget(uint32_t lo, uint32_t hi)
{
    s_normal.erase(s_normal.lower_bound(lo), s_normal.lower_bound(hi));
}

uint8_t *g_regions[REGION_COUNT];
static uint32_t s_region_size[REGION_COUNT];
static bool s_region_owned[REGION_COUNT];     /* allocated by mem_native_alloc, freed by mem_native_free */
static bool s_region_projected[REGION_COUNT]; /* a projection's rows (mem_region_projected) */

extern "C" int mem_region(void *base, uint32_t size)
{
    for (int n = 0; n < REGION_COUNT; n++)
        if (!g_regions[n] || g_regions[n] == base) {
            if (size > 0x10000) {
                port_fatal("mem: a native region of %u bytes: 64 KB at most", (unsigned)size);
            }
            g_regions[n] = (uint8_t *)base;
            s_region_size[n] = size;
            s_region_projected[n] = false;
            planes_views_reset(); /* a far pointer may name other memory now */
            return n;
        }
    port_fatal("mem: no native region left");
    return -1;
}

extern "C" int mem_region_projected(void *base, uint32_t size)
{
    int n = mem_region(base, size);
    s_region_projected[n] = true;
    return n;
}

extern "C" uint32_t mem_region_size(int n)
{
    return n >= 0 && n < REGION_COUNT && g_regions[n] ? s_region_size[n] : 0;
}

bool g_classic_check = debug_env_on(ENV_OPENCOL_CLASSIC_CHECK);

extern "C" void classic_check_failed(const char *what)
{
    port_fatal("classic check: %s, which only a raised limit needs", what);
}

extern "C" void mem_region_drop(void *base)
{
    for (int n = 0; n < REGION_COUNT; n++)
        if (g_regions[n] == base && !s_region_owned[n]) {
            g_regions[n] = nullptr;
            s_region_size[n] = 0;
            s_region_projected[n] = false;
            planes_views_reset();
        }
}

extern "C" uint32_t mem_native_alloc(void)
{
    classic_check("a native region (a bigger map's planes)");
    for (int n = 0; n < REGION_COUNT; n++)
        if (!g_regions[n]) {
            uint8_t *b = (uint8_t *)calloc(1, 0x10000);
            if (!b)
                return 0;
            g_regions[n] = b;
            s_region_size[n] = 0x10000;
            s_region_owned[n] = true;
            planes_views_reset();
            return (uint32_t)(REGION_SEG + n) << 16;
        }
    return 0;
}

extern "C" uint64_t mem_native_hash(uint64_t h)
{
    for (int n = 0; n < REGION_COUNT; n++)
        if (s_region_owned[n])
            for (uint32_t i = 0; i < s_region_size[n]; i++)
                h = (h ^ g_regions[n][i]) * 1099511628211ULL;
    return h;
}

extern "C" size_t mem_native_size(void)
{
    size_t n = 0;
    for (int r = 0; r < REGION_COUNT; r++)
        if (s_region_owned[r])
            n += s_region_size[r];
    return n;
}

extern "C" void mem_native_keep(uint8_t *kept)
{
    for (int r = 0; r < REGION_COUNT; r++)
        if (s_region_owned[r]) {
            memcpy(kept, g_regions[r], s_region_size[r]);
            kept += s_region_size[r];
        }
}

extern "C" void mem_native_give_back(const uint8_t *kept)
{
    for (int r = 0; r < REGION_COUNT; r++)
        if (s_region_owned[r]) {
            memcpy(g_regions[r], kept, s_region_size[r]);
            kept += s_region_size[r];
        }
}

extern "C" void mem_native_free(uint32_t far)
{
    unsigned n = (uint16_t)(far >> 16) - REGION_SEG;
    if (n < REGION_COUNT && s_region_owned[n]) {
        free(g_regions[n]);
        g_regions[n] = nullptr;
        s_region_size[n] = 0;
        s_region_owned[n] = false;
        planes_views_reset();
    }
}

extern "C" uint32_t mem_far_of(const void *p)
{
    if (!p)
        return 0;
    /* a native region's: its tag segment (a projected plane's rows are stored by their 1994
     * address, below) */
    for (int n = 0; n < REGION_COUNT; n++)
        if (g_regions[n] && !s_region_projected[n] && (const uint8_t *)p >= g_regions[n]
            && (const uint8_t *)p < g_regions[n] + s_region_size[n]) {
            classic_check("a far pointer into a native region");
            return (uint32_t)(REGION_SEG + n) << 16 | (uint32_t)((const uint8_t *)p - g_regions[n]);
        }
    uint32_t lin;
    if (in_mem(p))
        lin = (uint32_t)((const uint8_t *)p - g_mem);
    else if (!projection_address_of(p, &lin)) { /* a moved table's row: its 1994 address */
        if (is_code(p))                         /* a function stored as a far pointer: its code address */
            return mem_code_of(p);
        return (uint32_t)g_ds << 16 | intern(p);
    }
    /* a block DOS gave the game: its own segment (DGROUP's 64 KB reach past the program's
     * block into them, but the original's pointers there were seg:0 and up) */
    uint16_t seg = dos_block_of(lin);
    if (seg && seg != dos_psp()) {
        auto it = s_normal.upper_bound(lin); /* the last normalization at or below it */
        if (it != s_normal.begin()) {
            --it;
            uint32_t base = (uint32_t)it->second << 4;
            if (it->first >= ((uint32_t)seg << 4) && lin >= base && lin - base < 0x10000)
                return (uint32_t)it->second << 16 | (lin - base);
        }
        if (lin - ((uint32_t)seg << 4) < 0x10000)
            return (uint32_t)seg << 16 | (lin - ((uint32_t)seg << 4));
    }
    /* the program's far data segment (the route table, the coarse grids: the 380h bytes below
     * DGROUP): the original's pointers there were formed from its segment */
    uint16_t fseg = (uint16_t)(g_ds - DGROUP_SEG + 0x1b22);
    if (lin >= ((uint32_t)fseg << 4) && lin < ((uint32_t)g_ds << 4))
        return (uint32_t)fseg << 16 | (lin - ((uint32_t)fseg << 4));
    uint32_t ds = (uint32_t)g_ds << 4;
    if (lin >= ds && lin < ds + 0x10000)
        return (uint32_t)g_ds << 16 | (lin - ds);
    if (lin >= 0xa0000 && lin < 0xb0000)
        return 0xa000u << 16 | (lin - 0xa0000);
    return (lin >> 4) << 16 | (lin & 15);
}

extern "C" uint32_t mem_far_peek(const void *p)
{
    uint32_t lin;
    if (p && !in_mem(p) && !is_code(p) && !projection_address_of(p, &lin))
        return (uint32_t)g_ds << 16 | (uint16_t)(uintptr_t)p;
    return mem_far_of(p);
}

extern "C" uint16_t mem_near_of(const void *p)
{
    if (!p)
        return 0;
    uint32_t lin;
    if (!in_mem(p) && !projection_address_of(p, &lin))
        return intern(p);
    long off = in_mem(p) ? (long)((const uint8_t *)p - g_dgroup) : (long)lin - ((long)g_ds << 4);
    if (off < 0 || off > 0xffff) {
        port_fatal("mem: a near pointer outside the data segment (linear %05lx)",
                   (long)((const uint8_t *)p - g_mem));
    }
    return (uint16_t)off;
}

extern "C" void mem_bad_int(long v)
{
    port_fatal("mem: the integer %ld stored as a pointer", v);
}

/* ---------------------------------------------------------------- code addresses
 *
 * g_code_table (code.cpp, generated) lists every function with its far address in the
 * original, relative to the load segment. The load segment is DS less DGROUP's 1B5A. */
struct CodeEntry {
    uint32_t addr;
    const void *fn;
    const char *name;
};
extern "C" const CodeEntry g_code_table[];

static std::unordered_map<uint32_t, const void *> s_by_addr;
static std::unordered_map<const void *, uint32_t> s_by_fn;

static void code_index()
{
    if (!s_by_addr.empty())
        return;
    for (const CodeEntry *e = g_code_table; e->fn; e++) {
        s_by_addr[(e->addr >> 16) * 16 + (e->addr & 0xffff)] = e->fn; /* by linear address */
        s_by_fn.emplace(e->fn, e->addr); /* a function's first address is the one stored */
    }
}

static bool is_code(const void *p)
{
    code_index();
    return s_by_fn.count(p) != 0;
}

extern "C" void *mem_code(uint32_t v)
{
    if (!v)
        return nullptr;
    code_index();
    uint16_t load = (uint16_t)(g_ds - DGROUP_SEG);
    uint32_t rel = (uint32_t)(uint16_t)((v >> 16) - load) * 16 + (v & 0xffff);
    auto it = s_by_addr.find(rel);
    if (it == s_by_addr.end()) {
        port_fatal("mem: a call through %04x:%04x, which names no function the port has", (unsigned)(v >> 16),
                   (unsigned)(v & 0xffff));
    }
    return (void *)it->second;
}

extern "C" uint32_t mem_code_of(const void *fn)
{
    if (!fn)
        return 0;
    code_index();
    auto it = s_by_fn.find(fn);
    if (it == s_by_fn.end()) {
        port_fatal("mem: a function (%p) the code table does not list", fn);
    }
    uint16_t load = (uint16_t)(g_ds - DGROUP_SEG);
    return (uint32_t)(uint16_t)((it->second >> 16) + load) << 16 | (it->second & 0xffff);
}
