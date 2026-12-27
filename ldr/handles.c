#include <sched.h>
#include <stdlib.h>
#include <stdint.h>
#include "handles.h"

#define MAGIC ((void*)0xfee1deaddeadbeefll)

struct Resource
{
    void* magic;
    struct Resource* next;
    struct Resource** prev;
    void(*free)(void*);
};

static int lock;
static struct Resource* list;
/* The holder may be waiting for the heap (resource_realloc): the CPU is
   given up between two attempts. */
#define LOCK() while(__atomic_exchange_n(&lock, 1, __ATOMIC_ACQUIRE)) sched_yield()
#define UNLOCK() __atomic_exchange_n(&lock, 0, __ATOMIC_RELEASE)

static void unlink_locked(struct Resource* res)
{
    *res->prev = res->next;
    if(res->next)
        res->next->prev = res->prev;
    res->magic = 0;
}

static struct Resource* take(void* h)
{
    if(!h)
        return 0;
    struct Resource* res = (struct Resource*)h - 1;
    LOCK();
    if(res->magic != MAGIC)
        abort();
    unlink_locked(res);
    UNLOCK();
    return res;
}

void* resource_alloc(size_t sz, void(*free)(void*))
{
    if(sz > SIZE_MAX - sizeof(struct Resource))
        return 0;
    struct Resource* buf = malloc(sz + sizeof(struct Resource));
    if(!buf)
        return 0;
    buf->magic = MAGIC;
    buf->prev = &list;
    buf->free = free;
    LOCK();
    buf->next = list;
    if(list)
        list->prev = &buf->next;
    list = buf;
    UNLOCK();
    return buf + 1;
}

void* resource_realloc(void* h, size_t new_sz)
{
    if(!h || new_sz > SIZE_MAX - sizeof(struct Resource))
        return 0;
    LOCK();
    struct Resource* cur = (struct Resource*)h - 1;
    if(cur->magic != MAGIC)
        abort();
    struct Resource* resized = realloc(cur, new_sz + sizeof(struct Resource));
    if(!resized)
    {
        UNLOCK();
        return 0;
    }
    *resized->prev = resized;
    if(resized->next)
        resized->next->prev = &resized->next;
    UNLOCK();
    return resized + 1;
}

void resource_free(void* h)
{
    struct Resource* res = take(h);
    if(!res)
        return;
    /* Never run a native destructor with the global list lock held: a
       destructor may re-enter this API or block in libc. */
    res->free(h);
    free(res);
}

void resource_forget(void* h)
{
    struct Resource* res = take(h);
    if(res)
        free(res);
}

void resource_collect(void)
{
    for(;;)
    {
        LOCK();
        struct Resource* cur = list;
        if(cur)
        {
            if(cur->magic != MAGIC)
                abort();
            unlink_locked(cur);
        }
        UNLOCK();
        if(!cur)
            return;
        cur->free(cur + 1);
        free(cur);
    }
}
