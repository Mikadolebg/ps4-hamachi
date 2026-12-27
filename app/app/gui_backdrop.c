#include <math.h>
#include <stddef.h>

#include "gui_parts.h"
#include "waves.h"

/* The backgrounds of the themes. Each one is drawn once, then kept
   (gui_begin), but for the one that moves (gui_live.h): it is drawn here
   only when it cannot. */

void backdrop_plain(struct canvas* c, const struct theme* t)
{
    canvas_gradient(c, t->bg_top, t->bg_bottom);
}

/* The blurred parts are drawn in a small picture, then enlarged: lengths
   and positions there are divided by CANVAS_ENLARGE. */
#define SMALL(v) ((v) / (float)CANVAS_ENLARGE)
#define SMALL_W  (SCREEN_W / CANVAS_ENLARGE)
#define SMALL_H  (SCREEN_H / CANVAS_ENLARGE)

static struct canvas* begin_small(const struct theme* t)
{
    static uint32_t pixels[SMALL_W * SMALL_H];
    static struct canvas small = {pixels, SMALL_W, SMALL_H, SMALL_W, 0};
    canvas_gradient(&small, t->bg_top, t->bg_bottom);
    return &small;
}

static void draw_blob(struct canvas* small, int cx, int cy, int r, color_t col)
{
    canvas_blob(small, SMALL(cx), SMALL(cy), SMALL(r), col);
}

static color_t with_alpha(color_t col, unsigned a)
{
    return (col & 0xffffffu) | a << 24;
}

/* As they are when they do not move. */
void backdrop_waves(struct canvas* c, const struct theme* t)
{
    waves_colors(t->bg_top, t->bg_bottom, t->mark);
    waves_move(0);
    waves_draw(c->px, NULL, 0, c->h);
}

/* A little grain, one level up or down. */
void backdrop_paper(struct canvas* c, const struct theme* t)
{
    canvas_gradient(c, t->bg_top, t->bg_bottom);
    uint32_t seed = 1;
    for(int y = 0; y < c->h; y++)
        for(int x = 0; x < c->w; x++)
        {
            seed = seed * 1664525u + 1013904223u;
            if(seed >> 30 == 0)
                canvas_rect(c, x, y, 1, 1, t->mark);
        }
}

/* The dark rows of a tube, and its glow in the middle. */
void backdrop_scanlines(struct canvas* c, const struct theme* t)
{
    struct canvas* small = begin_small(t);
    draw_blob(small, SCREEN_W / 2, SCREEN_H / 2, 1150, t->mark);
    canvas_enlarge(c, small);
    for(int y = 0; y < c->h; y += 4)
        canvas_rect(c, 0, y, c->w, 2, t->mark2);
}

void backdrop_stars(struct canvas* c, const struct theme* t)
{
    canvas_gradient(c, t->bg_top, t->bg_bottom);
    uint32_t seed = 7;
    for(int i = 0; i < 150; i++)
    {
        seed = seed * 1664525u + 1013904223u;
        int x = (int)(seed >> 8) % (SCREEN_W / 4) * 4;
        seed = seed * 1664525u + 1013904223u;
        int y = (int)(seed >> 8) % (SCREEN_H / 4) * 4;
        canvas_rect(c, x, y, 4, 4, i % 3 ? t->mark : t->mark2);
        if(i % 15 == 0) /* a bright one, as a cross */
        {
            canvas_rect(c, x - 4, y, 12, 4, t->mark2);
            canvas_rect(c, x, y - 4, 4, 12, t->mark2);
        }
    }
}

/* The lines of a floor that all meet far above the horizon, 2 pixels wide
   and smooth. */
static void draw_floor(struct canvas* c, int horizon, color_t col)
{
    float peak = (float)(col >> 24);
    for(int y = horizon; y < SCREEN_H; y++)
        for(int i = -16; i <= 16; i++)
        {
            float x = SCREEN_W / 2 + i * (60 + 270.0f * (y - horizon) / (SCREEN_H - horizon));
            int left = (int)floorf(x);
            unsigned part = (unsigned)(peak * (x - left));
            canvas_rect(c, left, y, 1, 1, with_alpha(col, (unsigned)peak - part));
            canvas_rect(c, left + 1, y, 1, 1, col);
            canvas_rect(c, left + 2, y, 1, 1, with_alpha(col, part));
        }
}

/* A sun cut by its reflection over a grid that runs to the horizon. */
void backdrop_sunset(struct canvas* c, const struct theme* t)
{
    const int horizon = 700, cx = 1390, r = 330;
    struct canvas* small = begin_small(t);
    draw_blob(small, cx, horizon - 130, 760, with_alpha(t->mark, 0x50));
    canvas_enlarge(c, small);
    canvas_disc(c, cx, horizon - 130, r, t->mark2, t->mark, 0, 1, 0.7f);
    for(int i = 0; i < 7; i++) /* the cuts, thicker towards the horizon */
        canvas_rect(c, cx - r, horizon - 190 + i * 34, 2 * r, 5 + 3 * i, t->bg_top);
    canvas_rect(c, 0, horizon, c->w, c->h - horizon, t->bg_top);
    canvas_rect(c, 0, horizon, c->w, 3, t->mark);
    for(int i = 1; i < 11; i++)
        canvas_rect(c, 0, horizon + i * i * 4, c->w, 2, with_alpha(t->mark, 0x70));
    draw_floor(c, horizon, with_alpha(t->mark, 0x70));
}

void backdrop_aurora(struct canvas* c, const struct theme* t)
{
    struct canvas* small = begin_small(t);
    draw_blob(small, 260, 180, 900, t->mark);
    draw_blob(small, 1720, 260, 860, t->mark2);
    draw_blob(small, 1180, 1080, 900, t->mark);
    draw_blob(small, 120, 1040, 640, t->mark2);
    canvas_enlarge(c, small);
}

/* Dots that grow towards the bottom right corner. */
void backdrop_halftone(struct canvas* c, const struct theme* t)
{
    const int step = 36;
    canvas_gradient(c, t->bg_top, t->bg_bottom);
    for(int row = 0; row * step < SCREEN_H + step; row++)
        for(int x = row % 2 * step / 2; x < SCREEN_W + step; x += step)
        {
            float r = 12.0f * ((float)x / SCREEN_W + (float)(row * step) / SCREEN_H - 0.75f);
            if(r > 1.0f)
                canvas_circle(c, x, row * step, r, t->mark);
        }
}

/* Fine slanted lines, a radar, and marks at the corners of the safe area. */
void backdrop_hatch(struct canvas* c, const struct theme* t)
{
    canvas_gradient(c, t->bg_top, t->bg_bottom);
    for(int y = 0; y < c->h; y++)
        for(int x = (8 - y % 8) % 8; x < c->w; x += 8)
            canvas_rect(c, x, y, 1, 1, t->mark);
    for(int r = 160; r <= 640; r += 160)
        canvas_ring(c, 1500, 620, r, 2, t->mark2);
    canvas_rect(c, 860, 620, 1060, 1, t->mark2);
    canvas_rect(c, 1500, 0, 1, SCREEN_H, t->mark2);
    const int m = 36, len = 28;
    for(int i = 0; i < 4; i++)
    {
        int right = i & 1, low = i >> 1;
        int x = right ? SCREEN_W - m : m, y = low ? SCREEN_H - m : m;
        canvas_rect(c, right ? x - len : x, low ? y - 3 : y, len, 3, t->accent);
        canvas_rect(c, right ? x - 3 : x, low ? y - len : y, 3, len, t->accent);
    }
}

/* The waves of Japanese prints, each scale over the ones above it, and a
   red sun. */
void backdrop_seigaiha(struct canvas* c, const struct theme* t)
{
    const int r = 96;
    canvas_gradient(c, t->bg_top, t->bg_bottom);
    canvas_circle(c, 620, 104, 62, t->accent);
    for(int row = 0; row < 8; row++)
    {
        int y = SCREEN_H - 200 + row * r / 2;
        for(int x = row % 2 * r; x <= SCREEN_W + r; x += 2 * r)
        {
            canvas_circle(c, x, y, r, t->bg_bottom);
            for(int k = 0; k < 4; k++)
                canvas_ring(c, x, y, r - k * r / 4.0f, 4, t->mark);
        }
    }
}
