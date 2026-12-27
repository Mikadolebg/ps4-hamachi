/*
Engine thread diagnostics.

Diagnostic only: threads are not changed. impl_exit() frees every
tracked allocation (resource_collect) and the next ldr_main() unmaps and
reloads both ELFs, but nothing stops or joins the engine's worker threads
(pthread_cancel is a no-op). Whether worker threads are still alive at that
point depends on timing, so the threads are counted from creation to
return / pthread_exit and the count is logged at every emulated exit and
engine start.
*/

#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include "stdio_lock.h"

extern FILE* log_handle;

static int threads_alive;
static int threads_created;
static __thread int is_engine_thread;

struct thread_start
{
    void* (*routine)(void*);
    void* argument;
};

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
    __atomic_add_fetch(&threads_alive, 1, __ATOMIC_ACQ_REL);
    int rc = pthread_create(thread, attr, engine_thread_entry, start);
    if(rc)
    {
        __atomic_sub_fetch(&threads_alive, 1, __ATOMIC_ACQ_REL);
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
