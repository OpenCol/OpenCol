/* fiber.cpp -- fibers (fiber.h): Windows's own, else ucontext. */
#ifndef _WIN32
#define _XOPEN_SOURCE 600 /* (ucontext: macOS's header refuses without it) */
#if defined(__APPLE__)
#define _DARWIN_C_SOURCE /* (MAP_ANON) */
#endif
#endif
#include "fiber.h"
#include <stdint.h>
#include <stdlib.h>

#if defined(__has_feature)
#if __has_feature(address_sanitizer)
#define FIBER_ASAN 1
#endif
#endif
#if defined(__SANITIZE_ADDRESS__)
#define FIBER_ASAN 1
#endif
#ifdef FIBER_ASAN
/* AddressSanitizer keeps a shadow of each stack: it is told when the stack changes */
#include <sanitizer/common_interface_defs.h>
#endif

static Fiber *s_current; /* the fiber running, or none: the host */

#ifdef _WIN32
#include <windows.h>

struct Fiber {
    void *handle;
    void *host;
    void (*entry)(void *);
    void *arg;
    int done;
};

static void *s_host_fiber; /* the thread, made a fiber once */

static void WINAPI fiber_main(void *p)
{
    Fiber *f = (Fiber *)p;
    f->entry(f->arg);
    f->done = 1;
    for (;;) /* a fiber's function must never return: the thread would end */
        SwitchToFiber(f->host);
}

Fiber *fiber_create(size_t stack_bytes, void (*entry)(void *), void *arg)
{
    if (!s_host_fiber) {
        s_host_fiber = ConvertThreadToFiberEx(nullptr, FIBER_FLAG_FLOAT_SWITCH);
        if (!s_host_fiber) /* already a fiber (another library made it one) */
            s_host_fiber = GetCurrentFiber();
    }
    Fiber *f = (Fiber *)calloc(1, sizeof *f);
    if (!f)
        return nullptr;
    f->entry = entry;
    f->arg = arg;
    f->handle = CreateFiberEx(64 << 10, stack_bytes, FIBER_FLAG_FLOAT_SWITCH, fiber_main, f);
    if (!f->handle) {
        free(f);
        return nullptr;
    }
    return f;
}

int fiber_resume(Fiber *f)
{
    if (f->done)
        return 0;
    f->host = GetCurrentFiber();
    Fiber *was = s_current;
    s_current = f;
    SwitchToFiber(f->handle);
    s_current = was;
    return !f->done;
}

void fiber_yield(void)
{
    if (s_current)
        SwitchToFiber(s_current->host);
}

void fiber_destroy(Fiber *f)
{
    if (!f)
        return;
    DeleteFiber(f->handle);
    free(f);
}

#else
#include <sys/mman.h>
#include <ucontext.h>
#include <unistd.h>
#if defined(__clang__)
#pragma clang diagnostic ignored "-Wdeprecated-declarations"
#elif defined(__GNUC__)
#pragma GCC diagnostic ignored "-Wdeprecated-declarations"
#endif

struct Fiber {
    ucontext_t ctx, host;
    void (*entry)(void *);
    void *arg;
    uint8_t *map; /* the stack, a guard page below it */
    size_t map_bytes, page;
    int done;
#ifdef FIBER_ASAN
    void *fake;              /* ASan's fake stack of the side switched away from */
    const void *host_bottom; /* the host's stack, learned on the first switch in */
    size_t host_size;
#endif
};

static Fiber *s_starting; /* makecontext passes ints; the fiber it starts, by a static */

/* getcontext returns twice: nothing of the caller's may live across it (GCC's -Wclobbered), so it
 * has a function of its own */
__attribute__((noinline)) static int context_now(ucontext_t *ctx)
{
    return getcontext(ctx);
}

static void fiber_main(void)
{
    Fiber *f = s_starting;
#ifdef FIBER_ASAN
    __sanitizer_finish_switch_fiber(nullptr, &f->host_bottom, &f->host_size);
#endif
    f->entry(f->arg);
    f->done = 1;
#ifdef FIBER_ASAN
    __sanitizer_start_switch_fiber(nullptr, f->host_bottom, f->host_size); /* (this stack ends) */
#endif
    setcontext(&f->host);
}

Fiber *fiber_create(size_t stack_bytes, void (*entry)(void *), void *arg)
{
    Fiber *f = (Fiber *)calloc(1, sizeof *f);
    if (!f)
        return nullptr;
    f->entry = entry;
    f->arg = arg;
    f->page = (size_t)sysconf(_SC_PAGESIZE);
    f->map_bytes = (stack_bytes + f->page - 1) / f->page * f->page + f->page;
    void *m = mmap(nullptr, f->map_bytes, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANON, -1, 0);
    if (m == MAP_FAILED) {
        free(f);
        return nullptr;
    }
    f->map = (uint8_t *)m;
    mprotect(f->map, f->page, PROT_NONE); /* a stack that overflows stops at once */
    if (context_now(&f->ctx) != 0) {
        munmap(f->map, f->map_bytes);
        free(f);
        return nullptr;
    }
    f->ctx.uc_stack.ss_sp = f->map + f->page;
    f->ctx.uc_stack.ss_size = f->map_bytes - f->page;
    f->ctx.uc_link = nullptr;
    makecontext(&f->ctx, fiber_main, 0);
    return f;
}

int fiber_resume(Fiber *f)
{
    if (f->done)
        return 0;
    Fiber *was = s_current;
    s_current = f;
    s_starting = f;
#ifdef FIBER_ASAN
    __sanitizer_start_switch_fiber(&f->fake, f->map + f->page, f->map_bytes - f->page);
#endif
    swapcontext(&f->host, &f->ctx);
#ifdef FIBER_ASAN
    __sanitizer_finish_switch_fiber(f->fake, nullptr, nullptr);
#endif
    s_current = was;
    return !f->done;
}

void fiber_yield(void)
{
    Fiber *f = s_current;
    if (!f)
        return;
#ifdef FIBER_ASAN
    void *fake = nullptr;
    __sanitizer_start_switch_fiber(&fake, f->host_bottom, f->host_size);
#endif
    swapcontext(&f->ctx, &f->host);
#ifdef FIBER_ASAN
    __sanitizer_finish_switch_fiber(fake, &f->host_bottom, &f->host_size);
#endif
}

void fiber_destroy(Fiber *f)
{
    if (!f)
        return;
    munmap(f->map, f->map_bytes);
    free(f);
}
#endif

int fiber_running(void)
{
    return s_current != nullptr;
}
