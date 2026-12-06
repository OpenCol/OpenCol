/* options.h -- the port's improvements to the 1994 editor, each off unless asked for.
 *
 * Defined in sys/options.c. With every option off the editor is the 1994 program: the golden
 * and M4 sessions run so (docs/plan.md, M5). port/main.c sets them from the command line; a
 * program the editor is built into sets them before calling editor_main.
 *
 *   undo_levels  0: the original's Undo, one snapshot of the terrain plane taken at the start
 *                of every stroke. n: Undo steps back through the last n changes of all three
 *                saved planes, Redo steps forward again, and loading or creating a map
 *                forgets them (core/editstate.c).
 *   save_checks  before a map is saved, Find Continents runs and the map is checked for what
 *                the game would change or mind; a popup lists what was found and asks whether
 *                to save anyway (editor/checks.c).
 *   export_png   Editor > Export Map as PNG: the whole map at full zoom, written to
 *                export_dir (NULL or "": the current folder), else to export_fallback
 *                (ui/mapimage.c).
 *   play         Editor > Play This Map: saves the map if it has changes and leaves the
 *                editor with its file name in play_map, for the program around it to start a
 *                game on it (editor/mapedit.c).
 *   new_map_menu the editor starts with a choice -- New empty map, Load existing map, and
 *                Generate random map when generate_map is set -- instead of the file list,
 *                and Editor > Create Map offers the same (editor/mapedit.c).
 *   exit_choice  for a program that starts the editor: Editor > Exit to DOS becomes two items,
 *                Exit to Main Menu (it leaves the editor, as Exit to DOS did) and Exit Game,
 *                which leaves it the same way (asking first about unsaved changes) and sets
 *                exit_game, for the program around it to end as well (editor/mapedit.c).
 *   generate_map the program around the editor makes maps: given the four choices of the
 *                game's CUSTOMIZE New World screen (Land Mass, Land Form, Temperature,
 *                Climate, each 0-2), it fills a w x h terrain plane and continent plane as
 *                the game makes a New World. Returns 0, or nonzero when it could not.
 *   map_size     opencol: a new empty map asks for its width and height (MAPEDIT.TXT's XS and
 *                YS), Generate random map offers its sizes, and Map > Resize Map... changes the
 *                map's (editor/shape.c).
 *   wheel_zoom, middle_drag, edge_scroll
 *                opencol: the wheel zooms the view at the pointer, the middle button held drags
 *                the map (a middle click centres it there), the pointer resting at the window's
 *                edge scrolls it (editor/pointer.c), as the game's Settings > Input have them.
 *   click_paint  opencol, in and out: Map > Paint Without Shift is on -- a click paints and a
 *                right click picks up, as Shift with a click does (editor/pointer.c).
 *   long_names   opencol: the maps' names may be longer than DOS's 8.3, up to MAP_NAME_MAX - 1
 *                characters: the file lists show them, Save Map As and a new map's name take
 *                them, and Play This Map plays them (editor/mapedit.c).
 */
#ifndef MAPEDIT_OPTIONS_H
#define MAPEDIT_OPTIONS_H

#include "msc.h"

/* opencol: a map's name with long_names, its 0 counted: as the game's own (port/dos.h, DOS_NAME_MAX) */
#define MAP_NAME_MAX MSC_LONG_NAME

/* The port's own record, laid out naturally wherever it is included: the editor's modules
 * include it under #pragma pack(2), port/main.c and the program around the editor do not. */
#pragma pack(push, 8)
typedef struct {
    i16 undo_levels;
    i16 save_checks;
    i16 export_png;
    const char *export_dir;
    const char *export_fallback;
    i16 play;
    char play_map[MAP_NAME_MAX]; /* out: the map to play, or "" */
    i16 new_map_menu;
    i16 (*generate_map)(const i16 *choice, u8 *terrain, u8 *continent, i16 w, i16 h);
    i16 exit_choice;
    i16 exit_game;              /* out: Exit Game was chosen */
    i16 map_size;
    i16 wheel_zoom;
    i16 middle_drag;
    i16 edge_scroll;
    i16 click_paint;
    i16 long_names;
} EditorOptions;
#pragma pack(pop)

extern EditorOptions editor_options;

/* opencol: the characters a map's name may be typed in, dos the 1994 field's: with long_names
 * room for the name and its .MP */
#define MAP_NAME_ROOM(dos) (editor_options.long_names ? MAP_NAME_MAX - 4 : (dos))

#endif
