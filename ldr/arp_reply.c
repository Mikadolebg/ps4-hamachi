/* The driver only carries IPv4: tuntap_write answers the members' ARP
   requests itself, and the engine reads the replies as packets of the
   device. When a game starts on a network, every member asks at about the
   same time: each needs its reply, or it waits a second before asking
   again. */
#include <string.h>
#include "arp_reply.h"

#define ARP_REPLIES 16

static char frames[ARP_REPLIES][ARP_FRAME]; /* oldest first */
static int nframes;
static int reply_lock;
#define REPLY_LOCK() while(__atomic_exchange_n(&reply_lock, 1, __ATOMIC_ACQUIRE))
#define REPLY_UNLOCK() __atomic_store_n(&reply_lock, 0, __ATOMIC_RELEASE)

/* Called with the lock held. */
static void drop(int i)
{
    memmove(frames[i], frames[i + 1], (size_t)(nframes - i - 1) * ARP_FRAME);
    __atomic_store_n(&nframes, nframes - 1, __ATOMIC_RELAXED);
}

void arp_reply_put(const char frame[ARP_FRAME])
{
    REPLY_LOCK();
    int i = 0;
    while(i < nframes && memcmp(frames[i], frame, 6))
        i++;
    if(i < nframes)
        drop(i);
    else if(nframes == ARP_REPLIES)
        drop(0);
    memcpy(frames[nframes], frame, ARP_FRAME);
    __atomic_store_n(&nframes, nframes + 1, __ATOMIC_RELAXED);
    REPLY_UNLOCK();
}

int arp_reply_ready(void)
{
    return __atomic_load_n(&nframes, __ATOMIC_RELAXED) > 0;
}

size_t arp_reply_take(char* buf, size_t cnt)
{
    size_t len = 0;
    REPLY_LOCK();
    if(nframes && cnt >= ARP_FRAME)
    {
        memcpy(buf, frames[0], ARP_FRAME);
        drop(0);
        len = ARP_FRAME;
    }
    REPLY_UNLOCK();
    return len;
}
