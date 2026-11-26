/* Host test of tun/lan_view.h.
   cc -Wall -Wextra -o test_lan_view tun/tests/test_lan_view.c && ./test_lan_view
   Lists are built as the kernel builds them; checks that the LAN's values
   become the tun's and that nothing else changes. */
#include <arpa/inet.h>
#include <stdio.h>
#include <string.h>

#include "../lan_view.h"

static int failures;

static void check(int cond, const char* what)
{
    if(!cond)
    {
        printf("FAIL: %s\n", what);
        failures++;
    }
}

static struct lan_swap swap;

static void setup(void)
{
    swap.lan_addr = inet_addr("192.168.0.11");
    swap.lan_brd = inet_addr("192.168.0.255");
    swap.lan_mask = inet_addr("255.255.255.0");
    swap.tun_addr = inet_addr("25.1.2.5");
    swap.tun_brd = inet_addr("25.255.255.255");
    swap.tun_mask = inet_addr("255.0.0.0");
}

static void block(unsigned char* b, const char* addr, const char* brd, const char* mask)
{
    lv_put32(b, inet_addr(addr));
    lv_put32(b + 4, inet_addr(brd));
    lv_put32(b + 8, inet_addr(brd));
    lv_put32(b + 12, inet_addr(mask));
}

static void test_iflist(void)
{
    unsigned char buf[3 * IFLIST_ENTRY], before[sizeof(buf)];
    memset(buf, 0x5a, sizeof(buf));
    memcpy(buf, "lo0", 4);
    block(buf + IFLIST_IPV4, "127.0.0.1", "127.255.255.255", "255.0.0.0");
    memcpy(buf + IFLIST_ENTRY, "eth0", 5);
    block(buf + IFLIST_ENTRY + IFLIST_IPV4, "192.168.0.11", "192.168.0.255", "255.255.255.0");
    block(buf + IFLIST_ENTRY + IFLIST_IPV4 + 16, "169.254.3.4", "169.254.255.255", "255.255.0.0");
    memcpy(buf + 2 * IFLIST_ENTRY, "tun0", 5);
    block(buf + 2 * IFLIST_ENTRY + IFLIST_IPV4, "25.1.2.5", "25.255.255.255", "255.0.0.0");
    memcpy(before, buf, sizeof(buf));

    check(lan_swap_iflist(buf, sizeof(buf), &swap) == 1, "one block replaced");
    unsigned char want[16];
    block(want, "25.1.2.5", "25.255.255.255", "255.0.0.0");
    check(!memcmp(buf + IFLIST_ENTRY + IFLIST_IPV4, want, 16), "eth0 shows the tun address");
    memcpy(buf + IFLIST_ENTRY + IFLIST_IPV4, before + IFLIST_ENTRY + IFLIST_IPV4, 16);
    check(!memcmp(buf, before, sizeof(buf)), "nothing else changed");

    /* Same address, another netmask: not the LAN's block. */
    block(buf + IFLIST_ENTRY + IFLIST_IPV4, "192.168.0.11", "192.168.0.255", "255.255.0.0");
    check(lan_swap_iflist(buf, sizeof(buf), &swap) == 0, "partial match left alone");
    check(lan_swap_iflist(buf, IFLIST_ENTRY - 1, &swap) == 0, "a short buffer holds no entry");
}

/* Appends a sockaddr_in (len 16, or 8 for a netmask) and returns its size. */
static size_t sin_at(unsigned char* p, int len, int family, const char* addr)
{
    memset(p, 0, len);
    p[0] = len;
    p[1] = family;
    lv_put32(p + 4, inet_addr(addr));
    return lv_sa_size(p);
}

/* An RTM_NEWADDR with a netmask, the address and a broadcast address. */
static size_t newaddr(unsigned char* m, const char* addr, const char* mask, const char* brd)
{
    memset(m, 0, LV_IFA_MSGHDR);
    m[2] = 5;  /* RTM_VERSION */
    m[3] = LV_RTM_NEWADDR;
    lv_put32(m + 4, 1u << LV_RTAX_NETMASK | 1u << LV_RTAX_IFA | 1u << LV_RTAX_BRD);
    size_t p = LV_IFA_MSGHDR;
    p += sin_at(m + p, 8, LV_AF_INET, mask);
    p += sin_at(m + p, 16, LV_AF_INET, addr);
    p += sin_at(m + p, 16, LV_AF_INET, brd);
    m[0] = p;
    m[1] = p >> 8;
    return p;
}

static void test_rtmsgs(void)
{
    unsigned char buf[512], before[sizeof(buf)];
    memset(buf, 0, sizeof(buf));
    size_t len = 0;
    /* RTM_IFINFO of eth0 (type 0xe): skipped whole. */
    buf[0] = 40;
    buf[3] = 0xe;
    memset(buf + 4, 0x77, 36);
    len += 40;
    len += newaddr(buf + len, "127.0.0.1", "255.0.0.0", "127.255.255.255");
    size_t eth = len;
    len += newaddr(buf + len, "192.168.0.11", "255.255.255.0", "192.168.0.255");
    memcpy(before, buf, sizeof(buf));

    check(lan_swap_rtmsgs(buf, len, &swap) == 1, "one message changed");
    unsigned char want[64];
    size_t wl = newaddr(want, "25.1.2.5", "255.0.0.0", "25.255.255.255");
    check(!memcmp(buf + eth, want, wl), "eth0's address, netmask and broadcast are the tun's");
    check(!memcmp(buf, before, eth), "the other messages are unchanged");

    /* A message that claims more sockaddrs than it holds is left alone. */
    memcpy(buf, before, sizeof(buf));
    buf[eth] = LV_IFA_MSGHDR + 8;
    check(lan_swap_rtmsgs(buf, len, &swap) == 0, "a message that does not parse is left alone");
    /* A length past the buffer stops the walk. */
    memcpy(buf, before, sizeof(buf));
    check(lan_swap_rtmsgs(buf, len - 1, &swap) == 0, "a truncated last message is left alone");
}

static void test_ifconf(void)
{
    unsigned char buf[128], before[sizeof(buf)];
    memset(buf, 0, sizeof(buf));
    memcpy(buf, "lo0", 4);
    sin_at(buf + 16, 16, LV_AF_INET, "127.0.0.1");
    memcpy(buf + 32, "eth0", 5);
    buf[48] = 20;  /* AF_LINK sockaddr_dl, 20 bytes */
    buf[49] = 18;
    memcpy(buf + 68, "eth0", 5);
    sin_at(buf + 84, 16, LV_AF_INET, "192.168.0.11");
    size_t len = 100;
    memcpy(before, buf, sizeof(buf));
    check(lan_swap_ifconf(buf, len, &swap) == 1, "one address replaced");
    check(lv_get32(buf + 88) == swap.tun_addr, "eth0's AF_INET entry shows the tun address");
    lv_put32(buf + 88, swap.lan_addr);
    check(!memcmp(buf, before, sizeof(buf)), "nothing else changed");
}

static void test_ifreq(void)
{
    unsigned char ifr[32];
    memset(ifr, 0, sizeof(ifr));
    memcpy(ifr, "eth0", 5);
    sin_at(ifr + 16, 16, LV_AF_INET, "192.168.0.11");
    check(lan_swap_ifr_addr(ifr, 32, &swap) && lv_get32(ifr + 20) == swap.tun_addr, "SIOCGIFADDR");
    sin_at(ifr + 16, 16, LV_AF_INET, "192.168.0.255");
    check(lan_swap_ifr_brd(ifr, 32, &swap) && lv_get32(ifr + 20) == swap.tun_brd, "SIOCGIFBRDADDR");
    sin_at(ifr + 16, 8, 0, "255.255.255.0");
    check(lan_swap_ifr_mask(ifr, 32, &swap) && lv_get32(ifr + 20) == swap.tun_mask, "SIOCGIFNETMASK, family 0");
    sin_at(ifr + 16, 16, LV_AF_INET, "127.0.0.1");
    check(!lan_swap_ifr_addr(ifr, 32, &swap), "another interface's address is left alone");
}

int main(void)
{
    setup();
    test_iflist();
    test_rtmsgs();
    test_ifconf();
    test_ifreq();
    if(failures)
        return 1;
    puts("test_lan_view: OK");
    return 0;
}
