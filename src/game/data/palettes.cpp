/* data/palettes.cpp -- palette and colour-cycle files.
 *
 * From decomp/src/ovl30_781de, decomp/src/ovl30_783e4, decomp/src/ovl30_78548. */
#include "port.h"
#include "data/data.h"
#include "lib/lib.h"

int16_t load_palette_file(char *name, void *pal)
{
    int16_t err;
    FILE *fp;
    DOS_LOCAL(char, buf, [0x300]);

    err = 1;
    fp = file_open(name, LIT("rb"));
    if (fp != NULL && fread(buf, 0x300, 1, fp) != 0) {
        _fmemcpy(pal, buf, 0x300);
        err = 0;
    }
    if (fp != NULL)
        fclose(fp);
    return err;
}

void load_color_cycle(void)
{
    FILE *fp;

    g_color_cycle__i16[0] = 0;
    fp = file_open(LIT("CYCLE.DAT"), LIT_AT("rb", 0x25f6));
    if (fp != NULL)
        fread(g_color_cycle__i16, 0x22, 1, fp);
    if (fp != NULL)
        fclose(fp);
}

void read_palette(char *pal)
{
    g_palette_busy = 1;
    {
        /* 768 bytes from the DAC, 40h per vertical retrace */
        uint16_t bx = 0x40;
        uint16_t si = 0x300;
        uint8_t *di = (uint8_t *)pal;

        platform_outb(0x3c7, 0);
        do {
            while (platform_inb(0x3da) & 8)
                ;
            while (!(platform_inb(0x3da) & 8))
                ;
            /* cli ... sti */
            uint16_t cx = si;
            if ((uint16_t)(cx) > (uint16_t)(bx))
                cx = bx;
            uint16_t n = cx;
            do /* insb, two short jumps of delay; loop */
                *di++ = platform_inb(0x3c9);
            while (--cx);
            si -= n;
        } while (si);
    }
    g_palette_busy = 0;
}
