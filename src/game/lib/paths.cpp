/* lib/paths.cpp -- file names and paths.
 *
 * From decomp/src/root_09f6, decomp/src/root_0b32, decomp/src/root_0b3f, decomp/src/root_0b4e. */
#include "port.h"
#include "lib/lib.h"

char *append_number_padded(char *s, int16_t value, int16_t digits)
{
    int16_t i;
    int16_t pow = 1;
    int16_t digit;

    for (i = 0; i < digits; i++) {
        if (i > 0)
            pow *= 10;
        _fstrcat(s, LIT("0"));
    }
    i = _fstrlen(s) - digits;
    while (_fstrlen(s) > (size_t)i) {
        if (value >= pow) {
            digit = value / pow;
            value = value - (digit * pow);
            s[i] += digit;
        }
        pow = pow / 10;
        i++;
    }
    return s;
}

char *build_data_path(char *dst, char *name)
{
    if (*name == '*')
        name++;
    if (g_data_path_given == 0)
        _fstrcpy(dst, name);
    else
        MAKE_PATH(dst, g_data_path, name);
    return dst;
}

FILE *file_open(char *name, char *mode)
{
    DOS_LOCAL(char, path, [80]);

    build_data_path(path, name);
    return fopen(path, mode);
}

int32_t file_length(FILE *fp)
{
    return filelength(fp->_file);
}

int16_t file_exists(char *name)
{
    /* `call file_probe` (0b22:0022, an assembly module) with the name homed on the stack
     * (push bx) as its argument. file_probe copies the name into a local (lodsb/stosb/loopne,
     * at most 4Fh bytes, the NUL included), builds the data path from it (build_data_path),
     * hooks int 24h so a critical error fails the call, opens the path read-only (int 21h
     * 3D00h), closes it (3Eh) when that worked, restores int 24h and returns -1 when the open
     * worked, 0 when not. The int 24h vector ends as it was. Its AX is file_exists's. */
    char copy[0x53] = {0}; /* [bp-53h]; zeroed: a name of 4Fh bytes or more is cut */
    char path[0x100];      /* [bp-0A4h] (51h bytes there) */
    char *si = name;
    char *di = copy;
    uint16_t cx = 0x4f;
    char al;
    do {
        al = *si++;
        *di++ = al;
        cx--;
    } while ((uint16_t)(cx) != 0 && al != 0);
    build_data_path(path, copy);
    int16_t handle;
    if (dos_open(path, DOS_READ, &handle) != 0)
        return 0;
    dos_close(handle);
    return -1;
}

void ADD_EXTENSION(char *name, char *ext)
{
    if (!_fstrrchr(name, '.')) {
        _fstrcat(name, LIT("."));
        _fstrcat(name, ext);
    }
    _fstrupr(name);
}

void CHANGE_EXTENSION(char *dst, char *src, char *ext)
{
    char *p;

    if (dst != src)
        _fstrcpy(dst, src);
    p = _fstrrchr(dst, '.');
    if (p)
        *p = 0;
    _fstrcat(dst, LIT("."));
    _fstrcat(dst, ext);
    _fstrupr(dst);
}

char *GET_FILENAME(char *dst, char *src)
{
    DOS_LOCAL(char, buf, [80]);
    char *p;

    _fstrcpy(buf, src);
    p = _fstrrchr(buf, '\\');
    if (p)
        p++;
    else
        p = buf;
    _fstrcpy(dst, p);
    _fstrupr(dst);
    return dst;
}

char *GET_PATH(char *dst, char *src)
{
    DOS_LOCAL(char, buf, [80]);
    char *p;

    _fstrcpy(buf, src);
    p = _fstrrchr(buf, '\\');
    if (p) {
        if (p[1])
            *p = 0;
        _fstrcpy(dst, buf);
        *p = '\\';
    } else
        _fstrcpy(dst, buf);
    _fstrupr(dst);
    return dst;
}

char *MAKE_PATH(char *dst, char *dir, char *name)
{
    DOS_LOCAL(char, buf, [80]);
    char *p;

    _fstrcpy(buf, dir);
    for (p = buf; *p; p++)
        ;
    if (p[-1] != '\\')
        strcat(buf, LIT("\\"));
    _fstrcpy(dst, buf);
    _fstrcat(dst, name);
    _fstrupr(dst);
    return dst;
}
