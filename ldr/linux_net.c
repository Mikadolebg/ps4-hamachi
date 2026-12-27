/*
Linux numbers of the socket calls.

hamachid compares errno with Linux values after connect() (EINPROGRESS,
EAGAIN, ENETUNREACH, ETIMEDOUT), send(), recv() and OpenSSL's socket
reads (ENOTCONN, EALREADY...), and sets options by their Linux numbers. Up
to 34 both systems use the same error numbers, except EDEADLK; above,
none is the same.

The options are those of hamachid's seven setsockopt() and two
getsockopt() calls:
  - SO_RCVBUF and SO_SNDBUF, 1232896 bytes, on its UDP socket (0x46b27b);
  - IP_TTL, on the same socket (0x490bb3, 0x48f5ba): its first packet to a
    member leaves with a TTL of 2, enough to open the console's own NAT
    without reaching the member's, then the TTL is put back;
  - IP_MULTICAST_IF and SO_REUSEADDR, for the UPnP search (0x4a97ce).
*/
#include <sys/types.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <errno.h>
#include "linux_net.h"

#define LINUX_SOL_SOCKET 1
#define LINUX_SO_REUSEADDR 2
#define LINUX_SO_SNDBUF 7
#define LINUX_SO_RCVBUF 8
#define LINUX_SOL_IP 0
#define LINUX_IP_TTL 2
#define LINUX_IP_MULTICAST_IF 32

static const struct
{
    int native, number;
} errors[] = {
    {EDEADLK, 35},
    {EAGAIN, 11},
    {EINPROGRESS, 115},
    {EALREADY, 114},
    {ENOTSOCK, 88},
    {EDESTADDRREQ, 89},
    {EMSGSIZE, 90},
    {EPROTOTYPE, 91},
    {ENOPROTOOPT, 92},
    {EPROTONOSUPPORT, 93},
    {ESOCKTNOSUPPORT, 94},
    {EOPNOTSUPP, 95},
    {EPFNOSUPPORT, 96},
    {EAFNOSUPPORT, 97},
    {EADDRINUSE, 98},
    {EADDRNOTAVAIL, 99},
    {ENETDOWN, 100},
    {ENETUNREACH, 101},
    {ENETRESET, 102},
    {ECONNABORTED, 103},
    {ECONNRESET, 104},
    {ENOBUFS, 105},
    {EISCONN, 106},
    {ENOTCONN, 107},
    {ESHUTDOWN, 108},
    {ETOOMANYREFS, 109},
    {ETIMEDOUT, 110},
    {ECONNREFUSED, 111},
    {EHOSTDOWN, 112},
    {EHOSTUNREACH, 113},
    {ELOOP, 40},
    {ENAMETOOLONG, 36},
    {ENOTEMPTY, 39},
    {ENOSYS, 38},
    {EPROTO, 71},
};
#define NERRORS (sizeof(errors) / sizeof(errors[0]))

int linux_errno(int native)
{
    for(unsigned i = 0; i < NERRORS; i++)
        if(errors[i].native == native)
            return errors[i].number;
    return native;
}

int native_errno(int number)
{
    for(unsigned i = 0; i < NERRORS; i++)
        if(errors[i].number == number)
            return errors[i].native;
    return number;
}

static const struct
{
    int level, name, native_level, native_name;
} options[] = {
    {LINUX_SOL_SOCKET, LINUX_SO_REUSEADDR, SOL_SOCKET, SO_REUSEADDR},
    {LINUX_SOL_SOCKET, LINUX_SO_SNDBUF, SOL_SOCKET, SO_SNDBUF},
    {LINUX_SOL_SOCKET, LINUX_SO_RCVBUF, SOL_SOCKET, SO_RCVBUF},
    {LINUX_SOL_IP, LINUX_IP_TTL, IPPROTO_IP, IP_TTL},
    {LINUX_SOL_IP, LINUX_IP_MULTICAST_IF, IPPROTO_IP, IP_MULTICAST_IF},
};

int native_sockopt(int level, int name, int* native_level, int* native_name)
{
    for(unsigned i = 0; i < sizeof(options) / sizeof(options[0]); i++)
        if(options[i].level == level && options[i].name == name)
        {
            *native_level = options[i].native_level;
            *native_name = options[i].native_name;
            return 1;
        }
    return 0;
}
