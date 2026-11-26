/* Host tests for ldr/arp_hold.c (Linux/WSL), from the repo root:
     gcc -g -O1 -Wall -Wextra -pthread -fsanitize=address,undefined \
         -o /tmp/tah ldr/tests/test_arp_hold.c && setarch -R /tmp/tah
   The clock is simulated. Checks that a packet waits until its member's
   MAC is learned, that the newest one per member and the four most recent
   members are kept, that the oldest ready packet goes first, and that a
   stale, oversized or unframeable packet is dropped. */
#include <pthread.h>
#include <stdio.h>
#include <string.h>
#include <time.h>

static long long fake_ms;

static int fake_clock_gettime(clockid_t id, struct timespec* ts)
{
    (void)id;
    ts->tv_sec = fake_ms / 1000;
    ts->tv_nsec = fake_ms % 1000 * 1000000;
    return 0;
}
#define clock_gettime fake_clock_gettime
#include "../arp_hold.c"

static int failures;

static void check(int cond, const char* what)
{
    if(!cond)
    {
        printf("FAIL: %s\n", what);
        failures++;
    }
}

static void reset(void)
{
    memset(slots, 0, sizeof(slots));
    nready = 0;
    fake_ms = 100000;
}

/* A packet of len bytes filled with tag. */
static void put(in_addr_t dst, int tag, size_t len)
{
    unsigned char p[ARP_HOLD_MAX_LEN + 1];
    memset(p, tag, len);
    arp_hold_put(dst, p, len);
}

/* The tag of the packet taken, -1 if none; its dst in *dst. */
static int take(in_addr_t* dst, size_t cnt)
{
    unsigned char b[ARP_HOLD_MAX_LEN + 1];
    size_t n = arp_hold_take(b, cnt, dst);
    return n ? b[0] : -1;
}

static void test_waits_for_mac(void)
{
    reset();
    in_addr_t d;
    put(7, 0x11, 100);
    check(!arp_hold_ready() && take(&d, 2000) == -1, "nothing goes before the MAC");
    check(!arp_hold_resolved(8), "another member's MAC frees nothing");
    check(arp_hold_resolved(7) && arp_hold_ready(), "MAC learned: ready");
    check(take(&d, 2000) == 0x11 && d == 7, "the packet goes, to its member");
    check(!arp_hold_ready() && take(&d, 2000) == -1, "only once");
}

static void test_newest_per_member(void)
{
    reset();
    in_addr_t d;
    put(7, 0x11, 100);
    fake_ms += 10;
    put(7, 0x22, 100);
    arp_hold_resolved(7);
    check(take(&d, 2000) == 0x22, "the newest packet of a member");
    check(take(&d, 2000) == -1, "the older one is gone");
}

static void test_oldest_member_replaced(void)
{
    reset();
    in_addr_t d;
    for(int i = 1; i <= 5; i++)
    {
        put(i, i, 50);
        fake_ms += 10;
    }
    check(!arp_hold_resolved(1), "a fifth member replaces the oldest");
    for(int i = 2; i <= 5; i++)
        arp_hold_resolved(i);
    int order_ok = 1;
    for(int i = 2; i <= 5; i++)
        order_ok &= take(&d, 2000) == i && d == (in_addr_t)i;
    check(order_ok, "the oldest ready packet goes first");
}

static void test_dropped(void)
{
    reset();
    in_addr_t d;
    put(7, 0x11, 100);
    fake_ms += ARP_HOLD_MAX_MS + 1;
    arp_hold_resolved(7);
    check(take(&d, 2000) == -1 && !arp_hold_ready(), "a stale packet is dropped");
    put(8, 0x22, ARP_HOLD_MAX_LEN + 1);
    check(!arp_hold_resolved(8), "an oversized packet is not kept");
    put(9, 0x33, 300);
    arp_hold_resolved(9);
    check(take(&d, 200) == -1 && !arp_hold_ready(), "a packet larger than the buffer is dropped");
}

#define ROUNDS 20000

static void* putter(void* arg)
{
    (void)arg;
    for(int i = 0; i < ROUNDS; i++)
    {
        put(i % 6, 0x44, 64);
        arp_hold_resolved((i + 3) % 6);
    }
    return NULL;
}

static void* taker(void* arg)
{
    (void)arg;
    in_addr_t d;
    for(int i = 0; i < ROUNDS; i++)
    {
        int t = take(&d, 2000);
        if(t != -1 && t != 0x44)
            failures++;
    }
    return NULL;
}

static void test_threads(void)
{
    reset();
    pthread_t a, b;
    pthread_create(&a, NULL, putter, NULL);
    pthread_create(&b, NULL, taker, NULL);
    pthread_join(a, NULL);
    pthread_join(b, NULL);
    int ready = 0;
    for(int i = 0; i < ARP_HOLD_SLOTS; i++)
        ready += slots[i].ready;
    check(ready == nready, "ready count matches the slots after concurrent use");
}

int main(void)
{
    test_waits_for_mac();
    test_newest_per_member();
    test_oldest_member_replaced();
    test_dropped();
    test_threads();
    if(failures)
        return 1;
    puts("test_arp_hold: OK");
    return 0;
}
