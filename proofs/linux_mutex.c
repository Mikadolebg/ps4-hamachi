/* CBMC proof harness: ldr/linux_mutex.c, mutual exclusion.
   Two threads run lock -> critical section -> unlock concurrently on one
   zero-initialized (PTHREAD_MUTEX_INITIALIZER) mutex; CBMC explores every
   interleaving of their atomic steps (bounded by the CAS retry unwinding).
   Properties:
     - never two threads inside the critical section;
     - a successful unlock always leaves the mutex free;
     - a thread that does not hold the lock cannot release it (EPERM). */
#include <pthread.h>

/* Waiting is irrelevant to safety: retry immediately. */
#define LINUX_MUTEX_BACKOFF(attempt) ((void)(attempt))
#include "../ldr/linux_mutex.c"

static struct linux_mutex m;
static int inside;

static void* worker(void* unused)
{
    (void)unused;
    __CPROVER_assert(impl_pthread_mutex_lock(&m) == 0, "lock succeeds");
    inside++;
    __CPROVER_assert(inside == 1, "mutual exclusion");
    inside--;
    __CPROVER_assert(impl_pthread_mutex_unlock(&m) == 0, "unlock by the owner");
    return 0;
}

static void* intruder(void* unused)
{
    (void)unused;
    /* This thread never locks: whatever the interleaving, it must not be
       able to release the worker's lock. */
    __CPROVER_assert(impl_pthread_mutex_unlock(&m) == LINUX_EPERM, "unlock etranger refuse");
    return 0;
}

int main(void)
{
    pthread_t a, b, c;
    pthread_create(&a, 0, worker, 0);
    pthread_create(&b, 0, worker, 0);
    pthread_create(&c, 0, intruder, 0);
    pthread_join(a, 0);
    pthread_join(b, 0);
    pthread_join(c, 0);
    __CPROVER_assert(m.lock == 0 && m.owner == 0, "mutex free at the end");
    return 0;
}
