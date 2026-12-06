/* start/startup.cpp -- main: the command line, CONFIG.COL.
 *
 * From decomp/src/ovl25_70c6a. */
#include "port.h"
#include "start/start.h"
#include "data/data.h"
#include "lib/lib.h"
#include "sound/sound.h"

void startup_nop(void) {}

int16_t skip_to_char(char **pp, char c)
{
    int16_t r = 0;

    while (**pp != 0 && **pp != c)
        (*pp)++;
    if (c != 0 && **pp == c) {
        (*pp)++;
        r = 1;
    }
    if (**pp == 0)
        (*pp)--;
    return r;
}

void parse_switch(char **pp, char *prog)
{
    switch (toupper(**pp)) {
    case 'C':
        if (skip_to_char(pp, ':')) {
            g_sound_letter = 'N';
            skip_to_char(pp, 0);
        }
        break;
    case 'D':
        g_debug_mode = 1;
        g_autoplay = 1;
        break;
    case 'K':
        g_multi = 1;
        break;
    case 'L':
        g_switch_l = 1;
        break;
    case 'M':
        if (skip_to_char(pp, ':')) {
            strcpy(g_map_file_name, *pp);
            skip_to_char(pp, 0);
        }
        g_cmdline_map = 1;
        return;
    case 'O':
        g_from_opening = 1;
        return;
    case 'P':
        if (skip_to_char(pp, ':')) {
            strcpy(g_data_path, *pp);
            skip_to_char(pp, 0);
        } else
            GET_PATH(g_data_path, prog);
        g_data_path_given = 1;
        return;
    case 'W':
        g_independence_won = 1;
        return;
    case 'Z':
        g_debug_jump = 1;
        return;
    }
}

void load_config(void)
{
    FILE *fp;

    fp = fopen(LIT("CONFIG.COL"), LIT_AT("rb", 0x2056));
    if (fp != 0 && fread(&g_snd_260a, 2, 1, fp) && fread(&g_sound_device, 2, 1, fp)
        && fread(&g_snd_260e, 2, 1, fp) && fread(&g_snd_2610, 2, 1, fp) && fread(&g_snd_2612, 2, 1, fp)
        && fread(&g_snd_2614, 2, 1, fp))
        fread(&g_snd_2616, 2, 1, fp);
    if (fp != 0)
        fclose(fp);
    g_sound_letter = snd_rec_letter(g_sound_device);
}

void viceroy_main(int16_t argc, char **argv)
{
    int16_t z;
    int16_t i;
    char *p;

    g_xms_off = 1;
    stack_paint();
    ff_setup();
    g_flag_081c = z = 0;
    p = getenv(LIT("COLONIZE"));
    if (stricmp(p, LIT("MULTI")) == 0)
        g_multi = 1;
    startup_nop();
    load_config();
    for (i = 1; i < argc; i++) {
        if (strchr(LIT("-/"), argv[i][0])) {
            for (p = argv[i]; *p != 0; p++)
                parse_switch(&p, argv[0]);
        }
    }
    strcpy(g_map_file_name, LIT("viceroy"));
    game_main();
    if (g_exit_value)
        printf(LIT("Exit value: %d\n"), g_exit_value);
}
