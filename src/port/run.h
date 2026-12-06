/* run.h -- running the port: how a run ends, and the calls a test or the game's main makes. */
#ifndef PORT_RUN_H
#define PORT_RUN_H
#include <stdint.h>

/* the game called exit() */
struct PortExit {
    int16_t code;
};

/* the run cannot go on: a function still in assembly, a key the script does not have */
struct PortStall {
    const char *what;
};

extern "C" {
/* the clock (1: the tests' clock, every read one tick) and the seed (-1: from the clock) */
void port_configure(int virtual_clock, int32_t seed);
/* the keyboard script: n (polls, key) pairs */
void port_keys(const uint16_t *pairs, int n);
/* a polling place's turn for the host (docs/port.md, "The host's loop"): on a fiber (main.cpp),
 * back to the host's loop until it resumes the game; without one (a test's library), the host's
 * work done here (backend_host). wait_ms: how long the host may sleep first, the game having
 * nothing to do until an event or that time; 0, none. */
void port_yield(int wait_ms);
/* the host's loop: the wait the game's last yield asked for */
int port_yield_wait(void);
}
#endif
