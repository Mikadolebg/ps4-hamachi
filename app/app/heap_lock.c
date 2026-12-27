#include <pthread.h>
#include <stddef.h>

/* The linker sends every call of malloc, calloc, realloc and free here
   (--wrap in the Makefile), and each holds one lock while musl's function
   runs. OpenOrbis links musl's allocator, which takes its own locks only
   once musl has created a thread (its threads_minus_1 counter); threads
   come from libkernel's pthread_create here, so it never does, and two of
   them allocating at once corrupt the heap: the engine's workers, its main
   thread and the loader's waiter.

   ld.lld also wraps musl's own calls between them (calloc and realloc call
   malloc and free), so the thread that holds the lock may take it again:
   the lock counts its depth. It is not a recursive pthread mutex because
   the OpenOrbis headers give musl's mutex type values while libkernel
   expects FreeBSD's. */

void* __real_malloc(size_t size);
void* __real_calloc(size_t count, size_t size);
void* __real_realloc(void* p, size_t size);
void __real_free(void* p);

static pthread_mutex_t heap;
static int ready;
/* Written by the thread that holds heap; read by any thread, which only
   needs to know whether it is that thread itself. */
static pthread_t owner;
static int depth;

/* First thing in main, while there is a single thread: the allocations
   made before need no lock. Not a constructor: app/link.x has no
   .init_array, they would not run. */
void heap_lock_init(void)
{
    ready = pthread_mutex_init(&heap, NULL) == 0;
}

static void heap_lock(void)
{
    if(!ready)
        return;
    pthread_t self = pthread_self();
    int held = __atomic_load_n(&depth, __ATOMIC_RELAXED);
    if(held > 0 && pthread_equal(__atomic_load_n(&owner, __ATOMIC_RELAXED), self))
    {
        __atomic_store_n(&depth, held + 1, __ATOMIC_RELAXED);
        return;
    }
    pthread_mutex_lock(&heap);
    __atomic_store_n(&owner, self, __ATOMIC_RELAXED);
    __atomic_store_n(&depth, 1, __ATOMIC_RELAXED);
}

static void heap_unlock(void)
{
    if(!ready)
        return;
    int held = __atomic_load_n(&depth, __ATOMIC_RELAXED);
    if(held > 1)
    {
        __atomic_store_n(&depth, held - 1, __ATOMIC_RELAXED);
        return;
    }
    __atomic_store_n(&depth, 0, __ATOMIC_RELAXED);
    __atomic_store_n(&owner, (pthread_t)0, __ATOMIC_RELAXED);
    pthread_mutex_unlock(&heap);
}

void* __wrap_malloc(size_t size)
{
    heap_lock();
    void* p = __real_malloc(size);
    heap_unlock();
    return p;
}

void* __wrap_calloc(size_t count, size_t size)
{
    heap_lock();
    void* p = __real_calloc(count, size);
    heap_unlock();
    return p;
}

void* __wrap_realloc(void* p, size_t size)
{
    heap_lock();
    void* q = __real_realloc(p, size);
    heap_unlock();
    return q;
}

void __wrap_free(void* p)
{
    heap_lock();
    __real_free(p);
    heap_unlock();
}
