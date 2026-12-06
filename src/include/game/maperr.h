/* maperr.h -- why the last map file operation failed: g_map_load_error, 0 if none.
 *
 * load_map_file and save_map_file (map_memory.cpp) set it at the first failure, in the file's
 * order: the file, its header (size, then version), then the planes g_plane0..2. map_check sets
 * 9999 for a map the planes cannot hold, map_startup 19 when allocate_map_memory fails. Saving a
 * short third plane sets 5, not 6, as the code has it. The editor's map_error uses the same
 * numbers. load_map_file's value reaches g_exit_value (exitval.h).
 */
#ifndef MAPERR_H
#define MAPERR_H

#define MAPERR_OPEN      1 /* file_open failed */
#define MAPERR_HEADER    2 /* the size or version word */
#define MAPERR_VERSION   3 /* the version is not 4 */
#define MAPERR_PLANE0    4
#define MAPERR_PLANE1    5    /* and, saving, plane 2 */
#define MAPERR_PLANE2    6    /* loading */
#define MAPERR_NO_MEMORY 19   /* allocate_map_memory */
#define MAPERR_TOO_BIG   9999 /* map_check: bigger than the planes */

#endif
