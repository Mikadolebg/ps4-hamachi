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

/* The address (network byte order) that a valid text (ip4_text_valid)
   holds; 0 if a group is above 255. */
static inline uint32_t ip4_parse(const char* s)
{
    uint32_t addr = 0;
    unsigned char* b = (unsigned char*)&addr;
    unsigned group = 0;
    int i = 0;
    for(;; s++)
    {
        if(*s >= '0' && *s <= '9')
        {
            group = group * 10 + (*s - '0');
            if(group > 255)
                return 0;
            continue;
        }
        b[i++] = group;
        group = 0;
        if(*s != '.' || i == 4)
            return addr;
    }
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
