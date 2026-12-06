/* opencol_version.cpp -- OpenCol's version, as the build gives it (cmake/version.cmake). */
#include "port.h"
#include "opencol_version.h"

/* The version (`git describe`) changes at every commit; the code built with it need not. It
 * stands in a slot of fixed size after a marker, which the gate's identity of a build zeroes
 * (tools/gatecache.py, binary_id): the same code is the same build at any commit. */
#define VERSION_MARK "OPENCOL-VERSION-SLOT:"
static_assert(sizeof VERSION_MARK + sizeof OPENCOL_VERSION - 1 <= 80, "the version is longer than its slot");
static const char version_slot[80] = VERSION_MARK OPENCOL_VERSION;

const char *opencol_version(void)
{
    return version_slot + sizeof VERSION_MARK - 1;
}
