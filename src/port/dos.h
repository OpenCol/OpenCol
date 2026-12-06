/* dos.h -- the DOS services the game used, over the original's memory (src/port/dos.cpp).
 *
 * Memory is DOS's own: a chain of memory control blocks in g_mem, allocated first fit, so a
 * block lands at the segment it had in the original when the chain starts as it did. */
#ifndef PORT_DOS_H
#define PORT_DOS_H
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif
/* The chain: the program's block (its PSP and `paras` paragraphs), then the free memory up to
 * segment `top`. */
void dos_mem_init(uint16_t psp, uint16_t paras, uint16_t top);
/* int 21h 48h: a block of `paras` paragraphs; 0 (and the largest free block in *largest) when
 * there is none. */
uint16_t dos_alloc(uint16_t paras, uint16_t *largest);
/* int 21h 49h; 0 on success */
int dos_free(uint16_t seg);
/* int 21h 4Ah; 0 on success, else the largest size the block can take in *largest */
int dos_resize(uint16_t seg, uint16_t paras, uint16_t *largest);
/* The allocated block holding linear address `lin`: its segment, or 0. */
uint16_t dos_block_of(uint32_t lin);
/* the program's PSP: the segment of its own block */
uint16_t dos_psp(void);
/* the bytes of the block the program allocated at seg (its memory control block one paragraph
 * before it, owned by the program), or 0 when seg starts no such block; reads that one block's
 * header only, so any memory may be asked about */
uint32_t dos_owned_block_bytes(uint16_t seg);

/* Files. The game's directory is read from `read_dir`; what it writes (and what it wrote
 * before) is in `write_dir`, which is looked in first -- the original's directory, never
 * written, under a scratch one (as tests/oracle mounts the game). DOS names, case-insensitive.
 * Handles are DOS's: 0-4 the standard devices, files from 5. The functions return 0 or a DOS
 * error code (2 not found, 4 no handles, 5 denied, 6 bad handle). */
void dos_set_dirs(const char *read_dir, const char *write_dir);
/* folders read after write_dir and before read_dir, in order, never written (opencol's: its
 * maps folder, then its own, where a translator's LANG.po lies); kept across dos_set_dirs */
void dos_set_read_also(const char *const *dirs, int n);
enum { DOS_READ = 0, DOS_WRITE = 1, DOS_RW = 2 };
int dos_open(const char *name, int mode, int16_t *handle);
int dos_create(const char *name, int16_t *handle);
int dos_close(int16_t handle);
int dos_read(int16_t handle, void *buf, uint16_t n, uint16_t *got);
int dos_write(int16_t handle, const void *buf, uint16_t n, uint16_t *done);
int dos_seek(int16_t handle, int32_t off, int whence, int32_t *pos);
int dos_delete(const char *name);
/* find first/next: the next match of a pattern (*, ?) in the game's directory (and the write
 * directory) after `*index` matches; its name upper-cased and size */
int dos_find(const char *pattern, int *index, char name[13], uint32_t *size);
/* opencol: a file's name as the port's own menus may give it to the game, longer than DOS's 8.3
 * (dos_list): its room, the 0 counted. A popup lists 31 characters across the screen. */
#define DOS_NAME_MAX 32
/* 1 when name is a file of the write directory or the game's (by its own name: an .MPX is not
 * served for it) */
int dos_has_file(const char *name);
#ifdef __cplusplus
}
#endif
#endif
