/* IPv4 addresses as text, as SceNetCtlInfo carries them: at most 15
   characters and a NUL in a 16-byte field. Pure functions, shared by the
   kernel payload and its host test (tun/tests/test_netctl_ip.c). */
#pragma once

#ifdef _KERNEL
#include <sys/types.h>
#else
#include <stdint.h>
#endif

#define IP4_TEXT_SIZE 16

/* Whether the n bytes at s hold a dotted IPv4 address (four groups of one
   to three digits) followed by a NUL. */
static inline int ip4_text_valid(const char* s, int n)
{
    int dots = 0, digits = 0;
    for(int i = 0; i < n; i++)
    {
        char c = s[i];
        if(c == 0)
            return dots == 3 && digits > 0;
        if(c == '.')
        {
            if(!digits || ++dots > 3)
                return 0;
            digits = 0;
        }
        else if(c >= '0' && c <= '9')
        {
            if(++digits > 3)
                return 0;
        }
        else
            return 0;
    }
    return 0;
}

/* Whether mask (network byte order) is a netmask of addr: ones then zeros,
   not empty, and, when brd is not 0, giving brd as the broadcast address. */
static inline int ip4_mask_valid(uint32_t addr, uint32_t mask, uint32_t brd)
{
    uint32_t host = ~__builtin_bswap32(mask);
    if(host == 0xffffffffu || (host & (host + 1)))
        return 0;
    return !brd || (addr | ~mask) == brd;
}

/* Writes the address (network byte order) as dotted text into out,
   padded with NULs to IP4_TEXT_SIZE bytes. */
static inline void ip4_format(uint32_t addr, char out[IP4_TEXT_SIZE])
{
    const unsigned char* b = (const unsigned char*)&addr;
    int n = 0;
    for(int i = 0; i < 4; i++)
    {
        unsigned v = b[i];
        if(i)
            out[n++] = '.';
        if(v >= 100)
            out[n++] = '0' + v / 100;
        if(v >= 10)
            out[n++] = '0' + v / 10 % 10;
        out[n++] = '0' + v % 10;
    }
    while(n < IP4_TEXT_SIZE)
        out[n++] = 0;
}
