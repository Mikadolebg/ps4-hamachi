#include <sys/socket.h>
#include <netinet/in.h>
#include <limits.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#define MASK 0xdeadbeefu

struct hashmap_entry
{
    in_addr_t key;
    char mac[6];
    struct hashmap_entry* next;
};

static struct hashmap_entry** data = 0;
static int l = 0;
static int cap = 0;
static int map_lock;
#define MAP_LOCK() while(__atomic_exchange_n(&map_lock, 1, __ATOMIC_ACQUIRE))
#define MAP_UNLOCK() __atomic_store_n(&map_lock, 0, __ATOMIC_RELEASE)

/* data and its buckets are protected by map_lock. The entry lookup itself is
   only called with that lock held, so no internal MAC pointer escapes. */
static char* get_mac_for_ip_internal(in_addr_t addr)
{
    if(!cap)
        return 0;
    int hsh = (addr ^ MASK) % (unsigned int)cap;
    for(struct hashmap_entry* x = data[hsh]; x; x = x->next)
        if(x->key == addr)
            return x->mac;
    return 0;
}

int get_mac_for_ip(in_addr_t addr, char* mac)
{
    int found = 0;
    MAP_LOCK();
    char* ans = get_mac_for_ip_internal(addr);
    if(ans)
    {
        memcpy(mac, ans, 6);
        found = 1;
    }
    MAP_UNLOCK();
    return found;
}

void set_mac_for_ip(in_addr_t addr, const char* mac)
{
    MAP_LOCK();
    char* ans = get_mac_for_ip_internal(addr);
    if(ans)
    {
        memcpy(ans, mac, 6);
        MAP_UNLOCK();
        return;
    }
    if(l >= 2 * cap)
    {
        if(cap > (INT_MAX - 1) / 2)
        {
            MAP_UNLOCK();
            return;
        }
        int ll = 2 * cap + 1;
        if((size_t)ll > SIZE_MAX / sizeof(struct hashmap_entry*))
        {
            MAP_UNLOCK();
            return;
        }
        struct hashmap_entry** e = calloc((size_t)ll, sizeof(*e));
        if(!e)
        {
            MAP_UNLOCK();
            return;
        }
        for(int i = 0; i < cap; i++)
            for(struct hashmap_entry* x = data[i]; x;)
            {
                struct hashmap_entry* next = x->next;
                int hsh = (x->key ^ MASK) % (unsigned int)ll;
                x->next = e[hsh];
                e[hsh] = x;
                x = next;
            }
        free(data);
        data = e;
        cap = ll;
    }
    struct hashmap_entry* cur = malloc(sizeof(*cur));
    if(!cur)
    {
        MAP_UNLOCK();
        return;
    }
    int hsh = (addr ^ MASK) % (unsigned int)cap;
    cur->key = addr;
    memcpy(cur->mac, mac, 6);
    cur->next = data[hsh];
    data[hsh] = cur;
    l++;
    MAP_UNLOCK();
}
