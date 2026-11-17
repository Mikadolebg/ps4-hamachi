/* Host tests for ldr/linux_mutex.c (Linux/WSL, glibc), from the repo root:
     gcc -g -O1 -Wall -fsanitize=thread -pthread -o /tmp/tlm ldr/tests/test_linux_mutex.c && /tmp/tlm
   Also checks binary compatibility with the real glibc pthread_mutex_t. */
#define _GNU_SOURCE   /* glibc's *_MUTEX_INITIALIZER_NP static initializers */
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../linux_mutex.c"

#define CHECK(condition) do { \
    if(!(condition)) { \
        fprintf(stderr, "FAILED line %d: %s\n", __LINE__, #condition); \
        return 1; \
    } \
} while(0)

static int test_glibc_layout(void)
{
    /* The engine's static initializers are glibc's: same size, same kind field. */
    CHECK(sizeof(pthread_mutex_t) == sizeof(struct linux_mutex));
    pthread_mutex_t normal = PTHREAD_MUTEX_INITIALIZER;
    pthread_mutex_t recursive = PTHREAD_RECURSIVE_MUTEX_INITIALIZER_NP;
    pthread_mutex_t errorcheck = PTHREAD_ERRORCHECK_MUTEX_INITIALIZER_NP;
    struct linux_mutex m;
    memcpy(&m, &normal, sizeof(m));
    CHECK(m.lock == 0 && m.owner == 0 && m.kind == LINUX_MUTEX_NORMAL);
    memcpy(&m, &recursive, sizeof(m));
    CHECK(m.kind == LINUX_MUTEX_RECURSIVE);
    memcpy(&m, &errorcheck, sizeof(m));
    CHECK(m.kind == LINUX_MUTEX_ERRORCHECK);
    /* glibc's own attribute encoding for the kind */
    pthread_mutexattr_t attr;
    pthread_mutexattr_init(&attr);
    pthread_mutexattr_settype(&attr, PTHREAD_MUTEX_RECURSIVE);
    CHECK(impl_pthread_mutex_init(&m, (const int*)&attr) == 0 && m.kind == LINUX_MUTEX_RECURSIVE);
    pthread_mutexattr_destroy(&attr);
    CHECK(impl_pthread_mutex_init(&m, 0) == 0 && m.kind == LINUX_MUTEX_NORMAL);
    return 0;
}

#define THREADS 8
#define ROUNDS 20000
static struct linux_mutex shared;        /* zero = PTHREAD_MUTEX_INITIALIZER */
static long counter;                     /* deliberately non-atomic */
static int inside;

static void* worker(void* unused)
{
    (void)unused;
    for(int i = 0; i < ROUNDS; i++)
    {
        if(impl_pthread_mutex_lock(&shared))
            abort();
        if(__atomic_add_fetch(&inside, 1, __ATOMIC_RELAXED) != 1)
            abort();                     /* two threads inside: exclusion broken */
        counter++;
        __atomic_sub_fetch(&inside, 1, __ATOMIC_RELAXED);
        if(impl_pthread_mutex_unlock(&shared))
            abort();
    }
    return 0;
}

static int test_exclusion(void)
{
    pthread_t t[THREADS];
    for(int i = 0; i < THREADS; i++)
        CHECK(pthread_create(&t[i], 0, worker, 0) == 0);
    for(int i = 0; i < THREADS; i++)
        CHECK(pthread_join(t[i], 0) == 0);
    CHECK(counter == (long)THREADS * ROUNDS);
    CHECK(shared.lock == 0 && shared.owner == 0);
    return 0;
}

static struct linux_mutex held;
static int foreign_unlock_result, foreign_lock_done;

static void* foreign_unlock(void* unused)
{
    (void)unused;
    foreign_unlock_result = impl_pthread_mutex_unlock(&held);
    return 0;
}

static void* foreign_lock(void* unused)
{
    (void)unused;
    impl_pthread_mutex_lock(&held);      /* must wait for the owner */
    __atomic_store_n(&foreign_lock_done, 1, __ATOMIC_RELEASE);
    impl_pthread_mutex_unlock(&held);
    return 0;
}

static int test_rules(void)
{
    /* owner relock: EDEADLK for every non-recursive kind, no self-deadlock */
    for(int kind = 0; kind <= 3; kind++)
    {
        if(kind == LINUX_MUTEX_RECURSIVE)
            continue;
        struct linux_mutex m = {0};
        m.kind = kind;
        CHECK(impl_pthread_mutex_lock(&m) == 0);
        CHECK(impl_pthread_mutex_lock(&m) == LINUX_EDEADLK);
        CHECK(impl_pthread_mutex_unlock(&m) == 0);
        CHECK(impl_pthread_mutex_unlock(&m) == LINUX_EPERM);   /* not held anymore */
    }

    /* recursive depth */
    struct linux_mutex r = {0};
    r.kind = LINUX_MUTEX_RECURSIVE;
    for(int i = 0; i < 5; i++)
        CHECK(impl_pthread_mutex_lock(&r) == 0);
    for(int i = 0; i < 4; i++)
        CHECK(impl_pthread_mutex_unlock(&r) == 0 && r.lock == 1);
    CHECK(impl_pthread_mutex_unlock(&r) == 0 && r.lock == 0 && r.owner == 0);

    /* a non-owner can neither release nor take a held lock */
    CHECK(impl_pthread_mutex_lock(&held) == 0);
    pthread_t t;
    CHECK(pthread_create(&t, 0, foreign_unlock, 0) == 0);
    CHECK(pthread_join(t, 0) == 0);
    CHECK(foreign_unlock_result == LINUX_EPERM && held.lock == 1);
    CHECK(pthread_create(&t, 0, foreign_lock, 0) == 0);
    usleep(20000);
    CHECK(__atomic_load_n(&foreign_lock_done, __ATOMIC_ACQUIRE) == 0);
    CHECK(impl_pthread_mutex_unlock(&held) == 0);
    CHECK(pthread_join(t, 0) == 0);
    CHECK(foreign_lock_done == 1 && held.lock == 0);
    return 0;
}

int main(void)
{
    if(test_glibc_layout() || test_rules() || test_exclusion())
        return 1;
    puts("test_linux_mutex: OK");
    return 0;
}
