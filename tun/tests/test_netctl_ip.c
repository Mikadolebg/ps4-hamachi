/* Host test of tun/netctl_ip.h.
   cc -Wall -Wextra -o test_netctl_ip tun/tests/test_netctl_ip.c && ./test_netctl_ip */
#include <arpa/inet.h>
#include <stdio.h>
#include <string.h>

#include "../netctl_ip.h"

static int failures;

static void check(int cond, const char* what)
{
    if(!cond)
    {
        printf("FAIL: %s\n", what);
        failures++;
    }
}

static int valid(const char* s)
{
    char field[IP4_TEXT_SIZE];
    memset(field, 0, sizeof(field));
    memcpy(field, s, strlen(s) < sizeof(field) ? strlen(s) : sizeof(field));
    return ip4_text_valid(field, sizeof(field));
}

static void test_valid(void)
{
    check(valid("192.168.0.7"), "LAN address");
    check(valid("25.1.2.5"), "Hamachi address");
    check(valid("255.255.255.255"), "15 characters");
    check(valid("0.0.0.0"), "zeros");
    check(!valid(""), "empty");
    check(!valid("192.168.0"), "three groups");
    check(!valid("1.2.3.4.5"), "five groups");
    check(!valid("1..2.3"), "empty group");
    check(!valid(".1.2.3"), "leading dot");
    check(!valid("1.2.3."), "trailing dot");
    check(!valid("1234.1.1.1"), "four digits");
    check(!valid("eth0"), "interface name");
    check(!valid("1.2.3.4 "), "trailing space");
    /* 16 characters, no NUL in the field. */
    char full[IP4_TEXT_SIZE];
    memcpy(full, "1.1.1.11111111111", IP4_TEXT_SIZE);
    check(!ip4_text_valid(full, sizeof(full)), "no NUL");
}

static void test_format(void)
{
    static const char* cases[] = {"25.1.2.5", "0.0.0.0", "255.255.255.255", "10.100.1.200", "1.2.3.4"};
    for(size_t i = 0; i < sizeof(cases) / sizeof(cases[0]); i++)
    {
        char out[IP4_TEXT_SIZE];
        memset(out, 'x', sizeof(out));
        ip4_format(inet_addr(cases[i]), out);
        check(!strcmp(out, cases[i]), cases[i]);
        check(out[IP4_TEXT_SIZE - 1] == 0, "NUL padding");
        check(ip4_text_valid(out, sizeof(out)), "formatted text is valid");
    }
}

static int mask_valid(const char* addr, const char* mask, const char* brd)
{
    return ip4_mask_valid(inet_addr(addr), inet_addr(mask), brd ? inet_addr(brd) : 0);
}

static void test_mask(void)
{
    check(mask_valid("25.1.2.5", "255.0.0.0", "25.255.255.255"), "Hamachi /8");
    check(mask_valid("25.128.0.1", "255.0.0.0", "25.255.255.255"), "/8, host part starting with a one");
    check(mask_valid("192.168.0.7", "255.255.255.0", NULL), "/24, no broadcast");
    check(mask_valid("10.0.0.1", "255.255.255.255", NULL), "/32");
    check(mask_valid("10.0.0.1", "128.0.0.0", NULL), "/1");
    check(!mask_valid("10.0.0.1", "0.0.0.0", NULL), "empty mask");
    check(!mask_valid("10.0.0.1", "255.0.255.0", NULL), "holes");
    check(!mask_valid("10.0.0.1", "0.0.0.255", NULL), "zeros then ones");
    check(!mask_valid("25.1.2.5", "255.255.255.0", "25.255.255.255"), "broadcast of another mask");
}

static void test_parse(void)
{
    static const char* cases[] = {"192.168.0.11", "25.1.2.5", "0.0.0.0", "255.255.255.255", "10.0.0.1"};
    for(size_t i = 0; i < sizeof(cases) / sizeof(cases[0]); i++)
        check(ip4_parse(cases[i]) == inet_addr(cases[i]), cases[i]);
    check(ip4_parse("256.1.1.1") == 0, "group above 255");
    check(ip4_parse("1.2.3.999") == 0, "last group above 255");
    char out[IP4_TEXT_SIZE];
    ip4_format(ip4_parse("172.16.254.3"), out);
    check(!strcmp(out, "172.16.254.3"), "parse then format");
}

int main(void)
{
    test_valid();
    test_format();
    test_mask();
    test_parse();
    if(failures)
        return 1;
    printf("test_netctl_ip: OK\n");
    return 0;
}
