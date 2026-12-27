/* Host test for ldr/linux_net.c (Linux/WSL), from the repo root. The file
   is compiled with the PS4's headers, for the native numbers:
     gcc -nostdinc -isystem freebsd-headers -c -o /tmp/ln.o ldr/linux_net.c &&
     gcc -g -O1 -Wall -Wextra -o /tmp/tln ldr/tests/test_linux_net.c /tmp/ln.o && /tmp/tln
   The host is a Linux: its own errno.h and sys/socket.h give the numbers
   that the engine expects. */
#include <assert.h>
#include <errno.h>
#include <netinet/in.h>
#include <stdio.h>
#include <sys/socket.h>

#include "../linux_net.h"

/* FreeBSD's numbers (sys/errno.h), with the host's. */
static const struct
{
    int native, linux_number;
} pairs[] = {
    {4, EINTR}, {9, EBADF}, {11, EDEADLK}, {12, ENOMEM}, {22, EINVAL}, {25, ENOTTY}, {32, EPIPE},
    {35, EAGAIN}, {36, EINPROGRESS}, {37, EALREADY}, {38, ENOTSOCK}, {40, EMSGSIZE}, {42, ENOPROTOOPT},
    {43, EPROTONOSUPPORT}, {47, EAFNOSUPPORT}, {48, EADDRINUSE}, {49, EADDRNOTAVAIL}, {50, ENETDOWN},
    {51, ENETUNREACH}, {54, ECONNRESET}, {55, ENOBUFS}, {56, EISCONN}, {57, ENOTCONN}, {60, ETIMEDOUT},
    {61, ECONNREFUSED}, {62, ELOOP}, {63, ENAMETOOLONG}, {64, EHOSTDOWN}, {65, EHOSTUNREACH}, {66, ENOTEMPTY},
    {78, ENOSYS}, {92, EPROTO}, {39, EDESTADDRREQ}, {41, EPROTOTYPE}, {44, ESOCKTNOSUPPORT}, {45, EOPNOTSUPP},
    {46, EPFNOSUPPORT}, {52, ENETRESET}, {53, ECONNABORTED}, {58, ESHUTDOWN}, {59, ETOOMANYREFS},
};

static void check_option(int level, int name, int want_level, int want_name)
{
    int l = -1, n = -1;
    assert(native_sockopt(level, name, &l, &n) == 1);
    assert(l == want_level && n == want_name);
}

int main(void)
{
    for(size_t i = 0; i < sizeof(pairs) / sizeof(pairs[0]); i++)
    {
        assert(linux_errno(pairs[i].native) == pairs[i].linux_number);
        assert(native_errno(pairs[i].linux_number) == pairs[i].native);
    }

    check_option(SOL_SOCKET, SO_RCVBUF, 0xffff, 0x1002);
    check_option(SOL_SOCKET, SO_SNDBUF, 0xffff, 0x1001);
    check_option(SOL_SOCKET, SO_REUSEADDR, 0xffff, 4);
    check_option(IPPROTO_IP, IP_TTL, 0, 4);
    check_option(IPPROTO_IP, IP_MULTICAST_IF, 0, 9);

    /* Any other option is left alone. On FreeBSD, option 2 of IPPROTO_IP is
       IP_HDRINCL: a Linux number must never reach the kernel as it is. */
    int l = 7, n = 7;
    assert(native_sockopt(SOL_SOCKET, SO_KEEPALIVE, &l, &n) == 0);
    assert(native_sockopt(IPPROTO_TCP, 1, &l, &n) == 0);
    assert(l == 7 && n == 7);
    puts("linux_net: ok");
    return 0;
}
