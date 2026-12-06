/* dude.h -- the advisor portrait a popup shows (g_popup_dude, popm's and possible_popup's `dude`).
 *
 * popup_dude_ms appends the value to "MSS0" and loads that sprite; -1 is no portrait. Each role is
 * read from the messages that pass it: ship losses and sailing get 0, sieges and the revolution 1,
 * prices, recruits, purchases and treaties 2, landfall and roads 3, heresy and new colonists 4, a
 * full warehouse and the colony's name 5. 2 covers diplomacy and training as well as trade.
 */
#ifndef DUDE_H
#define DUDE_H

#define DUDE_NAVAL    0
#define DUDE_MILITARY 1
#define DUDE_TRADE    2
#define DUDE_SCOUT    3
#define DUDE_RELIGION 4
#define DUDE_COLONY   5

#endif
