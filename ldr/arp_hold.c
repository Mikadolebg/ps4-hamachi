#include <stdint.h>
#include <string.h>
#include <time.h>
#include "arp_hold.h"

/* tuntap_read turns the first packet to a member whose MAC is not known
   into an ARP request. The packet waits here until the reply comes in
   (tuntap_write), then goes out before anything newer, as on a LAN where
   the kernel keeps it in the ARP entry. A game's first packet to a member,
   often the request to join, is then not lost. The engine may read and
   write the device from different threads: the slots are under a spin
   lock. */
#define ARP_HOLD_SLOTS 4
#define ARP_HOLD_MAX_LEN 1500 /* the largest MTU of the tun interface */
#define ARP_HOLD_MAX_MS 2000  /* older than that, a game has sent again */

struct held
{
    in_addr_t dst;
    int used, ready;
    long long since_ms;
    size_t len;
    unsigned char ip[ARP_HOLD_MAX_LEN];
};

static struct held slots[ARP_HOLD_SLOTS];
static int nready; /* slots with ready set */
static int hold_lock;
#define HOLD_LOCK() while(__atomic_exchange_n(&hold_lock, 1, __ATOMIC_ACQUIRE))
#define HOLD_UNLOCK() __atomic_store_n(&hold_lock, 0, __ATOMIC_RELEASE)

static long long now_ms(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return ts.tv_sec * 1000LL + ts.tv_nsec / 1000000;
}

/* Called with the lock held. */
static void release(struct held* s)
{
    if(s->ready)
        __atomic_sub_fetch(&nready, 1, __ATOMIC_RELAXED);
    s->used = s->ready = 0;
}

void arp_hold_put(in_addr_t dst, const void* ip, size_t len)
{
    if(len > ARP_HOLD_MAX_LEN)
        return;
    long long now = now_ms();
    HOLD_LOCK();
    struct held* s = NULL;
    for(int i = 0; i < ARP_HOLD_SLOTS && !s; i++)
        if(slots[i].used && slots[i].dst == dst)
            s = &slots[i];
    for(int i = 0; i < ARP_HOLD_SLOTS && !s; i++)
        if(!slots[i].used)
            s = &slots[i];
    if(!s)
    {
        s = &slots[0];
        for(int i = 1; i < ARP_HOLD_SLOTS; i++)
            if(slots[i].since_ms < s->since_ms)
                s = &slots[i];
    }
    release(s);
    s->dst = dst;
    s->used = 1;
    s->since_ms = now;
    s->len = len;
    memcpy(s->ip, ip, len);
    HOLD_UNLOCK();
}

int arp_hold_resolved(in_addr_t addr)
{
    int found = 0;
    HOLD_LOCK();
    for(int i = 0; i < ARP_HOLD_SLOTS; i++)
        if(slots[i].used && !slots[i].ready && slots[i].dst == addr)
        {
            slots[i].ready = 1;
            __atomic_add_fetch(&nready, 1, __ATOMIC_RELAXED);
            found = 1;
        }
    HOLD_UNLOCK();
    return found;
}

int arp_hold_ready(void)
{
    return __atomic_load_n(&nready, __ATOMIC_RELAXED) > 0;
}

size_t arp_hold_take(void* buf, size_t cnt, in_addr_t* dst)
{
    size_t len = 0;
    long long now = now_ms();
    HOLD_LOCK();
    struct held* oldest = NULL;
    for(int i = 0; i < ARP_HOLD_SLOTS; i++)
    {
        struct held* s = &slots[i];
        if(!s->ready)
            continue;
        if(now - s->since_ms > ARP_HOLD_MAX_MS || s->len > cnt)
            release(s);
        else if(!oldest || s->since_ms < oldest->since_ms)
            oldest = s;
    }
    if(oldest)
    {
        memcpy(buf, oldest->ip, oldest->len);
        *dst = oldest->dst;
        len = oldest->len;
        release(oldest);
    }
    HOLD_UNLOCK();
    return len;
}
