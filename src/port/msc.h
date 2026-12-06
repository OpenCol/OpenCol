/* msc.h -- Microsoft C 6.00A's run-time library as the game used it (src/port/msc.cpp).
 *
 * The functions a modern C library lacks, or has with other behaviour: rand() bit for bit,
 * printf's 16-bit formats, itoa and friends, find first/next, and stdio. A FILE is Microsoft
 * C's 8 bytes (the game's far_fread reads _ptr and _cnt itself) and lives where the original
 * kept it: _iob at DS:290E, 20 of them. So a FILE * the game stores is the original's value. */
#ifndef PORT_MSC_H
#define PORT_MSC_H
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <time.h>
#include "mem.h"
#include <type_traits>

/* Microsoft C's int is 16 bits, so arithmetic on operands of 16 bits or fewer has a 16-bit
 * result there: unsigned if an operand is an unsigned int. MSC_INT(x, e) gives e the type
 * Microsoft C gave arithmetic on x, MSC_INT2(a, b, e) on a and b; an operand of 32 bits keeps
 * C++'s type. For the macros whose bodies compute (ABS, ABSDIFF), where tools/wrap16.py cannot
 * write a wrap: each argument is still evaluated as often as before. */
template <class T>
using msc_int_t = typename std::conditional<
    (sizeof(T) > 2), T,
    typename std::conditional<(sizeof(T) == 2 && std::is_unsigned<T>::value), uint16_t, int16_t>::type>::type;
template <class A, class B>
using msc_int2_t =
    typename std::conditional<(sizeof(A) > 2 || sizeof(B) > 2), decltype(A() + B()),
                              typename std::conditional<((sizeof(A) == 2 && std::is_unsigned<A>::value)
                                                         || (sizeof(B) == 2 && std::is_unsigned<B>::value)),
                                                        uint16_t, int16_t>::type>::type;
#define MSC_INT(x, e) ((msc_int_t<typename std::decay<decltype(x)>::type>)(e))
#define MSC_INT2(a, b, e)                                                                                    \
    ((msc_int2_t<typename std::decay<decltype(a)>::type, typename std::decay<decltype(b)>::type>)(e))

#pragma pack(push, 1)
struct MSC_FILE {
    near_ptr<char> _ptr;  /* the next byte of the buffer */
    int16_t _cnt;         /* the bytes left in it */
    near_ptr<char> _base; /* the buffer */
    char _flag;
    char _file; /* the DOS handle */
};
#pragma pack(pop)
static_assert(sizeof(MSC_FILE) == 8, "Microsoft C's FILE is 8 bytes");
enum { MSC_IOB = 0x290e, MSC_NFILE = 20 };
enum {
    MSC_IOREAD = 0x01,
    MSC_IOWRT = 0x02,
    MSC_IONBF = 0x04,
    MSC_IOMYBUF = 0x08,
    MSC_IOEOF = 0x10,
    MSC_IOERR = 0x20,
    MSC_IOSTRG = 0x40,
    MSC_IORW = 0x80
};

extern "C" {
int16_t msc_rand(void);
void msc_srand(uint16_t seed);
uint32_t msc_rand_state(void);         /* opencol: rand()'s state, read without a draw (random_streams.cpp) */
void msc_rand_restore(uint32_t state); /* opencol: rand()'s state set, not counted as a draw (mapgen.cpp) */
int16_t msc_sprintf(char *buf, const char *fmt, ...);
int16_t msc_vsprintf(char *buf, const char *fmt, va_list ap);
int16_t msc_printf(const char *fmt, ...);
int16_t msc_fprintf(MSC_FILE *fp, const char *fmt, ...);

MSC_FILE *msc_fopen(const char *name, const char *mode);
int16_t msc_fclose(MSC_FILE *fp);
uint16_t msc_fread(void *buf, uint16_t size, uint16_t n, MSC_FILE *fp);
uint16_t msc_fwrite(const void *buf, uint16_t size, uint16_t n, MSC_FILE *fp);
int16_t msc_fseek(MSC_FILE *fp, int32_t off, int16_t whence);
int32_t msc_ftell(MSC_FILE *fp);
void msc_rewind(MSC_FILE *fp);
int16_t msc_fgetc(MSC_FILE *fp);
int16_t msc_fputc(int16_t c, MSC_FILE *fp);
char *msc_fgets(char *s, int16_t n, MSC_FILE *fp);
int16_t msc_fputs(const char *s, MSC_FILE *fp);
int16_t msc_fflush(MSC_FILE *fp);
void msc_setbuf(MSC_FILE *fp, char *buf);
int16_t msc_fgetpos(MSC_FILE *fp, int32_t *pos);
int16_t msc_fsetpos(MSC_FILE *fp, const int32_t *pos);
int16_t msc_filbuf(MSC_FILE *fp);
int16_t msc_flsbuf(int16_t c, MSC_FILE *fp);
int16_t msc_remove(const char *name);
int16_t msc_read(int16_t fd, void *buf, uint16_t n);
int32_t msc_filelength(int16_t fd);

char *msc_itoa(int16_t v, char *s, int16_t radix);
char *msc_ltoa(int32_t v, char *s, int16_t radix);
char *msc_ultoa(uint32_t v, char *s, int16_t radix);
int16_t msc_atoi(const char *s);
int32_t msc_atol(const char *s);
char *msc_strupr(char *s);
/* MSC's strcpy and strcat copy forward, a byte at a time, and the game shifts a string left
 * over itself with them (strcpy(p, p + 1)): an overlapping copy C leaves undefined (ASan,
 * tools/soak.py). These copy as MSC's did, whatever the overlap. */
char *msc_strcpy(char *dst, const char *src);
char *msc_strcat(char *dst, const char *src);
char *msc_strlwr(char *s);
int16_t msc_stricmp(const char *a, const char *b);
int16_t msc_strnicmp(const char *a, const char *b, uint16_t n);
uint16_t msc_memmax(void);
char *msc_getenv(const char *name);
int32_t msc_time(int32_t *t);
void msc_exit(int16_t code);

struct find_t {
    char reserved[21];
    char attrib;
    uint16_t wr_time, wr_date;
    uint32_t size;
    char name[13];
};
uint16_t _dos_findfirst(const char *path, uint16_t attr, struct find_t *f);
uint16_t _dos_findnext(struct find_t *f);
uint16_t _dos_read(int16_t fd, void *buf, uint16_t n, uint16_t *got);
uint16_t _dos_write(int16_t fd, const void *buf, uint16_t n, uint16_t *done);
int16_t msc_execv(const char *path, char **argv);
}

/* The library's own data the game reads, where the original kept it */
#define _ctype   ((uint8_t *)(g_dgroup + 0x27ec)) /* the ctype table: _ctype[c + 1] */
#define _psp     (*(uint16_t *)(g_dgroup + 0x27b2))
#define _osmajor (*(uint8_t *)(g_dgroup + 0x27b4))

/* The game's names for them. msc.cpp itself sees the native ones (it defines MSC_IMPL). */
#ifndef MSC_IMPL
#undef _filbuf
#define _filbuf msc_filbuf
#undef _flsbuf
#define _flsbuf msc_flsbuf
#undef itoa
#define itoa msc_itoa
#undef ltoa
#define ltoa msc_ltoa
#undef ultoa
#define ultoa msc_ultoa
#undef strupr
#define strupr msc_strupr
#undef strcpy
#define strcpy msc_strcpy
#undef strcat
#define strcat msc_strcat
#undef strlwr
#define strlwr msc_strlwr
#undef stricmp
#define stricmp msc_stricmp
#undef strnicmp
#define strnicmp msc_strnicmp
#undef filelength
#define filelength msc_filelength
#undef execv
#define execv msc_execv
#undef _memmax
#define _memmax msc_memmax
#include <errno.h>
#undef errno
#define errno (*(int16_t *)(g_dgroup + 0x27ac))
#define FILE  MSC_FILE
#undef stdin
#undef stdout
#undef stderr
#define stdin    ((MSC_FILE *)(g_dgroup + MSC_IOB))
#define stdout   ((MSC_FILE *)(g_dgroup + MSC_IOB + 8))
#define stderr   ((MSC_FILE *)(g_dgroup + MSC_IOB + 16))
#define rand     msc_rand
#define srand    msc_srand
#define sprintf  msc_sprintf
#define vsprintf msc_vsprintf
#define printf   msc_printf
#define fprintf  msc_fprintf
#define fopen    msc_fopen
#define fclose   msc_fclose
#define fread    msc_fread
#define fwrite   msc_fwrite
#define fseek    msc_fseek
#define ftell    msc_ftell
#define rewind   msc_rewind
#define fgetc    msc_fgetc
#define fputc    msc_fputc
#define fgets    msc_fgets
#define fputs    msc_fputs
#define fflush   msc_fflush
#define setbuf   msc_setbuf
#define fgetpos  msc_fgetpos
#define fsetpos  msc_fsetpos
#define remove   msc_remove
#define read     msc_read
#define atoi     msc_atoi
#define atol     msc_atol
#define getenv   msc_getenv
#define time     msc_time
#define exit     msc_exit
#undef getc
#undef putc
#undef feof
#undef ferror
#define getc(f)    (--(f)->_cnt >= 0 ? 0xff & *(f)->_ptr++ : _filbuf(f))
#define putc(c, f) (--(f)->_cnt >= 0 ? 0xff & (*(f)->_ptr++ = (char)(c)) : _flsbuf((c), (f)))
#define feof(f)    ((f)->_flag & MSC_IOEOF)
#define ferror(f)  ((f)->_flag & MSC_IOERR)
#define fpos_t     int32_t
#endif

/* The far variants are the plain ones: every pointer the code holds is native. */
#define _fmemcpy  memcpy
#define _fmemset  memset
#define _fmemcmp  memcmp
#define _fmemmove memmove
#define _fstrcat  strcat
#define _fstrchr  strchr
#define _fstrcmp  strcmp
#define _fstrcpy  strcpy
#define _fstrlen  strlen
#define _fstrncmp strncmp
#define _fstrncpy strncpy
#define _fstrrchr strrchr
#define _fstricmp stricmp
#define _fstrupr  strupr
#define _fstrncat strncat
#endif
