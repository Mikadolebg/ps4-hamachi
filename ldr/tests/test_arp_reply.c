/* Host test for ldr/arp_reply.c (Linux/WSL), from the repo root:
     gcc -g -O1 -Wall -Wextra -fsanitize=address,undefined -o /tmp/tar_ \
         ldr/tests/test_arp_reply.c && /tmp/tar_ */
#include <assert.h>
#include <stdio.h>

#include "../arp_reply.c"

static void put(int member, char mark)
{
    char f[ARP_FRAME] = {0};
    f[5] = (char)member; /* the member's MAC */
    f[41] = mark;
    arp_reply_put(f);
}

static void expect(int member, char mark)
{
    char f[1500];
    assert(arp_reply_ready());
    assert(arp_reply_take(f, sizeof(f)) == ARP_FRAME);
    assert(f[5] == (char)member && f[41] == mark);
}

int main(void)
{
    char f[1500];
    assert(!arp_reply_ready() && arp_reply_take(f, sizeof(f)) == 0);

    /* Members that ask at the same time each get their reply, in order. */
    put(1, 'a');
    put(2, 'b');
    put(3, 'c');
    expect(1, 'a');
    expect(2, 'b');
    expect(3, 'c');
    assert(!arp_reply_ready());

    /* A member that asks again gets one reply, the last. */
    put(1, 'a');
    put(2, 'b');
    put(1, 'z');
    expect(2, 'b');
    expect(1, 'z');
    assert(!arp_reply_ready());

    /* One more than the places: the oldest goes. */
    for(int i = 1; i <= ARP_REPLIES + 1; i++)
        put(i, 'x');
    for(int i = 2; i <= ARP_REPLIES + 1; i++)
        expect(i, 'x');
    assert(!arp_reply_ready());

    /* A buffer too small leaves the reply in place. */
    put(9, 'k');
    assert(arp_reply_take(f, ARP_FRAME - 1) == 0);
    expect(9, 'k');
    puts("arp_reply: ok");
    return 0;
}
