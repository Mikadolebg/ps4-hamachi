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

/* int, from user space (IOC_IN, 0x80000000): MTU of this fd's interface,
   TUN_MTU_MIN to TUN_MTU_MAX (the engine asks for Hamachi's, 1404). The
   interface starts at 512. A driver without it answers ENOTTY. */
#define TUN_IOC_SET_MTU 0x8004bef3
#define TUN_MTU_MIN 576   /* datagram size every IPv4 host must accept */
#define TUN_MTU_MAX 1500  /* Ethernet's */

/* The driver's control node: opening it creates no interface. A driver
   without it was loaded at boot by a version older than this one. */
#define TUN_CTL_PATH "/dev/tunctl"
/* int, on TUN_CTL_PATH: the build of the driver, TUN_BUILD of the sources
   it was built from (tun_build.h, written by tun/Makefile). */
#define TUN_IOC_GET_BUILD 0x4004bef4

/* read() never blocks: it fails with EWOULDBLOCK when no packet is queued. */
#define TUN_CAP_NONBLOCKING_READ 1
/* TUN_IOC_WAIT_PACKET is available. */
#define TUN_CAP_WAIT_PACKET 2
