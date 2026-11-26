/* Host test of tun/mcast.h.
   cc -Wall -Wextra -o test_mcast tun/tests/test_mcast.c && ./test_mcast
   Checksums after a rewrite are compared with checksums computed from
   scratch over the whole datagram. */
#include <arpa/inet.h>
#include <stdio.h>
#include <string.h>

#include "../mcast.h"

static int failures;

static void check(int cond, const char* what)
{
    if(!cond)
    {
        printf("FAIL: %s\n", what);
        failures++;
    }
}

static uint32_t ip(const char* s)
{
    return inet_addr(s);
}

static void test_relay(void)
{
    check(mcast_relay_addr(ip("25.1.2.5"), ip("255.0.0.0")) == ip("25.1.2.4"), "/8: the neighbour");
    check(mcast_relay_addr(ip("25.0.0.1"), ip("255.0.0.0")) == ip("25.0.0.3"), "/8: never the network");
    check(mcast_relay_addr(ip("25.255.255.254"), ip("255.0.0.0")) == ip("25.255.255.252"),
          "/8: never the broadcast address");
    check(mcast_relay_addr(ip("10.0.0.1"), ip("255.255.255.252")) == ip("10.0.0.2"), "/30: the other host");
    check(mcast_relay_addr(ip("10.0.0.2"), ip("255.255.255.254")) == 0, "/31: none");
    check(mcast_relay_addr(ip("10.0.0.2"), ip("255.255.255.255")) == 0, "/32: none");
}

static uint32_t sum16(const unsigned char* p, size_t len, uint32_t sum)
{
    for(size_t i = 0; i + 1 < len; i += 2)
        sum += mc_get16(p + i);
    if(len & 1)
        sum += (uint32_t)p[len - 1] << 8;
    return sum;
}

/* The UDP checksum of the datagram (UDP header and data, udp_len bytes)
   from src to dst, computed from scratch. */
static uint32_t udp_checksum(uint32_t src, uint32_t dst, const unsigned char* udp, size_t udp_len)
{
    unsigned char pseudo[12];
    lv_put32(pseudo, src);
    lv_put32(pseudo + 4, dst);
    pseudo[8] = 0;
    pseudo[9] = MC_IPPROTO_UDP;
    mc_put16(pseudo + 10, udp_len);
    unsigned char copy[2048];
    memcpy(copy, udp, udp_len);
    mc_put16(copy + MC_UDP_CHECKSUM, 0);
    uint32_t c = ~mc_fold(sum16(copy, udp_len, sum16(pseudo, 12, 0))) & 0xffff;
    return c ? c : 0xffff;
}

static int ip_header_valid(const unsigned char* p)
{
    return mc_fold(sum16(p, (p[0] & 15) * 4, 0)) == 0xffff;
}

/* An IPv4 packet with a UDP datagram of n data bytes, checksums set. */
static size_t udp_packet(unsigned char* p, uint32_t src, uint32_t dst, size_t n, int fill)
{
    size_t len = MC_IP_HEADER + MC_UDP_HEADER + n;
    memset(p, 0, len);
    p[0] = 0x45;
    mc_put16(p + 2, len);
    mc_put16(p + 4, 0x1234);
    p[8] = 64;
    p[9] = MC_IPPROTO_UDP;
    lv_put32(p + MC_IP_SRC, src);
    lv_put32(p + MC_IP_SRC + 4, dst);
    mc_put16(p + MC_IP_CHECKSUM, ~mc_fold(sum16(p, MC_IP_HEADER, 0)));
    unsigned char* udp = p + MC_IP_HEADER;
    mc_put16(udp, 3074);
    mc_put16(udp + 2, 3074);
    mc_put16(udp + 4, MC_UDP_HEADER + n);
    for(size_t i = 0; i < n; i++)
        udp[MC_UDP_HEADER + i] = (unsigned char)(fill + 37 * i);
    mc_put16(udp + MC_UDP_CHECKSUM, udp_checksum(src, dst, udp, MC_UDP_HEADER + n));
    return len;
}

static void test_retarget(void)
{
    uint32_t lan = ip("192.168.0.11"), relay = ip("25.1.2.4"), tun = ip("25.1.2.5"), group = ip("239.255.255.250");
    unsigned char p[2048];
    for(size_t n = 0; n < 40; n += 7)
    {
        size_t len = udp_packet(p, lan, relay, n, (int)n);
        check(mcast_retarget(p, len, tun, group), "packet rewritten");
        check(lv_get32(p + MC_IP_SRC) == tun && lv_get32(p + MC_IP_SRC + 4) == group, "addresses set");
        check(ip_header_valid(p), "header checksum valid");
        check(mc_get16(p + MC_IP_HEADER + MC_UDP_CHECKSUM)
                  == udp_checksum(tun, group, p + MC_IP_HEADER, MC_UDP_HEADER + n),
              "UDP checksum as computed from scratch");
    }

    /* A datagram sent without checksum keeps none. */
    size_t len = udp_packet(p, lan, relay, 20, 1);
    mc_put16(p + MC_IP_HEADER + MC_UDP_CHECKSUM, 0);
    check(mcast_retarget(p, len, tun, group) && mc_get16(p + MC_IP_HEADER + MC_UDP_CHECKSUM) == 0,
          "no checksum stays none");

    /* Data whose checksum to the group is 0, sent as 0xffff. */
    len = udp_packet(p, lan, relay, 20, 2);
    unsigned char* udp = p + MC_IP_HEADER;
    mc_put16(udp + MC_UDP_HEADER, 0);
    unsigned char probe[64];
    memcpy(probe, udp, MC_UDP_HEADER + 20);
    uint32_t want = udp_checksum(tun, group, probe, MC_UDP_HEADER + 20);
    /* A data word w adds w to the sum, so this one makes the sum all ones. */
    mc_put16(udp + MC_UDP_HEADER, want == 0xffff ? 0 : want);
    mc_put16(udp + MC_UDP_CHECKSUM, udp_checksum(lan, relay, udp, MC_UDP_HEADER + 20));
    check(udp_checksum(tun, group, udp, MC_UDP_HEADER + 20) == 0xffff, "test datagram sums to all ones");
    check(mcast_retarget(p, len, tun, group) && mc_get16(udp + MC_UDP_CHECKSUM) == 0xffff, "zero sent as 0xffff");

    /* A datagram in two fragments: the first carries the UDP checksum of
       the whole datagram, the second only data. */
    unsigned char whole[2048], frag[2048];
    size_t n = 1000, half = 512;
    udp_packet(whole, lan, relay, n, 3);
    size_t len1 = MC_IP_HEADER + half;
    memcpy(frag, whole, len1);
    mc_put16(frag + 2, len1);
    mc_put16(frag + MC_IP_FRAGMENT, 0x2000);
    mc_put16(frag + MC_IP_CHECKSUM, 0);
    mc_put16(frag + MC_IP_CHECKSUM, ~mc_fold(sum16(frag, MC_IP_HEADER, 0)));
    check(mcast_retarget(frag, len1, tun, group) && ip_header_valid(frag), "first fragment rewritten");
    check(mc_get16(frag + MC_IP_HEADER + MC_UDP_CHECKSUM)
              == udp_checksum(tun, group, whole + MC_IP_HEADER, MC_UDP_HEADER + n),
          "first fragment: checksum of the whole datagram");
    size_t len2 = MC_IP_HEADER + (MC_UDP_HEADER + n - half);
    memcpy(frag, whole, MC_IP_HEADER);
    memcpy(frag + MC_IP_HEADER, whole + MC_IP_HEADER + half, len2 - MC_IP_HEADER);
    mc_put16(frag + 2, len2);
    mc_put16(frag + MC_IP_FRAGMENT, half / 8);
    mc_put16(frag + MC_IP_CHECKSUM, 0);
    mc_put16(frag + MC_IP_CHECKSUM, ~mc_fold(sum16(frag, MC_IP_HEADER, 0)));
    unsigned char data[2048];
    memcpy(data, frag + MC_IP_HEADER, len2 - MC_IP_HEADER);
    check(mcast_retarget(frag, len2, tun, group) && ip_header_valid(frag), "later fragment rewritten");
    check(!memcmp(frag + MC_IP_HEADER, data, len2 - MC_IP_HEADER), "later fragment: data unchanged");

    /* Not an IPv4 packet that fits: left as it is. */
    len = udp_packet(p, lan, relay, 20, 4);
    unsigned char before[2048];
    memcpy(before, p, len);
    check(!mcast_retarget(p, MC_IP_HEADER - 1, tun, group), "too short");
    check(!mcast_retarget(p, len - 1, tun, group), "total length beyond the buffer");
    p[0] = 0x65;
    check(!mcast_retarget(p, len, tun, group), "IPv6 version");
    p[0] = 0x44;
    check(!mcast_retarget(p, len, tun, group), "header shorter than 20 bytes");
    p[0] = 0x45;
    check(!memcmp(p, before, len), "nothing changed");
}

static void test_options(void)
{
    struct mcast_opt o;
    check(mcast_membership_opt(MC_IP_ADD_MEMBERSHIP, &o) && o.size == 8 && o.iface == 4 && !o.by_index, "ip_mreq");
    check(mcast_membership_opt(MC_IP_DROP_SOURCE_MEMBERSHIP, &o) && o.size == 12 && o.iface == 8 && !o.by_index,
          "ip_mreq_source");
    check(mcast_membership_opt(MC_MCAST_LEAVE_GROUP, &o) && o.size == 136 && o.iface == 0 && o.by_index, "group_req");
    check(mcast_membership_opt(MC_MCAST_UNBLOCK_SOURCE, &o) && o.size == 264 && o.by_index, "group_source_req");
    check(mcast_membership_opt(MC_IP_MSFILTER, &o) && o.size == 152 && o.iface == 0 && o.by_index, "__msfilterreq");
    check(!mcast_membership_opt(9, &o), "IP_MULTICAST_IF is not a membership");
    check(!mcast_membership_opt(1, &o), "IP_OPTIONS is not a membership");

    uint32_t tun = ip("25.1.2.5");
    unsigned char v[MC_OPT_MAX];
    mcast_membership_opt(MC_IP_ADD_MEMBERSHIP, &o);
    lv_put32(v, ip("239.255.255.250"));
    lv_put32(v + 4, 0);
    check(mcast_on_tun(v, &o, tun, 5) && lv_get32(v + 4) == tun && lv_get32(v) == ip("239.255.255.250"),
          "any interface becomes tun");
    check(!mcast_on_tun(v, &o, tun, 5), "tun already");

    mcast_membership_opt(MC_IP_ADD_SOURCE_MEMBERSHIP, &o);
    lv_put32(v + 4, ip("25.0.1.2"));
    lv_put32(v + 8, ip("192.168.0.11"));
    check(mcast_on_tun(v, &o, tun, 5) && lv_get32(v + 8) == tun && lv_get32(v + 4) == ip("25.0.1.2"),
          "LAN interface becomes tun, source kept");

    mcast_membership_opt(MC_MCAST_JOIN_GROUP, &o);
    memset(v, 0x5a, sizeof(v));
    lv_put32(v, 2);
    check(mcast_on_tun(v, &o, tun, 5) && lv_get32(v) == 5 && v[4] == 0x5a && v[135] == 0x5a, "index 2 becomes 5");
    check(!mcast_on_tun(v, &o, tun, 5), "index 5 already");
}

int main(void)
{
    test_relay();
    test_retarget();
    test_options();
    if(failures)
        return 1;
    printf("ok\n");
    return 0;
}
