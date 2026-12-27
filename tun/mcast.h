/* Multicast of games over the Hamachi network, the parts that only work on
   bytes: the relay address that takes a copy out through the tun
   interface, the rewrite of that copy into a multicast datagram, and the
   value of a membership option moved to the tun interface. Pure
   functions, shared by the kernel payload (tun/main.c) and its host test
   (tun/tests/test_mcast.c). Addresses in network byte order. */
#pragma once

#include "lan_view.h"

/* A unicast address of the tun network (address addr, netmask mask) that
   is not addr itself: a datagram sent to it leaves through the tun
   interface. 0 if the network has none (/31, /32). */
static inline uint32_t mcast_relay_addr(uint32_t addr, uint32_t mask)
{
    uint32_t a = __builtin_bswap32(addr), m = __builtin_bswap32(mask);
    for(uint32_t k = 1; k <= 3; k++)
    {
        uint32_t r = a ^ k, host = r & ~m;
        if((r & m) == (a & m) && host != 0 && host != ~m)
            return __builtin_bswap32(r);
    }
    return 0;
}

static inline uint32_t mc_get16(const unsigned char* p)
{
    return (uint32_t)p[0] << 8 | p[1];
}

static inline void mc_put16(unsigned char* p, uint32_t v)
{
    p[0] = v >> 8;
    p[1] = v;
}

static inline uint32_t mc_fold(uint32_t sum)
{
    while(sum >> 16)
        sum = (sum & 0xffff) + (sum >> 16);
    return sum;
}

#define MC_IP_HEADER 20
#define MC_IP_SRC 12 /* then the destination, at 16 */
#define MC_IP_CHECKSUM 10
#define MC_IP_FRAGMENT 6
#define MC_IP_OFFSET_MASK 0x1fff
#define MC_IPPROTO_UDP 17
#define MC_UDP_HEADER 8
#define MC_UDP_CHECKSUM 6
#define MC_HEADERS_MAX (60 + MC_UDP_HEADER) /* the largest IP header, then UDP's: what mcast_retarget touches */

/* The IPv4 packet p (len bytes) gets the source src and the destination
   dst. The header checksum is computed again. The UDP checksum, in the
   first fragment of the datagram, is updated for the new addresses of its
   pseudo-header (RFC 1624), so the datagram's later fragments need no
   change; a datagram sent without checksum (0) keeps none. Returns 0,
   with nothing changed, if p is not an IPv4 packet that fits in len. */
static inline int mcast_retarget(unsigned char* p, size_t len, uint32_t src, uint32_t dst)
{
    if(len < MC_IP_HEADER || p[0] >> 4 != 4)
        return 0;
    size_t ihl = (size_t)(p[0] & 15) * 4;
    if(ihl < MC_IP_HEADER || ihl > len || mc_get16(p + 2) < ihl || mc_get16(p + 2) > len)
        return 0;
    unsigned char old[8];
    for(int i = 0; i < 8; i++)
        old[i] = p[MC_IP_SRC + i];
    lv_put32(p + MC_IP_SRC, src);
    lv_put32(p + MC_IP_SRC + 4, dst);
    mc_put16(p + MC_IP_CHECKSUM, 0);
    uint32_t sum = 0;
    for(size_t i = 0; i < ihl; i += 2)
        sum += mc_get16(p + i);
    mc_put16(p + MC_IP_CHECKSUM, ~mc_fold(sum));
    unsigned char* udp = p + ihl;
    if(p[9] != MC_IPPROTO_UDP || (mc_get16(p + MC_IP_FRAGMENT) & MC_IP_OFFSET_MASK) || ihl + MC_UDP_HEADER > len
       || !mc_get16(udp + MC_UDP_CHECKSUM))
        return 1;
    sum = ~mc_get16(udp + MC_UDP_CHECKSUM) & 0xffff;
    for(int i = 0; i < 8; i += 2)
        sum += (~mc_get16(old + i) & 0xffff) + mc_get16(p + MC_IP_SRC + i);
    uint32_t csum = ~mc_fold(sum) & 0xffff;
    mc_put16(udp + MC_UDP_CHECKSUM, csum ? csum : 0xffff);
    return 1;
}

/* The IPPROTO_IP options that join, leave or filter a multicast group on
   one interface (FreeBSD 9's netinet/in.h), and their values: the
   interface is named by one of its IPv4 addresses (struct ip_mreq,
   struct ip_mreq_source) or by its index (struct group_req, struct
   group_source_req, struct __msfilterreq). */
#define MC_IP_ADD_MEMBERSHIP 12
#define MC_IP_DROP_MEMBERSHIP 13
#define MC_IP_ADD_SOURCE_MEMBERSHIP 70
#define MC_IP_DROP_SOURCE_MEMBERSHIP 71
#define MC_IP_BLOCK_SOURCE 72
#define MC_IP_UNBLOCK_SOURCE 73
#define MC_IP_MSFILTER 74
#define MC_MCAST_JOIN_GROUP 80
#define MC_MCAST_LEAVE_GROUP 81
#define MC_MCAST_JOIN_SOURCE_GROUP 82
#define MC_MCAST_LEAVE_SOURCE_GROUP 83
#define MC_MCAST_BLOCK_SOURCE 84
#define MC_MCAST_UNBLOCK_SOURCE 85

#define MC_IP_MREQ_SIZE 8
#define MC_IP_MREQ_IFACE 4
#define MC_IP_MREQ_SOURCE_SIZE 12
#define MC_IP_MREQ_SOURCE_IFACE 8
#define MC_GROUP_REQ_SIZE 136
#define MC_GROUP_SOURCE_REQ_SIZE 264
#define MC_MSFILTERREQ_SIZE 152
#define MC_OPT_MAX MC_GROUP_SOURCE_REQ_SIZE

struct mcast_opt
{
    size_t size;  /* bytes the kernel reads */
    size_t iface; /* where the interface is named */
    int by_index; /* by index, or by an IPv4 address */
};

/* The value of option name, 0 if it is not one of the options above. */
static inline int mcast_membership_opt(int name, struct mcast_opt* o)
{
    o->iface = 0;
    o->by_index = 1;
    switch(name)
    {
    case MC_IP_ADD_MEMBERSHIP:
    case MC_IP_DROP_MEMBERSHIP:
        o->size = MC_IP_MREQ_SIZE;
        o->iface = MC_IP_MREQ_IFACE;
        o->by_index = 0;
        return 1;
    case MC_IP_ADD_SOURCE_MEMBERSHIP:
    case MC_IP_DROP_SOURCE_MEMBERSHIP:
    case MC_IP_BLOCK_SOURCE:
    case MC_IP_UNBLOCK_SOURCE:
        o->size = MC_IP_MREQ_SOURCE_SIZE;
        o->iface = MC_IP_MREQ_SOURCE_IFACE;
        o->by_index = 0;
        return 1;
    case MC_MCAST_JOIN_GROUP:
    case MC_MCAST_LEAVE_GROUP:
        o->size = MC_GROUP_REQ_SIZE;
        return 1;
    case MC_MCAST_JOIN_SOURCE_GROUP:
    case MC_MCAST_LEAVE_SOURCE_GROUP:
    case MC_MCAST_BLOCK_SOURCE:
    case MC_MCAST_UNBLOCK_SOURCE:
        o->size = MC_GROUP_SOURCE_REQ_SIZE;
        return 1;
    case MC_IP_MSFILTER:
        o->size = MC_MSFILTERREQ_SIZE;
        return 1;
    }
    return 0;
}

/* The value val of option o names the tun interface (address tun_addr,
   index tun_index) instead of the one it named. Returns 0, with val
   unchanged, if it named the tun interface already. */
static inline int mcast_on_tun(unsigned char* val, const struct mcast_opt* o, uint32_t tun_addr, uint32_t tun_index)
{
    uint32_t want = o->by_index ? tun_index : tun_addr;
    if(lv_get32(val + o->iface) == want)
        return 0;
    lv_put32(val + o->iface, want);
    return 1;
}
