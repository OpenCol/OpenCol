/* random_streams.h -- OpenCol's own random numbers (docs/state-plan.md).
 *
 * A feature that needs chance must not draw from the original's rand(): one more draw moves every
 * draw after it, and the classic game would no longer be the original's. It draws from a stream of
 * its own instead: a PCG32 generator per stream, its state a row of the side table "RANDOM", so a
 * saved game keeps it and a loaded game goes on where it was. The streams are seeded for a new
 * game from rand()'s state, read without a draw, so a game started from the same seed (the tests'
 * --seed) has the same streams.
 *
 * A stream is a number here, saved by that number: a new feature appends one, never reuses one. */
#ifndef PORT_RANDOM_STREAMS_H
#define PORT_RANDOM_STREAMS_H
#include <stdint.h>

enum RandomStream {
    STREAM_TEST,         /* tests/rules only */
    STREAM_COLONY_NAMES, /* the founding name box's die and a computer's colony names (colony_names.h) */
    RANDOM_STREAMS = 16
};

#ifdef __cplusplus
extern "C" {
#endif
/* the stream's next 32 bits */
uint32_t random_stream(int16_t stream);
/* an integer from lo to hi, both included (hi >= lo) */
int16_t random_stream_range(int16_t stream, int16_t lo, int16_t hi);
#ifdef __cplusplus
}
#endif
#endif
