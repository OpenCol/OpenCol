/* svx.h -- the .SVX saved game (docs/proposals/svx-mpx.md) around the game's own save and load.
 *
 * The game writes and reads its saved game as the original did: one stream of records through its
 * FILE (save_game, load_game_file), every call, every local and every random draw the original's.
 * The file on disk is an .SVX: that stream cut into chunks, one per record (ocf.h), with what the
 * original's records cannot hold (the units' native fields, the wide counts' high bytes) in
 * chunks of their own. So:
 *
 *   saving   the game writes its stream to a scratch file (svx_save_begin); svx_save_end cuts it
 *            into the .SVX and puts that in the slot's place at once (a new file, then renamed)
 *   loading  svx_load_begin joins an .SVX's chunks back into the stream in a scratch file, and the
 *            game reads that; a slot with no .SVX loads its .SAV (the original's saves), as before
 *
 * The game keeps naming its slots COLONYnn.SAV, in its own memory as the original did; the file
 * of that slot is COLONYnn.SVX. For a game the original can hold, the chunks' data in order is the
 * original's .SAV byte for byte (the projection rule): tools/ocf.py to-sav joins them, and the
 * gate compares that with the oracle's saves.
 *
 * The stream may carry two forms the original never wrote -- version 0x0100 for a map past 60 x
 * 72, and the "OPENCOL\0" part after the routes -- only between the game and an .SVX: a .SAV file
 * that holds either is refused (svx_streaming). */
#ifndef PORT_SVX_H
#define PORT_SVX_H
#include <stdint.h>
#include "ocf.h"

#ifdef __cplusplus
extern "C" {
#endif

/* the stream's file name to fopen for writing the slot `name` (COLONYnn.SAV) */
const char *svx_save_begin(const char *name);
/* after the stream's fclose: written (nonzero) puts it in the slot as an .SVX; 0 when it is there.
 * Either way the scratch file is gone. */
int svx_save_end(const char *name, int written);

/* the file name to fopen for reading the slot `name`: the scratch file with the .SVX's stream,
 * or `name` itself when the slot has no .SVX (or the .SVX is refused: its bytes then are no
 * stream, and the game says it is not a saved game) */
const char *svx_load_begin(const char *name);
/* after the fclose: the scratch file removed */
void svx_load_end(void);
/* 1 between svx_load_begin and svx_load_end when the game reads an .SVX's stream */
int svx_streaming(void);
/* on: the next loads read the slot's .SAV even beside an .SVX (Import 1994 save...) */
void svx_prefer_sav(int on);

/* What a slot's .SVX is, for the menus: SVX_NONE (the slot has no .SVX), SVX_OK, or why it is
 * refused. The words for the slot menu ("(DAMAGED)"), and a sentence saying why, with the name
 * of the OpenCol that wrote it and what it needs when its INFO chunk says (why: size bytes). */
enum { SVX_NONE, SVX_OK, SVX_DAMAGED, SVX_NEWER, SVX_NOT_SVX };
int svx_slot(const char *name, const char **label, char *why, int size);
/* 1 when the slot loads a .SAV: it has one and no .SVX (the menus mark it "(1994)") */
int svx_slot_is_sav(const char *name);

/* beyond ocf.h's errors: a stream that is not save_game's (svx_from_stream), an .SVX whose
 * chunks are not where or what a saved game's are (svx_to_stream) */
enum { SVX_E_STREAM = 32, SVX_E_LAYOUT };

/* the stream (a .SAV's bytes, or OpenCol's forms of it) as an .SVX in w: OCF_OK, or why not.
 * Everything comes from the stream: its version and size, the counts in its game record. writer
 * ("OpenCol 0.6.0"): an INFO chunk last, with it and the features the file needs ("limits" for the
 * OpenCol part's chunks, "map:big" past 60 x 72), as "key=value" lines; NULL: none. */
int svx_from_stream(const uint8_t *stream, uint32_t len, OcfWriter *w, const char *writer);
/* an .SVX's stream, in a buffer the caller frees (free): OCF_OK, or why not */
int svx_to_stream(const uint8_t *svx, uint32_t len, uint8_t **stream, uint32_t *stream_len);

#ifdef __cplusplus
}
#endif
#endif
