/* One lock around the native stdio streams (stdio_lock.c). */
#pragma once

void stdio_lock(void);
void stdio_unlock(void);
