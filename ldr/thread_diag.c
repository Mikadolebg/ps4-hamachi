/*
Engine threads: when they start, and how many are left.

A new thread waits until the engine is back in its event loop
(engine_loop_turn). hamachid's resolver starts its worker, and only then
stores the descriptor that the worker closes to report its end (0x50ba16,
0x50bafa). A numeric address is resolved here in microseconds: a worker that
finished first closed a number that was never set, and the engine waited for
its end for ever, in the middle of its login.

The rest is diagnostic only. impl_exit() frees every
tracked allocation (resource_collect) and the next ldr_main() unmaps and
reloads both ELFs, but nothing stops or joins the engine's worker threads
(pthread_cancel is a no-op). Whether worker threads are still alive at that
point depends on timing, so the threads are counted from creation to
return / pthread_exit and the count is logged at every emulated exit and
engine start.
*/

#include <errno.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include "stdio_lock.h"

extern FILE* log_handle;

static int threads_alive;
static int threads_created;
static __thread int is_engine_thread;

struct thread_start
{
    void* (*routine)(void*);
    void* argument;
    unsigned int turn; /* of the event loop, when it was created */
};

/* A creator that never comes back to the loop does not hold a thread any
   longer than this. */
#define START_WAIT_S 1

static pthread_mutex_t turn_lock = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t turn_cond = PTHREAD_COND_INITIALIZER;
static unsigned int turn; /* counts the turns that found a thread waiting */
static int starting;      /* threads created that have not begun */

/* Called at each wait of the event loop: the threads created since the
   last one may begin. */
void engine_loop_turn(void)
{
    if(!__atomic_load_n(&starting, __ATOMIC_ACQUIRE))
        return;
    pthread_mutex_lock(&turn_lock);
    turn++;
    pthread_cond_broadcast(&turn_cond);
    pthread_mutex_unlock(&turn_lock);
}

static unsigned int current_turn(void)
{
    pthread_mutex_lock(&turn_lock);
    unsigned int now = turn;
    pthread_mutex_unlock(&turn_lock);
    return now;
}

static void wait_for_turn(unsigned int created)
{
    struct timespec limit;
    clock_gettime(CLOCK_REALTIME, &limit); /* pthread_cond_timedwait's */
    limit.tv_sec += START_WAIT_S;
    pthread_mutex_lock(&turn_lock);
    while(turn == created && pthread_cond_timedwait(&turn_cond, &turn_lock, &limit) != ETIMEDOUT)
        ;
    pthread_mutex_unlock(&turn_lock);
    __atomic_sub_fetch(&starting, 1, __ATOMIC_ACQ_REL);
}

static void thread_finished(void)
{
    if(is_engine_thread)
    {
        is_engine_thread = 0;
        __atomic_sub_fetch(&threads_alive, 1, __ATOMIC_ACQ_REL);
    }
}

static void* engine_thread_entry(void* p)
{
    struct thread_start start = *(struct thread_start*)p;
    free(p);
    wait_for_turn(start.turn);
    is_engine_thread = 1;
    void* result = start.routine(start.argument);
    thread_finished();
    return result;
}

int impl_pthread_create(pthread_t* thread, const pthread_attr_t* attr,
                        void* (*routine)(void*), void* argument)
{
    struct thread_start* start = malloc(sizeof(*start));
    if(!start)
        return pthread_create(thread, attr, routine, argument); /* untracked, unchanged */
    start->routine = routine;
    start->argument = argument;
    start->turn = current_turn();
    __atomic_add_fetch(&starting, 1, __ATOMIC_ACQ_REL);
    __atomic_add_fetch(&threads_alive, 1, __ATOMIC_ACQ_REL);
    int rc = pthread_create(thread, attr, engine_thread_entry, start);
    if(rc)
    {
        __atomic_sub_fetch(&threads_alive, 1, __ATOMIC_ACQ_REL);
        __atomic_sub_fetch(&starting, 1, __ATOMIC_ACQ_REL);
        free(start);
    }
    else
        __atomic_add_fetch(&threads_created, 1, __ATOMIC_RELAXED);
    return rc;
}

void impl_pthread_exit(void* value)
{
    thread_finished();
    pthread_exit(value);
}

int thread_diag_alive(void)
{
    return __atomic_load_n(&threads_alive, __ATOMIC_ACQUIRE);
}

void thread_diag_report(const char* when)
{
    int alive = thread_diag_alive();
    int created = __atomic_load_n(&threads_created, __ATOMIC_RELAXED);
    stdio_lock();
    printf("[ldr] %s: %d engine thread(s) still running (%d created since load)\n", when, alive, created);
    if(log_handle)
    {
        fprintf(log_handle, "[ldr] %s: %d engine thread(s) still running (%d created since load)\n",
                when, alive, created);
        fflush(log_handle);
    }
    stdio_unlock();
}
