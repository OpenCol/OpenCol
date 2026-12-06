/* msc.cpp -- Microsoft C 6.00A's run-time library as the game used it (msc.h).
 *
 * Everything that the original kept in its data segment stays there: rand()'s state at DS:28EE,
 * the FILEs at _iob (DS:290E), errno. File buffers come from the top of the original's stack
 * (DS:D540-E940), which the port's native code does not use. Files are DOS handles (dos.h). */
#define MSC_IMPL
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <algorithm>
#include "mem.h"
#include "dos.h"
#include "msc.h"
#include "run.h"
#include "platform.h"
#include "ai/ai.h"
#include "debug_env.h"

#define HOLDRAND  (*(uint32_t *)(g_dgroup + 0x28ee))
#define MSC_ERRNO (*(int16_t *)(g_dgroup + 0x27ac))

/* ---------------------------------------------------------------- rand */

extern uint32_t g_rand_calls; /* run.cpp: the checkpoints carry the count */

/* PORT_RANDLOG=file[,tick]: every rand() call from that tick on, with its callers, for
 * tests/lockstep/randdiff.py */
static FILE *s_randlog;
static int32_t s_randlog_t0;

static void randlog(int16_t v)
{
    static int checked;
    if (!checked) {
        checked = 1;
        if (const char *e = debug_env(ENV_PORT_RANDLOG)) {
            char path[512];
            snprintf(path, sizeof path, "%s", e);
            if (char *c = strchr(path, ',')) {
                *c = 0;
                s_randlog_t0 = (int32_t)strtol(c + 1, nullptr, 0);
            }
            s_randlog = ::fopen(path, "w");
        }
    }
    if (!s_randlog || *(int32_t *)(g_dgroup + 0x92e8) < s_randlog_t0)
        return;
    ::fprintf(s_randlog, "R %08x %04x %u", (unsigned)*(int32_t *)(g_dgroup + 0x92e8), (unsigned)v,
              g_rand_calls);
    mem_callers(s_randlog, 1, 4);
    ::fputc('\n', s_randlog);
}

extern "C" int16_t msc_rand(void)
{
    g_rand_calls++;
    HOLDRAND = HOLDRAND * 214013u + 2531011u;
    int16_t v = (int16_t)((HOLDRAND >> 16) & 0x7fff);
    randlog(v);
    return v;
}

extern "C" uint32_t msc_rand_state(void)
{
    return HOLDRAND;
}

extern "C" void msc_rand_restore(uint32_t state)
{
    HOLDRAND = state;
}

extern "C" void msc_srand(uint16_t seed)
{
    HOLDRAND = seed;
}

/* ---------------------------------------------------------------- printf
 *
 * Microsoft C's widths: %d %u %x %o %c take an int (16 bits), %ld and the rest of the l family
 * a long (32). The port's int16_t arguments arrive promoted to int, its int32_t ones as int. */

static int format(char *out, size_t cap, const char *fmt, va_list ap)
{
    size_t n = 0;
    auto put = [&](const char *s, size_t len) {
        for (size_t i = 0; i < len; i++, n++)
            if (n + 1 < cap)
                out[n] = s[i];
    };
    for (const char *p = fmt; *p; p++) {
        if (*p != '%') {
            put(p, 1);
            continue;
        }
        char spec[32];
        size_t k = 0;
        spec[k++] = '%';
        p++;
        while (*p && strchr("-+ #0", *p) && k < 20)
            spec[k++] = *p++;
        if (*p == '*') {
            k += snprintf(spec + k, sizeof spec - k, "%d", (int)(int16_t)va_arg(ap, int));
            p++;
        } else
            while (isdigit((unsigned char)*p) && k < 24)
                spec[k++] = *p++;
        if (*p == '.') {
            spec[k++] = *p++;
            if (*p == '*') {
                k += snprintf(spec + k, sizeof spec - k, "%d", (int)(int16_t)va_arg(ap, int));
                p++;
            } else
                while (isdigit((unsigned char)*p) && k < 28)
                    spec[k++] = *p++;
        }
        bool lng = false;
        while (*p && strchr("lhFNL", *p)) { /* F and N: far and near; the port's are one */
            if (*p == 'l' || *p == 'L')
                lng = true;
            p++;
        }
        char conv = *p;
        if (!conv)
            break;
        char buf[512];
        int len = 0;
        spec[k++] = conv;
        spec[k] = 0;
        switch (conv) {
        case 'd':
        case 'i':
            len = snprintf(buf, sizeof buf, spec, lng ? (int)va_arg(ap, int) : (int)(int16_t)va_arg(ap, int));
            break;
        case 'u':
        case 'x':
        case 'X':
        case 'o':
            len = snprintf(buf, sizeof buf, spec,
                           lng ? (unsigned)va_arg(ap, int) : (unsigned)(uint16_t)va_arg(ap, int));
            break;
        case 'c':
            len = snprintf(buf, sizeof buf, spec, (int)(unsigned char)va_arg(ap, int));
            break;
        case 's': {
            const char *s = va_arg(ap, const char *);
            len = snprintf(buf, sizeof buf, spec, s ? s : "(null)");
            break;
        }
        case 'e':
        case 'E':
        case 'f':
        case 'g':
        case 'G':
            len = snprintf(buf, sizeof buf, spec, va_arg(ap, double));
            break;
        case 'p': {
            uint32_t v = mem_far_of(va_arg(ap, void *));
            len = snprintf(buf, sizeof buf, "%04X:%04X", (unsigned)(v >> 16), (unsigned)(v & 0xffff));
            break;
        }
        case 'n':
            *va_arg(ap, int16_t *) = (int16_t)n;
            break;
        default:
            buf[0] = conv;
            len = 1;
            break;
        }
        put(buf, (size_t)(len < 0 ? 0 : len < (int)sizeof buf ? len : (int)sizeof buf - 1));
    }
    if (cap)
        out[n < cap ? n : cap - 1] = 0;
    return (int)n;
}

extern "C" int16_t msc_vsprintf(char *buf, const char *fmt, va_list ap)
{
    return (int16_t)format(buf, 0x10000, fmt, ap);
}

extern "C" int16_t msc_sprintf(char *buf, const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    int n = format(buf, 0x10000, fmt, ap);
    va_end(ap);
    return (int16_t)n;
}

extern "C" int16_t msc_fprintf(MSC_FILE *fp, const char *fmt, ...)
{
    char buf[1024];
    va_list ap;
    va_start(ap, fmt);
    int n = format(buf, sizeof buf, fmt, ap);
    va_end(ap);
    msc_fwrite(buf, 1, (uint16_t)strlen(buf), fp);
    return (int16_t)n;
}

extern "C" int16_t msc_printf(const char *fmt, ...)
{
    char buf[1024];
    va_list ap;
    va_start(ap, fmt);
    int n = format(buf, sizeof buf, fmt, ap);
    va_end(ap);
    msc_fwrite(buf, 1, (uint16_t)strlen(buf), (MSC_FILE *)(g_dgroup + MSC_IOB + 8));
    return (int16_t)n;
}

/* ---------------------------------------------------------------- numbers and strings */

static char *to_text(uint32_t v, bool neg, char *s, int radix)
{
    char tmp[34];
    int k = 0;
    do {
        int d = (int)(v % (unsigned)radix);
        tmp[k++] = (char)(d < 10 ? '0' + d : 'a' + d - 10);
        v /= (unsigned)radix;
    } while (v);
    char *p = s;
    if (neg)
        *p++ = '-';
    while (k)
        *p++ = tmp[--k];
    *p = 0;
    return s;
}

/* a negative number is signed in base 10 only; other bases show its bits */
extern "C" char *msc_itoa(int16_t v, char *s, int16_t radix)
{
    if (radix == 10 && v < 0)
        return to_text((uint32_t)(-(int32_t)v), true, s, 10);
    return to_text((uint16_t)v, false, s, radix);
}

extern "C" char *msc_ltoa(int32_t v, char *s, int16_t radix)
{
    if (radix == 10 && v < 0)
        return to_text((uint32_t)(-(int64_t)v), true, s, 10);
    return to_text((uint32_t)v, false, s, radix);
}

extern "C" char *msc_ultoa(uint32_t v, char *s, int16_t radix)
{
    return to_text(v, false, s, radix);
}

extern "C" int32_t msc_atol(const char *s)
{
    while (*s == ' ' || *s == '\t')
        s++;
    bool neg = *s == '-';
    if (*s == '-' || *s == '+')
        s++;
    uint32_t v = 0;
    while (*s >= '0' && *s <= '9')
        v = v * 10 + (uint32_t)(*s++ - '0');
    return (int32_t)(neg ? 0u - v : v);
}

extern "C" int16_t msc_atoi(const char *s)
{
    return (int16_t)msc_atol(s);
}

extern "C" char *msc_strcpy(char *dst, const char *src)
{
    char *d = dst;
    while ((*d++ = *src++) != 0)
        ;
    return dst;
}

extern "C" char *msc_strcat(char *dst, const char *src)
{
    char *d = dst;
    while (*d)
        d++;
    while ((*d++ = *src++) != 0)
        ;
    return dst;
}

extern "C" char *msc_strupr(char *s)
{
    for (char *p = s; *p; p++)
        *p = (char)toupper((unsigned char)*p);
    return s;
}

extern "C" char *msc_strlwr(char *s)
{
    for (char *p = s; *p; p++)
        *p = (char)tolower((unsigned char)*p);
    return s;
}

/* a NULL near pointer reads DS:0, as the original's did (getenv's NULL in main) */
static const char *near_or_ds0(const char *s)
{
    return s ? s : (const char *)g_dgroup;
}

extern "C" int16_t msc_strnicmp(const char *a, const char *b, uint16_t n)
{
    a = near_or_ds0(a);
    b = near_or_ds0(b);
    for (; n; n--, a++, b++) {
        int x = tolower((unsigned char)*a), y = tolower((unsigned char)*b);
        if (x != y)
            return (int16_t)(x - y);
        if (!x)
            break;
    }
    return 0;
}

extern "C" int16_t msc_stricmp(const char *a, const char *b)
{
    return msc_strnicmp(a, b, 0xffff);
}

/* the largest block the near heap could give */
extern "C" uint16_t msc_memmax(void)
{
    return 0;
}

extern "C" char *msc_getenv(const char *name)
{
    (void)name;
    return nullptr; /* the port's environment names nothing the game asks */
}

extern "C" int32_t msc_time(int32_t *t)
{
    /* with a real clock, the host's; else the virtual clock's, so a test's run repeats */
    int32_t v = platform_wall_time();
    if (v < 0)
        v = (int32_t)(platform_ticks() / 18);
    if (t)
        *t = v;
    return v;
}

extern "C" void msc_exit(int16_t code)
{
    for (int i = 0; i < MSC_NFILE; i++) {
        MSC_FILE *fp = (MSC_FILE *)(g_dgroup + MSC_IOB + 8 * i);
        if (i >= 3 && (fp->_flag & (MSC_IOREAD | MSC_IOWRT | MSC_IORW)))
            msc_fclose(fp);
    }
    platform_exit(code);
}

/* ---------------------------------------------------------------- stdio
 *
 * Microsoft C's FILE: _ptr, _cnt, _base, _flag, _file. A read buffer is filled by _filbuf
 * (with _cnt bytes left at _ptr); a write buffer is drained by _flsbuf. Buffers are 512 bytes
 * of the original's stack area. A file opened without "b" is text: CR LF reads as LF, ^Z ends it, LF
 * writes as CR LF. */

enum {
    BUFSZ = 512,
    HEAP_LO = 0xd540,
    HEAP_HI = 0xe940
}; /* the top of the original's stack: unused by the port */
static uint16_t s_buffers[(HEAP_HI - HEAP_LO) / BUFSZ]; /* the offsets of the free ones */
static int s_nfree = -1;
static bool s_text[20]; /* by DOS handle */
static int16_t s_bufsiz[MSC_NFILE];

/* a new run (port_run): the file buffers all free again, as a program started anew has them */
void msc_files_reset(void)
{
    s_nfree = -1;
    memset(s_text, 0, sizeof s_text);
    memset(s_bufsiz, 0, sizeof s_bufsiz);
}

static MSC_FILE *iob(int i)
{
    return (MSC_FILE *)(g_dgroup + MSC_IOB + 8 * i);
}

static int iob_index(MSC_FILE *fp)
{
    return (int)(((uint8_t *)fp - (g_dgroup + MSC_IOB)) / 8);
}

static uint16_t get_buffer()
{
    if (s_nfree < 0) {
        s_nfree = 0;
        for (uint16_t off = HEAP_LO; off + BUFSZ <= HEAP_HI; off += BUFSZ)
            s_buffers[s_nfree++] = off;
        std::reverse(s_buffers, s_buffers + s_nfree);
    }
    return s_nfree > 0 ? s_buffers[--s_nfree] : 0;
}

static void put_buffer(uint16_t off)
{
    if (off >= HEAP_LO && off < HEAP_HI)
        s_buffers[s_nfree++] = off;
}

/* the low-level read: text mode translated */
static int low_read(int16_t h, char *buf, uint16_t n)
{
    uint16_t got = 0;
    if (dos_read(h, buf, n, &got) != 0)
        return -1;
    if (!s_text[h] || !got)
        return got;
    uint16_t o = 0;
    for (uint16_t i = 0; i < got; i++) {
        if (buf[i] == 0x1a) { /* ^Z: the end; back the file up to it */
            int32_t pos;
            dos_seek(h, (int32_t)i - (int32_t)got, 1, &pos);
            break;
        }
        if (buf[i] == '\r' && i + 1 < got && buf[i + 1] == '\n')
            continue;
        if (buf[i] == '\r' && i + 1 == got) {
            /* a CR that ends what was read: Microsoft C reads one byte more. Before an LF the CR
             * is dropped -- the LF is this read's if nothing else is, else the file backs up to
             * it -- and before anything else the CR stays and the file backs up one byte. */
            char peek;
            uint16_t one = 0;
            int32_t pos;
            if (dos_read(h, &peek, 1, &one) != 0 || one == 0) {
                buf[o++] = '\r';
                break;
            }
            if (peek == '\n' && o == 0) {
                buf[o++] = '\n';
                break;
            }
            dos_seek(h, -1, 1, &pos);
            if (peek != '\n')
                buf[o++] = '\r';
            break;
        }
        buf[o++] = buf[i];
    }
    return o;
}

static int low_write(int16_t h, const char *buf, uint16_t n)
{
    uint16_t done = 0;
    if (!s_text[h])
        return dos_write(h, buf, n, &done) == 0 ? done : -1;
    for (uint16_t i = 0; i < n; i++) {
        char crlf[2] = {'\r', '\n'};
        if (buf[i] == '\n' ? dos_write(h, crlf, 2, &done) != 0 : dos_write(h, buf + i, 1, &done) != 0)
            return -1;
    }
    return n;
}

extern "C" MSC_FILE *msc_fopen(const char *name, const char *mode)
{
    int i;
    for (i = 3; i < MSC_NFILE; i++)
        if (!(iob(i)->_flag & (MSC_IOREAD | MSC_IOWRT | MSC_IORW)))
            break;
    if (i == MSC_NFILE)
        return nullptr;
    bool plus = strchr(mode, '+') != nullptr, text = !strchr(mode, 'b');
    int16_t h;
    int err;
    if (mode[0] == 'r')
        err = dos_open(name, plus ? DOS_RW : DOS_READ, &h);
    else if (mode[0] == 'w')
        err = dos_create(name, &h);
    else { /* 'a': at the end, created if need be */
        err = dos_open(name, plus ? DOS_RW : DOS_WRITE, &h);
        if (err == 2)
            err = dos_create(name, &h);
        int32_t pos;
        if (!err)
            dos_seek(h, 0, 2, &pos);
    }
    if (err) {
        MSC_ERRNO = (int16_t)(err == 2 ? 2 : 13);
        return nullptr;
    }
    s_text[h] = text;
    MSC_FILE *fp = iob(i);
    fp->_ptr = nullptr;
    fp->_base = nullptr;
    fp->_cnt = 0;
    fp->_file = (char)h;
    fp->_flag = (char)(plus ? MSC_IORW : mode[0] == 'r' ? MSC_IOREAD : MSC_IOWRT);
    s_bufsiz[i] = 0;
    return fp;
}

extern "C" int16_t msc_fflush(MSC_FILE *fp)
{
    int i = iob_index(fp);
    if ((fp->_flag & MSC_IOWRT) && fp->_base.off && s_bufsiz[i]) {
        uint16_t n = (uint16_t)(fp->_ptr.off - fp->_base.off);
        if (n && low_write(fp->_file, (char *)fp->_base, n) != n) {
            fp->_flag |= MSC_IOERR;
            return -1;
        }
        fp->_ptr = fp->_base;
        fp->_cnt = 0;
    } else if (fp->_flag & MSC_IOREAD) {
        fp->_cnt = 0;
        fp->_ptr = fp->_base;
    }
    if (fp->_flag & MSC_IORW)
        fp->_flag &= ~(MSC_IOREAD | MSC_IOWRT);
    return 0;
}

extern "C" int16_t msc_fclose(MSC_FILE *fp)
{
    if (!(fp->_flag & (MSC_IOREAD | MSC_IOWRT | MSC_IORW)))
        return -1;
    msc_fflush(fp);
    int i = iob_index(fp);
    if (fp->_flag & MSC_IOMYBUF)
        put_buffer(fp->_base.off);
    dos_close(fp->_file);
    fp->_flag = 0;
    fp->_ptr = nullptr;
    fp->_base = nullptr;
    fp->_cnt = 0;
    s_bufsiz[i] = 0;
    return 0;
}

extern "C" void msc_setbuf(MSC_FILE *fp, char *buf)
{
    int i = iob_index(fp);
    msc_fflush(fp); /* what is buffered is written first (setvbuf's _flush) */
    if (fp->_flag & MSC_IOMYBUF)
        put_buffer(fp->_base.off);
    fp->_flag &= ~(MSC_IOMYBUF | MSC_IONBF);
    if (buf) {
        fp->_base = buf;
        s_bufsiz[i] = BUFSZ;
    } else {
        fp->_flag |= MSC_IONBF;
        fp->_base = nullptr;
        s_bufsiz[i] = 0;
    }
    fp->_ptr = fp->_base;
    fp->_cnt = 0;
}

/* the buffer a FILE gets on its first read or write: 512 bytes, or none (unbuffered) */
static void get_buf(MSC_FILE *fp)
{
    int i = iob_index(fp);
    if (fp->_base.off || (fp->_flag & MSC_IONBF))
        return;
    uint16_t b = get_buffer();
    if (!b) {
        fp->_flag |= MSC_IONBF;
        return;
    }
    fp->_base.off = b;
    fp->_ptr = fp->_base; /* empty: nothing to write back yet */
    fp->_cnt = 0;
    fp->_flag |= MSC_IOMYBUF;
    s_bufsiz[i] = BUFSZ;
}

extern "C" int16_t msc_filbuf(MSC_FILE *fp)
{
    if (fp->_flag & MSC_IORW)
        fp->_flag |= MSC_IOREAD;
    if (!(fp->_flag & MSC_IOREAD) || (fp->_flag & (MSC_IOEOF | MSC_IOERR)))
        return -1;
    get_buf(fp);
    int i = iob_index(fp);
    if (fp->_flag & MSC_IONBF) {
        char c;
        int n = low_read(fp->_file, &c, 1);
        fp->_cnt = 0;
        if (n <= 0) {
            fp->_flag |= n < 0 ? MSC_IOERR : MSC_IOEOF;
            return -1;
        }
        return (unsigned char)c;
    }
    int n = low_read(fp->_file, (char *)fp->_base, (uint16_t)s_bufsiz[i]);
    fp->_ptr = fp->_base;
    if (n <= 0) {
        fp->_cnt = 0;
        fp->_flag |= n < 0 ? MSC_IOERR : MSC_IOEOF;
        return -1;
    }
    fp->_cnt = (int16_t)(n - 1);
    char c = *fp->_ptr;
    fp->_ptr++;
    return (unsigned char)c;
}

extern "C" int16_t msc_flsbuf(int16_t c, MSC_FILE *fp)
{
    if (fp->_flag & MSC_IORW)
        fp->_flag |= MSC_IOWRT;
    if (!(fp->_flag & MSC_IOWRT) || (fp->_flag & MSC_IOERR))
        return -1;
    get_buf(fp);
    int i = iob_index(fp);
    char ch = (char)c;
    if (fp->_flag & MSC_IONBF) {
        fp->_cnt = 0;
        if (low_write(fp->_file, &ch, 1) != 1) {
            fp->_flag |= MSC_IOERR;
            return -1;
        }
        return (unsigned char)ch;
    }
    uint16_t n = (uint16_t)(fp->_ptr.off - fp->_base.off);
    if (n && low_write(fp->_file, (char *)fp->_base, n) != n) {
        fp->_flag |= MSC_IOERR;
        return -1;
    }
    fp->_ptr = fp->_base;
    *fp->_ptr = ch;
    fp->_ptr++;
    fp->_cnt = (int16_t)(s_bufsiz[i] - 1);
    return (unsigned char)ch;
}

extern "C" int16_t msc_fgetc(MSC_FILE *fp)
{
    if (--fp->_cnt >= 0) {
        char c = *fp->_ptr;
        fp->_ptr++;
        return (unsigned char)c;
    }
    return msc_filbuf(fp);
}

extern "C" int16_t msc_fputc(int16_t c, MSC_FILE *fp)
{
    if (--fp->_cnt >= 0) {
        *fp->_ptr = (char)c;
        fp->_ptr++;
        return (unsigned char)c;
    }
    return msc_flsbuf(c, fp);
}

extern "C" uint16_t msc_fread(void *buf, uint16_t size, uint16_t n, MSC_FILE *fp)
{
    uint32_t total = (uint32_t)size * n, got = 0;
    char *p = (char *)buf;
    if (!total)
        return 0;
    while (got < total) {
        if (fp->_cnt > 0) {
            uint32_t k = (uint32_t)fp->_cnt < total - got ? (uint32_t)fp->_cnt : total - got;
            memcpy(p + got, (char *)fp->_ptr, k);
            fp->_ptr += (long)k;
            fp->_cnt = (int16_t)(fp->_cnt - k);
            got += k;
            continue;
        }
        int c = msc_filbuf(fp);
        if (c < 0)
            break;
        p[got++] = (char)c;
    }
    return (uint16_t)(got / size);
}

extern "C" uint16_t msc_fwrite(const void *buf, uint16_t size, uint16_t n, MSC_FILE *fp)
{
    uint32_t total = (uint32_t)size * n;
    const char *p = (const char *)buf;
    for (uint32_t i = 0; i < total; i++)
        if (msc_fputc((unsigned char)p[i], fp) < 0)
            return (uint16_t)(i / size);
    return n;
}

extern "C" int32_t msc_ftell(MSC_FILE *fp)
{
    int32_t pos;
    if (dos_seek(fp->_file, 0, 1, &pos))
        return -1;
    if (fp->_flag & MSC_IOREAD)
        return pos - (fp->_cnt > 0 ? fp->_cnt : 0);
    if ((fp->_flag & MSC_IOWRT) && fp->_base.off)
        return pos + (int32_t)(uint16_t)(fp->_ptr.off - fp->_base.off);
    return pos;
}

extern "C" int16_t msc_fseek(MSC_FILE *fp, int32_t off, int16_t whence)
{
    if (whence == 1)
        off = msc_ftell(fp) + off, whence = 0;
    msc_fflush(fp);
    fp->_flag &= ~MSC_IOEOF;
    fp->_ptr = fp->_base;
    fp->_cnt = 0;
    int32_t pos;
    return dos_seek(fp->_file, off, whence, &pos) ? -1 : 0;
}

extern "C" void msc_rewind(MSC_FILE *fp)
{
    msc_fseek(fp, 0, 0);
    fp->_flag &= ~MSC_IOERR;
}

extern "C" char *msc_fgets(char *s, int16_t n, MSC_FILE *fp)
{
    int16_t k = 0;
    while (k < n - 1) {
        int c = msc_fgetc(fp);
        if (c < 0) {
            if (!k)
                return nullptr;
            break;
        }
        s[k++] = (char)c;
        if (c == '\n')
            break;
    }
    s[k] = 0;
    return s;
}

extern "C" int16_t msc_fputs(const char *s, MSC_FILE *fp)
{
    uint16_t n = (uint16_t)strlen(s);
    return msc_fwrite(s, 1, n, fp) == n ? 0 : -1;
}

extern "C" int16_t msc_fgetpos(MSC_FILE *fp, int32_t *pos)
{
    *pos = msc_ftell(fp);
    return *pos < 0 ? -1 : 0;
}

extern "C" int16_t msc_fsetpos(MSC_FILE *fp, const int32_t *pos)
{
    return msc_fseek(fp, *pos, 0);
}

extern "C" int16_t msc_remove(const char *name)
{
    int err = dos_delete(name);
    if (err)
        MSC_ERRNO = 2;
    return err ? -1 : 0;
}

extern "C" int16_t msc_read(int16_t fd, void *buf, uint16_t n)
{
    return (int16_t)low_read(fd, (char *)buf, n);
}

extern "C" int32_t msc_filelength(int16_t fd)
{
    int32_t here, end;
    if (dos_seek(fd, 0, 1, &here) || dos_seek(fd, 0, 2, &end))
        return -1;
    dos_seek(fd, here, 0, &here);
    return end;
}

extern "C" uint16_t _dos_read(int16_t fd, void *buf, uint16_t n, uint16_t *got)
{
    return (uint16_t)dos_read(fd, buf, n, got);
}

extern "C" uint16_t _dos_write(int16_t fd, const void *buf, uint16_t n, uint16_t *done)
{
    return (uint16_t)dos_write(fd, buf, n, done);
}

/* find first/next: the find_t keeps the pattern and the place in its reserved bytes, as DOS's
 * DTA keeps its search state */
extern "C" uint16_t _dos_findnext(struct find_t *f)
{
    int index;
    memcpy(&index, f->reserved, sizeof index);
    uint32_t size;
    char name[13];
    int err = dos_find(f->reserved + 4, &index, name, &size);
    if (err)
        return (uint16_t)err;
    memcpy(f->reserved, &index, sizeof index);
    f->attrib = 0x20;
    f->wr_time = f->wr_date = 0;
    f->size = size;
    memcpy(f->name, name, 13);
    return 0;
}

extern "C" uint16_t _dos_findfirst(const char *path, uint16_t attr, struct find_t *f)
{
    (void)attr;
    int index = 0;
    memcpy(f->reserved, &index, sizeof index);
    snprintf(f->reserved + 4, sizeof f->reserved - 4, "%s",
             strrchr(path, '\\') ? strrchr(path, '\\') + 1 : path);
    return _dos_findnext(f);
}

/* exec: the game hands the machine to another program (the debug demo's end runs the opening,
 * which starts a new game). The port runs no other program: the run ends here, as the game's
 * did. (A failed exec would return -1, and the game would go on to exit.) */
extern "C" int16_t msc_execv(const char *path, char **argv)
{
    (void)argv;
    static char why[160];
    snprintf(why, sizeof why, "the game ran another program (execv %s)", path);
    throw PortStall{why};
}
