/* Host tests for ldr/tun_wait.c (Linux/WSL), from the repo root:
     gcc -g -O1 -Wall -pthread -fsanitize=address,undefined \
         -o /tmp/ttw ldr/tests/test_tun_wait.c && /tmp/ttw
   The driver is replaced by a queue: TUN_IOC_WAIT_PACKET sleeps until the
   queue holds a packet. Checks that a packet wakes the event loop's socket
   at once, only when the waiter is armed, and that a packet queued before
   the arming is not missed. */
#include <errno.h>
#include <pthread.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/ioctl.h>
#include <sys/select.h>
#include <time.h>
#include <unistd.h>

static pthread_mutex_t q_lock = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t q_cond = PTHREAD_COND_INITIALIZER;
static int q_packets;
static int q_fail;   /* TUN_IOC_WAIT_PACKET fails at once */
static int q_caps;

int fake_ioctl(int fd, unsigned long request, ...);
#define ioctl fake_ioctl
#include "../tun_wait.c"
#undef ioctl

int fake_ioctl(int fd, unsigned long request, ...)
{
    (void)fd;
    va_list ap;
    va_start(ap, request);
    int* out = va_arg(ap, int*);
    va_end(ap);
    if(request == (unsigned int)TUN_IOC_GET_CAPS)
    {
        *out = q_caps;
        return 0;
    }
    if(request != (unsigned int)TUN_IOC_WAIT_PACKET)
    {
        errno = ENOTTY;
        return -1;
    }
    pthread_mutex_lock(&q_lock);
    if(q_fail)
    {
        pthread_mutex_unlock(&q_lock);
        errno = EIO;
        return -1;
    }
    while(!q_packets)
        pthread_cond_wait(&q_cond, &q_lock);
    pthread_mutex_unlock(&q_lock);
    *out = 0;
    return 0;
}

static void queue_packets(int n)
{
    pthread_mutex_lock(&q_lock);
    q_packets = n;
    pthread_cond_broadcast(&q_cond);
    pthread_mutex_unlock(&q_lock);
}

static double now_ms(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return ts.tv_sec * 1e3 + ts.tv_nsec / 1e6;
}

/* Milliseconds until the wake socket is readable, or -1 after limit_ms. */
static double wait_wake(int limit_ms)
{
    double start = now_ms();
    fd_set r;
    FD_ZERO(&r);
    FD_SET(tun_wait_fd(), &r);
    struct timeval tv = {0, limit_ms * 1000};
    if(select(tun_wait_fd() + 1, &r, NULL, NULL, &tv) <= 0)
        return -1;
    tun_wait_drain();
    return now_ms() - start;
}

#define CHECK(condition) do { \
    if(!(condition)) { \
        fprintf(stderr, "FAILED line %d: %s\n", __LINE__, #condition); \
        return 1; \
    } \
} while(0)

int main(void)
{
    q_caps = TUN_CAP_NONBLOCKING_READ;                   /* older payload */
    CHECK(tun_wait_start(3) == -1 && !tun_wait_active() && tun_wait_fd() == -1);
    tun_wait_arm();                                      /* no-op */
    ldr_wake_epoll();                                    /* no-op */

    q_caps = TUN_CAP_NONBLOCKING_READ | TUN_CAP_WAIT_PACKET;
    CHECK(tun_wait_start(3) == 0 && tun_wait_active() && tun_wait_fd() >= 0);
    CHECK(tun_wait_start(3) == 0);                       /* once per process */

    queue_packets(1);                                    /* not armed: silence */
    CHECK(wait_wake(100) < 0);

    tun_wait_arm();                                      /* queued before arming */
    double t = wait_wake(1000);
    CHECK(t >= 0 && t < 20);

    queue_packets(0);                                    /* drained, then armed */
    tun_wait_arm();
    CHECK(wait_wake(100) < 0);
    double worst = 0;
    for(int i = 0; i < 200; i++)
    {
        double sent = now_ms();
        queue_packets(1);
        t = wait_wake(1000);
        CHECK(t >= 0);
        t = now_ms() - sent;
        if(t > worst)
            worst = t;
        queue_packets(0);
        tun_wait_arm();
    }
    printf("test_tun_wait: packet -> wake-up, worst of 200: %.3f ms\n", worst);
    CHECK(worst < 20);

    tun_wait_arm();                                      /* already armed: one wake */
    queue_packets(1);
    CHECK(wait_wake(1000) >= 0);
    CHECK(wait_wake(100) < 0);

    ldr_wake_epoll();                                    /* other loader events */
    CHECK(wait_wake(100) >= 0);

    pthread_mutex_lock(&q_lock);                         /* driver error: bounded rate */
    q_fail = 1;
    pthread_mutex_unlock(&q_lock);
    queue_packets(0);
    for(int i = 0; i < 2; i++)
    {
        tun_wait_arm();
        double s = now_ms();
        CHECK(wait_wake(1000) >= 0);
        CHECK(now_ms() - s >= 40);
    }
    puts("test_tun_wait: OK");
    return 0;
}
