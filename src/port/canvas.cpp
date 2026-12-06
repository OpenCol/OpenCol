/* canvas.cpp -- the wide view's screens (canvas.h, docs/resolution-plan.md). */
#define MSC_IMPL /* the native C library, not the game's */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <vector>
#ifndef _WIN32
#include <signal.h>
#include <sys/mman.h>
#include <execinfo.h>
#include <unistd.h>
#endif
#include "port.h"
#include "gfx/gfx.h"
#include "lib/lib.h"
#include "ui/ui.h"
#include "view/view.h"
#include "canvas.h"
#include "debug_env.h"
#include "log.h"

/* the screen port's, the Europe (background) port's, the selftest's (N_OWN); then two over
 * another's pixels (canvas_wrap) */
enum { N_CANVAS = 5, N_OWN = 3 };
static Canvas s_canvas[N_CANVAS];
static std::vector<uint8_t> s_pixels[N_CANVAS];
static Canvas s_front;
static std::vector<uint8_t> s_front_pixels;
static std::vector<uint8_t> s_screen_tags, s_front_tags; /* what drew each pixel (canvas.h) */
static int s_layer = LAYER_NONE;
struct SavedUnder { /* a menu or popup open on the screen: its rectangle, and the tags under it */
    int x, y, w, h;
    std::vector<uint8_t> tags;
};
static std::vector<SavedUnder> s_saved;
static int s_w, s_h;
static bool s_lines;             /* fit: the canvas is the window divided by the UI scale */
static int s_scale = 2;          /* the UI scale: the window's points to a game pixel */
enum { FIT_ROWS = 360 };         /* filling the window, no scale chosen: the display's game rows, at least */
static bool s_scale_chosen;      /* by the player (OPENCOL.INI, --scale, OPENCOL_SCALE), else the display's */
static bool s_tall;              /* --aspect 4:3 */
static bool s_pages_over = true; /* pages over the map */
static bool s_map;
static int s_cw, s_ch;     /* the canvases' size, once made */
static bool s_ports_known; /* game_main made the original's ports */
static int s_pages;        /* PageScopes open */
static struct {            /* a new screen setting, for the map's safe point */
    bool on;
    int w, h;   /* 0 x 0: the original's; w -1: the window's shape */
    bool lines; /* the width follows the window from then on */
} s_pending;

int display_fit_canvas(int *w, int *h);      /* the backend's (sdl.cpp, headless.cpp): 0 if no window */
static DosPort s_page_screen, s_page_europe; /* the original's records, for page mode */
static DosPort s_map_screen, s_map_europe;   /* the canvases' */

Canvas *canvas_of(const DosPort &p)
{
    if (!port_is_canvas(p))
        return nullptr;
    unsigned i = (unsigned)(p.bits.off - CANVAS_OFF) >> 4;
    return i < N_CANVAS && s_canvas[i].px ? &s_canvas[i] : nullptr;
}

uint8_t *canvas_stage_mem(void)
{
    return g_mem + ((uint32_t)STAGE_SEG << 4);
}

Canvas *canvas_front(void)
{
    return s_front.px ? &s_front : nullptr;
}

/* ---------------------------------------------------------------- the trap */

#ifndef _WIN32
static void trap_handler(int sig, siginfo_t *si, void *)
{
    uint8_t *a = (uint8_t *)si->si_addr;
    if (a >= g_mem + 0x100000 && a < g_mem + 0x110000) {
        static const char msg[] = "opencol: a canvas was addressed by its segment (canvas.h); the callers:\n";
        ssize_t w = write(2, msg, sizeof msg - 1);
        (void)w; /* a signal handler has nowhere to report a failed write */
        void *frames[48];
        int n = backtrace(frames, 48);
        backtrace_symbols_fd(frames, n, 2);
    }
    signal(sig, SIG_DFL);
    raise(sig);
}

static void trap_arm(void)
{
    if (!debug_env(ENV_OPENCOL_CANVAS_TRAP))
        return;
    long page = sysconf(_SC_PAGESIZE);
    uintptr_t lo = ((uintptr_t)(g_mem + 0x100000) + page - 1) & ~(uintptr_t)(page - 1);
    uintptr_t hi = (uintptr_t)(g_mem + 0x110000) & ~(uintptr_t)(page - 1);
    if (hi <= lo || mprotect((void *)lo, hi - lo, PROT_NONE) != 0) {
        log_msg(LOG_WARN, "OPENCOL_CANVAS_TRAP: the HMA cannot be protected");
        return;
    }
    struct sigaction sa;
    memset(&sa, 0, sizeof sa);
    sa.sa_sigaction = trap_handler;
    sa.sa_flags = SA_SIGINFO;
    sigaction(SIGSEGV, &sa, nullptr);
    sigaction(SIGBUS, &sa, nullptr);
}
#else
static void trap_arm(void) {}
#endif

/* ---------------------------------------------------------------- the wide view */

void wide_configure(int w, int h)
{
    s_lines = w == -1;
    if (s_lines) { /* fit: the window decides (wide_w, wide_h) */
        s_w = s_h = -1;
        return;
    }
    if (h <= 0 || w <= 0) {
        s_w = s_h = 0;
        return;
    }
    s_w = w < 320 ? 320 : w;
    s_h = h < 200 ? 200 : h;
}

void display_set_scale(int k)
{
    s_scale = k < 1 ? 1 : k > 16 ? 16 : k;
    s_scale_chosen = true;
}

bool display_scale_chosen(void)
{
    return s_scale_chosen;
}

void display_fit_scale(int usable_w, int usable_h)
{
    int cw, ch;
    bool fit;
    screen_current(&cw, &ch, &fit);
    if (s_scale_chosen || usable_w <= 0 || usable_h <= 0)
        return;
    if (fit) { /* the window decides how much map: game pixels about 360 rows of the display */
        int k = usable_h / display_height(FIT_ROWS);
        s_scale = k < 1 ? 1 : k > 6 ? 6 : k;
        return;
    }
    if (!ch)
        cw = 320, ch = 200;
    /* (room for the window's title bar and borders, which the window's size does not count) */
    int kw = (usable_w - 32) / cw, kh = (usable_h - 48) / display_height(ch), k = kw < kh ? kw : kh;
    s_scale = k < 1 ? 1 : k > 6 ? 6 : k; /* (the UI Scale menu's 1x to 6x) */
}

int display_scale(void)
{
    return s_scale;
}

/* fit, not yet sized: the window's size divided by the UI scale (640 x 400 before a window) */
static void resolve_fit(void)
{
    if (s_w != -1)
        return;
    int w = 640, h = 400;
    display_fit_canvas(&w, &h);
    s_w = w < 320 ? 320 : w;
    s_h = h < 200 ? 200 : h;
}

void display_set_tall_pixels(bool on)
{
    s_tall = on;
}

static bool s_stretch; /* the picture enlarged to fill the window, past the UI scale */

void display_set_stretch(bool on)
{
    s_stretch = on;
}

bool display_stretch(void)
{
    return s_stretch;
}

int display_height(int h)
{
    return s_tall ? h * 6 / 5 : h;
}

bool wide_on(void)
{
    return s_h != 0;
}

int wide_w(void)
{
    resolve_fit();
    return s_w ? s_w : 320;
}

int wide_h(void)
{
    resolve_fit();
    return s_h ? s_h : 200;
}

bool screen_is_map(void)
{
    return s_map;
}

static void make_canvas(int i, DosPort *rec, int w, int h)
{
    s_pixels[i].assign((size_t)w * h, 0);
    s_canvas[i].w = w;
    s_canvas[i].h = h;
    s_canvas[i].px = s_pixels[i].data();
    rec->w = (int16_t)w;
    rec->h = (int16_t)h;
    rec->bits.seg = CANVAS_SEG;
    rec->bits.off = (uint16_t)(CANVAS_OFF + 0x10 * i);
}

bool canvas_wrap(DosPort *rec, uint8_t *px, int w, int h)
{
    for (int i = N_OWN; i < N_CANVAS; i++)
        if (!s_canvas[i].px) {
            s_canvas[i].w = w;
            s_canvas[i].h = h;
            s_canvas[i].px = px;
            rec->w = (int16_t)w;
            rec->h = (int16_t)h;
            rec->bits.seg = CANVAS_SEG;
            rec->bits.off = (uint16_t)(CANVAS_OFF + 0x10 * i);
            return true;
        }
    return false;
}

void canvas_unwrap(const DosPort &rec)
{
    Canvas *c = canvas_of(rec);
    if (c && c >= &s_canvas[N_OWN])
        c->px = nullptr;
}

void wide_ports_created(void)
{
    s_page_screen = g_screen_port;
    s_page_europe = g_europe_port;
    s_ports_known = true;
}

void cursor_mode_change(bool to_map); /* machine.cpp */

void wide_restart(void)
{
    if (s_map)
        cursor_mode_change(false);
    s_map = false;
    s_pages = 0;
    s_ports_known = false;
    s_saved.clear();
}

/* the canvases at the configured size (made, or made again, before map mode) */
static void ensure_canvases(void)
{
    s_w = wide_w();
    if (s_cw == s_w && s_ch == s_h)
        return;
    if (!s_cw)
        trap_arm();
    make_canvas(0, &s_map_screen, s_w, s_h);
    make_canvas(1, &s_map_europe, s_w, s_h);
    s_screen_tags.assign((size_t)s_w * s_h, TAG_GAME);
    s_canvas[0].tag = s_screen_tags.data();
    s_saved.clear();
    s_front_pixels.assign((size_t)s_w * s_h, 0);
    s_front_tags.assign((size_t)s_w * s_h, TAG_GAME);
    s_front.w = s_w;
    s_front.h = s_h;
    s_front.px = s_front_pixels.data();
    s_front.tag = s_front_tags.data();
    s_cw = s_w;
    s_ch = s_h;
}

void page_depth(int d)
{
    s_pages += d;
}

void cursor_mode_change(bool to_map); /* machine.cpp */

/* the menu bar's right-aligned titles (menu_add_submenu's `right`, placed once from the
 * screen's width then): kept at the right edge of the screen in either mode */
static void menu_right_align(int from_w, int to_w)
{
    Menu *m = (Menu *)(void *)g_menu;
    if (!m || from_w == to_w)
        return;
    for (MenuSub *s = m->subs; s; s = s->next)
        if (s->x + s->w + m->title_gap == from_w)
            s->x = (int16_t)(to_w - m->title_gap - s->w);
}

static int selftest(long ops);

/* The VIEW menu names its four zoom levels by the original screen's squares ("Zoom Level 120 x 96"
 * ... "15 x 12", MENU.TXT's items 38 to 41). In the wide view they name the canvas's, in a
 * buffer of the menu's own memory made once per menu; back in the original's screen, its words. */
static struct {
    void *menu;
    int w, h;
    uint32_t orig[4];
    char *buf[4];
} s_zl;

/* The labels' snprintfs cut what does not fit, as they are meant to (a label goes into a 32-byte
 * buffer): GCC's -Wformat-truncation takes that for a mistake. */
#if defined(__GNUC__) && !defined(__clang__)
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wformat-truncation"
#endif
static void zoom_labels(void)
{
    Menu *m = (Menu *)(void *)g_menu;
    int w = wide_on() ? wide_w() : 0, h = wide_on() ? s_h : 0;
    if (!m)
        return;
    if ((void *)m != s_zl.menu) {
        if (!w)
            return; /* the original's labels, as the menu was made */
        s_zl = {};
        s_zl.menu = m;
    } else if (s_zl.w == w && s_zl.h == h)
        return;
    s_zl.w = w;
    s_zl.h = h;
    for (MenuSub *sub = m->subs; sub; sub = sub->next) {
        if (sub->id != 2) /* VIEW */
            continue;
        /* the labels keep the dropdown's width (its saved-under area, a memory request of the
         * original's, depends on it): "Zoom Level ..." where all four fit, else "Zoom ..." */
        char text[2][4][32];
        bool fits = true;
        for (MenuItem *it = sub->items; it; it = it->next) {
            if (it->id < 38 || it->id > 41)
                continue;
            int k = it->id - 38, tile = 16 >> (3 - k);
            char cols[8], rows[8]; /* '#' pads to three figures, as MENU.TXT's "#60 x 48" */
            snprintf(cols, sizeof cols, "%s%d", (w - 80) / tile < 100 ? "#" : "", (w - 80) / tile);
            snprintf(rows, sizeof rows, "%d", (h - 8) / tile);
            snprintf(text[0][k], 32, "Zoom Level %s x %s", cols, rows);
            snprintf(text[1][k], 32, "Zoom %s x %s", cols, rows);
            if (w && menu_text_width(&m->drop, text[0][k]) + m->item_pad * 2 > sub->drop_w)
                fits = false;
        }
        for (MenuItem *it = sub->items; it; it = it->next) {
            if (it->id < 38 || it->id > 41)
                continue;
            int k = it->id - 38;
            if (!s_zl.orig[k])
                s_zl.orig[k] = it->text.value();
            if (!w) {
                it->text.off = (uint16_t)s_zl.orig[k];
                it->text.seg = (uint16_t)(s_zl.orig[k] >> 16);
                continue;
            }
            if (!s_zl.buf[k])
                s_zl.buf[k] = (char *)heap_get(32L, (Arena *)(m->arena));
            if (!s_zl.buf[k])
                continue;
            strcpy(s_zl.buf[k], text[fits ? 0 : 1][k]);
            it->text = s_zl.buf[k];
        }
    }
}
#if defined(__GNUC__) && !defined(__clang__)
#pragma GCC diagnostic pop
#endif

void screen_mode_map(void)
{
    zoom_labels();
    if (!wide_on() || s_map || !s_ports_known)
        return;
    ensure_canvases();
    if (const char *t = debug_env(ENV_OPENCOL_CANVAS_SELFTEST))
        exit(selftest(atol(t) > 0 ? atol(t) : 100000));
    cursor_mode_change(true);
    g_screen_port = s_map_screen;
    g_europe_port = s_map_europe;
    s_map = true;
    g_view_pw = LAYOUT_R(0xf0); /* the map's pixels, as allocate_map_memory sets them */
    g_view_ph = LAYOUT_B(0xc0);
    menu_right_align(0x140, s_w);
    mouse_screen_init();
}

void screen_mode_page(void)
{
    if (!s_map)
        return;
    g_screen_port = s_page_screen;
    g_europe_port = s_page_europe;
    s_map = false;
    g_view_pw = LAYOUT_R(0xf0);
    g_view_ph = LAYOUT_B(0xc0);
    menu_right_align(s_w, 0x140);
    cursor_mode_change(false);
    mouse_screen_init();
}

/* ---------------------------------------------------------------- the operations */

/* a port's pixel (x, y) as a native address, flat: a canvas's, or a DOS port's at its linear
 * address (the original's normalized pointers named the same bytes) */
static uint8_t *flat(const DosPort &p, int x, int y)
{
    if (Canvas *c = canvas_of(p))
        return c->px + (ptrdiff_t)y * c->w + x;
    return g_mem + ((uint32_t)p.bits.seg << 4) + p.bits.off + (int32_t)y * p.w + x;
}

/* clip a rectangle to a port: false if nothing is left */
static bool clip(const DosPort &p, int &x, int &y, int &w, int &h)
{
    if (x < 0)
        w += x, x = 0;
    if (y < 0)
        h += y, y = 0;
    if (x + w > p.w)
        w = p.w - x;
    if (y + h > p.h)
        h = p.h - y;
    return w > 0 && h > 0;
}

/* ---------------------------------------------------------------- what drew each pixel */

int canvas_layer(int layer)
{
    int was = s_layer;
    s_layer = layer;
    return was;
}

static int tag_now(void)
{
    return s_layer != LAYER_NONE ? s_layer : s_saved.empty() ? TAG_GAME : TAG_UI;
}

/* the tags of a rectangle already clipped to the port, as now in force */
static void tag_rect(const DosPort &p, int x, int y, int w, int h)
{
    Canvas *c = canvas_of(p);
    int t = tag_now();
    if (!c || !c->tag || t == LAYER_KEEP)
        return;
    for (int r = 0; r < h; r++)
        memset(c->tag + (size_t)(y + r) * c->w + x, t, (size_t)w);
}

void canvas_tag_changed(Canvas *c, int y, int xa, int xb, const uint8_t *drawn)
{
    int t = tag_now();
    if (!c->tag || t == LAYER_KEEP)
        return;
    const uint8_t *was = c->px + (size_t)y * c->w;
    uint8_t *tag = c->tag + (size_t)y * c->w;
    for (int x = xa; x < xb; x++)
        if (drawn[x - xa] != was[x])
            tag[x] = (uint8_t)t;
}

/* the screen's rectangle as a canvas with tags names it, clipped; nullptr if none */
static Canvas *tagged(const DosPort *port, int &x, int &y, int &w, int &h)
{
    Canvas *c = port ? canvas_of(*port) : nullptr;
    if (!c || !c->tag || !clip(*port, x, y, w, h))
        return nullptr;
    return c;
}

void canvas_saved_under(const DosPort *port, int x, int y, int w, int h)
{
    Canvas *c = tagged(port, x, y, w, h);
    if (!c)
        return;
    SavedUnder s = {x, y, w, h, std::vector<uint8_t>((size_t)w * h)};
    for (int r = 0; r < h; r++)
        memcpy(&s.tags[(size_t)r * w], c->tag + (size_t)(y + r) * c->w + x, (size_t)w);
    s_saved.push_back(std::move(s));
}

CanvasRestore::CanvasRestore(const DosPort *port, int x, int y, int w, int h) : was(canvas_layer(LAYER_KEEP))
{
    Canvas *c = tagged(port, x, y, w, h);
    if (!c)
        return;
    for (size_t i = s_saved.size(); i-- > 0;) {
        const SavedUnder &s = s_saved[i];
        if (s.x == x && s.y == y && s.w == w && s.h == h) {
            for (int r = 0; r < h; r++)
                memcpy(c->tag + (size_t)(y + r) * c->w + x, &s.tags[(size_t)r * w], (size_t)w);
            s_saved.resize(i); /* (with any opened over it and never restored) */
            return;
        }
    }
}

CanvasRestore::~CanvasRestore()
{
    canvas_layer(was);
}

int canvas_open_under(void)
{
    return (int)s_saved.size();
}

static void (*s_front_watch)(void);
static unsigned s_front_gen;

unsigned canvas_front_gen(void)
{
    return s_front_gen;
}

void canvas_front_watch(void (*fn)(void))
{
    s_front_watch = fn;
}

const uint8_t *canvas_front_tags(void)
{
    return s_front.px ? s_front.tag : nullptr;
}

/* ---------------------------------------------------------------- the operations, drawn */

void canvas_to_front(const DosPort &src, int sx, int sy, int dx, int dy, int w, int h)
{
    if (!s_front.px)
        return;
    /* the source and the front clipped together */
    if (sx < 0)
        dx -= sx, w += sx, sx = 0;
    if (sy < 0)
        dy -= sy, h += sy, sy = 0;
    if (dx < 0)
        sx -= dx, w += dx, dx = 0;
    if (dy < 0)
        sy -= dy, h += dy, dy = 0;
    if (sx + w > src.w)
        w = src.w - sx;
    if (sy + h > src.h)
        h = src.h - sy;
    if (dx + w > s_front.w)
        w = s_front.w - dx;
    if (dy + h > s_front.h)
        h = s_front.h - dy;
    if (w <= 0 || h <= 0) /* off the screen (the original wrote past A000's 64000) */
        return;
    for (int r = 0; r < h; r++)
        memcpy(s_front.px + (size_t)(dy + r) * s_front.w + dx, flat(src, sx, sy + r), w);
    const Canvas *c = canvas_of(src);
    for (int r = 0; r < h; r++) {
        uint8_t *t = s_front.tag + (size_t)(dy + r) * s_front.w + dx;
        if (c && c->tag)
            memcpy(t, c->tag + (size_t)(sy + r) * c->w + sx, w);
        else
            memset(t, TAG_GAME, w);
    }
    s_front_gen++;
    if (s_front_watch)
        s_front_watch();
}

int16_t canvas_fill_rect(int16_t x, int16_t y, int16_t w, const DosPort &port, int16_t h, char color)
{
    int X = x, Y = y, W = w, H = h;
    if (!clip(port, X, Y, W, H))
        return 1;
    for (int r = 0; r < H; r++)
        memset(flat(port, X, Y + r), (uint8_t)color, W);
    tag_rect(port, X, Y, W, H);
    return 1;
}

int16_t canvas_blit(int16_t sx, int16_t sy, int16_t dx, const DosPort &src, const DosPort &dst, int16_t dy,
                    int16_t w, int16_t h)
{
    if (src.bits.value() == 0 || dst.bits.value() == 0)
        return 0;
    int SX = sx, SY = sy, DX = dx, DY = dy, W = w, H = h;
    /* the original does not clip; a canvas is clipped, both sides together */
    if (SX < 0)
        DX -= SX, W += SX, SX = 0;
    if (SY < 0)
        DY -= SY, H += SY, SY = 0;
    if (DX < 0)
        SX -= DX, W += DX, DX = 0;
    if (DY < 0)
        SY -= DY, H += DY, DY = 0;
    if (SX + W > src.w)
        W = src.w - SX;
    if (SY + H > src.h)
        H = src.h - SY;
    if (DX + W > dst.w)
        W = dst.w - DX;
    if (DY + H > dst.h)
        H = dst.h - DY;
    if (W <= 0 || H <= 0)
        return 1;
    /* the original's order: rows from the top, each by words from the left (each word read
     * whole, then written), the odd byte last; an overlap of a port with itself smears as it did */
    for (int r = 0; r < H; r++) {
        uint8_t *d = flat(dst, DX, DY + r);
        const uint8_t *s = flat(src, SX, SY + r);
        int i = 0;
        for (; i + 1 < W; i += 2) {
            uint8_t lo = s[i], hi = s[i + 1];
            d[i] = lo;
            d[i + 1] = hi;
        }
        if (i < W)
            d[i] = s[i];
    }
    tag_rect(dst, DX, DY, W, H);
    return 1;
}

void canvas_hline(int16_t x0, int16_t x1, int16_t y, const DosPort &port, char color)
{
    if (y < 0 || y >= port.h)
        return;
    int a = x0 < 0 ? 0 : x0, b = x1 > port.w - 1 ? port.w - 1 : x1;
    if (b >= a) {
        memset(flat(port, a, y), (uint8_t)color, b - a + 1);
        tag_rect(port, a, y, b - a + 1, 1);
    }
}

void canvas_vline(int16_t x, int16_t y0, int16_t y1, const DosPort &port, char color)
{
    if (x < 0 || x >= port.w)
        return;
    int a = y0 < 0 ? 0 : y0, b = y1 > port.h - 1 ? port.h - 1 : y1;
    for (int y = a; y <= b; y++)
        *flat(port, x, y) = (uint8_t)color;
    if (b >= a)
        tag_rect(port, x, a, 1, b - a + 1);
}

int16_t canvas_replace_colour(int16_t x, int16_t y, int16_t w, const DosPort &port, int16_t h, char from,
                              char to)
{
    int X = x, Y = y, W = w, H = h;
    if (!clip(port, X, Y, W, H))
        return 1;
    Canvas *c = canvas_of(port);
    int t = tag_now();
    for (int r = 0; r < H; r++) {
        uint8_t *p = flat(port, X, Y + r);
        uint8_t *tag = c && c->tag && t != LAYER_KEEP ? c->tag + (size_t)(Y + r) * c->w + X : nullptr;
        for (int i = 0; i < W; i++)
            if (p[i] == (uint8_t)from) {
                p[i] = (uint8_t)to;
                if (tag)
                    tag[i] = (uint8_t)t;
            }
    }
    return 1;
}

char *canvas_row_buffer(void)
{
    return (char *)canvas_stage_mem();
}

char *canvas_row_out(const DosPort &port, int16_t x, int16_t y, int16_t w)
{
    int X = x, Y = y, W = w, H = 1;
    memset(canvas_stage_mem(), 0, w > 0 ? w : 0);
    if (clip(port, X, Y, W, H))
        memcpy(canvas_stage_mem() + (X - x), flat(port, X, Y), W);
    return canvas_row_buffer();
}

void canvas_row_in(const DosPort &port, int16_t x, int16_t y, int16_t w)
{
    int X = x, Y = y, W = w, H = 1;
    if (clip(port, X, Y, W, H)) {
        if (Canvas *c = canvas_of(port))
            canvas_tag_changed(c, Y, X, X + W, canvas_stage_mem() + (X - x));
        memcpy(flat(port, X, Y), canvas_stage_mem() + (X - x), W);
    }
}

void canvas_unsupported(const char *what)
{
    static std::vector<const char *> said;
    for (const char *s : said)
        if (s == what)
            return;
    said.push_back(what);
    fprintf(stderr, "opencol: %s on a canvas is not supported; skipped. Callers:", what);
    mem_callers(stderr, 1, 6);
    fprintf(stderr, "\n");
}

void display_frame(const uint8_t **px, int *w, int *h)
{
    if (s_map && s_front.px) {
        *px = s_front.px;
        *w = s_front.w;
        *h = s_front.h;
    } else {
        *px = g_mem + 0xa0000;
        *w = 320;
        *h = 200;
    }
}

int16_t screen_w(void)
{
    return g_screen_port.w;
}

int16_t screen_h(void)
{
    return g_screen_port.h;
}

void display_write_ppm(const char *path)
{
    FILE *f = fopen(path, "wb");
    if (!f)
        return;
    const uint8_t *dac = platform_dac(), *px;
    int w, h;
    display_frame(&px, &w, &h);
    fprintf(f, "P6\n%d %d\n255\n", w, h);
    std::vector<uint8_t> row((size_t)w * 3);
    for (int y = 0; y < h; y++) {
        for (int x = 0; x < w; x++) {
            const uint8_t *c = dac + 3 * px[(size_t)y * w + x];
            for (int k = 0; k < 3; k++)
                row[3 * x + k] = (uint8_t)(c[k] << 2 | c[k] >> 4);
        }
        fwrite(row.data(), 1, row.size(), f);
    }
    fclose(f);
}

/* the tests' (tests/lockstep --wide): the wide view for a run through the library */
extern "C" void port_wide(int w, int h)
{
    wide_configure(w, h);
}

void classic_view(int16_t *x0, int16_t *y0, int16_t *x1, int16_t *y1)
{
    if (!wide_on() || g_redraw_mode != 0) { /* the classic game, or the colony's 5 x 5 */
        *x0 = g_view_x0;
        *y0 = g_view_y0;
        *x1 = g_view_x1;
        *y1 = g_view_y1;
        return;
    }
    int cols = 15 << g_zoom, rows = 12 << g_zoom;
    int vx = g_map_center_x - (cols >> 1), vy = g_map_center_y - (rows >> 1);
    int mw = g_map_size.w, mh = g_map_size.h;
    vx = vx < 1 ? 1 : vx;
    vx = vx > mw - cols - 1 ? mw - cols - 1 : vx;
    vy = vy < 1 ? 1 : vy;
    vy = vy > mh - rows - 1 ? mh - rows - 1 : vy;
    if (mw - 2 < cols) {
        vx = 1;
        cols = mw - 2;
    }
    if (mh - 2 < rows) {
        vy = 1;
        rows = mh - 2;
    }
    *x0 = (int16_t)vx;
    *y0 = (int16_t)vy;
    *x1 = (int16_t)(cols + vx - 1);
    *y1 = (int16_t)(rows + vy - 1);
}

/* ---------------------------------------------------------------- the selftest
 *
 * docs/resolution-plan.md, proof 2: a canvas draws what a DOS port draws. OPENCOL_CANVAS_SELFTEST=N
 * (with the wide view, run when the map is first shown, so that the game's icons, tiles and fonts
 * are loaded) draws N random operations on the original's 320 x 200 screen port and on a 320 x 200
 * canvas, from the same random start, and compares every pixel after each; then exits, 0 if all
 * agree. The operations' arguments stay where the original's own calls keep them (blits and
 * colour replacement and tiles inside the port, lines that are not empty after clipping, text
 * whose row fits), the clipping ones also outside it. */

static uint32_t s_rng = 0x1994;

static int rnd(int lo, int hi)
{
    s_rng = s_rng * 1103515245u + 12345u;
    return lo + (int)((s_rng >> 8) % (uint32_t)(hi - lo + 1));
}

/* a sheet's icon count (its header's word at 4); an icon with no size is drawn as nothing */
static int icon_count(IconSheet__v2 *sheet)
{
    int n = *(int16_t *)((uint8_t *)sheet + 4);
    return n > 0 && n < 1024 ? n : 0;
}

static char s_last[160]; /* the last operation's arguments, for the report */

static int selftest(long ops)
{
    DosPort A = s_page_screen, E = s_page_europe, B;
    make_canvas(2, &B, 320, 200);
    uint8_t *a = g_mem + ((uint32_t)A.bits.seg << 4) + A.bits.off;
    uint8_t *e = g_mem + ((uint32_t)E.bits.seg << 4) + E.bits.off;
    uint8_t *b = s_canvas[2].px;
    for (int i = 0; i < 64000; i++) {
        a[i] = b[i] = (uint8_t)rnd(0, 255);
        e[i] = (uint8_t)rnd(0, 255);
    }
    IconSheet__v2 *sheets[2] = {(IconSheet__v2 *)(void *)g_icons, (IconSheet__v2 *)(void *)g_building_icons};
    int nicons[2] = {sheets[0] ? icon_count(sheets[0]) : 0, sheets[1] ? icon_count(sheets[1]) : 0};

    uint8_t *fonts[2] = {(uint8_t *)(void *)g_font, (uint8_t *)(void *)g_popup_font};
    char *tiles = (char *)(void *)g_terrain_tiles;
    DosPort *wood = g_wood_tile;
    static const char *kinds[] = {"fill_rect",
                                  "hline",
                                  "vline",
                                  "frame_rect",
                                  "blit from a DOS port",
                                  "blit within the port",
                                  "port_blit",
                                  "replace_colour",
                                  "buffer_put",
                                  "draw_icon",
                                  "draw_icon_under",
                                  "draw_icon_scaled",
                                  "draw_icon_scaled_under",
                                  "draw_icon_shadow",
                                  "tile_draw",
                                  "draw_text",
                                  "fill_rect_tiled",
                                  "swap_out_rect/swap_in_rect",
                                  "blit to a DOS port"};
    long counts[19] = {0};
    static uint8_t before_a[64000], before_b[64000];
    bool debug = debug_env(ENV_SELFTEST_DEBUG) != nullptr;
    for (long n = 0; n < ops; n++) {
        int k = rnd(0, 18);
        uint8_t back[2][32 * 32];
        if (debug) {
            memcpy(before_a, a, 64000);
            memcpy(before_b, b, 64000);
        }
        for (int side = 0; side < 2; side++) {
            DosPort P = side ? B : A;
            uint32_t keep = s_rng; /* both sides draw with the same arguments */
            switch (k) {
            case 0:
                fill_rect((int16_t)rnd(-40, 340), (int16_t)rnd(-40, 220), (int16_t)rnd(0, 120), P,
                          (int16_t)rnd(0, 120), (char)rnd(0, 255));
                break;
            case 1: {
                int y = rnd(-5, 205), x0 = rnd(-30, 319), x1 = rnd(x0 < 0 ? 0 : x0, 350);
                hline((int16_t)x0, (int16_t)x1, (int16_t)y, P, (char)rnd(0, 255));
                break;
            }
            case 2: {
                int x = rnd(-5, 325), y0 = rnd(-30, 199), y1 = rnd(y0 < 0 ? 0 : y0, 230);
                vline((int16_t)x, (int16_t)y0, (int16_t)y1, P, (char)rnd(0, 255));
                break;
            }
            case 3: {
                int x0 = rnd(0, 319), y0 = rnd(0, 199);
                frame_rect((int16_t)x0, (int16_t)y0, (int16_t)rnd(x0, 319), P, (int16_t)rnd(y0, 199),
                           (char)rnd(0, 255));
                break;
            }
            case 4:
            case 5:
            case 18: {
                int w = rnd(0, k == 18 ? 32 : 160), h = rnd(1, k == 18 ? 32 : 100);
                int sx = rnd(0, 320 - w), sy = rnd(0, 200 - h);
                int dx = rnd(0, (k == 18 ? 32 : 320) - w), dy = rnd(0, (k == 18 ? 32 : 200) - h);
                if (k == 4)
                    port_blit_xy((int16_t)sx, (int16_t)sy, (int16_t)dx, E, P, (int16_t)dy, (int16_t)w,
                                 (int16_t)h);
                else if (k == 5)
                    port_blit_xy((int16_t)sx, (int16_t)sy, (int16_t)dx, P, P, (int16_t)dy, (int16_t)w,
                                 (int16_t)h);
                else {
                    DosPort S = g_slide_port;
                    port_blit_xy((int16_t)sx, (int16_t)sy, (int16_t)dx, P, S, (int16_t)dy, (int16_t)w,
                                 (int16_t)h);
                    memcpy(back[side], g_mem + ((uint32_t)S.bits.seg << 4) + S.bits.off, 32 * 32);
                }
                break;
            }
            case 6: {
                int w = rnd(0, 200), h = rnd(1, 120), x = rnd(0, 320 - w), y = rnd(0, 200 - h);
                port_blit((int16_t)x, (int16_t)y, (int16_t)w, E, P, (int16_t)h);
                break;
            }
            case 7: {
                int w = rnd(1, 200), h = rnd(1, 120), x = rnd(0, 320 - w), y = rnd(0, 200 - h);
                replace_colour((int16_t)x, (int16_t)y, (int16_t)w, P, (int16_t)h, (char)rnd(0, 255),
                               (char)rnd(0, 255));
                break;
            }
            case 8:
                buffer_put((int16_t)rnd(0, 319), (int16_t)rnd(0, 199), (int16_t)rnd(0, 255), P);
                break;
            case 9:
            case 10:
            case 11:
            case 12:
            case 13: {
                int s = rnd(0, 1);
                if (!nicons[s])
                    break;
                int icon = rnd(0, nicons[s] - 1) | (rnd(0, 3) == 0 ? 0x8000 : 0);
                int x = rnd(-40, 330), y = rnd(-40, 210), scale = rnd(20, 100);
                snprintf(s_last, sizeof s_last, "sheet %d icon %d (w %d h %d) at %d, %d, scale %d", s, icon,
                         sheets[s]->icon[icon & 0x7fff].w, sheets[s]->icon[icon & 0x7fff].h, x, y, scale);
                if (k == 9)
                    draw_icon((int16_t)icon, sheets[s], &P, (int16_t)x, (int16_t)y);
                if (k == 10)
                    draw_icon_under((int16_t)icon, sheets[s], &P, (int16_t)x, (int16_t)y);
                if (k == 11)
                    draw_icon_scaled((int16_t)icon, sheets[s], &P, (int16_t)x, (int16_t)y, (int16_t)scale);
                if (k == 12)
                    draw_icon_scaled_under((int16_t)icon, sheets[s], &P, (int16_t)x, (int16_t)y,
                                           (int16_t)scale);
                if (k == 13)
                    draw_icon_shadow((int16_t)icon, sheets[s], &P, (int16_t)x, (int16_t)y, (char)rnd(0, 255));
                break;
            }
            case 14: {
                if (!tiles)
                    break;
                int t = rnd(0, 0x1f), which = rnd(0, 3), shift = rnd(1, 3); /* tiles do not clip */
                int x = which < 2 ? rnd(0, 304) : rnd(8, 311), y = which < 2 ? rnd(0, 184) : rnd(15, 199);
                if (which == 0)
                    tile_draw(tiles, (int16_t)t, &P, (int16_t)x, (int16_t)y);
                if (which == 1)
                    tile_draw_under(tiles, (int16_t)t, &P, (int16_t)x, (int16_t)y);
                if (which == 2)
                    tile_draw_small(tiles, (int16_t)t, &P, (int16_t)x, (int16_t)y, (int16_t)shift);
                if (which == 3)
                    tile_draw_small_under(tiles, (int16_t)t, &P, (int16_t)x, (int16_t)y, (int16_t)shift);
                break;
            }
            case 15: {
                uint8_t *font = fonts[rnd(0, 1)];
                if (!font)
                    break;
                char *s = (char *)canvas_stage_mem() + 0xff00; /* in DOS memory, as the game's strings */
                int len = rnd(1, 24), gap = rnd(0, 2);
                for (int i = 0; i < len; i++)
                    s[i] = (char)rnd(0x20, 0x7a);
                s[len] = 0;
                text_colors((int16_t)rnd(0, 255), (int16_t)rnd(0, 255), (int16_t)rnd(0, 255),
                            (int16_t)rnd(0, 255));
                int w = text_width((int16_t)gap, font, s);
                if (w >= 318)
                    break;
                draw_text(&P, (int16_t)rnd(0, 319 - w), (int16_t)rnd(-12, 205), font, s, (int16_t)gap);
                break;
            }
            case 16: {
                if (!wood)
                    break;
                int w = rnd(1, 200), h = rnd(1, 120), x = rnd(0, 320 - w), y = rnd(0, 200 - h);
                fill_rect_tiled(P, *wood, (int16_t)x, (int16_t)y, (int16_t)w, (int16_t)h, (int16_t)rnd(0, 40),
                                (int16_t)rnd(0, 40));
                break;
            }
            case 17: {
                int w = rnd(1, 120), h = rnd(1, 80), x = rnd(0, 320 - w), y = rnd(0, 200 - h);
                int slot = swap_out_rect(&P, (int16_t)x, (int16_t)y, (int16_t)w, (int16_t)h);
                fill_rect((int16_t)x, (int16_t)y, (int16_t)w, P, (int16_t)h, (char)rnd(0, 255));
                if (slot >= 0)
                    swap_in_rect(&P, (int16_t)slot, 0, (int16_t)x, (int16_t)y, (int16_t)w, (int16_t)h);
                break;
            }
            }
            if (!side)
                s_rng = keep;
        }
        counts[k]++;
        if (k == 18 && memcmp(back[0], back[1], sizeof back[0]) != 0) {
            fprintf(stderr, "canvas selftest: operation %ld (%s): what was read differs\n", n, kinds[k]);
            return 1;
        }
        for (int i = 0; i < 64000; i++)
            if (a[i] != b[i]) {
                fprintf(
                    stderr,
                    "canvas selftest: operation %ld (%s) differs at (%d, %d): %02x, the DOS port %02x%s%s\n",
                    n, kinds[k], i % 320, i / 320, b[i], a[i], k >= 9 && k <= 13 ? "; " : "",
                    k >= 9 && k <= 13 ? s_last : "");
                if (debug) {
                    int ax0 = 999, ay0 = 999, ax1 = -1, ay1 = -1, bx0 = 999, by0 = 999, bx1 = -1, by1 = -1,
                        na = 0, nb = 0;
                    for (int j = 0; j < 64000; j++) {
                        int jx = j % 320, jy = j / 320;
                        if (a[j] != before_a[j]) {
                            na++;
                            if (jx < ax0)
                                ax0 = jx;
                            if (jx > ax1)
                                ax1 = jx;
                            if (jy < ay0)
                                ay0 = jy;
                            if (jy > ay1)
                                ay1 = jy;
                        }
                        if (b[j] != before_b[j]) {
                            nb++;
                            if (jx < bx0)
                                bx0 = jx;
                            if (jx > bx1)
                                bx1 = jx;
                            if (jy < by0)
                                by0 = jy;
                            if (jy > by1)
                                by1 = jy;
                        }
                    }
                    fprintf(stderr,
                            "  the DOS port changed %d pixels in (%d,%d)-(%d,%d); the canvas %d in "
                            "(%d,%d)-(%d,%d)\n",
                            na, ax0, ay0, ax1, ay1, nb, bx0, by0, bx1, by1);
                }
                return 1;
            }
    }
    for (int k = 0; k < 19; k++)
        fprintf(stderr, "  %-28s %ld\n", kinds[k], counts[k]);
    fprintf(stderr,
            "canvas selftest: %ld operations of 19 kinds (%d + %d icons), the canvas and the DOS port"
            " agree at every pixel\n",
            ops, nicons[0], nicons[1]);
    return 0;
}

void wide_request_fit(int w, int h)
{
    if (!s_lines || !s_front.px)
        return;
    w = w < 320 ? 320 : w > 4096 ? 4096 : w;
    h = h < 200 ? 200 : h > 4096 ? 4096 : h;
    if (w != s_w || h != s_h)
        screen_request(w, h, true);
}

void screen_request(int w, int h, bool lines)
{
    s_pending.on = true;
    s_pending.w = w;
    s_pending.h = h;
    s_pending.lines = lines;
}

void screen_set_now(int w, int h, bool lines)
{
    s_pending.on = false;
    if (h == 0 && !lines) {
        s_w = s_h = 0;
        s_lines = false;
        return;
    }
    if (w == -1) { /* fit: the window's size divided by the UI scale */
        w = 640;
        h = 400;
        display_fit_canvas(&w, &h);
    }
    s_w = w < 320 ? 320 : w > 4096 ? 4096 : w;
    s_h = h < 200 ? 200 : h > 4096 ? 4096 : h;
    s_lines = lines;
}

/* the pending setting, now: the map screen is redrawn in it */
static void screen_apply(void)
{
    screen_mode_page();
    screen_set_now(s_pending.w, s_pending.h, s_pending.lines);
    main_screen_draw(); /* map mode again (or the original's screen), all of it, changing nothing */
    zoom_labels();
}

void wide_resize_point(void)
{
    if (!s_pending.on || s_pages > 0 || !s_ports_known)
        return;
    screen_apply();
}

/* the tests' (tests/lockstep --wide-switch): the setting at once, where a game's map is shown */
extern "C" void port_screen_switch(int w, int h)
{
    screen_request(w, h, false);
    if (s_pages == 0 && s_ports_known && g_game.game_in_progress && (void *)g_menu) /* the map screen's */
        screen_apply();
}

bool wide_view_has_margin(void)
{
    return s_map && (g_view_cols * g_tile_w < g_view_pw || g_view_rows * g_tile_h < g_view_ph);
}

void screen_current(int *w, int *h, bool *lines)
{
    if (s_pending.on) { /* chosen, for the map's safe point */
        *w = s_pending.h > 0 ? s_pending.w : 0;
        *h = s_pending.h > 0 ? s_pending.h : 0;
        *lines = s_pending.lines;
        return;
    }
    *w = wide_on() ? wide_w() : 0;
    *h = wide_on() ? s_h : 0;
    *lines = s_lines;
}

void display_set_pages_over_map(bool on)
{
    s_pages_over = on;
}

bool display_pages_over_map_setting(void)
{
    return s_pages_over;
}

bool display_pages_over_map(void)
{
    return s_pages_over && wide_on() && !s_map && s_cw > 0 && g_game.game_in_progress;
}
