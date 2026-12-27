#ifndef HAMACHI_PAD_H
#define HAMACHI_PAD_H

#include <orbis/Pad.h>

/* The right stick pushed up, down or right: keys of its own, on bits
   above those of the buttons. The left stick acts as the d-pad. */
#define PAD_RSTICK_UP    0x1000000u
#define PAD_RSTICK_DOWN  0x2000000u
#define PAD_RSTICK_RIGHT 0x4000000u

void pad_open(int user);

/* Waits for the keys to be released, then for a new press, and returns the
   keys held (ORBIS_PAD_BUTTON_* and the ones above). With timeout_ms != 0,
   returns 0 if nothing was pressed within that time. */
unsigned int pad_wait(unsigned int timeout_ms);

#endif
