/* ocf.h -- OpenCol's file container: the .SVX saved game and the .MPX map (docs/proposals/svx-mpx.md).
 *
 * A file is a header and a list of chunks:
 *
 *     magic   4 bytes  "OCSV" (.SVX) or "OCMP" (.MPX)
 *     guard   4 bytes  0D 0A 1A 0A, which a text-mode copy or a transfer damages
 *     major   u16      the container's version: a reader refuses a higher one
 *     minor   u16      informational
 *     chunks, the last one "END " with no data
 *
 *     chunk:  id (4 ASCII bytes)  length u32  version u16  flags u16  data  crc32 u32
 *
 * Integers are little-endian. The CRC is zlib's crc32 over the chunk from its id to the end of its
 * data. A chunk's version is its own layout's. OCF_REQUIRED marks a chunk that changes how the
 * game plays: a reader that does not know it refuses the file (ocf_unknown). OCF_KEEP marks one
 * an older reader may copy unchanged when it saves the game again. The other flag bits are 0; a
 * reader refuses a chunk that sets one, since it would not know what it means.
 *
 * Both sides work on memory: a writer builds the whole file in a buffer, which its caller writes
 * at once (to a temporary name, then renamed); a reader walks a file read whole. C and C++. */
#ifndef PORT_OCF_H
#define PORT_OCF_H
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif
#pragma pack(push, 8) /* the records below as ocf.cpp lays them out, whatever packing the includer set */

enum { OCF_MAJOR = 1, OCF_MINOR = 0 };
enum { OCF_HEADER = 12, OCF_CHUNK_HEAD = 12, OCF_CHUNK_TAIL = 4 };
enum { OCF_REQUIRED = 1, OCF_KEEP = 2, OCF_FLAGS_KNOWN = OCF_REQUIRED | OCF_KEEP };

/* what a reader found wrong; OCF_OK is 0 */
enum {
    OCF_OK = 0,
    OCF_E_MAGIC,    /* not this kind of file (or not an OpenCol file at all) */
    OCF_E_GUARD,    /* the guard bytes changed: a text-mode copy or a damaged transfer */
    OCF_E_NEWER,    /* a newer container, or a chunk flag this reader does not know */
    OCF_E_SHORT,    /* the file ends inside a header or a chunk, or before "END " */
    OCF_E_CRC,      /* a chunk's CRC does not match: the file is damaged */
    OCF_E_TRAILING, /* bytes after "END " */
    OCF_E_REQUIRED, /* a REQUIRED chunk the reader does not know (ocf_unknown) */
    OCF_E_FULL,     /* a writer's buffer could not grow, or a file past 4 GB */
    OCF_E_USAGE     /* a writer's calls out of order: a chunk opened in another, or none open */
};

/* a file being written, in memory; zero it before ocf_begin */
typedef struct OcfWriter {
    uint8_t *data;
    uint32_t len, cap;
    uint32_t open_at; /* the open chunk's offset, or 0 when none is open */
    int err;          /* the first error, after which every call does nothing */
} OcfWriter;

/* starts the file: its magic, the guard, the container's version */
void ocf_begin(OcfWriter *w, const char magic[4]);
/* one whole chunk */
void ocf_chunk(OcfWriter *w, const char id[4], uint16_t version, uint16_t flags, const void *data,
               uint32_t len);
/* a chunk written in pieces: ocf_open, then ocf_put as often as needed, then ocf_close */
void ocf_open(OcfWriter *w, const char id[4], uint16_t version, uint16_t flags);
void ocf_put(OcfWriter *w, const void *data, uint32_t len);
void ocf_put_u16(OcfWriter *w, uint16_t v);
void ocf_put_u32(OcfWriter *w, uint32_t v);
void ocf_close(OcfWriter *w);
/* ends the file with "END ": OCF_OK, or the first error; the file is w->data, w->len long */
int ocf_end(OcfWriter *w);
void ocf_free(OcfWriter *w);

/* one chunk as a reader finds it; data points into the file */
typedef struct OcfChunk {
    char id[4];
    uint16_t version, flags;
    const uint8_t *data;
    uint32_t len;
} OcfChunk;

/* a file being read: a whole file in memory, which must outlive the reader */
typedef struct OcfReader {
    const uint8_t *data;
    uint32_t len, pos;
    uint16_t major, minor;
    int err;
} OcfReader;

/* checks the header: OCF_OK, or why the file is refused */
int ocf_read(OcfReader *r, const void *data, uint32_t len, const char magic[4]);
/* the next chunk: 1 and *c filled, 0 at "END " (with nothing after it), -1 on an error (r->err) */
int ocf_next(OcfReader *r, OcfChunk *c);
/* a chunk the reader does not know: OCF_E_REQUIRED for a REQUIRED one, which refuses the file,
 * else OCF_OK, and the chunk is skipped */
int ocf_unknown(OcfReader *r, const OcfChunk *c);
/* 1 when c is the chunk id */
int ocf_is(const OcfChunk *c, const char id[4]);

/* a reader inside one chunk's data, for its fields; a read past the end gives 0 and sets short_ */
typedef struct OcfField {
    const uint8_t *data;
    uint32_t len, pos;
    int short_;
} OcfField;
void ocf_fields(OcfField *f, const OcfChunk *c);
uint16_t ocf_get_u16(OcfField *f);
uint32_t ocf_get_u32(OcfField *f);
/* n bytes, or NULL (and short_ set) when fewer are left */
const uint8_t *ocf_get(OcfField *f, uint32_t n);

/* zlib's crc32, continued from crc (0 to start) */
uint32_t ocf_crc32(uint32_t crc, const void *data, uint32_t len);
/* the error's text, for messages and tests */
const char *ocf_error(int err);

#pragma pack(pop)
#ifdef __cplusplus
}
#endif
#endif
