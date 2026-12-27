#ifndef HAMACHI_CANVAS_H
#define HAMACHI_CANVAS_H

#include <stdint.h>

/* Drawing into a 32-bit image in ordinary memory (0xAARRGGBB pixels, the
   layout of the PS4 A8R8G8B8 framebuffer). The image is then copied to
   video memory in one pass: video memory is slow to read, so nothing is
   ever blended there. Shapes are anti-aliased by coverage. An image cleared
   to 0 is transparent: what is drawn on it can go over another one later,
   each pixel holding its colour times its alpha. */

typedef uint32_t color_t;

#define RGB(r, g, b)      ((color_t)(0xff000000u | (uint32_t)(r) << 16 | (uint32_t)(g) << 8 | (uint32_t)(b)))
#define RGBA(r, g, b, a)  ((color_t)((uint32_t)(a) << 24 | (uint32_t)(r) << 16 | (uint32_t)(g) << 8 | (uint32_t)(b)))

struct canvas
{
    uint32_t* px;
    int w, h;
    int stride; /* pixels per row */
    int grain;  /* pixel art: shapes are made of squares of this side; smooth when 0 */
};

enum corner
{
    CORNER_ROUND,
    CORNER_CUT /* at 45 degrees */
};

struct box
{
    float x, y, w, h;
    float r; /* of the corners */
    enum corner corner;
};

/* Fills the canvas, dithered: a gradient over few levels shows no bands. */
void canvas_gradient(struct canvas* c, color_t top, color_t bottom);
/* Fills the canvas with src, CANVAS_ENLARGE times smaller, smoothed between
   its pixels and dithered: blurred pictures are drawn small. */
#define CANVAS_ENLARGE 4
void canvas_enlarge(struct canvas* c, const struct canvas* src);
void canvas_rect(struct canvas* c, int x, int y, int w, int h, color_t col);
void canvas_box(struct canvas* c, const struct box* b, color_t col);
/* The inner t pixels of the box's edge; in dashes of that length, as many
   on each side of the middle, when dash is not 0. */
void canvas_box_frame(struct canvas* c, const struct box* b, float t, color_t col);
void canvas_box_dashes(struct canvas* c, const struct box* b, float t, float dash, color_t col);
/* A light around the box, gone at spread pixels from it. */
void canvas_box_glow(struct canvas* c, const struct box* b, float spread, color_t col);
void canvas_circle(struct canvas* c, float cx, float cy, float r, color_t col);
void canvas_ring(struct canvas* c, float cx, float cy, float r, float t, color_t col);
/* A ring open around the direction (dx, dy), a unit vector: where the
   cosine of the angle to it is above open. */
void canvas_arc(struct canvas* c, float cx, float cy, float r, float t, float dx, float dy, float open, color_t col);
/* A disc whose colour goes from from to to along the direction (dx, dy), a
   unit vector: from at -1 radius, to from edge radius on. */
void canvas_disc(struct canvas* c, float cx, float cy, float r, color_t from, color_t to, float dx, float dy, float edge);
/* A spot of col that fades out to its edge. */
void canvas_blob(struct canvas* c, float cx, float cy, float r, color_t col);
/* Convex polygon, n points (x, y pairs), any winding. */
void canvas_polygon(struct canvas* c, const float* xy, int n, color_t col);
/* A line of thickness t with square ends. */
void canvas_line(struct canvas* c, float x0, float y0, float x1, float y1, float t, color_t col);
/* An 8-bit coverage mask (a glyph) tinted with col. */
void canvas_mask(struct canvas* c, int x, int y, const uint8_t* mask, int w, int h, int pitch, color_t col);

#endif
