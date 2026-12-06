/* lib/time.cpp -- the clock: ticks and the timer.
 *
 * From decomp/src/root_0c0c, decomp/src/root_0c10. */
#include "port.h"
#include "lib/lib.h"

int32_t get_ticks(void)
{
    if (platform_virtual_clock()) /* the tests' clock: every read is one tick */
        return platform_vtick();
    return *g_tick_ptr;
}

int32_t bios_ticks(void)
{
    if (platform_virtual_clock()) /* the tests' clock: every read is one tick */
        return platform_vtick();
    return *(int32_t *)mem_far(0x0040006c);
}

int32_t fast_ticks(void)
{
    if (platform_virtual_clock()) /* the tests' clock: every read is one tick */
        return platform_vtick();
    return g_fast_ticks;
}

int32_t timer_ticks(void)
{
    if (platform_virtual_clock()) /* the tests' clock: every read is one tick */
        return platform_vtick();
    return g_timer_ticks;
}

void timer_driver_cycle(void)
{
    timer_install();
    sound_driver_poll();
    sound_driver_unlink();
    timer_remove();
}

void timer_rate(uint16_t divisor)
{
    /* cli; PIT channel 0, lobyte/hibyte, mode 3 (36h to port 43h), then the divisor's low and
     * high bytes to port 40h; sti */
    platform_outb(0x43, 0x36);
    platform_outb(0x40, (uint8_t)divisor);
    platform_outb(0x40, (uint8_t)(divisor >> 8));
}
