/* watchdog.cpp -- a time limit on what this thread runs (watchdog.h).
 *
 * One thread, made at the first arming and never ended, waits on a condition variable for the
 * armed thread's time to be up. Its state is made once with new and never freed: the thread may
 * still wait on it while the program ends, after static objects are destroyed. */
#include "watchdog.h"
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <mutex>
#include <new>
#include <thread>
#ifdef _WIN32
#include <windows.h>
#else
#include <errno.h>
#include <pthread.h>
#include <signal.h>
/* the signal the armed thread is stopped with: SIGURG, whose default is to be ignored, so a stray
 * one harms nothing (Go stops its goroutines with it the same way) */
#define WATCHDOG_SIGNAL SIGURG
#endif

using Clock = std::chrono::steady_clock;

struct Dog {
    std::mutex mu;
    std::condition_variable cv;
    bool armed = false, fired = false;
    Clock::time_point deadline;
    std::atomic<std::thread::id> owner{};
    /* the pauses, kept by the armed thread alone and without the mutex (the game's build_check is
     * paused out thousands of times a run): their time so far, and the one going on (0: none), in
     * the clock's ticks; depth is the armed thread's own */
    std::atomic<bool> live{false};
    std::atomic<int64_t> paused_ticks{0}, pause_from{0};
    int depth = 0;
    WatchdogFire fire = nullptr;
    void *arg = nullptr;
#ifdef _WIN32
    HANDLE thread = nullptr; /* the armed thread, to suspend */
#else
    pthread_t thread;
#endif
};

static Dog *s_dog;
static std::once_flag s_once;
static bool s_started;

#ifndef _WIN32
/* what the signal handler calls: set just before the signal is sent, taken by the handler or by
 * watchdog_disarm, whichever comes first (lock-free atomics: safe in a handler) */
static std::atomic<WatchdogFire> s_sig_fire;
static std::atomic<void *> s_sig_arg;

static void on_signal(int)
{
    int saved = errno;
    WatchdogFire f = s_sig_fire.exchange(nullptr);
    if (f)
        f(s_sig_arg.load());
    errno = saved;
}
#endif

/* the armed thread stopped where it is, fire called, the thread let go (under the mutex) */
static void fire_now(Dog *d)
{
#ifdef _WIN32
    if (SuspendThread(d->thread) == (DWORD)-1)
        return;
    CONTEXT ctx;
    ctx.ContextFlags = CONTEXT_CONTROL;
    GetThreadContext(d->thread, &ctx); /* returns once the thread has really stopped */
    d->fire(d->arg);
    ResumeThread(d->thread);
#else
    s_sig_arg.store(d->arg);
    s_sig_fire.store(d->fire);
    pthread_kill(d->thread, WATCHDOG_SIGNAL);
#endif
}

static int64_t ticks(Clock::time_point t)
{
    return (int64_t)t.time_since_epoch().count();
}

/* wait on the condition variable until t on the steady clock, at most 100 ms at a time, through
 * the system clock: libstdc++ waits on the steady clock with pthread_cond_clockwait, which needs
 * glibc 2.30, and the Linux release runs on glibc 2.29 (tools/release.sh checks it). dog_main
 * reads the steady clock again after every wake, so a jump of the system clock only wakes it
 * early or by up to 100 ms late. */
static void wait_until(Dog *d, std::unique_lock<std::mutex> &lk, Clock::time_point t)
{
    Clock::duration left = t - Clock::now();
    if (left <= Clock::duration::zero())
        return;
    if (left > std::chrono::milliseconds(100))
        left = std::chrono::milliseconds(100);
    d->cv.wait_until(lk,
                     std::chrono::system_clock::now()
                         + std::chrono::duration_cast<std::chrono::system_clock::duration>(left));
}

static void dog_main(Dog *d)
{
    std::unique_lock<std::mutex> lk(d->mu);
    for (;;) {
        if (!d->armed || d->fired) {
            d->cv.wait(lk);
            continue;
        }
        Clock::time_point now = Clock::now();
        if (now < d->deadline) {
            wait_until(d, lk, d->deadline);
            continue;
        }
        /* the deadline moved on by the pauses: while one goes on, look again a little later */
        int64_t from = d->pause_from.load();
        if (from) {
            wait_until(d, lk, Clock::now() + std::chrono::milliseconds(10));
            continue;
        }
        Clock::time_point due = d->deadline + Clock::duration(d->paused_ticks.load());
        if (now < due) {
            wait_until(d, lk, due);
            continue;
        }
        d->fired = true;
        fire_now(d);
    }
}

static void start(void)
{
#ifndef _WIN32
    struct sigaction sa = {};
    sa.sa_handler = on_signal;
    sigemptyset(&sa.sa_mask);
    sa.sa_flags = SA_RESTART; /* a system call the signal interrupts goes on */
    if (sigaction(WATCHDOG_SIGNAL, &sa, nullptr) != 0)
        return;
#endif
    Dog *d = new (std::nothrow) Dog;
    if (!d)
        return;
    try {
        std::thread(dog_main, d).detach();
    } catch (...) {
        delete d;
        return;
    }
    s_dog = d;
    s_started = true;
}

extern "C" int watchdog_arm(uint32_t ms, WatchdogFire fire, void *arg)
{
    std::call_once(s_once, start);
    if (!s_started || !fire)
        return -1;
    Dog *d = s_dog;
    std::lock_guard<std::mutex> lk(d->mu);
    if (d->armed)
        return -1;
#ifdef _WIN32
    HANDLE h = nullptr;
    if (!DuplicateHandle(GetCurrentProcess(), GetCurrentThread(), GetCurrentProcess(), &h,
                         THREAD_SUSPEND_RESUME | THREAD_GET_CONTEXT, FALSE, 0))
        return -1;
    d->thread = h;
#else
    sigset_t set;
    sigemptyset(&set);
    sigaddset(&set, WATCHDOG_SIGNAL);
    pthread_sigmask(SIG_UNBLOCK, &set, nullptr); /* this thread must get it */
    d->thread = pthread_self();
#endif
    d->owner.store(std::this_thread::get_id());
    d->fire = fire;
    d->arg = arg;
    d->fired = false;
    d->paused_ticks.store(0);
    d->pause_from.store(0);
    d->depth = 0;
    d->live.store(true);
    d->deadline = Clock::now() + std::chrono::milliseconds(ms);
    d->armed = true;
    d->cv.notify_one();
    return 0;
}

extern "C" void watchdog_disarm(void)
{
    if (!s_started)
        return;
    Dog *d = s_dog;
    std::lock_guard<std::mutex> lk(d->mu);
    if (!d->armed || d->owner.load() != std::this_thread::get_id())
        return;
    d->armed = false;
    d->live.store(false);
#ifdef _WIN32
    CloseHandle(d->thread);
    d->thread = nullptr;
#else
    /* a signal sent but not handled yet finds nothing to call */
    s_sig_fire.store(nullptr);
#endif
    d->cv.notify_one();
}

/* the armed thread's own: no mutex, no waking the watchdog (it reads the pauses when its time is up) */
static bool is_owner(Dog *d)
{
    return d->live.load() && d->owner.load() == std::this_thread::get_id();
}

extern "C" void watchdog_pause(void)
{
    if (!s_started || !is_owner(s_dog))
        return;
    Dog *d = s_dog;
    if (d->depth++ == 0)
        d->pause_from.store(ticks(Clock::now()));
}

extern "C" void watchdog_resume(void)
{
    if (!s_started || !is_owner(s_dog))
        return;
    Dog *d = s_dog;
    if (d->depth == 0 || --d->depth != 0)
        return;
    int64_t from = d->pause_from.load();
    d->paused_ticks.fetch_add(ticks(Clock::now()) - from);
    d->pause_from.store(0);
}
