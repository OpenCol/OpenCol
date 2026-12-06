/* lib/random.cpp -- random numbers and their seed.
 *
 * From decomp/src/root_09ef. */
#include "port.h"
#include "lib/lib.h"

int16_t random_seed_zero(void)
{
    return 0;
}

void random_seed_now(void)
{
    int32_t t = bios_ticks();
    srand(platform_seed() >= 0 ? (uint16_t)platform_seed() : (uint16_t)t & 0x7fff); /* a test pins the seed */
}

void random_reseed(int16_t seed)
{
    srand(seed & 0x7fff);
}

void random_activate(int16_t seed)
{
    random_seed_now();
}

int16_t rand_range(int16_t lo, int16_t hi)
{
    int32_t r;

    r = (int32_t)rand() * ((int16_t)((hi - lo) + 1));
    return (int16_t)(r >> 15) + lo;
}
