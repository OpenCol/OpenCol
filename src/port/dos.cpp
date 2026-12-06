/* dos.cpp -- the DOS services the game used (dos.h). */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "mem.h"
#include "dos.h"
#include "projection.h"
#include "dos_files.h"
#include "mpx.h"
#include "debug_env.h"
#include "crash.h"
#include "log.h"

/* A memory control block: one paragraph before the block it describes. */
#pragma pack(push, 1)
struct Mcb {
    char kind;      /* 'M', or 'Z' for the last */
    uint16_t owner; /* the owning PSP; 0 when free */
    uint16_t size;  /* paragraphs, not counting this one */
    char reserved[3];
    char name[8];
};
#pragma pack(pop)
static_assert(sizeof(Mcb) == 16, "an MCB is one paragraph");

static uint16_t s_first; /* the first MCB's segment */
static uint16_t s_owner; /* the program's PSP: the owner of what it allocates */

static Mcb *mcb(uint16_t seg)
{
    Mcb *m = (Mcb *)(g_mem + ((uint32_t)seg << 4));
    if (m->kind != 'M' && m->kind != 'Z') {
        port_fatal("dos: the memory chain is broken at segment %04x", seg);
    }
    return m;
}

extern "C" void dos_mem_init(uint16_t psp, uint16_t paras, uint16_t top)
{
    s_first = (uint16_t)(psp - 1);
    s_owner = psp;
    Mcb *m = (Mcb *)(g_mem + ((uint32_t)s_first << 4));
    memset(m, 0, sizeof *m);
    m->kind = 'M';
    m->owner = psp;
    m->size = paras;
    uint16_t free_seg = (uint16_t)(psp + paras);
    Mcb *f = (Mcb *)(g_mem + ((uint32_t)free_seg << 4));
    memset(f, 0, sizeof *f);
    f->kind = 'Z';
    f->owner = 0;
    f->size = (uint16_t)(top - free_seg - 1);
}

/* DOS joins free neighbours as it walks the chain to allocate */
static void join_free(uint16_t seg)
{
    Mcb *m = mcb(seg);
    while (m->owner == 0 && m->kind == 'M') {
        Mcb *n = mcb((uint16_t)(seg + 1 + m->size));
        if (n->owner != 0)
            break;
        m->kind = n->kind;
        m->size = (uint16_t)(m->size + 1 + n->size);
    }
}

extern "C" uint16_t dos_alloc(uint16_t paras, uint16_t *largest)
{
    uint16_t best = 0;
    for (uint16_t seg = s_first;;) {
        Mcb *m = mcb(seg);
        if (m->owner == 0) {
            join_free(seg);
            if (m->size >= paras) {
                if (m->size > paras) {
                    uint16_t rest = (uint16_t)(seg + 1 + paras);
                    Mcb *r = (Mcb *)(g_mem + ((uint32_t)rest << 4));
                    memset(r, 0, sizeof *r);
                    r->kind = m->kind;
                    r->owner = 0;
                    r->size = (uint16_t)(m->size - paras - 1);
                    m->kind = 'M';
                    m->size = paras;
                }
                m->owner = s_owner;
                return (uint16_t)(seg + 1);
            }
            if (m->size > best)
                best = m->size;
        }
        if (m->kind == 'Z')
            break;
        seg = (uint16_t)(seg + 1 + m->size);
    }
    if (largest)
        *largest = best;
    return 0;
}

extern "C" int dos_free(uint16_t seg)
{
    Mcb *m = (Mcb *)(g_mem + ((uint32_t)(uint16_t)(seg - 1) << 4));
    if (m->kind != 'M' && m->kind != 'Z')
        return 9;                       /* invalid memory block address */
    projection_dos_block_changing(seg); /* a projected map plane: written back first */
    m->owner = 0;
    mem_forget((uint32_t)seg << 4, ((uint32_t)seg + m->size) << 4);
    return 0;
}

extern "C" int dos_resize(uint16_t seg, uint16_t paras, uint16_t *largest)
{
    uint16_t at = (uint16_t)(seg - 1);
    Mcb *m = (Mcb *)(g_mem + ((uint32_t)at << 4));
    if (m->kind != 'M' && m->kind != 'Z')
        return 9;
    projection_dos_block_changing(seg); /* a projected map plane: written back first */
    if (paras <= m->size) {             /* shrink: the rest becomes a free block */
        if (paras < m->size) {
            uint16_t rest = (uint16_t)(seg + paras);
            Mcb *r = (Mcb *)(g_mem + ((uint32_t)rest << 4));
            memset(r, 0, sizeof *r);
            r->kind = m->kind;
            r->owner = 0;
            r->size = (uint16_t)(m->size - paras - 1);
            m->kind = 'M';
            m->size = paras;
            join_free(rest);
        }
        return 0;
    }
    /* grow into the free block after, if it is big enough */
    uint32_t avail = m->size;
    if (m->kind == 'M') {
        uint16_t next = (uint16_t)(seg + m->size);
        join_free(next);
        Mcb *n = mcb(next);
        if (n->owner == 0)
            avail += 1 + n->size;
        if (avail >= paras) {
            char kind = n->kind;
            uint32_t left = avail - paras;
            m->size = paras;
            if (left > 0) {
                Mcb *r = (Mcb *)(g_mem + ((uint32_t)(uint16_t)(seg + paras) << 4));
                memset(r, 0, sizeof *r);
                r->kind = kind;
                r->owner = 0;
                r->size = (uint16_t)(left - 1);
                m->kind = 'M';
            } else {
                m->kind = kind;
            }
            return 0;
        }
    }
    if (largest)
        *largest = (uint16_t)avail;
    return 8; /* insufficient memory */
}

extern "C" uint16_t dos_psp(void)
{
    return s_owner;
}

extern "C" uint32_t dos_owned_block_bytes(uint16_t seg)
{
    if (!s_owner || seg < 1 || seg >= 0xa000)
        return 0;
    const Mcb *m = (const Mcb *)(g_mem + ((uint32_t)(uint16_t)(seg - 1) << 4));
    if ((m->kind != 'M' && m->kind != 'Z') || m->owner != s_owner)
        return 0;
    return (uint32_t)m->size << 4;
}

extern "C" uint16_t dos_block_of(uint32_t lin)
{
    if (!s_first)
        return 0;
    for (uint16_t seg = s_first;;) {
        Mcb *m = mcb(seg);
        uint32_t lo = ((uint32_t)seg + 1) << 4, hi = lo + ((uint32_t)m->size << 4);
        if (lin >= lo && lin < hi)
            return m->owner ? (uint16_t)(seg + 1) : 0;
        if (m->kind != 'M')
            return 0;
        seg = (uint16_t)(seg + 1 + m->size);
    }
}

/* ---------------------------------------------------------------- files */

#ifdef _WIN32 /* MoveFileExA, declared here: windows.h defines near and far, which the port's types use */
extern "C"
    __declspec(dllimport) int __stdcall MoveFileExA(const char *from, const char *to, unsigned long flags);
enum { MOVEFILE_REPLACE_EXISTING = 1, MOVEFILE_WRITE_THROUGH = 8 };
#endif
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <strings.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>
#include <map>
#include <string>
#include <unordered_map>
#include <vector>
#include <algorithm>
#include "data/data.h"

#ifndef O_BINARY
#define O_BINARY 0 /* (Windows translates line ends without it) */
#endif

static std::string s_read_dir = ".", s_write_dir = ".";
static std::vector<std::string> s_also_dirs; /* read between the two (dos_set_read_also) */
enum { NHANDLES = 20 };
static int s_fd[NHANDLES] = {0, 1, 2, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1};
static std::string s_path[NHANDLES]; /* the host file behind a handle */
static bool s_wrote[NHANDLES];       /* written since it was opened */
/* a handle whose file is bytes in memory (an .MPX served as the .MP the game reads: served) */
static std::vector<uint8_t> s_mem[NHANDLES];
static bool s_in_mem[NHANDLES];
static uint32_t s_mem_pos[NHANDLES];

/* PORT_SAVES=dir: a copy of every saved game the game writes, as it stands when the game closes
 * it (a .SAV) or the port puts it in place (an .SVX, svx.cpp), named NNN_NAME in the order written
 * (tests/lockstep compares them with the oracle's) */
static void keep_save(const std::string &p)
{
    static int n;
    const char *dir = debug_env(ENV_PORT_SAVES);
    if (!dir || p.size() < 4
        || (strcasecmp(p.c_str() + p.size() - 4, ".SAV") != 0
            && strcasecmp(p.c_str() + p.size() - 4, ".SVX") != 0))
        return;
    char out[1024];
    snprintf(out, sizeof out, "%s/%03d_%s", dir, n++, p.substr(p.find_last_of('/') + 1).c_str());
    FILE *in = fopen(p.c_str(), "rb"), *o = fopen(out, "wb");
    char buf[8192];
    size_t k;
    while (in && o && (k = fread(buf, 1, sizeof buf, in)) > 0)
        fwrite(buf, 1, k, o);
    if (in)
        fclose(in);
    if (o)
        fclose(o);
}

extern "C" void dos_set_dirs(const char *read_dir, const char *write_dir)
{
    s_read_dir = read_dir;
    s_write_dir = write_dir;
    for (int i = 5; i < NHANDLES; i++) {
        if (s_fd[i] >= 0 && !s_in_mem[i])
            close(s_fd[i]);
        s_fd[i] = -1;
        s_in_mem[i] = false;
        s_mem[i].clear();
    }
}

extern "C" void dos_set_read_also(const char *const *dirs, int n)
{
    s_also_dirs.clear();
    for (int i = 0; i < n; i++)
        if (dirs[i] && *dirs[i])
            s_also_dirs.push_back(dirs[i]);
}

/* A DOS name's last component (the game names its files in its own directory). */
static std::string base_name(const char *name)
{
    const char *b = name;
    for (const char *p = name; *p; p++)
        if (*p == '\\' || *p == '/' || *p == ':')
            b = p + 1;
    return b;
}

/* dir/name, matching name without regard to case; "" if dir has no such file */
/* find_in's listings: a directory's names by their upper case, kept until it changes. The DOS
 * layer's own creations, renames and deletions drop them (listings_drop); a change from outside
 * (a file the port writes natively, the player's copying) shows in the directory's modification
 * time. A directory changed in the last two seconds is listed again at each open, as a time kept
 * in whole seconds (Windows, FAT, network disks) cannot tell two changes in one apart. Each open
 * listed the whole directory before: a game founding many colonies (a colony's
 * name is read from its text file) spent half its turn there. */
struct Listing {
    long long stamp;
    std::unordered_map<std::string, std::string> names; /* upper case -> the name on the disk */
};
static std::map<std::string, Listing> s_listings;

static long long dir_stamp(const std::string &dir)
{
    struct stat st;
    if (stat(dir.c_str(), &st) != 0)
        return -1;
#if defined(__APPLE__)
    return (long long)st.st_mtimespec.tv_sec * 1000000000LL + st.st_mtimespec.tv_nsec;
#elif defined(_WIN32)
    return (long long)st.st_mtime * 1000000000LL;
#else
    return (long long)st.st_mtim.tv_sec * 1000000000LL + st.st_mtim.tv_nsec;
#endif
}

static void listings_drop() /* the DOS layer writes only in the write folder */
{
    s_listings.erase(s_write_dir);
}

static std::string upper_name(const char *s)
{
    std::string u(s);
    for (auto &c : u)
        c = (char)toupper((unsigned char)c);
    return u;
}

static std::string find_in(const std::string &dir, const std::string &name)
{
    long long stamp = dir_stamp(dir);
    if (stamp < 0)
        return "";
    auto it = s_listings.find(dir);
    if (it == s_listings.end() || it->second.stamp != stamp) {
        DIR *d = opendir(dir.c_str());
        if (!d)
            return "";
        Listing l;
        l.stamp = stamp;
        while (struct dirent *e = readdir(d))
            l.names.emplace(upper_name(e->d_name), e->d_name); /* the first in the listing, as before */
        closedir(d);
        if (time(nullptr) - stamp / 1000000000LL < 2) { /* too fresh to keep */
            auto f = l.names.find(upper_name(name.c_str()));
            return f == l.names.end() ? "" : dir + "/" + f->second;
        }
        it = s_listings.insert_or_assign(dir, std::move(l)).first;
    }
    auto f = it->second.names.find(upper_name(name.c_str()));
    return f == it->second.names.end() ? "" : dir + "/" + f->second;
}

/* the folders a file is read from, the first that has it winning: the write folder, the ones
 * between (dos_set_read_also), the game's */
static std::vector<std::string> read_dirs()
{
    std::vector<std::string> dirs{s_write_dir};
    dirs.insert(dirs.end(), s_also_dirs.begin(), s_also_dirs.end());
    dirs.push_back(s_read_dir);
    return dirs;
}

/* name in the first of read_dirs that has it; "" if none */
static std::string find_read(const std::string &name)
{
    for (const std::string &dir : read_dirs()) {
        std::string path = find_in(dir, name);
        if (!path.empty())
            return path;
    }
    return "";
}

static int free_handle()
{
    for (int i = 5; i < NHANDLES; i++)
        if (s_fd[i] < 0)
            return i;
    return -1;
}

static std::string upper(std::string s)
{
    for (auto &c : s)
        c = (char)toupper((unsigned char)c);
    return s;
}

/* a file opened for writing is copied to the write directory first, as an overlay does */
static std::string writable(const std::string &name)
{
    std::string w = find_in(s_write_dir, name);
    if (!w.empty())
        return w;
    w = s_write_dir + "/" + upper(name);
    std::string r = find_read(name);
    if (!r.empty()) {
        FILE *in = fopen(r.c_str(), "rb"), *out = fopen(w.c_str(), "wb");
        char buf[8192];
        size_t n;
        while (in && out && (n = fread(buf, 1, sizeof buf, in)) > 0)
            fwrite(buf, 1, n, out);
        if (in)
            fclose(in);
        if (out)
            fclose(out);
    }
    return w;
}

void i18n_opencol_txt(std::vector<uint8_t> &out); /* i18n.cpp: OPENCOL.TXT, its keys replaced */

/* OPENCOL.TXT, OpenCol's dialogs in the player's language, read as if in the game's folder (1);
 * and an .MPX read as the map the game names (mpx.h): for NAME.MP or NAME.MPP, when NAME.MPX is
 * in the write or the game's directory, 1 and the bytes the game reads (a .MPP's only when the .MPX
 * has villages: else 2, none), or 5 when the .MPX cannot be read; 0 when there is no .MPX. */
static int served(const std::string &b, std::vector<uint8_t> &out)
{
    std::string u = upper(b);
    if (u == "OPENCOL.TXT") { /* OpenCol's dialogs, in the player's language (i18n.h) */
        i18n_opencol_txt(out);
        return 1;
    }
    size_t dot = u.rfind('.');
    if (dot == std::string::npos)
        return 0;
    std::string ext = u.substr(dot);
    if (ext != ".MP" && ext != ".MPP")
        return 0;
    std::string x = u.substr(0, dot) + ".MPX", path = find_read(x);
    std::vector<uint8_t> mpx;
    if (path.empty() || !dos_read_whole(x.c_str(), mpx))
        return 0;
    uint8_t *mp, *mpp;
    uint32_t mp_len, mpp_len;
    if (mpx_to_mp(mpx.data(), (uint32_t)mpx.size(), &mp, &mp_len, &mpp, &mpp_len) != OCF_OK)
        return 5;
    bool want_mpp = ext == ".MPP";
    const uint8_t *p = want_mpp ? mpp : mp;
    uint32_t n = want_mpp ? mpp_len : mp_len;
    if (p)
        out.assign(p, p + n);
    free(mp);
    free(mpp);
    return p ? 1 : 2;
}

extern "C" int dos_open(const char *name, int mode, int16_t *handle)
{
    int h = free_handle();
    if (h < 0)
        return 4;
    std::string b = base_name(name), path;
    if (mode == DOS_READ) { /* a map's .MPX, as its .MP and .MPP */
        int s = served(b, s_mem[h]);
        if (s > 1)
            return s;
        if (s == 1) {
            s_in_mem[h] = true;
            s_mem_pos[h] = 0;
            s_fd[h] = h; /* (not a host file: s_in_mem) */
            s_path[h] = b;
            s_wrote[h] = false;
            *handle = (int16_t)h;
            return 0;
        }
    }
    if (mode == DOS_READ) {
        path = find_read(b);
        if (path.empty())
            return 2;
    } else {
        path = writable(b);
        struct stat st;
        if (stat(path.c_str(), &st) != 0)
            return 2;
    }
    int fd = open(path.c_str(),
                  O_BINARY
                      | (mode == DOS_READ        ? O_RDONLY
                             : mode == DOS_WRITE ? O_WRONLY
                                                 : O_RDWR));
    if (fd < 0)
        return 5;
    s_fd[h] = fd;
    s_path[h] = path;
    s_wrote[h] = false;
    *handle = (int16_t)h;
    return 0;
}

extern "C" int dos_create(const char *name, int16_t *handle)
{
    int h = free_handle();
    if (h < 0)
        return 4;
    std::string b = base_name(name), path = find_in(s_write_dir, b);
    if (path.empty())
        path = s_write_dir + "/" + upper(b);
    int fd = open(path.c_str(), O_BINARY | O_RDWR | O_CREAT | O_TRUNC, 0644);
    listings_drop();
    if (fd < 0)
        return 5;
    s_fd[h] = fd;
    s_path[h] = path;
    s_wrote[h] = false;
    *handle = (int16_t)h;
    return 0;
}

static int fd_of(int16_t h)
{
    return h >= 0 && h < NHANDLES ? s_fd[h] : -1;
}

extern "C" int dos_close(int16_t handle)
{
    int fd = fd_of(handle);
    if (fd < 0)
        return 6;
    if (handle >= 5 && s_in_mem[handle]) {
        s_in_mem[handle] = false;
        s_mem[handle].clear();
    } else if (handle >= 5) {
        close(fd);
        if (s_wrote[handle])
            keep_save(s_path[handle]);
    }
    s_fd[handle] = handle < 3 ? handle : -1;
    return 0;
}

extern "C" int dos_read(int16_t handle, void *buf, uint16_t n, uint16_t *got)
{
    int fd = fd_of(handle);
    if (fd < 0)
        return 6;
    if (handle >= 5 && s_in_mem[handle]) {
        uint32_t left = (uint32_t)s_mem[handle].size() - s_mem_pos[handle];
        uint16_t k = left < n ? (uint16_t)left : n;
        memcpy(buf, s_mem[handle].data() + s_mem_pos[handle], k);
        s_mem_pos[handle] += k;
        *got = k;
        return 0;
    }
    ssize_t r = handle == 0 ? 0 : read(fd, buf, n);
    if (r < 0)
        return 5;
    *got = (uint16_t)r;
    return 0;
}

extern "C" int dos_write(int16_t handle, const void *buf, uint16_t n, uint16_t *done)
{
    int fd = fd_of(handle);
    if (fd < 0)
        return 6;
    if (handle >= 5 && s_in_mem[handle])
        return 5; /* a served map is read only */
    ssize_t r = n ? write(fd, buf, n) : 0;
    if (r < 0)
        return 5;
    if (handle == 1 || handle == 2)
        log_game_output(buf, n); /* an error's text, which the original left on the DOS screen */
    if (handle >= 5)
        s_wrote[handle] = true;
    if (n == 0 && handle >= 5) { /* a write of 0 bytes truncates the file there */
        int t = ftruncate(fd, lseek(fd, 0, SEEK_CUR));
        (void)t; /* the write reports its 0 bytes either way, as before */
    }
    *done = (uint16_t)r;
    return 0;
}

extern "C" int dos_seek(int16_t handle, int32_t off, int whence, int32_t *pos)
{
    int fd = fd_of(handle);
    if (fd < 0)
        return 6;
    if (handle >= 5 && s_in_mem[handle]) {
        int64_t base = whence == 0 ? 0
            : whence == 1          ? (int64_t)s_mem_pos[handle]
                                   : (int64_t)s_mem[handle].size();
        if (base + off < 0)
            return 0x19;
        s_mem_pos[handle] = (uint32_t)std::min<int64_t>(base + off, (int64_t)s_mem[handle].size());
        *pos = (int32_t)(base + off);
        return 0;
    }
    off_t r = lseek(fd, off, whence == 0 ? SEEK_SET : whence == 1 ? SEEK_CUR : SEEK_END);
    if (r < 0)
        return 0x19;
    *pos = (int32_t)r;
    return 0;
}

/* fresh renamed over path at once (Windows' rename does not replace a file: MoveFileEx does) */
static bool replace_file(const std::string &fresh, const std::string &path)
{
    listings_drop();
#ifdef _WIN32
    return MoveFileExA(fresh.c_str(), path.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH) != 0;
#else
    return rename(fresh.c_str(), path.c_str()) == 0;
#endif
}

bool dos_read_whole(const char *name, std::vector<uint8_t> &out)
{
    std::string path = find_read(base_name(name));
    FILE *f = path.empty() ? nullptr : fopen(path.c_str(), "rb");
    if (!f)
        return false;
    out.clear();
    char buf[8192];
    size_t k;
    while ((k = fread(buf, 1, sizeof buf, f)) > 0)
        out.insert(out.end(), buf, buf + k);
    bool ok = !ferror(f);
    fclose(f);
    return ok;
}

bool dos_file_time(const char *name, int64_t *when)
{
    std::string path = find_read(base_name(name));
    struct stat st;
    if (path.empty() || stat(path.c_str(), &st) != 0)
        return false;
    *when = (int64_t)st.st_mtime;
    return true;
}

int dos_replace(const char *name, const void *data, size_t len, int keep)
{
    std::string b = base_name(name), path = find_in(s_write_dir, b);
    if (path.empty())
        path = s_write_dir + "/" + upper(b);
    std::string fresh = path + ".new";
    FILE *f = fopen(fresh.c_str(), "wb");
    if (!f)
        return 5;
    bool ok = fwrite(data, 1, len, f) == len;
    ok = fclose(f) == 0 && ok;
    if (!ok || !replace_file(fresh, path)) {
        unlink(fresh.c_str());
        listings_drop();
        return 5;
    }
    if (keep)
        keep_save(path);
    return 0;
}

extern "C" int dos_has_file(const char *name)
{
    return !find_read(base_name(name)).empty();
}

extern "C" int dos_delete(const char *name)
{
    std::string path = find_in(s_write_dir, base_name(name));
    if (path.empty())
        return find_read(base_name(name)).empty() ? 2 : 5; /* the original's files stay */
    listings_drop();
    return unlink(path.c_str()) == 0 ? 0 : 5;
}

static bool wild_match(const char *pat, const char *s)
{
    if (!*pat)
        return !*s;
    if (*pat == '*')
        return wild_match(pat + 1, s) || (*s && wild_match(pat, s + 1));
    if (*s && (*pat == '?' || toupper((unsigned char)*pat) == toupper((unsigned char)*s)))
        return wild_match(pat + 1, s + 1);
    return false;
}

/* the matches of pattern no longer than longest */
static std::vector<std::string> list_names(const char *pattern, size_t longest)
{
    std::string pat = base_name(pattern);
    if (pat == "*.*")
        pat = "*";
    std::vector<std::string> names;
    for (const std::string &dir : read_dirs()) {
        DIR *d = opendir(dir.c_str());
        if (!d)
            continue;
        while (struct dirent *e = readdir(d)) {
            std::string n = upper(e->d_name);
            /* a map's .MPX is listed as the .MP the game names it (mpx.h) */
            if (n.size() > 4 && n.compare(n.size() - 4, 4, ".MPX") == 0
                && !wild_match(pat.c_str(), n.c_str()))
                n.pop_back();
            if (n.size() <= longest && n[0] != '.' && wild_match(pat.c_str(), n.c_str())
                && std::find(names.begin(), names.end(), n) == names.end())
                names.push_back(n);
        }
        closedir(d);
    }
    std::sort(names.begin(), names.end());
    return names;
}

std::vector<std::string> dos_list(const char *pattern)
{
    return list_names(pattern, DOS_NAME_MAX - 1);
}

extern "C" int dos_find(const char *pattern, int *index, char name[13], uint32_t *size)
{
    std::vector<std::string> names = list_names(pattern, 12);
    if (*index >= (int)names.size())
        return 0x12; /* no more files */
    const std::string &n = names[(*index)++];
    snprintf(name, 13, "%s", n.c_str());
    std::string path = find_read(n);
    struct stat st;
    *size = stat(path.c_str(), &st) == 0 ? (uint32_t)st.st_size : 0;
    return 0;
}
