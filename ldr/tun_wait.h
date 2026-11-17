/* Wake-ups of the epoll emulation: tun packets and loader events
   (tun_wait.c). */
#pragma once

/* Starts the waiter on a /dev/tun descriptor that stays open as long as the
   process. 0 when the driver can wait for packets; -1 otherwise, and the
   caller keeps polling the device. */
int tun_wait_start(int fd);
/* The waiter runs. */
int tun_wait_active(void);
/* The device was found empty: wake the event loop at the next packet. */
void tun_wait_arm(void);
/* Socket to put in the event loop's select(), -1 if none. */
int tun_wait_fd(void);
/* Reads the pending wake-ups of tun_wait_fd(). */
void tun_wait_drain(void);
/* Ends the event loop's current sleep (another loader event to report). */
void ldr_wake_epoll(void);
