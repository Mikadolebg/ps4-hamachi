/*
The sleep of the epoll emulation (glue.c, impl_epoll_wait).

The event loop sleeps in select() on the engine's sockets and on the
loader's wake-up socket, so that any of them ends the sleep at once. But the
loop must never spin when select() does not sleep: should it fail, or return
before its timeout with nothing ready, the rest of the time is slept with
usleep(). Without this guarantee, an early return turns impl_epoll_wait's
loop into a busy loop on a console core.
*/
#include <errno.h>
#include <stdio.h>
#include <time.h>
#include <unistd.h>
#include "sock_wait.h"
#include "stdio_lock.h"

extern FILE* log_handle;

long long ldr_monotonic_ms(void)
{
    struct timespec ts = {0, 0};
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (long long)ts.tv_sec * 1000 + ts.tv_nsec / 1000000;
}

/* Reported once: a failing select() would otherwise fill the logs. */
static void report_select_failure(int err)
{
    static int reported;
    if(reported)
        return;
    reported = 1;
    stdio_lock();
    printf("ldr: select() failed (errno %d), the event loop sleeps without it\n", err);
    if(log_handle)
        fprintf(log_handle, "ldr: select() failed (errno %d), the event loop sleeps without it\n", err);
    stdio_unlock();
}

int sock_wait(int nfds, fd_set* r, fd_set* w, int wait_ms)
{
    long long start = ldr_monotonic_ms();
    int ready = 0;
    if(nfds > 0)
    {
        struct timeval tv = {wait_ms / 1000, (wait_ms % 1000) * 1000};
        ready = select(nfds, r, w, NULL, &tv);
        if(ready > 0)
            return ready;
        int err = errno;
        if(ready < 0 && err != EINTR)
            report_select_failure(err);
    }
    FD_ZERO(r);
    FD_ZERO(w);
    long long left = wait_ms - (ldr_monotonic_ms() - start);
    if(left > 0)
        usleep((useconds_t)left * 1000);
    return 0;
}
