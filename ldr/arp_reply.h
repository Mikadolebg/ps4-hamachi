/* ARP replies of this console, waiting for the engine to read them
   (arp_reply.c). */
#pragma once

#include <stddef.h>

#define ARP_FRAME 42 /* Ethernet header and ARP packet */

/* Queues a reply frame. One already waiting for the same member (its MAC,
   the first 6 bytes) is replaced; the oldest one goes when all places are
   taken. */
void arp_reply_put(const char frame[ARP_FRAME]);
/* True when a reply waits. Lock-free, for the event loop. */
int arp_reply_ready(void);
/* Copies the oldest reply into buf and returns its length, 0 if none waits
   or if it is larger than cnt. */
size_t arp_reply_take(char* buf, size_t cnt);
