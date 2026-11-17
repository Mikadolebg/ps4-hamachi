/*
Linux-ABI pthread mutexes for the engine.

hamachid 2.1.0.203 calls pthread_mutex_lock, _unlock and _init (635 / 556 / 2
call sites). Most of them are on the log mutex 0x97e740, used only when the
engine logs to a file (byte 0x97f780). The native lock cannot be used: it
reads the first 8 bytes of the 40-byte glibc object as a libthr pointer
(NIDs 7H0iTOciTLo / 2Z+PpY6CaJg in libkernel.sprx; FreeBSD's default mutex
type is ERRORCHECK).

This file gives them real semantics on the glibc layout:
  - mutual exclusion through one atomic compare-and-swap on __lock;
  - waiting by polling with bounded backoff (pause, sched_yield, then
    usleep up to ~1 ms): no wake-up protocol, hence no lost wake-up;
  - a thread can never release a lock it does not hold (EPERM), whatever
    the mutex kind, so an unbalanced unlock cannot release another
    thread's lock;
  - an owner relocking a non-recursive mutex gets EDEADLK at once (like
    FreeBSD's ERRORCHECK default) instead of glibc's self-deadlock for the
    NORMAL kind;
  - recursive mutexes (glibc __kind 1, e.g. PTHREAD_RECURSIVE_MUTEX_
    INITIALIZER_NP) count their depth.
Return values are Linux error numbers (pthread functions return them).
*/

#include <limits.h>
#include <sched.h>
#include <string.h>
#include <unistd.h>

#define LINUX_EPERM 1
#define LINUX_EAGAIN 11
#define LINUX_EDEADLK 35

enum
{
    LINUX_MUTEX_NORMAL = 0,      /* PTHREAD_MUTEX_TIMED_NP / DEFAULT */
    LINUX_MUTEX_RECURSIVE = 1,
    LINUX_MUTEX_ERRORCHECK = 2,
    LINUX_MUTEX_ADAPTIVE = 3,
    LINUX_MUTEX_KIND_MASK = 3,
};

/* glibc x86_64 struct __pthread_mutex_s (40 bytes). */
struct linux_mutex
{
    int lock;            /* 0 = free, 1 = held */
    unsigned int count;  /* recursion depth while held */
    int owner;           /* thread token of the holder, 0 when free */
    unsigned int nusers;
    int kind;
    short spins;
    short elision;
    void* list_prev;
    void* list_next;
};

_Static_assert(sizeof(struct linux_mutex) == 40, "glibc pthread_mutex_t is 40 bytes");
_Static_assert(__builtin_offsetof(struct linux_mutex, kind) == 16, "glibc __kind offset");

/* Per-thread non-zero token (thread ids are not guaranteed to fit an int). */
static int next_token;
static __thread int thread_token;

static int self_token(void)
{
    int token = thread_token;
    while(!token)
        token = __atomic_add_fetch(&next_token, 1, __ATOMIC_RELAXED);
    thread_token = token;
    return token;
}

#ifndef LINUX_MUTEX_BACKOFF
#define LINUX_MUTEX_BACKOFF linux_mutex_backoff
#define SPIN_ATTEMPTS 64u
#define YIELD_ATTEMPTS 128u
#define MAX_SLEEP_SHIFT 5u   /* 32 us << 5 = 1024 us */
static void linux_mutex_backoff(unsigned attempt)
{
    if(attempt < SPIN_ATTEMPTS)
        __builtin_ia32_pause();
    else if(attempt < YIELD_ATTEMPTS)
        sched_yield();
    else
    {
        unsigned shift = attempt - YIELD_ATTEMPTS;
        usleep(32u << (shift < MAX_SLEEP_SHIFT ? shift : MAX_SLEEP_SHIFT));
    }
}
#endif

int impl_pthread_mutex_init(struct linux_mutex* mutex, const int* attr)
{
    memset(mutex, 0, sizeof(*mutex));
    /* glibc keeps the kind in the low bits of pthread_mutexattr_t */
    mutex->kind = attr ? (*attr & LINUX_MUTEX_KIND_MASK) : LINUX_MUTEX_NORMAL;
    return 0;
}

int impl_pthread_mutex_lock(struct linux_mutex* mutex)
{
    int self = self_token();
    int kind = __atomic_load_n(&mutex->kind, __ATOMIC_RELAXED) & LINUX_MUTEX_KIND_MASK;
    /* Only this thread ever stores its own token into owner, so reading
       it back means this thread holds the lock right now. */
    if(__atomic_load_n(&mutex->owner, __ATOMIC_RELAXED) == self)
    {
        if(kind != LINUX_MUTEX_RECURSIVE)
            return LINUX_EDEADLK;
        if(mutex->count == UINT_MAX)
            return LINUX_EAGAIN;
        mutex->count++;
        return 0;
    }
    for(unsigned attempt = 0;; attempt++)
    {
        int expected = 0;
        if(__atomic_compare_exchange_n(&mutex->lock, &expected, 1, 0,
                                       __ATOMIC_ACQUIRE, __ATOMIC_RELAXED))
            break;
        LINUX_MUTEX_BACKOFF(attempt);
    }
    mutex->count = 1;
    __atomic_store_n(&mutex->owner, self, __ATOMIC_RELAXED);
    return 0;
}

int impl_pthread_mutex_unlock(struct linux_mutex* mutex)
{
    int self = self_token();
    if(__atomic_load_n(&mutex->owner, __ATOMIC_RELAXED) != self)
        return LINUX_EPERM;
    if((__atomic_load_n(&mutex->kind, __ATOMIC_RELAXED) & LINUX_MUTEX_KIND_MASK) == LINUX_MUTEX_RECURSIVE
       && mutex->count > 1)
    {
        mutex->count--;
        return 0;
    }
    mutex->count = 0;
    __atomic_store_n(&mutex->owner, 0, __ATOMIC_RELAXED);
    __atomic_store_n(&mutex->lock, 0, __ATOMIC_RELEASE);
    return 0;
}
