/* data/text_resources.cpp -- the text resources (*.TXT).
 *
 * From decomp/src/ovl24_6f8e0. */
#include "port.h"
#include "data/data.h"
#include "lib/lib.h"

void text_close(void)
{
    if (g_text_file != NULL) {
        fclose(g_text_file);
        g_text_file = nullptr;
    }
}

int16_t text_open(char *name, char *key)
{
    int16_t wrap;
    int16_t found;
    DOS_LOCAL(char, tag, [0x50]);
    DOS_LOCAL(char, path, [0x50]);

    wrap = 0;
    tag[0] = '@';
    tag[1] = 0;
    strcat(tag, key);
    strupr(tag);
    if (name != NULL) {
        text_close();
        strcpy(path, name);
        add_extension(path, LIT("TXT"));
        g_text_file = file_open(path, LIT("rt"));
        if (g_text_file == NULL) {
            text_close();
            return 1;
        }
    } else
        wrap = 1;
    if (key != NULL) {
        found = 0;
        do {
            if (fgets(g_text_buf, 0x50, g_text_file) == NULL) {
                if (wrap == 0) { /* the key is not in the file: it is closed */
                    text_close();
                    return 1;
                }
                wrap = 0;
                g_text_buf[0] = 0;
            }
            cut_at_newline(g_text_buf);
            fileio_purge_all_spaces(g_text_buf);
            if (strcmp(g_text_buf, tag) == 0)
                found = 1;
        } while (found == 0);
        g_text_cursor = g_text_buf + strlen(g_text_buf);
    }
    return 0;
}

char *text_get(void)
{
    char *p;

    p = NULL;
    if (fgets(g_text_buf, 0x50, g_text_file) != NULL) {
        cut_at_newline(g_text_buf);
        fileio_purge_all_spaces(g_text_buf);
        do {
            p = strchr(g_text_buf, '_');
            if (p != NULL)
                *p = ' ';
        } while (p != NULL);
        p = g_text_cursor = g_text_buf;
    }
    if (p == NULL)
        text_close();
    return p;
}

char *text_item_get(void)
{
    char *d = g_field;

    while (*g_text_cursor != 0 && *g_text_cursor != ',') {
        *d = *g_text_cursor;
        g_text_cursor++;
        d++;
    }
    if (*g_text_cursor != 0)
        g_text_cursor++;
    *d = 0;
    fileio_purge_all_spaces(g_field);
    return g_field;
}

int16_t text_item_number(void)
{
    return stoi(text_item_get());
}

void text_buf_seek_end(void)
{
    g_text_cursor = g_text_buf + strlen(g_text_buf);
}

int16_t text_string(void)
{
    text_get();
    return strings_store(g_text_buf);
}

int16_t text_item_string(void)
{
    text_item_get();
    return strings_store(g_field);
}

uint8_t text_item_binary(void)
{
    uint8_t v;
    char *p;

    v = 0;
    text_item_get();
    p = g_field;
    while (*p == '0' || *p == '1') {
        v <<= 1;
        if (*p == '1')
            v++;
        p++;
    }
    return v;
}

int16_t text_search(char *name, char *key, int16_t n)
{
    int16_t err;
    int16_t i;

    err = 1;
    if (text_open(name, key) == 0) {
        for (i = 0; i <= n; i++)
            text_get();
        err = 0;
    }
    text_close();
    return err;
}
