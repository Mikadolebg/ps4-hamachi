/*
Wake-ups for the epoll emulation (glue.c, impl_epoll_wait).

The PS4's select() cannot watch the tun device (it blocks forever on it).
Polling the device would add up to the polling period to every packet
leaving the console. Instead, a waiter thread sleeps in the driver
(TUN_IOC_WAIT_PACKET) until a packet is queued, and then wakes the event
loop through a pair of loopback UDP sockets: the receiving one is part of
the select() the event loop sleeps in, next to the engine's sockets.

Protocol, without lost wake-ups:
  - the event loop reads the device until it is empty, then arms the
    waiter (tun_wait_arm);
  - the armed waiter sleeps in the driver; the driver returns as soon as a
    packet is queued, including one queued before the sleep began, so a
    packet arriving between the last read and the arming is not missed;
  - the waiter sends one byte, and sleeps again only once re-armed: while
    the event loop drains the device, the waiter stays idle.
The other wake-up sources of the event loop (the loader's fake ARP replies,
a pipe whose other end was closed) send a byte as well (ldr_wake_epoll).

Everything here lives as long as the process: tun_wait_start() takes a
descriptor that stays open as long as the process, so the waiter outlives
engine restarts and needs no shutdown; the kernel ends its sleep when the
process dies.
*/
#include <errno.h>
#include <fcntl.h>
#include <pthread.h>
#include <string.h>
#include <unistd.h>
#include <sys/ioctl.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include "../tun/tun_ioctl.h"
#include "tun_wait.h"

/* Pause after a failed wait, so that a driver error cannot turn the waiter
   into a busy loop (the event loop then polls the device at this pace). */
#define FAILED_WAIT_US 50000

static int wake_rx = -1;
static int wake_tx = -1;
static int device_fd = -1;
static pthread_mutex_t arm_lock;
static pthread_cond_t arm_cond;
static int armed;

static void* waiter_main(void* unused)
{
    (void)unused;
    for(;;)
    {
        pthread_mutex_lock(&arm_lock);
        while(!armed)
            pthread_cond_wait(&arm_cond, &arm_lock);
        armed = 0;
        pthread_mutex_unlock(&arm_lock);
        int unused_result;
        int rc;
        /* Retried after a signal: the sleep ends for good with a queued
           packet. */
        while((rc = ioctl(device_fd, TUN_IOC_WAIT_PACKET, &unused_result)) < 0 && errno == EINTR)
            ;
        if(rc < 0)
            usleep(FAILED_WAIT_US);
        ldr_wake_epoll();
    }
    return 0;
}

/* Two loopback UDP sockets connected to each other. */
static int make_wake_pair(void)
{
    struct sockaddr_in a;
    struct sockaddr_in b;
    socklen_t len = sizeof(a);
    int rx = socket(AF_INET, SOCK_DGRAM, 0);
    int tx = socket(AF_INET, SOCK_DGRAM, 0);
    if(rx < 0 || tx < 0)
        goto fail;
    memset(&a, 0, sizeof(a));
    a.sin_family = AF_INET;
    a.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    b = a;
    if(bind(rx, (struct sockaddr*)&a, sizeof(a)) || getsockname(rx, (struct sockaddr*)&a, &len))
        goto fail;
    len = sizeof(b);
    if(bind(tx, (struct sockaddr*)&b, sizeof(b)) || getsockname(tx, (struct sockaddr*)&b, &len))
        goto fail;
    if(connect(tx, (struct sockaddr*)&a, sizeof(a)) || connect(rx, (struct sockaddr*)&b, sizeof(b)))
        goto fail;
    if(fcntl(rx, F_SETFL, O_NONBLOCK) || fcntl(tx, F_SETFL, O_NONBLOCK))
        goto fail;
    wake_rx = rx;
    wake_tx = tx;
    return 0;
fail:
    if(rx >= 0)
        close(rx);
    if(tx >= 0)
        close(tx);
    return -1;
}

int tun_wait_start(int fd)
{
    if(device_fd >= 0)
        return 0;
    int caps = 0;
    if(ioctl(fd, TUN_IOC_GET_CAPS, &caps) || !(caps & TUN_CAP_WAIT_PACKET))
        return -1;
    if(make_wake_pair())
        return -1;
    pthread_mutex_init(&arm_lock, 0);
    pthread_cond_init(&arm_cond, 0);
    armed = 0;
    device_fd = fd;
    pthread_t thread;
    if(pthread_create(&thread, 0, waiter_main, 0))
    {
        device_fd = -1;
        close(wake_rx);
        close(wake_tx);
        wake_rx = wake_tx = -1;
        return -1;
    }
    pthread_detach(thread);
    return 0;
}

int tun_wait_active(void)
{
    return device_fd >= 0;
}

void tun_wait_arm(void)
{
    if(device_fd < 0)
        return;
    pthread_mutex_lock(&arm_lock);
    if(!armed)
    {
        armed = 1;
        pthread_cond_signal(&arm_cond);
    }
    pthread_mutex_unlock(&arm_lock);
}

int tun_wait_fd(void)
{
    return wake_rx;
}

void ldr_wake_epoll(void)
{
    if(wake_tx >= 0)
        send(wake_tx, "", 1, 0);
}

void tun_wait_drain(void)
{
    char buf[64];
    while(wake_rx >= 0 && recv(wake_rx, buf, sizeof(buf), 0) > 0)
        ;
}
