/* saves.h -- opencol's own saves (saves.cpp): the list Load Game's "Quick save and autosaves..."
 * shows. The rest is declared in canvas.h, where the game's files see it. */
#ifndef PORT_SAVES_H
#define PORT_SAVES_H
#include <string>
#include <vector>

/* Quick Save's and the autosaves kept, the latest first: their files (as the game names them,
 * NAME.SAV) and their words for the menu; how many */
int saves_list(std::vector<std::string> &files, std::vector<std::string> &labels);
#endif
