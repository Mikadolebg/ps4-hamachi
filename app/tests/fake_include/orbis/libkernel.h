/* Host-test stand-in for the OpenOrbis header (app/tests only). */
#pragma once
#include <stdint.h>
int sceKernelUsleep(unsigned int microseconds);
uint64_t sceKernelGetProcessTime(void);
typedef void* OrbisPthread;
OrbisPthread scePthreadSelf(void);
int scePthreadSetprio(OrbisPthread thread, int priority);
#ifndef ORBIS_KERNEL_PRIO_FIFO_LOWEST
#define ORBIS_KERNEL_PRIO_FIFO_LOWEST 767
#endif
