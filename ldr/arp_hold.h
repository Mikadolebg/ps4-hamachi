/* Packets kept while the MAC of their member is being resolved (arp_hold.c),
   as the ARP of an Ethernet LAN keeps them, instead of dropping them. */
#pragma once

#include <stddef.h>
#include <netinet/in.h>

/* Keeps a copy of the IPv4 packet for dst, in place of an older one for
   the same dst, or of the oldest one when every slot is taken. A packet
   larger than ARP_HOLD_MAX_LEN is not kept. */
void arp_hold_put(in_addr_t dst, const void* ip, size_t len);
/* The MAC of addr has just been learned: true if a packet waits for it. */
int arp_hold_resolved(in_addr_t addr);
/* True when a packet can go (arp_hold_take). Lock-free, for the event
   loop's readiness test. */
int arp_hold_ready(void);
/* Copies into buf (cnt bytes) a packet whose MAC is now known, sets *dst,
   frees its slot and returns its length. Packets kept longer than
   ARP_HOLD_MAX_MS are dropped instead. 0 if none can go. */
size_t arp_hold_take(void* buf, size_t cnt, in_addr_t* dst);
