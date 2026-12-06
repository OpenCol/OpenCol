/* mpx_files.c -- opencol: the editor's maps as .MPX files (src/port/mpx.h).
 *
 * The editor names a map NAME.MP, as it always did; its file is NAME.MPX, else the original's
 * NAME.MP and the villages' NAME.MPP beside it. The editor's own run-time opens them
 * (env_open), so they are where its other files are: the write root first, then the game folder. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "msc.h"
#include "../../port/mpx.h"
#include "mpx_files.h"

MSC_FILE *env_open(char *name, char *mode);
const char *opencol_version(void);

/* name with its extension replaced by ext ("MPX") */
static void with_ext(char *dst, size_t size, const char *name, const char *ext)
{
    const char *dot = strrchr(name, '.');
    size_t base = dot ? (size_t)(dot - name) : strlen(name);
    snprintf(dst, size, "%.*s.%s", (int)base, name, ext);
}

/* the file's bytes, whole, in a buffer to free; NULL when it does not open */
static u8 *read_whole(char *name, u32 *len)
{
    MSC_FILE *fh = env_open(name, "rb");
    u8 *buf = 0, *grown;
    u32 n = 0, cap = 0;
    u16 got;

    *len = 0;
    if (fh == 0)
        return 0;
    for (;;) {
        if (n + 4096 > cap) {
            cap = cap ? cap * 2 : 65536;
            grown = (u8 *)realloc(buf, cap);
            if (grown == 0) {
                free(buf);
                buf = 0;
                break;
            }
            buf = grown;
        }
        got = msc_fread(buf + n, 1, 4096, fh);
        n += got;
        if (got < 4096)
            break;
    }
    msc_fclose(fh);
    *len = n;
    return buf;
}

static int last_refusal = OCF_OK; /* mpx_files_load's last .MPX refused: ocf.h's error */

const char *mpx_files_why(void)
{
    return mpx_error(last_refusal);
}

i16 mpx_files_load(char *name, u8 **mp, u32 *mp_len, char **mpp, u32 *mpp_len)
{
    char other[96];
    u8 *file;
    u32 len;
    int err;

    *mp = 0;
    *mpp = 0;
    *mp_len = *mpp_len = 0;
    with_ext(other, sizeof other, name, "MPX");
    file = read_whole(other, &len);
    if (file != 0) {
        err = mpx_to_mp(file, len, mp, mp_len, (u8 **)mpp, mpp_len);
        free(file);
        last_refusal = err;
        return err == OCF_OK ? 0 : 3;
    }
    *mp = read_whole(name, mp_len);
    if (*mp == 0)
        return 1;
    with_ext(other, sizeof other, name, "MPP");
    *mpp = (char *)read_whole(other, mpp_len);
    return 0;
}

i16 mpx_files_layers(char *name, i16 w, i16 h, void *layers)
{
    char other[96];
    u8 *file;
    u32 len;
    int err;

    with_ext(other, sizeof other, name, "MPX");
    file = read_whole(other, &len);
    if (file == 0)
        return 0;
    err = mpx_read_layers(file, len, w, h, (MpxLayers *)layers);
    free(file);
    return err == OCF_OK;
}

void mpx_files_free_layers(void *layers)
{
    mpx_free_layers((MpxLayers *)layers);
}

i16 mpx_files_save(char *name, i16 w, i16 h, u8 *terrain_plane, u8 *feature_plane, u8 *continent_plane,
                   char *villages, u32 villages_len, const void *layers)
{
    char file[96], writer[48];
    OcfWriter out;
    MSC_FILE *fh;
    u32 at;
    u16 k;
    i16 err = 1;

    memset(&out, 0, sizeof out);
    snprintf(writer, sizeof writer, "OpenCol %s", opencol_version());
    if (mpx_from_map(w, h, terrain_plane, feature_plane, continent_plane, villages, villages_len,
                     (const MpxLayers *)layers, writer, &out)
        != OCF_OK)
        goto out;
    with_ext(file, sizeof file, name, "MPX");
    fh = env_open(file, "wb");
    if (fh == 0)
        goto out;
    err = 0;
    for (at = 0; at < out.len; at += k) {
        k = out.len - at > 0x4000 ? 0x4000 : (u16)(out.len - at);
        if (msc_fwrite(out.data + at, 1, k, fh) != k) {
            err = 1;
            break;
        }
    }
    msc_fclose(fh);
out:
    ocf_free(&out);
    return err;
}

void mpx_files_free(void *p)
{
    free(p);
}
