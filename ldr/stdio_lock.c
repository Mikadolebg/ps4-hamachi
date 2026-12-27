/*
Lock of the stdio streams that several engine threads write to: the engine
log and stdout.

The PS4 toolchain links musl's stdio, which locks a FILE only once musl
itself has created a thread. Threads come from libkernel's pthread_create
here, so its streams never lock: two threads writing the log at once mix
their lines, and can write past the end of the stream's buffer. The
loader's writes, and those it makes for the engine, are between these two
calls, not nested. Left out: puts(), which the engine only calls to print
its version and its usage, before it has threads.
*/
#include <pthread.h>
#include "stdio_lock.h"

static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;

void stdio_lock(void)
{
    pthread_mutex_lock(&lock);
}

void stdio_unlock(void)
{
    pthread_mutex_unlock(&lock);
}
