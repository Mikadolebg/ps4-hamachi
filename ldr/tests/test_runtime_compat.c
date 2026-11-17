/* Host tests for ldr/runtime_compat.c (Linux/WSL):
     gcc -O1 -Wall -Wextra -pthread -o /tmp/trc ldr/tests/test_runtime_compat.c && /tmp/trc
   Also run with -fsanitize=thread to check the once/futex emulation. */
#include <errno.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>

int* impl___errno_location(void) { return &errno; }

#include "../runtime_compat.c"

#define CHECK(condition) do { \
    if(!(condition)) { \
        fprintf(stderr, "FAILED line %d: %s\n", __LINE__, #condition); \
        return 1; \
    } \
} while(0)

#define THREADS 8

static int once_word;           /* Linux PTHREAD_ONCE_INIT == 0 */
static int init_calls;
static int observed_after_once[THREADS];

static void slow_init(void)
{
    __atomic_add_fetch(&init_calls, 1, __ATOMIC_RELAXED);
    usleep(20000);              /* force the other threads to wait */
}

static void* once_worker(void* argument)
{
    long id = (long)argument;
    impl_pthread_once(&once_word, slow_init);
    observed_after_once[id] = __atomic_load_n(&init_calls, __ATOMIC_ACQUIRE);
    return 0;
}

static int test_once(void)
{
    pthread_t threads[THREADS];
    for(long i = 0; i < THREADS; i++)
        CHECK(pthread_create(&threads[i], 0, once_worker, (void*)i) == 0);
    for(int i = 0; i < THREADS; i++)
        CHECK(pthread_join(threads[i], 0) == 0);
    CHECK(init_calls == 1);
    for(int i = 0; i < THREADS; i++)
        CHECK(observed_after_once[i] == 1);   /* nobody returned before init finished */
    CHECK(impl_pthread_once(&once_word, slow_init) == 0);
    CHECK(init_calls == 1);
    return 0;
}

static int test_single_threaded_flag(void)
{
    /* libstdc++ takes its multi-threaded (atomic) paths only when 0. */
    CHECK(linux_libc_single_threaded == 0);
    return 0;
}

static int futex_word;

static void* release_guard(void* unused)
{
    (void)unused;
    usleep(5000);
    __atomic_store_n(&futex_word, 1, __ATOMIC_RELEASE);
    impl_syscall(LINUX_SYS_futex, (long)&futex_word, LINUX_FUTEX_WAKE | LINUX_FUTEX_PRIVATE_FLAG, 0x7fffffff, 0, 0);
    return 0;
}

static int test_futex(void)
{
    /* Value mismatch: EAGAIN without sleeping. */
    futex_word = 5;
    errno = 0;
    CHECK(impl_syscall(LINUX_SYS_futex, (long)&futex_word, LINUX_FUTEX_WAIT, 4, 0, 0) == -1);
    CHECK(errno == LINUX_EAGAIN);

    /* Same loop shape as __cxa_guard_acquire: wait while the word is 0x10100. */
    futex_word = 0x10100;
    pthread_t releaser;
    CHECK(pthread_create(&releaser, 0, release_guard, 0) == 0);
    int spins = 0;
    while(__atomic_load_n(&futex_word, __ATOMIC_ACQUIRE) == 0x10100)
    {
        CHECK(impl_syscall(LINUX_SYS_futex, (long)&futex_word, LINUX_FUTEX_WAIT, 0x10100, 0, 0) == 0);
        CHECK(++spins < 10000);
    }
    CHECK(pthread_join(releaser, 0) == 0);
    CHECK(futex_word == 1);

    CHECK(impl_syscall(LINUX_SYS_futex, (long)&futex_word, LINUX_FUTEX_WAKE, 1, 0, 0) == 0);
    errno = 0;
    CHECK(impl_syscall(LINUX_SYS_futex, (long)&futex_word, 9 /* FUTEX_WAIT_BITSET */, 1, 0, 0) == -1);
    CHECK(errno == LINUX_ENOSYS);
    errno = 0;
    CHECK(impl_syscall(39 /* getpid */, 0, 0, 0, 0, 0) == -1);
    CHECK(errno == LINUX_ENOSYS);
    return 0;
}

int main(void)
{
    if(test_single_threaded_flag() || test_once() || test_futex())
        return 1;
    puts("test_runtime_compat: OK");
    return 0;
}
