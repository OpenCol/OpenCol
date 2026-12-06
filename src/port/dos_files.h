/* dos_files.h -- the port's own access to the game's files (svx.cpp), beside the game's (dos.h):
 * no handle, nothing in the game's memory. C++, and kept out of dos.h, which every game file reads. */
#ifndef PORT_DOS_FILES_H
#define PORT_DOS_FILES_H
#include <stddef.h>
#include <stdint.h>
#include <string>
#include <vector>

/* a whole file, from the write directory or else the game's: true and its bytes */
bool dos_read_whole(const char *name, std::vector<uint8_t> &out);
/* when that file was last written (the host's seconds since 1970): false when there is none */
bool dos_file_time(const char *name, int64_t *when);
/* name in the write directory replaced by these bytes at once: written to a new file, then
 * renamed over it. keep: a saved game PORT_SAVES keeps a copy of. 0, or a DOS error. */
int dos_replace(const char *name, const void *data, size_t len, int keep);
/* the files matching a pattern (*, ?) in the game's folders, as dos_find lists them (upper case,
 * sorted, a map's .MPX as its .MP), but of any length that fits DOS_NAME_MAX: the names the
 * port's own menus offer, where dos_find gives the game's 8.3 */
std::vector<std::string> dos_list(const char *pattern);
#endif
