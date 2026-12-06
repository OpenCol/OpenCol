/* mapedit_run.h -- the map editor built into opencol (run.cpp): one session in the game's window. */
#ifndef OPENCOL_MAPEDIT_RUN_H
#define OPENCOL_MAPEDIT_RUN_H

extern "C" {
/* the editor on the game in dir (the folder with its art, only read) until the player leaves
 * it; the maps it saves go to save_dir, where it also looks first ("" or null: dir). Returns 0;
 * 1 if it could not start or stopped on an error (mapedit_failure says which); 2 if the window
 * was closed or the player chose Exit Game (the program is to end); 3 if the player chose Play This Map: the map's file
 * name (8.3) is in play[size]. open: a map (NAME.MP) the editor edits at once, as its M:file flag
 * asks (opencol's Return to Map Editor), or null for the editor's own start */
int mapedit_run(const char *dir, const char *save_dir, const char *open, char *play, int size);
/* why the last session returned 1, for the player */
const char *mapedit_failure(void);
/* host.cpp: the window was closed during the session (does not return) */
void mapedit_window_closed(void);
}
#endif
