/* lib/sort.cpp -- sorting pairs by their key.
 *
 * From decomp/src/root_0d05. */
#include "port.h"
#include "lib/lib.h"

void sort_pairs_by_key(int16_t n, char *payload, uint8_t *key)
{
    DOS_LOCAL(char, pad, [14]);
    int16_t i;

    i = 0;
    (void)pad;
    /* An insertion sort of key[0..n-1], payload[] moved with it. From i, the first j with
     * key[j+1] < key[j] (unsigned); i follows the scan, so a restart resumes there. key[j+1]
     * (AL/AX) and payload[j+1] (DL) are lifted out: both arrays close the gap with a forward
     * copy (rep movsb / rep movsb). Then the first k in [0, n-1) with key[k] >= the lifted
     * key (k = n-1 when none); both arrays open a gap at k with a backward copy (std; rep), and
     * the pair goes in. The rep copies run element by element in the asm's direction. */
    for (;;) {
        int16_t si = i;
        int16_t dx = n - 1;
        for (;;) {
            if (!(si < dx))
                return;
            if (key[si + 1] < key[si])
                break;
            si++;
            i = si;
        }
        /* lift */
        uint8_t ax = key[si + 1];
        uint16_t cx = (dx - si) - 1;
        for (uint16_t k = 0; (uint16_t)(k) < (uint16_t)(cx); k++)
            key[(int16_t)(si + 1) + k] = key[(int16_t)(si + 2) + k];
        char dl = payload[si + 1];
        for (uint16_t k = 0; (uint16_t)(k) < (uint16_t)(cx); k++)
            payload[(int16_t)(si + 1) + k] = payload[(int16_t)(si + 2) + k];
        /* find */
        int16_t pos = 0;
        int16_t lim = n - 1;
        while (pos < lim && !(ax <= key[pos]))
            pos++;
        /* place */
        uint16_t m = lim - pos;
        if ((uint16_t)(m) != 0) {
            for (uint16_t k = m; (uint16_t)(k) != 0; k--)
                key[pos + k] = key[(uint16_t)(pos + k) - 1];
            for (uint16_t k = m; (uint16_t)(k) != 0; k--)
                payload[pos + k] = payload[(uint16_t)(pos + k) - 1];
        }
        /* put */
        payload[pos] = dl;
        key[pos] = ax;
    }
}
