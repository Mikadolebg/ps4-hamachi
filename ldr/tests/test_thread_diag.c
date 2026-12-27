/* Host tests for ldr/thread_diag.c (Linux/WSL), from the repo root:
     gcc -g -O1 -Wall -fsanitize=thread -pthread -o /tmp/ttd ldr/tests/test_thread_diag.c && /tmp/ttd */
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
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
