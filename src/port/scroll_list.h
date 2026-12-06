/* scroll_list.h -- OpenCol's scrolling list: a window onto `count` rows of `row_h` pixels, moved
 * a pixel at a time, and the scroll bar beside it. The game has no such element
 * (docs/ui-kit.md, "Missing elements"): its long lists are paged. The bar is drawn from the game's
 * own pieces (frame_rect, fill_rect, a screen's colours), so it is not new art.
 *
 * The game's drawing does not clip to a part of the screen, so a list keeps the page as drawn
 * without its rows (scroll_list_keep), and each time it moves (scroll_list_draw) puts that back,
 * draws the rows that show at their pixel offsets, puts the page back over what spilled above and
 * below the rows' area, and draws the bar.
 *
 * Up/Down move the chosen row (or, without a cursor, the view a row), PgUp/PgDn a whole window,
 * Home/End to the ends; the wheel and a trackpad move the view by pixels (OPENCOL.INI's
 * list-wheel-pixels a notch, a trackpad's fractions too) and leave the choice; on the bar, a
 * click on an arrow moves a row and holding it scrolls on steadily, a pixel at a time; the track
 * moves a window, the thumb drags. The rows' own clicks stay the screen's (scroll_list_row_at). A
 * move glides over about 120 ms on the host's clock; without one (headless) it lands at once.
 * opencol only: no screen of the classic game uses it. */
#ifndef OPENCOL_SCROLL_LIST_H
#define OPENCOL_SCROLL_LIST_H

#include <stdint.h>
#include <string>
#include <vector>

struct ScrollList {
    int count;   /* the rows */
    int rows;    /* the rows the window shows */
    int x, y, w; /* the rows' area: its top left and width, the bar at its right edge, inside it */
    int row_h;   /* a row's height */
    int clip_h;  /* the area's height the rows draw in: rows * row_h, or less to leave a line below
                  * them to the page (a grid's bottom line) */
    int chosen;  /* the chosen row */
    bool cursor; /* a chosen row (a list); without, Up and Down move the view (a report) */
    int colour;  /* the bar's frame and thumb (the report's selection colour, 119) */
    int light;   /* its arrows and the thumb's edge (the report's OK, 146) */
    int dim;     /* an arrow the view cannot move by (the frame's colour) */
    int bar_w;   /* the bar's width: SCROLL_BAR_W, or less for a bar without arrows (a panel's) */
    /* the view: its top, in pixels from the first row's; where it is going, from where, since when */
    int pos, target, from;
    uint64_t since;
    /* the pointer, between turns */
    int grab;                  /* dragging the thumb: the pointer's offset into it; -1 not */
    int held;                  /* an arrow (-1, 1) or the track (-2, 2) held, 0 none */
    bool on_bar;               /* the button went down on the bar: its release is the list's too */
    uint64_t next;             /* when a held arrow starts scrolling on, a held track moves again */
    uint64_t last;             /* a held arrow's scroll: when it last moved the view */
    double carry;              /* its fraction of a pixel not moved yet; the wheel's too */
    std::vector<uint8_t> page; /* the page without its rows (scroll_list_keep) */
};

enum { SCROLL_BAR_W = 9 };
/* what scroll_list_input did */
enum { SCROLL_NONE = 0, SCROLL_MOVED = 1, SCROLL_KEY = 2, SCROLL_MOUSE = 4 };

void scroll_list_init(ScrollList *s, int count, int rows, int x, int y, int w, int row_h);
/* the count changed (a new sort, a filter): the view and the choice back at the top */
void scroll_list_set_count(ScrollList *s, int count);
/* the width the rows may use: w less the bar's, when there is a bar */
int scroll_list_text_w(const ScrollList *s);
/* the first row any of which shows */
int scroll_list_first(const ScrollList *s);
/* the row under the pointer, -1 for none (outside, below the last, or on the bar) */
int scroll_list_row_at(const ScrollList *s, int px, int py);
/* still gliding: the screen's loop runs on without waiting for the clock's tick */
bool scroll_list_moving(const ScrollList *s);
/* the page as now drawn, without its rows, kept for scroll_list_draw */
void scroll_list_keep(ScrollList *s);
/* the rows that show, each by row(i, y, ctx) with y its top on the screen, over the kept page, then
 * the bar; the screen still copies it to the display (screen_update) */
void scroll_list_draw(const ScrollList *s, void (*row)(int i, int y, void *ctx), void *ctx);
/* the wheel's turns since the last call, the view moved by them; whether it turned. For a list
 * that takes only the wheel (scroll_list_input takes it too) */
bool scroll_list_wheel(ScrollList *s);
/* the view where its glide is now, for a list that takes only the wheel; whether it moved */
bool scroll_list_glide(ScrollList *s);
/* one turn of the screen's loop, after poll_input: key (0 for none) and the pointer. Flags:
 * SCROLL_MOVED the view or the choice moved (the screen draws); SCROLL_KEY the key was the list's;
 * SCROLL_MOUSE the pointer's press, drag or release was the bar's (the screen ignores this turn's
 * click). */
int scroll_list_input(ScrollList *s, int key);

/* scroll_popup.cpp: a popup whose items scroll inside it, in place of pages with "(More)" items.
 * The caller makes p (popup_create, its title and text) with no items; it gets items[0..n) shown
 * `window` at a time, the popup laid out at that size (as wide as the widest item and the bar). Up,
 * Down, PgUp, PgDn, Home, End, the wheel and the bar move the chosen item and the view; the pointer
 * held over an item chooses it, its release there (or Enter, Space) takes it; Esc leaves. The item
 * taken, from 1, or 0 for none; open_on (from 1) chosen first. With n <= window it is the
 * popup's own Popup_exec with the items. The caller still deletes p (Popup_dtor). */
struct DosPopup;
int popup_scroll(DosPopup *p, const std::vector<std::string> &items, int window, int open_on);
/* the same with each item's own key (what Popup_item takes), grey ones (Popup_grey: faded, not
 * taken) and lit ones (Popup_hilite: the other text colour); `|` in a text puts what follows it at the
 * right, as the popup's own items. The key taken, or 0 for none (Esc; a click outside a popup with
 * flag 1). open_key: the item chosen first. With g_popup_help, F1 or a right click on an item takes
 * it and sets g_dialog_help_used, as the popup's own. */
struct PopupScrollItem {
    std::string text;
    int16_t key;
    bool grey;
    bool lit;
};
int popup_scroll_items(DosPopup *p, const std::vector<PopupScrollItem> &items, int window, int open_key);

#endif
