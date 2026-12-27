/* Host tests for ldr/thread_diag.c (Linux/WSL), from the repo root:
     gcc -g -O1 -Wall -fsanitize=thread -pthread -o /tmp/ttd ldr/tests/test_thread_diag.c && /tmp/ttd */
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include <unistd.h>

FILE* log_handle;   /* defined by glue.c in the real build */
void stdio_lock(void) {}
void stdio_unlock(void) {}

#include "../thread_diag.c"

#define CHECK(condition) do { \
    if(!(condition)) { \
        fprintf(stderr, "FAILED line %d: %s\n", __LINE__, #condition); \
        return 1; \
    } \
} while(0)

static void* returns(void* unused) { (void)unused; return 0; }
static void* exits(void* unused) { (void)unused; impl_pthread_exit(0); return 0; }

/* As hamachid's resolver: the creator stores what the worker reads after
   it has started it. */
static int stored;
static int seen;
static void* reads(void* unused)
{
    (void)unused;
    __atomic_store_n(&seen, stored, __ATOMIC_RELEASE);
    return 0;
}

static double seconds(void)
{
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return t.tv_sec + t.tv_nsec / 1e9;
}

static int release;
static void* blocks(void* unused)
{
    (void)unused;
    while(!__atomic_load_n(&release, __ATOMIC_ACQUIRE))
        usleep(1000);
    return 0;
}

static void* untracked_exit(void* unused)
{
    (void)unused;
    impl_pthread_exit(0);   /* not created through the wrapper */
    return 0;
}

static int wait_alive(int expected)
{
    for(int i = 0; i < 2000 && thread_diag_alive() != expected; i++)
        usleep(1000);
    return thread_diag_alive() == expected;
}

int main(void)
{
    /* A thread sees what its creator stores before going back to the event
       loop, however late. */
    pthread_t late;
    CHECK(impl_pthread_create(&late, 0, reads, 0) == 0);
    usleep(50000);
    stored = 42;
    engine_loop_turn();
    CHECK(pthread_join(late, 0) == 0);
    CHECK(seen == 42);

    /* Without an event loop, it starts all the same, a moment later. */
    double start = seconds();
    CHECK(impl_pthread_create(&late, 0, returns, 0) == 0);
    CHECK(pthread_join(late, 0) == 0);
    CHECK(seconds() - start > 0.5 && seconds() - start < 3);

    pthread_t t[5];
    CHECK(impl_pthread_create(&t[0], 0, returns, 0) == 0);
    CHECK(impl_pthread_create(&t[1], 0, returns, 0) == 0);
    CHECK(impl_pthread_create(&t[2], 0, exits, 0) == 0);
    CHECK(impl_pthread_create(&t[3], 0, exits, 0) == 0);
    CHECK(impl_pthread_create(&t[4], 0, blocks, 0) == 0);
    for(int i = 0; i < 4; i++)
        CHECK(pthread_join(t[i], 0) == 0);
    CHECK(wait_alive(1));                 /* only the blocked one is left */
    thread_diag_report("test (attendu: 1)");
    __atomic_store_n(&release, 1, __ATOMIC_RELEASE);
    CHECK(pthread_join(t[4], 0) == 0);
    CHECK(wait_alive(0));

    pthread_t plain;
    CHECK(pthread_create(&plain, 0, untracked_exit, 0) == 0);
    CHECK(pthread_join(plain, 0) == 0);
    CHECK(thread_diag_alive() == 0);      /* untracked exit leaves the count alone */
    puts("test_thread_diag: OK");
    return 0;
}
