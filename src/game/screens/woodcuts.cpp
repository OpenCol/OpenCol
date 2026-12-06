/* screens/woodcuts.cpp -- the woodcuts.
 *
 * From decomp/src/root_02fd, decomp/src/ovl22_6b6c4. */
#include "port.h"
#include "screens/screens.h"
#include "data/data.h"
#include "gfx/gfx.h"
#include "lib/lib.h"
#include "sound/sound.h"
#include "ui/ui.h"
#include "view/view.h"

void woodcut_set(int16_t n, int16_t on)
{
    int16_t idx;
    int16_t mask;

    n--;
    idx = n >> 3;
    mask = 1 << (n & 7);
    if (on)
        g_game.woodcuts_seen[idx] |= mask;
    else
        g_game.woodcuts_seen[idx] &= ~mask;
}

int16_t woodcut_get(int16_t n)
{
    int16_t idx;
    DOS_LOCAL(int16_t, mask, );

    n--;
    idx = n >> 3;
    mask = 1 << (n & 7);
    return (uint8_t)(g_game.woodcuts_seen[idx] & mask);
}

int16_t woodcut(int16_t hint)
{
    int16_t r;

    r = 1;
    if (hint > 0) {
        if (woodcut_get(hint) != 0)
            return r;
        woodcut_set(hint, 1);
    }
    switch (hint) {
    case WOODCUT_A_NEW_WORLD:
    case WOODCUT_DISCOVERY_OF_THE_NEW_WORLD:
        if (g_sound_event_music != 0 && g_sound_music == 0)
            force_mood(2);
        break;
    case WOODCUT_BUILDING_A_COLONY:
        new_mood(2);
        break;
    case WOODCUT_MEETING_THE_NATIVES:
        force_music(SOUND_MUSIC_NATIVES);
        break;
    case WOODCUT_THE_AZTEC_EMPIRE:
        force_music(SOUND_MUSIC_TENOCHTITLAN);
        break;
    case WOODCUT_THE_INCA_NATION:
        force_music(SOUND_MUSIC_PIZARRO_AT_CUZCO);
        break;
    case WOODCUT_DISCOVERY_OF_THE_PACIFIC_OCEAN:
        force_music(SOUND_MUSIC_HORNPIPE);
        break;
    case WOODCUT_ENTERING_INDIAN_VILLAGE:
        break;
    case WOODCUT_THE_FOUNTAIN_OF_YOUTH:
        break;
    case WOODCUT_CARGO_FROM_THE_NEW_WORLD:
        force_mood(2);
        break;
    case WOODCUT_MEETING_FELLOW_EUROPEANS:
        break;
    }
    r = woodcut_show(hint);
    return r;
}

void blank_screen(void)
{
    port_fill(0, g_screen_port);
    screen_update(0, 0, 0, 0, 320, 200);
}

void woodcut_draw_sheet(IconSheet *s)
{
    IconEntry *e;
    int16_t x;
    int16_t y;

    e = &s->icon[1];
    x = e->f4 - (e->w >> 1);
    y = (e->f6 - e->h) + 1;
    draw_icon(1, (IconSheet__v2 *)(s), &g_screen_port, x, y);
}

/* woodcut_show's drawing once the font is loaded: 0 when the woodcut was shown, 1 when a picture did
 * not load (the caller restores the screen) */
static int16_t woodcut_draw(int16_t n, int16_t quiet, DosFont *font, char *bufs, char *pal, char *name)
{
    int16_t tw_v;
    int16_t total;
    IconSheet *plate;
    int16_t w_left6;
    int16_t x;
    int16_t w_right_v;
    int16_t i;
    int16_t y;
    int16_t w_mid9;
    int16_t count;
    char *lines = 0;
    IconSheet *frame;
    IconSheet *pic;

    frame = (IconSheet *)(pool_load(LIT("WOODFRAM"), 0));
    if (frame == 0)
        return 1;
    plate = (IconSheet *)(pool_load(LIT("NAMEPLAT"), 0));
    if (plate == 0)
        return 1;
    if (quiet) {
        read_palette(pal);
        palette_fade_out(1, pal);
    }
    g_palette_dest = pal;
    pic = (IconSheet *)(pool_load(name, 0));
    if (pic == 0)
        return 1;
    blank_screen();
    if (!quiet)
        g_water_cycling = 0;
    set_palette((uint8_t *)(pal));
    woodcut_draw_sheet(frame);
    w_left6 = plate->icon[1].w;
    w_mid9 = plate->icon[2].w;
    w_right_v = plate->icon[3].w;
    if (quiet && n == 1)
        n = 0;
    text_open(LIT("WOODCUT"), LIT("WOODCUT"));
    for (i = 0; i <= n; i++)
        lines = text_get();
    text_close();
    strcpy(name, lines);
    bufs[0] = 0;
    itoa(g_game.year, bufs, 10);
    strcat(bufs, LIT_AT(": ", 0x1f39));
    strcat(bufs, name);
    strcpy(bufs, name);
    tw_v = text_width(0, font, bufs);
    count = total = 0;
    while (total < tw_v) {
        total += w_mid9;
        count++;
    }
    y = 162;
    x = 0xa0 - (((int16_t)((total + w_right_v) + w_left6)) >> 1);
    draw_icon(1, (IconSheet__v2 *)(plate), &g_screen_port, x, y);
    x += w_left6;
    for (i = 0; i < count; i++) {
        draw_icon(2, (IconSheet__v2 *)(plate), &g_screen_port, x, y);
        x += w_mid9;
    }
    draw_icon(3, (IconSheet__v2 *)(plate), &g_screen_port, x, y);
    x = 0xa0 - (tw_v >> 1);
    text_colors(-1, 92, 94, 93);
    y = 165;
    draw_text(&g_screen_port, x, y, (uint8_t *)(font), bufs, 0);
    fill_rect(63, 40, 192, g_screen_port, 112, 10);
    screen_update(0, 0, 0, 0, 320, 200);
    woodcut_draw_sheet(pic);
    refresh_map(8);
    if (!quiet) {
        key_flush();
        wait_for_key();
        blank_screen();
    }
    return 0;
}

int16_t woodcut_show(int16_t n)
{
    PageScope page; /* the wide view: this screen is a page (canvas.h) */
    DOS_LOCAL(char, bufs, [0x50]);
    DOS_LOCAL(char, pal, [0x300]);
    int16_t result;
    DOS_LOCAL(char, name, [0x50]);
    DosFont *font;
    int16_t quiet;

    result = 1;
    quiet = 0;
    font = 0;
    if (n < 0) {
        n = ABS(n);
        quiet = 1;
    }
    strcpy(name, LIT("WDCUT"));
    append_number_padded(name, n, 2);
    ADD_EXTENSION(name, LIT("SS"));
    if (!file_exists(name))
        return result;
    font = (DosFont *)(ff_load(LIT("FONT-NP")));
    if (font == 0)
        return result;
    pool_reset();
    result = woodcut_draw(n, quiet, font, bufs, pal, name);
    if (!quiet) {
        set_palette((uint8_t *)((char *)mem_far(0xa000fc00)));
        g_water_cycling = !(g_game.game_flags & 0x100);
    }
    g_palette_dest = 0;
    if (font != 0)
        Popup_dtor(font);
    pool_setup();
    if (!quiet)
        main_screen_redraw();
    return result;
}
