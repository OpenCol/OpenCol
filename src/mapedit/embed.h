/* embed.h -- put before every source of the map editor built into opencol (CMakeLists.txt).
 *
 * The editor is OpenCol/mapedit's code, copied here (ORIGIN.md). Its globals become
 * mapedit_NAME (prefix.h), so they cannot meet the game's, which are 1994 code with the same
 * run-time and many of the same names; and its fatal error exit returns to the game (mapedit_exit, run.cpp) instead of ending
 * the program. */
#ifndef OPENCOL_MAPEDIT_EMBED_H
#define OPENCOL_MAPEDIT_EMBED_H
#include "prefix.h"
#define exit mapedit_exit
#endif
