/* random_streams.cpp -- OpenCol's own random numbers (random_streams.h): PCG32 (M. E. O'Neill,
 * pcg-random.org, the XSH RR variant), one per row of the side table RANDOM. */
#define MSC_IMPL
#include <stdint.h>
#include <vector> /* (side_tables.h: before port.h's names) */
#include "port.h"
#include "side_tables.h"
#include "random_streams.h"

struct Pcg {
    uint64_t state, inc;
};

static uint64_t splitmix(uint64_t *x)
{
    uint64_t z = (*x += 0x9e3779b97f4a7c15ULL);
    z = (z ^ (z >> 30)) * 0xbf58476d1ce4e5b9ULL;
    z = (z ^ (z >> 27)) * 0x94d049bb133111ebULL;
    return z ^ (z >> 31);
}

static uint32_t pcg_next(Pcg *g)
{
    uint64_t old = g->state;
    g->state = old * 6364136223846793005ULL + g->inc;
    uint32_t xorshifted = (uint32_t)(((old >> 18) ^ old) >> 27);
    uint32_t rot = (uint32_t)(old >> 59);
    return (xorshifted >> rot) | (xorshifted << ((-rot) & 31));
}

/* a new game's streams, or a loaded game's saved without them: from rand()'s state, not drawn */
static void streams_fresh(SideTable *t)
{
    uint64_t x = msc_rand_state();
    for (int16_t s = 0; s < t->length; s++) {
        Pcg &g = side_row<Pcg>(t, s);
        g.inc = splitmix(&x) | 1; /* (the increment is odd) */
        g.state = 0;
        pcg_next(&g);
        g.state += splitmix(&x);
        pcg_next(&g);
    }
}

static SideTable s_streams("RANDOM", 1, 0, SIDE_GAME, sizeof(Pcg), 0, nullptr, streams_fresh, RANDOM_STREAMS);

extern "C" uint32_t random_stream(int16_t stream)
{
    if (stream < 0 || stream >= RANDOM_STREAMS)
        stream = 0;
    return pcg_next(&side_row<Pcg>(&s_streams, stream));
}

extern "C" int16_t random_stream_range(int16_t stream, int16_t lo, int16_t hi)
{
    uint32_t span = (uint32_t)((int32_t)hi - lo + 1), limit = span ? (uint32_t)(0x100000000ULL % span) : 0;
    uint32_t r;
    do /* no bias: draws below the remainder are drawn again */
        r = random_stream(stream);
    while (span && r < limit);
    return span ? (int16_t)(lo + (int32_t)(r % span)) : lo;
}
