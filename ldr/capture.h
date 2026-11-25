/* Capture of the IPv4 packets that cross the tun interface, for diagnosis
   (capture.c). */
#pragma once

#include <stddef.h>

/* Called when the engine opens the tun device: starts the capture if the
   flag file exists. Only the first call of the process looks. */
void capture_start(void);
/* Appends one IPv4 packet, either way, while a capture runs. */
void capture_packet(const void* ip, size_t len);
