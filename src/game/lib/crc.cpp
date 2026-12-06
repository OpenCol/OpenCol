/* lib/crc.cpp -- a checksum.
 *
 * From decomp/src/ovl04_36976. */
#include "port.h"
#include "lib/lib.h"

uint16_t crc(uint16_t *p, uint16_t poly)
{
    uint16_t v;

    v = *p;
    /* one bit of a CRC: shift right, and XOR the polynomial when the bit shifted out was 1 */
    {
        uint16_t ax = v >> 1;
        if (v & 1)
            ax ^= poly;
        return ax;
    }
}
