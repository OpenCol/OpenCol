/* port.h -- what every file of the port includes.
 *
 * The game's types are the 1994 ones: int16_t where the original had int, int32_t for long,
 * char signed (build with -fsigned-char). Its data is the original's memory (mem.h): every
 * global an accessor at its offset in the data segment (dgroup.h), every stored pointer the
 * value the original stored. */
#ifndef PORT_H
#define PORT_H
#include <stdint.h>
#include "mem.h"
#include "dos.h"
#include "msc.h"
#include "records.h"
#include "game.h"
#include "dgroup.h"
#include "platform.h"
#include "load.h"
#include "canvas.h"
#include "game_limits.h"
#include "rules.h"
#include "tables.h"
#include "draw_check.h"
#include "decisions.h"
#include "action_cursor.h"

/* Microsoft C's <stdlib.h> macros */
#ifndef max
#define max(a, b) (((a) > (b)) ? (a) : (b))
#define min(a, b) (((a) < (b)) ? (a) : (b))
#endif
#endif
