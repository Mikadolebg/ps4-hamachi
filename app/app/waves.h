#ifndef HAMACHI_WAVES_H
#define HAMACHI_WAVES_H

#include "canvas.h"

/* Two slow waves of light over a gradient, cheap enough to move behind a
   screen. The light is one number per pixel: how much of the colour mark
   covers the gradient. It is worked out on a coarse grid, a point every
   16 x 4 pixels, where the only sines are two per wave and column; then it
   is spread between the points and coloured, 16 pixels at a time. */

/* The size of the display: the only one they are drawn for. */
#define WAVES_W    1920
#define WAVES_H    1080
#define WAVES_CELL 16 /* pixels drawn at a time */

/* The colours; mark's alpha, 0x40 at most, is the most light of a wave. */
void waves_colors(color_t top, color_t bottom, color_t mark);

/* The waves as they are after that many seconds. */
void waves_move(double seconds);

/* Above this row there is never any light. */
int waves_first_row(void);

/* A screen to show over the waves: a canvas of their size, cleared to 0,
   then drawn on (canvas.h). drawn has a bit for each cell that is not
   empty: most are, and those of px are not even read. */
struct waves_screen
{
    const uint32_t* px;
    uint32_t drawn[WAVES_H][(WAVES_W / WAVES_CELL + 31) / 32];
};

void waves_screen_set(struct waves_screen* s, const uint32_t* px);

/* Rows y0 to y1 (left out) of the waves, with s over them, into out
   (WAVES_W pixels per row). s NULL: the waves alone. */
void waves_draw(uint32_t* out, const struct waves_screen* s, int y0, int y1);

#endif
