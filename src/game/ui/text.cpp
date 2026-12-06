/* ui/text.cpp -- building and drawing strings.
 *
 * From decomp/src/root_004b. */
#include "port.h"
#include "ui/ui.h"
#include "data/data.h"
#include "gfx/gfx.h"

void space_string(char *buf)
{
    strcat(buf, LIT(" "));
}

void spacer(char *buf, int16_t n)
{
    int16_t i;

    for (i = 0; i < n; i++)
        space_string(buf);
}

void comma_string(char *buf)
{
    strcat(buf, LIT(", "));
}

void colon_string(char *buf)
{
    strcat(buf, LIT(": "));
}

void period_string(char *buf)
{
    strcat(buf, LIT(".  "));
}

void percent_string(char *buf)
{
    strcat(buf, LIT("%"));
}

void open_string(char *buf)
{
    strcat(buf, LIT("("));
}

void close_string(char *buf)
{
    strcat(buf, LIT(")"));
}

void lbrace_string(char *buf)
{
    strcat(buf, LIT("{"));
}

void rbrace_string(char *buf)
{
    strcat(buf, LIT("}"));
}

void plus_string(char *buf)
{
    strcat(buf, LIT("+"));
}

void minus_string(char *buf)
{
    strcat(buf, LIT("-"));
}

void times_string(char *buf)
{
    strcat(buf, LIT("x"));
}

void say_string(char *buf, int16_t word)
{
    _fstrcat(buf, strings(word));
}

void say_string_hilite(char *buf, int16_t word)
{
    lbrace_string(buf);
    _fstrcat(buf, strings(word));
    rbrace_string(buf);
}

void say_number(char *s, int16_t number)
{
    DOS_LOCAL(char, buf, [0x14]);

    itoa(number, buf, 10);
    _fstrcat(s, buf);
}

void say_binary(char *s, int16_t number)
{
    DOS_LOCAL(char, buf, [0x14]);
    int16_t i;
    int16_t len;

    itoa(number, buf, 2);
    len = strlen(buf);
    for (i = 0; i < (int16_t)(8 - len); i++)
        _fstrcat(s, LIT("0"));
    _fstrcat(s, buf);
}

void say_long(char *s, int32_t number)
{
    DOS_LOCAL(char, buf, [0x14]);

    ltoa(number, buf, 10);
    _fstrcat(s, buf);
}

void say_bucks(char *s, int32_t number)
{
    say_long(s, number);
    _fstrcat(s, LIT("$"));
}

int16_t text_width_far(char *s)
{
    return text_width(0, g_font__far_void, s) - 1;
}

int16_t text_width_big(char *s)
{
    return text_width(0, g_popup_font__far_void, s) - 1;
}

int16_t draw_string_plain(char *s, int16_t x, int16_t y)
{
    text_colors(-1, g_colour_table__u8, 0, 0);
    return draw_text(&g_screen_port, x, y, (uint8_t *)(g_font__far_void), s, 0);
}

int16_t draw_string(char *s, int16_t x, int16_t y, int16_t color)
{
    int16_t c;
    int16_t xr;

    xr = x;
    c = color;
    if (0)
        xr = 0;
    text_colors(-1, c, c, c);
    return draw_text(&g_screen_port, xr, y, (uint8_t *)(g_font__far_void), s, 0);
}

int16_t draw_string_right(char *s, int16_t x, int16_t y, int16_t color)
{
    text_colors(-1, color, color, color);
    x -= text_width(0, g_font__far_void, s);
    draw_text(&g_screen_port, x, y, (uint8_t *)(g_font__far_void), s, 0);
    return x;
}

void draw_centered(char *s, int16_t x, int16_t w, int16_t y, int16_t color)
{
    int16_t left;

    left = ((w >> 1) - (text_width_far(s) >> 1)) + x;
    left = max(left, 0);
    draw_string(s, left, y, color);
}

void big_text_plain(char *s, int16_t x, int16_t y)
{
    text_colors(-1, g_colour_table__u8, g_colour_table[3], 0);
    draw_text(&g_screen_port, x, y, (uint8_t *)(g_popup_font__far_void), s, 0);
}

void big_text_color(char *s, int16_t x, int16_t y, int16_t color, int16_t shadow)
{
    text_colors(-1, color, shadow, 0);
    draw_text(&g_screen_port, x, y, (uint8_t *)(g_popup_font__far_void), s, 0);
}

int16_t big_text_at(char *s, int16_t x, int16_t y, int16_t color, int16_t shadow)
{
    text_colors(-1, color, shadow, 0);
    x -= text_width(0, g_popup_font__far_void, s);
    draw_text(&g_screen_port, x, y, (uint8_t *)(g_popup_font__far_void), s, 0);
    return x;
}

void big_text(char *s, int16_t x, int16_t w, int16_t y, int16_t color, int16_t shadow)
{
    int16_t left;

    left = ((w >> 1) - (text_width_big(s) >> 1)) + x;
    left = max(left, 0);
    big_text_color(s, left, y, color, shadow);
}

void say_terrain(char *buf, int16_t t)
{
    if (t >= 0)
        say_string(buf, g_terrain_rows[t].name);
    else
        say_string(buf, g_misc_words[MISC_LAKE]);
    if (t >= 8 && t < 24) {
        space_string(buf);
        say_string(buf, g_feature_words__i16);
    }
}
