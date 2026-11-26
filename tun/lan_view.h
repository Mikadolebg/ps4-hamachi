/* The LAN interface as games see it while Hamachi runs: in a copy of an
   interface list, the LAN's IPv4 address, broadcast address and netmask
   become the tun interface's. A value is only replaced where the list
   holds the LAN's, so nothing changes in an unexpected layout. Pure
   functions, shared by the kernel payload (tun/main.c) and its host test
   (tun/tests/test_lan_view.c). Addresses in network byte order. */
#pragma once

#ifdef _KERNEL
#include <sys/types.h>
#else
#include <stddef.h>
#include <stdint.h>
#endif

struct lan_swap
{
    uint32_t lan_addr, lan_brd, lan_mask;
    uint32_t tun_addr, tun_brd, tun_mask;
};

#define LV_AF_INET 2

static inline uint32_t lv_get32(const unsigned char* p)
{
    return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24;
}

static inline void lv_put32(unsigned char* p, uint32_t v)
{
    p[0] = v;
    p[1] = v >> 8;
    p[2] = v >> 16;
    p[3] = v >> 24;
}

/* netgetiflist (system call 125, sceNetGetIfList, sceNetConfigGetIfaddr):
   entries of 480 bytes, each with two IPv4 blocks of 16 bytes at +0x28:
   address, broadcast address twice, netmask (3.50 to 14.00). A block
   equal to the LAN's becomes the tun's. Returns the number replaced. */
#define IFLIST_ENTRY 0x1e0
#define IFLIST_IPV4 0x28
#define IFLIST_IPV4_BLOCKS 2

static inline int lan_swap_iflist(unsigned char* buf, size_t len, const struct lan_swap* s)
{
    int n = 0;
    for(size_t e = 0; e + IFLIST_ENTRY <= len; e += IFLIST_ENTRY)
        for(int k = 0; k < IFLIST_IPV4_BLOCKS; k++)
        {
            unsigned char* b = buf + e + IFLIST_IPV4 + 16 * k;
            if(lv_get32(b) != s->lan_addr || lv_get32(b + 4) != s->lan_brd || lv_get32(b + 8) != s->lan_brd
               || lv_get32(b + 12) != s->lan_mask)
                continue;
            lv_put32(b, s->tun_addr);
            lv_put32(b + 4, s->tun_brd);
            lv_put32(b + 8, s->tun_brd);
            lv_put32(b + 12, s->tun_mask);
            n++;
        }
    return n;
}

/* The IPv4 address of the sockaddr at sa (room bytes available): from
   becomes to. AF_INET is required unless any_family: a netmask's family
   may be left at 0. */
static inline int lv_swap_sin(unsigned char* sa, size_t room, uint32_t from, uint32_t to, int any_family)
{
    if(room < 8 || sa[0] < 8 || (sa[1] != LV_AF_INET && !any_family) || lv_get32(sa + 4) != from)
        return 0;
    lv_put32(sa + 4, to);
    return 1;
}

/* sysctl {CTL_NET, PF_ROUTE, 0, af, NET_RT_IFLIST} (getifaddrs): routing
   messages. In each RTM_NEWADDR (struct ifa_msghdr, 20 bytes, then one
   sockaddr per bit of ifam_addrs, each rounded up to 8 bytes) whose
   interface address is the LAN's, the address, netmask and broadcast
   address become the tun's. A message that does not parse is left as it
   is. Returns the number of messages changed. */
#define LV_RTM_NEWADDR 0xc
#define LV_IFA_MSGHDR 20
#define LV_RTAX_NETMASK 2
#define LV_RTAX_IFA 5
#define LV_RTAX_BRD 7
#define LV_RTAX_MAX 8

static inline size_t lv_sa_size(const unsigned char* sa)
{
    return sa[0] ? 1 + ((sa[0] - 1) | 7u) : 8;
}

static inline int lan_swap_rtmsgs(unsigned char* buf, size_t len, const struct lan_swap* s)
{
    int n = 0;
    size_t off = 0;
    while(off + 4 <= len)
    {
        size_t msglen = buf[off] | buf[off + 1] << 8;
        if(msglen < 4 || off + msglen > len)
            break;
        unsigned char* m = buf + off;
        off += msglen;
        if(m[3] != LV_RTM_NEWADDR || msglen < LV_IFA_MSGHDR)
            continue;
        uint32_t addrs = lv_get32(m + 4);
        unsigned char* sa[LV_RTAX_MAX] = {0};
        size_t p = LV_IFA_MSGHDR;
        int ok = 1;
        for(int i = 0; i < LV_RTAX_MAX && ok; i++)
        {
            if(!(addrs & (1u << i)))
                continue;
            if(p >= msglen || p + lv_sa_size(m + p) > msglen)
                ok = 0;
            else
            {
                sa[i] = m + p;
                p += lv_sa_size(m + p);
            }
        }
        unsigned char* ifa = sa[LV_RTAX_IFA];
        if(!ok || !ifa || ifa[0] < 8 || ifa[1] != LV_AF_INET || lv_get32(ifa + 4) != s->lan_addr)
            continue;
        lv_swap_sin(ifa, ifa[0], s->lan_addr, s->tun_addr, 0);
        if(sa[LV_RTAX_NETMASK])
            lv_swap_sin(sa[LV_RTAX_NETMASK], sa[LV_RTAX_NETMASK][0], s->lan_mask, s->tun_mask, 1);
        if(sa[LV_RTAX_BRD])
            lv_swap_sin(sa[LV_RTAX_BRD], sa[LV_RTAX_BRD][0], s->lan_brd, s->tun_brd, 0);
        n++;
    }
    return n;
}

/* SIOCGIFCONF: struct ifreq entries, the name (16 bytes) then a sockaddr
   of sa_len bytes, 16 at least. AF_INET addresses equal to the LAN's
   become the tun's. Returns the number replaced. */
static inline int lan_swap_ifconf(unsigned char* buf, size_t len, const struct lan_swap* s)
{
    int n = 0;
    size_t off = 0;
    while(off + 32 <= len)
    {
        unsigned char* sa = buf + off + 16;
        size_t sl = sa[0] < 16 ? 16 : sa[0];
        if(off + 16 + sl > len)
            break;
        n += lv_swap_sin(sa, sl, s->lan_addr, s->tun_addr, 0);
        off += 16 + sl;
    }
    return n;
}

/* SIOCGIFADDR, SIOCGIFBRDADDR, SIOCGIFNETMASK: one struct ifreq (32 bytes),
   its sockaddr at +16. */
static inline int lan_swap_ifr_addr(unsigned char* ifr, size_t len, const struct lan_swap* s)
{
    return len >= 32 && lv_swap_sin(ifr + 16, 16, s->lan_addr, s->tun_addr, 0);
}

static inline int lan_swap_ifr_brd(unsigned char* ifr, size_t len, const struct lan_swap* s)
{
    return len >= 32 && lv_swap_sin(ifr + 16, 16, s->lan_brd, s->tun_brd, 0);
}

static inline int lan_swap_ifr_mask(unsigned char* ifr, size_t len, const struct lan_swap* s)
{
    return len >= 32 && lv_swap_sin(ifr + 16, 16, s->lan_mask, s->tun_mask, 1);
}
