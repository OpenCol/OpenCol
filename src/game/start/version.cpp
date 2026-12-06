/* start/version.cpp -- the saved game's version.
 *
 * From decomp/src/ovl01_20ee0. */
#include "port.h"
#include "start/start.h"
#include "ui/ui.h"

void set_version_slots(void)
{
    set_name_slot(0, LIT("3.0"));
    set_name_slot(1, LIT("7-Feb-95"));
}
