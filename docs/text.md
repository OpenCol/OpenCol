# OpenCol's own text, and translating it

OpenCol adds words the 1994 game never had: its Settings, its main menu's items, its messages.
They are a [gettext](https://www.gnu.org/software/gettext/manual/) catalogue, so that they can be
translated with the tools translators already use (Poedit, Weblate, Crowdin, Lokalise...).

The game's own words are not this: they come from the player's copy of the game (GAME.TXT and the
other `.TXT` files), in the language of that copy. OpenCol never ships them.

## The files (`src/port/text/`)

| File | What it is |
|---|---|
| `opencol.pot` | The English: every string under a key (`msgctxt "settings.title"`), with a comment saying where it is shown. The template of every translation. |
| `LANG.po` | A translation (`de.po`, `pt_BR.po`): the same keys, its words in `msgstr`. |
| `OPENCOL.TXT` | The layout of OpenCol's dialogs in the game's own text format (sections `@KEY`, as GAME.TXT), each word a key: `<<settings.title>>`. Not translated: the words come from the catalogue. |

All three are built into the program (CMakeLists.txt makes their bytes a source of the build):
a release is still one file.

## Translating

1. `python3 tools/text.py new LANG` makes `src/port/text/LANG.po` from the English. Set its
   `Plural-Forms` line for the language (the
   [gettext manual](https://www.gnu.org/software/gettext/manual/html_node/Plural-forms.html) lists
   them).
2. Translate it in any PO editor. Keep each `%d`, `%s` (or put them in another order as `%1$d`,
   `%2$d`), and the `~` before an item's key letter.
3. **See it without a build**: put `LANG.po` in the folder OpenCol keeps its saves in, and
   `language=LANG` in its `OPENCOL.INI`. OpenCol reads that file instead of its own.
4. `python3 tools/text.py check` checks it (below), `python3 tools/text.py stats` says how much
   is done.

A string not translated yet, or marked fuzzy, is shown in English.

**The game's fonts draw 7-bit ASCII only.** Each has 128 glyphs (dos-tools reads them: `coldos/formats/ff.py`),
and the popup font has no `\`, `|` or `` ` ``. Until OpenCol has fonts of its own, a letter with
an accent is written without it (`RÉGLAGES` shows as `REGLAGES`), and a script past Latin as `?`.
Write the translation as it should be: when the fonts come, it shows as written.

## In the code (`src/port/i18n.h`)

    menu(tr("settings.title"), ...);                          // a word
    trf(buf, sizeof buf, "display.screen_size", w, h);        // "Screen Size: %1$dx%2$d"
    trf_n(buf, sizeof buf, "saves.keep", n, n);               // the language's plural form for n

C, so the game's own code calls it too (the main menu's items, src/game/ui/popups.cpp). A dialog
the game's popup code shows is a section of `OPENCOL.TXT`:
`ask_text_resource(LIT("OPENCOL"), LIT("SETTINGS"), sel)` reads it with its keys replaced
(dos.cpp serves the file). A new string is a new entry in `opencol.pot`; its key is
`area.what`, lower case.

## The check (`tools/text.py check`, in tools/ci.py)

It fails on:
- a key the code or `OPENCOL.TXT` names that `opencol.pot` has not, or an entry nothing names;
- a translation whose conversions are not the English's, or whose plural forms are not as many as
  its `Plural-Forms` says;
- a line of `OPENCOL.TXT` past 79 characters once its keys are replaced, in any language (the
  game reads 80 bytes a line);
- a character the popup font cannot draw.

It notes, without failing, a translation's characters past ASCII, its strings not translated or
fuzzy, its keys the English no longer has, and an item that lost its `~`.

## What is not done yet

- Some of OpenCol's strings are still in the code: the Load Game slots' words ("(1994)", "Import
  1994 save..."), the saved games' refusals. Each moves as Settings did. The map editor's are in
  the catalogue (`editor.*`); its 1994 words are the player's MAPEDIT.TXT and MAPMENU.TXT, and the
  few the 1994 program has built in (its info panel's) stay as they were.
- No language is chosen in the menus yet: `language=` in `OPENCOL.INI`. By default it should follow
  the player's copy (a German GAME.TXT, German menus).
- OpenCol's own fonts, for the letters past ASCII.
- Width: the check counts characters; a string can still be wider in pixels than its popup.
  Measuring with the game's font needs the player's font files, which the repository does not hold.
