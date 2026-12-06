/* pedia.h -- the Colonopedia's kinds of entry: pedia_menu's and pedia_list_fill's `kind`.
 *
 * menu_command opens the Colonopedia with pedia_menu(cmd - CMD_PEDIA_CARGO), so a kind is a row of
 * MENU.TXT's PEDIA section in order (menucmd.h); pedia_list_fill agrees arm by arm: goods, unit
 * types, terrain, colonist skills, buildings, founding fathers, and the misc words. COMPLETE is
 * every kind at once (pedia_menu fills 0..6). The menu adds no item for MISC or COMPLETE.
 */
#ifndef PEDIA_H
#define PEDIA_H

#define PEDIA_CARGO     0
#define PEDIA_UNITS     1
#define PEDIA_TERRAIN   2
#define PEDIA_SKILLS    3
#define PEDIA_BUILDINGS 4
#define PEDIA_FATHERS   5
#define PEDIA_MISC      6
#define PEDIA_COMPLETE  7

#endif
