/* lib/errors.cpp -- fatal errors and the exit screen.
 *
 * From decomp/src/ovl29_77990. */
#include "port.h"
#include "lib/lib.h"
#include "units/units.h"

int16_t read_nth_line(char *dest, char *name, int16_t n)
{
    DOS_LOCAL(char, line, [36]);
    int16_t err;
    int16_t k;
    FILE *handle;

    err = 1;
    handle = file_open(name, LIT("rt"));
    if (handle != NULL) {
        for (k = 1; k <= n; k++) {
            if (feof(handle) || fgets(line, 36, handle) == NULL) {
                fclose(handle);
                return err;
            }
        }
        for (k = 0; k < (int16_t)strlen(line); k++)
            if (line[k] < ' ')
                line[k] = 0;
        strcpy(dest, line);
        err = 0;
    }
    if (handle != NULL)
        fclose(handle);
    return err;
}

void type_file(char *name)
{
    DOS_LOCAL(char, line, [80]);
    int16_t loop;
    int16_t k;
    FILE *handle;

    handle = file_open(name, LIT_AT("rt", 0x24c8));
    if (handle != NULL) {
        loop = 1;
        do {
            if (feof(handle))
                break;
            if (fgets(line, 0x4f, handle) == NULL)
                break;
            for (k = 0; k < (int16_t)strlen(line); k++)
                if (line[k] < ' ')
                    line[k] = 0;
            if (strncmp(line, LIT("***"), 3) == 0)
                loop = 0;
            else
                show_line(1, line);
        } while (loop != 0);
    }
    if (handle != NULL)
        fclose(handle);
}

/* BIOS int 10h with AX as given (no other register is set): here AH=0 set video mode,
 * AL=3, the 80x25 text mode. */

void shutdown_screen(void)
{
    if (sound_driver_loaded()) {
        sound_control(0);
        sound_driver_stop();
    }
    timer_remove();
    mouse_init(0, 3);
    platform_int10(3); /* mov ax, 3; int 10h */
}

void error_report(char *errtext, char *modtext, char *numtext, char *extra, int32_t memfree, int16_t code)
{
    DOS_LOCAL(char, line, [80]);

    shutdown_screen();
    if (code != -20) {
        strcpy(line, LIT("Error \""));
        strcat(line, errtext);
        strcat(line, LIT("\" in module \""));
        strcat(line, modtext);
        strcat(line, LIT("\" data: "));
        strcat(line, numtext);
        strcat(line, LIT_AT(" ", 0x24ee));
        strcat(line, extra);
        show_line(1, line);
        if (strlen(g_dialog_key))
            show_line(1, g_dialog_key);
        if (g_mem_trace) {
            ltoa(g_mem_request, numtext, 10);
            ltoa(g_mem_avail, extra, 10);
            strcpy(line, LIT("Tried to allocate "));
            strcat(line, numtext);
            strcat(line, LIT(" bytes when only "));
            strcat(line, extra);
            strcat(line, LIT(" bytes were free."));
            show_line(1, line);
        }
        show_line(1, LIT_AT(" ", 0x24ee));
        strcpy(line, LIT("Most recent memory check: "));
        ltoa(memfree, numtext, 10);
        strcat(line, numtext);
        show_line(1, line);
        strcpy(line, LIT("Most recent DOS error:    "));
        itoa(errno, numtext, 10);
        strcat(line, numtext);
        show_line(1, line);
        strcpy(line, LIT("Stack use indicator:      "));
        /* called without arguments (181f:08bc, a thunk to the units' stack_check): the original read
         * whatever the stack held. Not 0: with no game loaded unit 0 links to itself, and the walk
         * never ends; -1 is no unit, so the error's report goes on to its exit */
        itoa(stack_check(-1, 0), numtext, 10);
        strcat(line, numtext);
        show_line(1, line);
        show_line(1, LIT_AT(" ", 0x24ee));
        type_file(LIT("*warn0.dat"));
    } else
        type_file(LIT("*warn6.dat"));
    if (g_exit_hook_b)
        (*g_exit_hook_b)();
    if (g_exit_hook_a)
        (*g_exit_hook_a)();
    exit(3);
}

void fatal_error(int16_t code, int16_t level, int16_t module, int32_t data1, int32_t data2)
{
    DOS_LOCAL(char, d1, [12]);
    DOS_LOCAL(char, d2, [12]);
    DOS_LOCAL(char, emsg, [40]);
    DOS_LOCAL(char, mname, [40]);

    if (g_err_level <= level) {
        itoa(code, emsg, 10);
        itoa(module, mname, 10);
        ltoa(data1, d1, 10);
        ltoa(data2, d2, 10);
        read_nth_line(emsg, LIT("*ERRORS.DB"), ~code + 1);
        read_nth_line(mname, LIT("*MODULES.DB"), module);
        error_report(emsg, mname, d1, d2, far_mem_free(), code);
    }
}
