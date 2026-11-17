/* CBMC proof harness: ldr/runtime_compat.c impl_pthread_once().
   Two threads race on one Linux pthread_once_t (0 = PTHREAD_ONCE_INIT);
   CBMC explores every interleaving (waiting loop bounded by unwinding):
     - the init routine runs exactly once;
     - no thread returns before the init routine has completed. */
#include <errno.h>
#include <pthread.h>
#include <unistd.h>

int* impl___errno_location(void) { return &errno; }
#define usleep(us) ((void)(us))   /* waiting is irrelevant to safety */
#include "../ldr/runtime_compat.c"

static int once;
static int init_runs, init_done;

static void init(void)
{
    init_runs++;
    init_done = 1;
}

static void* racer(void* unused)
{
    (void)unused;
    impl_pthread_once(&once, init);
    __CPROVER_assert(init_done == 1, "returns only after the initialization");
    return 0;
}

int main(void)
{
    pthread_t a, b;
    pthread_create(&a, 0, racer, 0);
    pthread_create(&b, 0, racer, 0);
    pthread_join(a, 0);
    pthread_join(b, 0);
    __CPROVER_assert(init_runs == 1, "initialization runs exactly once");
    return 0;
}
