/* The sleep of the epoll emulation (sock_wait.c). */
#pragma once
#include <sys/select.h>

/* Milliseconds of a clock that never goes back. */
long long ldr_monotonic_ms(void);
/* Waits up to wait_ms for one of the sockets of r and w (nfds as for
   select(); 0 when there are none). Returns the number of ready sockets,
   or 0 once wait_ms has passed, with r and w then emptied. Never returns
   earlier with nothing ready. */
int sock_wait(int nfds, fd_set* r, fd_set* w, int wait_ms);
