/* i18n.h -- OpenCol's own text in the player's language (docs/text.md).
 *
 * OpenCol's words are a gettext catalogue: src/port/text/opencol.pot holds the English, each
 * string under a stable key (msgctxt "settings.title"), and src/port/text/LANG.po a language's
 * translations. Both are built in; a LANG.po in the folder OpenCol writes to (or the game's) is
 * read instead, so a translator sees their work without a build. A string a translation lacks,
 * or marks fuzzy, is the English.
 *
 *     menu(tr("settings.title"), ...);
 *     trf(buf, sizeof buf, "display.screen_size", w, h);        // "Screen Size: %1$dx%2$d"
 *     trf_n(buf, sizeof buf, "saves.keep", n, n);                 // one form for 1, another for 2...
 *
 * The game's fonts draw 7-bit ASCII only (128 glyphs each): what a translation holds past it is
 * written in ASCII (an accent dropped, else "?") until OpenCol has fonts of its own;
 * tools/text.py check names those characters. The game's own text (GAME.TXT, the player's copy)
 * is not this: it is the player's, in the language of their copy.
 *
 * OPENCOL.TXT (src/port/text/OPENCOL.TXT) is the layout of OpenCol's dialogs in the game's own
 * text format, each word a key (<<settings.title>>): the game's popup code reads it as a file
 * (dos.cpp serves it), the keys replaced in the language chosen. C, so that the game's code
 * includes it too. */
#ifndef PORT_I18N_H
#define PORT_I18N_H
#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif
/* the language, by its code ("de", "pt_BR"; "en" or "": OpenCol's English): 1 when its catalogue
 * was found, else 0 and English */
int i18n_set_language(const char *code);
const char *i18n_language(void);
/* the game's folders are set (port_run): the language read again at its next word, a translator's
 * LANG.po found there */
void i18n_folders_set(void);

/* the text under key, in the game's characters; the key itself when the catalogue has none */
const char *tr(const char *key);
/* the plural form for n (the language's Plural-Forms rule) */
const char *tr_n(const char *key, long n);
/* the text formatted with the arguments its conversions name: %d %i %u %x %ld %s %c %%, and
 * positional %1$d, %2$s, ... (a translation may put them in another order). Every argument is an
 * int, a long (%ld) or a char * already in the game's characters. Returns the length written. */
int trf(char *out, size_t size, const char *key, ...);
int trf_n(char *out, size_t size, const char *key, long n, ...);
#ifdef __cplusplus
}
#endif
/* (i18n.cpp's i18n_opencol_txt, OPENCOL.TXT with its keys replaced, is declared where dos.cpp
 * serves it: a header the game's code includes takes no <vector>) */
#endif
