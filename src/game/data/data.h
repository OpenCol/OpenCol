/* data/data.h -- the game's data files and pictures.
 *
 * The functions src/game/data/ defines, by file, in the order of their definitions. C linkage:
 * the tests call the port's functions by their names. */
#ifndef GAME_DATA_H
#define GAME_DATA_H
// clang-format off: one declaration per line, the table the tools read
#include "records.h"
extern "C" {

/* data/compressed_files.cpp */
int32_t far_fread(char *p, int32_t size, int32_t n, FILE *fp);
uint16_t ff_read_mem(char *buf, uint16_t *n);
uint16_t ff_write_mem(char *buf, uint16_t *n);
uint16_t ff_read_file(char *buf, uint16_t *n);
uint16_t ff_write_file(char *buf, uint16_t *n);
void ff_setup(void);
int16_t ff_open(char *how, int16_t mode, FileIO *fh, char *name);
void ff_set_flag(int16_t flag, FileIO *fh);
int16_t ff_close(FileIO *fh);
int32_t ff_read(int32_t size, void *dst, int32_t count, FileIO *fh);
uint16_t far_offset(void *p);
void io_call_hook(void);
void io_set_hooks(void ( *a)(void), void ( *b)(void));
int32_t ff_decode(int16_t method, int16_t from_file, int16_t to_file, int32_t bytes, void *src, void *dst);
int32_t far_fwrite(char *p, int32_t size, int32_t n, FILE *fp);
int16_t ff_copy(void);
int16_t ff_codec(int16_t method, int16_t kind);

/* data/images.cpp */
Sheet * sheet_load(char *name, int16_t flags);
int16_t load_picture(char *name, DosPort port, int16_t flags);
int16_t pic_load_181f_044e(char *name, DosPort port, int16_t flags, void *pal);
void * ff_load(char *name);

/* data/palettes.cpp */
int16_t load_palette_file(char *name, void *pal);
void load_color_cycle(void);
void read_palette(char *pal);

/* data/pool.cpp */
void pool_reset(void);
int16_t pool_init(void);
char * pool_load(char *name, uint16_t size);
int16_t pool_setup(void);

/* data/strings.cpp */
void strings_init(int32_t size);
void strings_compact(void);
int16_t strings_store(char *s);
char *strings(int16_t n);
char * load_string(char *s, FILE *fp);
void save_string(char *s, FILE *fp);

/* data/text_resources.cpp */
void text_close(void);
int16_t text_open(char *name, char *key);
char *text_get(void);
char *text_item_get(void);
int16_t text_item_number(void);
void text_buf_seek_end(void);
int16_t text_string(void);
int16_t text_item_string(void);
uint8_t text_item_binary(void);
int16_t text_search(char *name, char *key, int16_t n);
}
// clang-format on
#endif
