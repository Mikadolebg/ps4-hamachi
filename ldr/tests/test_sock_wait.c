/* Host tests for ldr/sock_wait.c (Linux/WSL), from the repo root:
     gcc -g -O1 -Wall -Wextra -fsanitize=address,undefined \
         -o /tmp/tsw ldr/tests/test_sock_wait.c && /tmp/tsw
   The event loop's sleep must cost no CPU, whatever select() does: sleep
   its whole timeout, return early with nothing, or fail. Each case runs an
   idle event loop for one second and measures the CPU time it used; the
   same loop without sock_wait's guarantee is measured too, to show the
   busy loop it prevents. */
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/resource.h>
#include <sys/select.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <time.h>
#include <unistd.h>

FILE* log_handle;
void stdio_lock(void) {}
void stdio_unlock(void) {}

enum select_mode { SELECT_REAL, SELECT_RETURNS_AT_ONCE, SELECT_FAILS, SELECT_INTERRUPTED };
static enum select_mode select_mode;

static int fake_select(int n, fd_set* r, fd_set* w, fd_set* e, struct timeval* tv)
{
    switch(select_mode)
    {
    case SELECT_RETURNS_AT_ONCE:
        return 0;
    case SELECT_FAILS:
        errno = EBADF;
        return -1;
    case SELECT_INTERRUPTED:
        errno = EINTR;
        return -1;
    default:
        return select(n, r, w, e, tv);
    }
}

#define select fake_select
#include "../sock_wait.c"
#undef select

#define CHECK(condition) do { \
    if(!(condition)) { \
        fprintf(stderr, "FAILED line %d: %s\n", __LINE__, #condition); \
        return 1; \
    } \
} while(0)

#define IDLE_RUN_MS 1000
#define WAIT_MS 50

static long long cpu_us(void)
{
    struct rusage ru;
    getrusage(RUSAGE_SELF, &ru);
    return (long long)(ru.ru_utime.tv_sec + ru.ru_stime.tv_sec) * 1000000
         + ru.ru_utime.tv_usec + ru.ru_stime.tv_usec;
}

/* For comparison: a wait that trusts select() alone to sleep. */
static int unguarded_wait(int nfds, fd_set* r, fd_set* w, int wait_ms)
{
    struct timeval tv = {wait_ms / 1000, (wait_ms % 1000) * 1000};
    int ready = fake_select(nfds, r, w, NULL, &tv);
    if(ready <= 0)
    {
        FD_ZERO(r);
        FD_ZERO(w);
    }
    return ready > 0 ? ready : 0;
}

/* An idle event loop on one silent socket, as impl_epoll_wait runs it until
   its deadline. Returns the CPU time used, in percent of the elapsed time. */
static double idle_loop_cpu(int (*wait)(int, fd_set*, fd_set*, int), int fd)
{
    long long cpu0 = cpu_us();
    long long start = ldr_monotonic_ms();
    long long deadline = start + IDLE_RUN_MS;
    for(;;)
    {
        long long left = deadline - ldr_monotonic_ms();
        if(left <= 0)
            break;
        fd_set r, w;
        FD_ZERO(&r);
        FD_ZERO(&w);
        FD_SET(fd, &r);
        wait(fd + 1, &r, &w, left < WAIT_MS ? (int)left : WAIT_MS);
    }
    long long elapsed_us = (ldr_monotonic_ms() - start) * 1000;
    return 100.0 * (double)(cpu_us() - cpu0) / (double)elapsed_us;
}

int main(void)
{
    int pair[2];
    CHECK(socketpair(AF_UNIX, SOCK_STREAM, 0, pair) == 0);
    const char* names[] = {"select sleeps", "select returns at once", "select fails", "select interrupted"};

    for(int mode = SELECT_REAL; mode <= SELECT_INTERRUPTED; mode++)
    {
        select_mode = (enum select_mode)mode;
        fd_set r, w;                                     /* a whole timeout, sets emptied */
        FD_ZERO(&r);
        FD_ZERO(&w);
        FD_SET(pair[0], &r);
        long long t0 = ldr_monotonic_ms();
        CHECK(sock_wait(pair[0] + 1, &r, &w, 200) == 0);
        long long slept = ldr_monotonic_ms() - t0;
        CHECK(slept >= 199 && slept < 400);
        CHECK(!FD_ISSET(pair[0], &r));

        double guarded = idle_loop_cpu(sock_wait, pair[0]);
        double unguarded = idle_loop_cpu(unguarded_wait, pair[0]);
        printf("test_sock_wait: %-23s idle CPU %5.2f %% (without the guarantee: %6.2f %%)\n",
               names[mode], guarded, unguarded);
        CHECK(guarded < 2.0);
    }

    select_mode = SELECT_REAL;                           /* a ready socket: at once */
    CHECK(write(pair[1], "x", 1) == 1);
    fd_set r, w;
    FD_ZERO(&r);
    FD_ZERO(&w);
    FD_SET(pair[0], &r);
    long long t0 = ldr_monotonic_ms();
    CHECK(sock_wait(pair[0] + 1, &r, &w, 500) == 1);
    CHECK(ldr_monotonic_ms() - t0 < 50);
    CHECK(FD_ISSET(pair[0], &r));

    FD_ZERO(&r);                                         /* no socket: still sleeps */
    FD_ZERO(&w);
    t0 = ldr_monotonic_ms();
    CHECK(sock_wait(0, &r, &w, 100) == 0);
    CHECK(ldr_monotonic_ms() - t0 >= 99);

    FD_ZERO(&r);                                         /* zero timeout: just looks */
    FD_ZERO(&w);
    FD_SET(pair[1], &r);
    t0 = ldr_monotonic_ms();
    CHECK(sock_wait(pair[1] + 1, &r, &w, 0) == 0);
    CHECK(ldr_monotonic_ms() - t0 < 20);

    puts("test_sock_wait: OK");
    return 0;
}
