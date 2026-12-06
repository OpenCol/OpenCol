/* data/strings.cpp -- the string pool; strings in saved games.
 *
 * From decomp/src/root_0000, decomp/src/root_0b2c. */
#include "port.h"
#include "data/data.h"
#include "lib/lib.h"

void strings_init(int32_t size)
{
    arena_create(9, &g_text_pool, size, LIT("$STRING"));
    g_text_count = 0;
}

void strings_compact(void)
{
    arena_shrink(&g_text_pool);
}

int16_t strings_store(char *s)
{
    _fstrcpy(heap_get((int16_t)_fstrlen(s) + 1, &g_text_pool), s);
    return g_text_count++;
}

char *strings(int16_t n)
{
    char *p;

    p = g_text_pool.base;
    /* ES:DI = the pool as stored; skip n NUL-terminated strings with repne scasb (CX = FFFF
     * each, DI wrapping inside the segment). A string not ended within FFFF bytes stops the
     * scan where it is. The result is ES:DI. */
    {
        uint16_t es = g_text_pool.base.seg;
        uint16_t di = g_text_pool.base.off;
        uint16_t dx = (uint16_t)n;
        if ((uint16_t)(dx) != 0) {
            for (;;) {
                uint16_t cx = 0xffff;
                bool zf = false;
                while ((uint16_t)(cx) != 0) {
                    cx--;
                    uint8_t b = g_mem[((uint32_t)es << 4) + di];
                    di++;
                    if (b == 0) {
                        zf = true;
                        break;
                    }
                }
                if (!zf)
                    break;
                if ((uint16_t)(--dx) == 0)
                    break;
            }
        }
        (void)p;
        return (char *)mem_far((uint32_t)es << 16 | di);
    }
}

char *load_string(char *s, FILE *fp)
{
    char *p;
    int16_t i;
    int16_t c;

    p = s;
    i = 0;
    while (i < 0x4f) {
        c = fgetc(fp);
        *p++ = (char)c;
        i++;
        if (!c)
            break;
    }
    fgetc(fp);
    return s;
}

void save_string(char *s, FILE *fp)
{
    int16_t c;

    do
        fputc(c = *s++, fp);
    while (c);
    fputc(0x1a, fp);
}
