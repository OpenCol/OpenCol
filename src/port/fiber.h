/* fiber.h -- the game on a stack of its own, so that the host's loop is the program's (docs/port.md,
 * "The host's loop").
 *
 * The 1994 game owns its loop: it polls the keyboard, the mouse and the clock wherever it waits,
 * and never returns to a caller between two frames. On a fiber it can keep that shape: the host
 * resumes it, it runs until a polling place yields (run.h, port_yield), and the host takes its
 * events, presents the screen and sleeps on its own stack, then resumes it again. One thread: the
 * game and the host never run at once, so the host reads the game's memory between two slices.
 *
 *     Fiber *f = fiber_create(16 << 20, entry, arg);
 *     while (fiber_resume(f))     // 1: it yielded; 0: entry returned
 *         host_work();
 *     fiber_destroy(f);
 *
 * Windows: the system's fibers. Elsewhere: ucontext (deprecated on macOS, still there and kept by
 * its libc). An exception must not leave entry: catch it there (main.cpp keeps it for the host). */
#ifndef PORT_FIBER_H
#define PORT_FIBER_H
#include <stddef.h>

struct Fiber;

/* a fiber that will run entry(arg) on a stack of stack_bytes; nullptr if none could be made */
Fiber *fiber_create(size_t stack_bytes, void (*entry)(void *), void *arg);
/* from the host: run f until it yields (1) or its entry returns (0) */
int fiber_resume(Fiber *f);
/* in a fiber: back to the host; returns when the host resumes it */
void fiber_yield(void);
/* 1 when called on a fiber */
int fiber_running(void);
/* after its entry returned (or before it ever ran) */
void fiber_destroy(Fiber *f);
#endif
