/* ioctls of the /dev/tun kernel driver (tun/main.c), shared with the loader
   (ldr/glue.c) and the daemon (app/app/daemon.c). Bit 0x40000000 (IOC_OUT)
   makes the kernel copy the 4-byte result back to user space. */
#pragma once

/* int: index N of the driver's tunN interface for this fd. */
#define TUN_IOC_GET_INDEX 0x4004beef
/* Announces a GUI-requested daemon stop: the next close takes the full
   teardown path (see opaque_free). */
#define TUN_IOC_ARM_TEARDOWN 0x4004bef0
/* int: TUN_CAP_* bits. A driver without it (older payload still loaded
   until the console reboots) answers ENOTTY. */
#define TUN_IOC_GET_CAPS 0x4004bef1

/* int: sleeps until a packet is queued, without taking it off the queue.
   Ends early on a signal or when the process dies. Answers 0; fails with
   EPIPE when the device can receive no more. */
#define TUN_IOC_WAIT_PACKET 0x4004bef2

/* read() never blocks: it fails with EWOULDBLOCK when no packet is queued. */
#define TUN_CAP_NONBLOCKING_READ 1
/* TUN_IOC_WAIT_PACKET is available. */
#define TUN_CAP_WAIT_PACKET 2
