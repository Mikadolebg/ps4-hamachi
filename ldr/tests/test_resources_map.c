#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int fail_allocations;
static void* test_malloc(size_t size)
{
    if(fail_allocations)
        return 0;
    return malloc(size);
}
static void* test_realloc(void* ptr, size_t size)
{
    if(fail_allocations)
        return 0;
    return realloc(ptr, size);
}

#define malloc test_malloc
#define realloc test_realloc
#include "../handles.c"
#include "../map.c"
#undef realloc
#undef malloc

#define CHECK(condition) do { \
    if(!(condition)) { \
        fprintf(stderr, "FAILED line %d: %s\n", __LINE__, #condition); \
        return 1; \
    } \
} while(0)

static int destructor_calls;
static void count_destructor(void* ptr) { (void)ptr; destructor_calls++; }
static void reentrant_destructor(void* ptr)
{
    (void)ptr;
    destructor_calls++;
    void* nested = resource_alloc(8, count_destructor);
    if(!nested)
        abort();
    resource_free(nested);
}

static int test_resources(void)
{
    destructor_calls = 0;
    void* single = resource_alloc(8, count_destructor);
    CHECK(single != 0);
    resource_free(single);
    CHECK(destructor_calls == 1);

    unsigned char* first = resource_alloc(8, count_destructor);
    unsigned char* middle = resource_alloc(8, count_destructor);
    void* last = resource_alloc(8, count_destructor);
    CHECK(first && middle && last);
    memset(first, 0x5a, 8);
    memset(middle, 0xa5, 8);
    resource_free(first);              /* head, then the last link */
    resource_free(last);               /* tail, next == NULL */
    middle = resource_realloc(middle, 4096);
    CHECK(middle != 0);
    for(int i = 0; i < 8; i++) CHECK(middle[i] == 0xa5);
    first = resource_alloc(8, count_destructor);
    CHECK(first != 0);
    first = resource_realloc(first, 32); /* tail */
    middle = resource_realloc(middle, 8192); /* middle, now the head */
    CHECK(first && middle);
    resource_free(first);
    resource_free(middle);

    void* preserved = resource_alloc(16, count_destructor);
    CHECK(preserved != 0);
    memset(preserved, 0x3c, 16);
    fail_allocations = 1;
    CHECK(resource_alloc(16, count_destructor) == 0);
    CHECK(resource_realloc(preserved, 4096) == 0);
    fail_allocations = 0;
    for(int i = 0; i < 16; i++) CHECK(((unsigned char*)preserved)[i] == 0x3c);
    resource_free(preserved);

    void* forgotten = resource_alloc(8, count_destructor);
    CHECK(forgotten != 0);
    int before_forget = destructor_calls;
    resource_forget(forgotten);
    CHECK(destructor_calls == before_forget);

    for(int i = 0; i < 128; i++)
        CHECK(resource_alloc(16, count_destructor) != 0);
    resource_collect();
    resource_collect();

    void* reentrant = resource_alloc(8, reentrant_destructor);
    CHECK(reentrant != 0);
    resource_free(reentrant);
    resource_collect();
    CHECK(resource_alloc((size_t)-1, count_destructor) == 0);
    return 0;
}

static void fill_mac(in_addr_t key, char mac[6])
{
    for(int i = 0; i < 6; i++)
        mac[i] = (char)(key >> (i * 5));
}

static int test_map_bulk(void)
{
    for(in_addr_t key = 1; key <= 1024; key++)
    {
        char mac[6];
        fill_mac(key, mac);
        set_mac_for_ip(key, mac);
    }
    for(in_addr_t key = 1; key <= 1024; key++)
    {
        char expected[6], actual[6] = {0};
        fill_mac(key, expected);
        CHECK(get_mac_for_ip(key, actual) == 1);
        CHECK(memcmp(expected, actual, 6) == 0);
    }
    for(in_addr_t key = 1; key <= 1024; key += 2)
    {
        char mac[6] = {9, 8, 7, 6, 5, 4};
        set_mac_for_ip(key, mac);
    }
    for(in_addr_t key = 1; key <= 1024; key += 2)
    {
        char expected[6] = {9, 8, 7, 6, 5, 4}, actual[6] = {0};
        CHECK(get_mac_for_ip(key, actual) == 1);
        CHECK(memcmp(expected, actual, 6) == 0);
    }
    char actual[6];
    CHECK(get_mac_for_ip(0xf1234567, actual) == 0);
    fail_allocations = 1;
    set_mac_for_ip(0xabcdef01, actual);
    fail_allocations = 0;
    CHECK(get_mac_for_ip(0xabcdef01, actual) == 0);
    return 0;
}

#define THREADS 4
#define KEYS_PER_THREAD 2000
static volatile int thread_failed;

static void* map_worker(void* argument)
{
    unsigned long id = (unsigned long)argument;
    for(in_addr_t i = 1; i <= KEYS_PER_THREAD; i++)
    {
        in_addr_t key = ((in_addr_t)id << 24) | i;
        char expected[6], actual[6] = {0};
        fill_mac(key, expected);
        set_mac_for_ip(key, expected);
        if(!get_mac_for_ip(key, actual) || memcmp(expected, actual, 6))
        {
            thread_failed = 1;
            break;
        }
    }
    return 0;
}

static int test_map_threads(void)
{
    pthread_t threads[THREADS];
    thread_failed = 0;
    for(unsigned long i = 0; i < THREADS; i++)
        CHECK(pthread_create(&threads[i], 0, map_worker, (void*)i) == 0);
    for(int i = 0; i < THREADS; i++)
        CHECK(pthread_join(threads[i], 0) == 0);
    CHECK(thread_failed == 0);
    for(unsigned long id = 0; id < THREADS; id++)
        for(in_addr_t i = 1; i <= KEYS_PER_THREAD; i++)
        {
            in_addr_t key = ((in_addr_t)id << 24) | i;
            char expected[6], actual[6] = {0};
            fill_mac(key, expected);
            CHECK(get_mac_for_ip(key, actual) == 1);
            CHECK(memcmp(expected, actual, 6) == 0);
        }
    return 0;
}

int main(void)
{
    if(test_resources() || test_map_bulk() || test_map_threads())
        return 1;
    puts("test_resources_map: OK");
    return 0;
}
