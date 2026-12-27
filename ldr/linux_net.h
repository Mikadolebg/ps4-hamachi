/* Linux numbers of the socket calls: error codes and socket options
   (linux_net.c). */
#pragma once

/* The Linux error number of a native (FreeBSD) one, and the reverse. A
   number without a counterpart is returned as it is. */
int linux_errno(int native);
int native_errno(int number);

/* The native level and name of a Linux socket option that the engine uses.
   Returns 0, with nothing written, for any other. */
int native_sockopt(int level, int name, int* native_level, int* native_name);
