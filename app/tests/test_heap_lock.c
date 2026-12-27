/* Host test for app/app/heap_lock.c (Linux/WSL), from the repo root:
     gcc -g -O1 -Wall -Wextra -fsanitize=thread -pthread -o /tmp/thl \
         app/tests/test_heap_lock.c && setarch x86_64 -R /tmp/thl
   The stand-ins of musl's four functions call one another through the
   wrappers, as ld.lld links them on the console (calloc and realloc reach
   malloc and free through __wrap_*), and count the threads that enter the
   allocator while another is inside. */
#include <assert.h>
#include <malloc.h>
#include <pthread.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../app/heap_lock.c"

#define THREADS 4
#define ROUNDS 20000

static pthread_t inside;
static int inside_depth;
static int overlaps;

static void enter(void)
{
    if(inside_depth > 0 && !pthread_equal(inside, pthread_self()))
        __atomic_add_fetch(&overlaps, 1, __ATOMIC_RELAXED);
    inside = pthread_self();
    inside_depth++;
}

static void leave(void)
{
    inside_depth--;
}

void* __real_malloc(size_t size)
{
    enter();
    void* p = malloc(size);
    leave();
    return p;
}

void __real_free(void* p)
{
    enter();
    free(p);
    leave();
}

void* __real_calloc(size_t count, size_t size)
{
    enter();
    void* p = __wrap_malloc(count * size);
    if(p)
        memset(p, 0, count * size);
    leave();
    return p;
}

void* __real_realloc(void* p, size_t size)
{
    enter();
    void* q = __wrap_malloc(size);
    if(q && p)
    {
        size_t old = malloc_usable_size(p);
        memcpy(q, p, old < size ? old : size);
    }
    __wrap_free(p);
    leave();
    return q;
}

static void* worker(void* unused)
{
    (void)unused;
    intptr_t wrong = 0;
    for(int i = 0; i < ROUNDS; i++)
    {
        char* a = __wrap_malloc(16);
        char* b = __wrap_calloc(4, 8);
        if(!a || !b || b[31] != 0)
            wrong++;
        if(a)
            memset(a, 1, 16);
        a = __wrap_realloc(a, 64);
        if(!a || a[15] != 1)
            wrong++;
        __wrap_free(a);
        __wrap_free(b);
    }
    return (void*)wrong;
}

int main(void)
{
    heap_lock_init();
    pthread_t t[THREADS];
    for(int i = 0; i < THREADS; i++)
        assert(!pthread_create(&t[i], NULL, worker, NULL));
    for(int i = 0; i < THREADS; i++)
    {
        void* wrong;
        assert(!pthread_join(t[i], &wrong));
        assert(!wrong);
    }
    assert(!overlaps && !inside_depth);
    puts("heap_lock: ok");
    return 0;
}
