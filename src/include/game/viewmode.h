/* viewmode.h -- GameState.view_mode: moving units, or the free "view" cursor.
 *
 * The main loop sends keys to unit_mode_key for 0 and view_mode_key for 1; main_screen draws the
 * active unit for 0 and the cursor icon for 1. GameBrains_SetViewMode writes 1, and selecting a
 * unit writes 0.
 */
#ifndef VIEWMODE_H
#define VIEWMODE_H

#define VIEWMODE_UNIT 0
#define VIEWMODE_VIEW 1

#endif
