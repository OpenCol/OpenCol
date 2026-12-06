/* lib/lib.h -- the program's library: memory, files, strings.
 *
 * The functions src/game/lib/ defines, by file, in the order of their definitions. C linkage:
 * the tests call the port's functions by their names. */
#ifndef GAME_LIB_H
#define GAME_LIB_H
// clang-format off: one declaration per line, the table the tools read
#include "records.h"
extern "C" {

/* lib/crc.cpp */
uint16_t crc(uint16_t *p, uint16_t poly);

/* lib/debug.cpp */
void show_line(int16_t kind, char *text);
void map_number(int16_t x, int16_t y, int16_t n, int16_t color);
void bad_defense(char *msg, int16_t a, int16_t b, int16_t c);
void debug_log(int16_t a, int16_t b, int16_t c, char *msg);

/* lib/errors.cpp */
int16_t read_nth_line(char *dest, char *name, int16_t n);
void type_file(char *name);
void shutdown_screen(void);
void error_report(char *errtext, char *modtext, char *numtext, char *extra, int32_t memfree, int16_t code);
void fatal_error(int16_t code, int16_t level, int16_t module, int32_t data1, int32_t data2);

/* lib/memory.cpp */
char * PTR_NORMALIZE(char *p);
int16_t xms_probe(void);
void call_guarded(uint16_t off, uint16_t seg);
void * far_alloc_tagged(int32_t size, char *tag);
void * far_alloc(int32_t size);
int16_t POPUP_DTOR(void *p);
int16_t far_resize(int32_t size, void *p);
void mem_low_save(void);
void mem_low_refresh(void);
int32_t dos_mem_avail(void);
int32_t far_mem_free(void);
void mem_nop(void);
int16_t arena_create(int16_t kind, Arena *a, int32_t size, char *tag);
void arena_wrap(int16_t kind, Arena *a, char *base, int32_t size);
void arena_free(Arena *a);
char * heap_get(int32_t n, Arena *a);
int32_t arena_shrink(Arena *a);

/* lib/paths.cpp */
char * append_number_padded(char *s, int16_t value, int16_t digits);
char *build_data_path(char *dst, char *name);
FILE * file_open(char *name, char *mode);
int32_t file_length(FILE *fp);
int16_t file_exists(char *name);
void ADD_EXTENSION(char *name, char *ext);
void CHANGE_EXTENSION(char *dst, char *src, char *ext);
char * GET_FILENAME(char *dst, char *src);
char * GET_PATH(char *dst, char *src);
char * MAKE_PATH(char *dst, char *dir, char *name);

/* lib/random.cpp */
int16_t random_seed_zero(void);
void random_seed_now(void);
void random_reseed(int16_t seed);
void random_activate(int16_t seed);
int16_t rand_range(int16_t lo, int16_t hi);

/* lib/sort.cpp */
void sort_pairs_by_key(int16_t n, char *payload, uint8_t *key);

/* lib/strings.cpp */
char * CUT_AT_NEWLINE(char *s);
void ADD_NEWLINE(char *s);
void FILEIO_PURGE_ALL_SPACES(char *s);
int16_t stoi(char *s);
void TRIM_TRAILING(char *s);
int16_t xtoi(char *p);
int16_t btoi(char *p);

/* lib/time.cpp */
int32_t get_ticks(void);
int32_t bios_ticks(void);
int32_t fast_ticks(void);
int32_t timer_ticks(void);
void timer_driver_cycle(void);
void timer_rate(uint16_t divisor);
}

#define Popup_dtor POPUP_DTOR
#define add_extension ADD_EXTENSION
#define cut_at_newline CUT_AT_NEWLINE
#define fileio_purge_all_spaces FILEIO_PURGE_ALL_SPACES
// clang-format on
#endif
