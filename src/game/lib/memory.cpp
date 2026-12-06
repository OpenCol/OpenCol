/* lib/memory.cpp -- memory: far blocks, arenas, the low-memory check.
 *
 * From decomp/src/root_0c05, decomp/src/root_108c, decomp/src/ovl31_78856,
 * decomp/src/ovl31_78af2, decomp/src/ovl31_78b3e. */
#include "port.h"
#include "lib/lib.h"

char *PTR_NORMALIZE(char *p)
{
    /* segment += offset >> 4, offset &= 15: the same byte; the port's pointers are linear. Where
     * the game stores a normalized pointer, its form is recorded there (mem_normalized). */
    return p;
}

int16_t xms_probe(void)
{
    void *p;

    g_xms_ok = 0;
    /* The original asks int 2Fh 4300h whether an XMS driver is installed (unless g_xms_off
     * is set) and, when AL = 80h, takes the driver's entry (4310h: g_xms_entry = ES:BX), calls
     * function 0 for the version (g_xms_version) and sets g_xms_ok = -1 for 2.00 or later. The
     * port has no XMS: it is the machine without a driver, where AL comes back other than 80h
     * and nothing of that is written. */
    /* no_xms: */
    g_heap_first = -1L; /* both words FFFF */
    g_heap_low_set = 0; /* a byte write */
    if (g_xms_ok) {
        p = umb_alloc(1L);
        if (p != 0) {
            g_umb_arena_seg = FP_SEG(p) - 1; /* the block's arena header */
            umb_free(p);
        }
    }
    return g_xms_ok;
}

void call_guarded(uint16_t off, uint16_t seg)
{
    if ((off | seg)) {
        g_in_callback = 1;
        /* the far code address seg:off, called through the port's function it names */
        ((void (*)(void))mem_code((uint32_t)seg << 16 | off))();
        g_in_callback = 0;
    }
}

void *far_alloc_tagged(int32_t size, char *tag)
{
    int32_t heapfree;
    void *mblk;
    int16_t paras;
    int32_t dosfree;

    mblk = 0;
    if (size <= 0) {
        g_mem_trace = 1; /* no block */
        return mblk;
    }
    dosfree = dos_mem_avail();
    heapfree = umb_free_size();
    g_mem_request = size;
    g_mem_avail = dosfree;
    g_mem_heap = heapfree;
    if (!g_dos_low_set) {
        g_dos_first = dosfree;
        g_dos_low = dosfree;
        g_dos_low_set = 1;
    }
    if (!g_heap_low_set) {
        g_heap_first = heapfree;
        g_heap_low = heapfree;
        g_heap_low_set = 1;
    }
    paras = (int16_t)(size >> 4) + 1;
    if (heapfree >= size) {
        mblk = umb_alloc(size);
        if (mblk != 0) {
            heapfree = umb_free_size();
            if (heapfree < g_heap_low)
                g_heap_low = heapfree;
        }
    }
    if (mblk == 0) {
        /* not from the upper memory: int 21h 48h, BX = paras; on success (CF clear) the block is
         * AX:0000, and either way the lowest DOS memory free is noted */
        uint16_t largest;
        uint16_t seg = dos_alloc((uint16_t)paras, &largest);
        if ((uint16_t)(seg) != 0)
            mblk = MK_FP(seg, 0);
        heapfree = dos_mem_avail();
        if (heapfree < g_dos_low)
            g_dos_low = heapfree;
    }
    g_mem_trace = mblk == 0 ? 1 : 0;
    return mblk;
}

void *far_alloc(int32_t size)
{
    return far_alloc_tagged(size, LIT("$sys$"));
}

int16_t POPUP_DTOR(void *p)
{
    uint16_t sg;
    int16_t inheap;
    int16_t result;

    sg = FP_SEG(p);
    inheap = (uint16_t)(sg) >= 0xa000 ? 1 : 0;
    if (sg >= REGION_SEG && sg < REGION_SEG + REGION_COUNT) { /* a native block (mem_native_alloc) */
        mem_native_free((uint32_t)sg << 16);
        result = 0;
    } else if (inheap == 1)
        result = umb_free(p);
    else {
        /* int 21h 49h, ES = p's segment; rcr al,1 / cbw / mov al,ah: -1 when the carry was
         * set, 0 when not */
        result = dos_free(sg) != 0 ? -1 : 0;
    }
    call_guarded(((uint16_t *)&g_free_hook)[0], ((uint16_t *)&g_free_hook)[1]);
    return result;
}

int16_t far_resize(int32_t size, void *p)
{
    int16_t paras;

    paras = (int16_t)(size >> 4) + 1;
    /* int 21h 4Ah, ES = p's segment, BX = paras; then rcr al,1 / cbw / mov al,ah turns the
     * carry into AX: -1 on failure, 0 on success */
    {
        uint16_t largest;
        return dos_resize(FP_SEG(p), (uint16_t)paras, &largest) != 0 ? -1 : 0;
    }
}

void mem_low_save(void)
{
    g_dos_low_saved = g_dos_low;
    g_heap_low_saved = g_heap_low;
}

void mem_low_refresh(void)
{
    g_dos_low = min(g_dos_low_saved, dos_mem_avail());
    g_heap_low = min(g_heap_low_saved, umb_free_size());
}

int32_t dos_mem_avail(void)
{
    /* int 21h 48h with BX = FFFF fails and leaves the largest free block's paragraphs in BX
     * (a success would leave BX as it was). DX:AX = BX * 16: DX = BH << 4 >> 8, AX = BX << 4. */
    uint16_t largest = 0xffff;
    uint16_t bx;
    if (dos_alloc(0xffff, &largest) != 0)
        bx = 0xffff;
    else
        bx = largest;
    uint16_t dx = ((bx >> 8) << 4) >> 8;
    uint16_t ax = bx << 4;
    return (int32_t)((uint32_t)dx << 16 | ax);
}

int32_t far_mem_free(void)
{
    int32_t dos;
    int32_t heap;

    dos = dos_mem_avail();
    heap = umb_free_size();
    return heap >= dos ? heap : dos;
}

void mem_nop(void) {}

int16_t arena_create(int16_t kind, Arena *a, int32_t size, char *tag)
{
    int16_t err;

    err = 1;
    a->kind = kind;
    a->base = far_alloc_tagged(size, tag);
    if (a->base == 0)
        fatal_error(-60, 2, kind, size, far_mem_free());
    else {
        a->owned = 1;
        a->next = a->base;
        a->size = a->left = size;
        err = 0;
    }
    return err;
}

void arena_wrap(int16_t kind, Arena *a, char *base, int32_t size)
{
    a->owned = 0;
    a->kind = kind;
    a->base = a->next = base;
    a->size = a->left = size;
}

void arena_free(Arena *a)
{
    if (a->owned)
        POPUP_DTOR(a->base);
    a->base = 0;
    a->size = a->left = 0;
}

char *heap_get(int32_t n, Arena *a)
{
    char *r;

    r = 0;
    if (a->left < n)
        fatal_error(-61, 2, (uint8_t)a->kind, n, a->left);
    else {
        r = (char *)mem_formed(a->next, a->next.seg); /* the block it hands out keeps the arena's segment */
        a->next += (uint16_t)n;
        a->left -= n;
    }
    return r;
}

int32_t arena_shrink(Arena *a)
{
    int32_t used;
    int16_t blocks;

    if (a->left < 0x10)
        ;
    else {
        used = a->size - a->left;
        used = a->size - a->left;
        blocks = (int16_t)((used + 15) >> 4);
        /* int 21h 4Ah, ES = the base's segment, BX = blocks; the result is not looked at */
        {
            uint16_t largest;
            dos_resize(a->base.seg, (uint16_t)blocks, &largest);
        }
        a->size = used;
        a->left = 0;
    }
    return a->size;
}
