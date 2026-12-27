#ifndef HAMACHI_GUI_LIVE_H
#define HAMACHI_GUI_LIVE_H

#include "canvas.h"

/* The moving background of a theme (theme.live). A screen is drawn once,
   on a canvas cleared to 0; a thread then shows it over the background as
   it moves, 30 times a second at most, until live_hide(). */

/* 0 when there is no memory for it: the background then stays still. */
int live_available(void);

/* Shows c now, and from then on. Its pixels are kept until the next call:
   c gets others, for the next screen. */
void live_show(struct canvas* c);

/* Before anything else is sent to the display. */
void live_hide(void);

#endif
