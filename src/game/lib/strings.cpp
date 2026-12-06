/* lib/strings.cpp -- small string and number helpers.
 *
 * From decomp/src/root_0afb, decomp/src/root_0b57, decomp/src/root_0c06, decomp/src/root_1094,
 * decomp/src/root_109a, decomp/src/root_10a0. */
#include "port.h"
#include "lib/lib.h"

char *CUT_AT_NEWLINE(char *s)
{
    char *p;

    p = _fstrrchr(s, '\n');
    if (p)
        *p = 0;
    return p;
}

void ADD_NEWLINE(char *s)
{
    char *t;

    t = s + _fstrlen(s);
    *t++ = '\n';
    *t = 0;
}

void FILEIO_PURGE_ALL_SPACES(char *s)
{
    DOS_LOCAL(char, buf, [256]);
    char *p;

    TRIM_TRAILING(s);
    p = s;
    while (*p && (*p == ' ' || *p == '\t'))
        p++;
    _fstrcpy(buf, p);
    _fstrcpy(s, buf);
}

int16_t stoi(char *s)
{
    char c;

    if (s[0] == '0') {
        c = s[1];
        if ((_ctype + 1)[(uint8_t)c] & 2)
            c -= 0x20;
        if (c == 'X')
            return xtoi(s + 2);
        if (c == 'B')
            return btoi(s + 2);
        if (c == 'D')
            return atoi(s + 2);
    }
    return atoi(s);
}

void TRIM_TRAILING(char *s)
{
    char *p;
    int16_t more;

    do {
        more = -1;
        p = &s[(int16_t)(_fstrlen(s) - 1)]; /* the original's 16-bit int: an empty string's -1 */
        if (*p == ' ' || *p == '\t')
            *p = 0;
        else
            more = 0;
        if (p - 1 < s)
            more = 0;
    } while (more);
}

int16_t xtoi(char *p)
{
    int16_t result = 0;
    int16_t ch;

    while (*p != 0) {
        ch = *p;
        p++;
        ch = toupper(ch);
        if (isdigit(ch)) {
            result = result << 4;
            result += (int16_t)(ch - '0');
        } else if (ch >= 'A' && ch <= 'F') {
            result = result << 4;
            result += (int16_t)(ch - 0x37);
        } else {
            while (*p != 0)
                p++;
        }
    }
    return result;
}

int16_t btoi(char *p)
{
    int16_t value = 0;
    int16_t c;

    while (*p != 0) {
        c = *p;
        p++;
        c = toupper(c);
        if (c == '0' || c == '1') {
            value = value * 2;
            value += (int16_t)(c - '0');
        } else {
            while (*p != 0)
                p++;
        }
    }
    return value;
}
