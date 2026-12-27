#ifndef HAMACHI_FONT_H
#define HAMACHI_FONT_H

#include "canvas.h"

/* Text with FreeType. Each glyph is rendered once per size and kept in a
   cache. A code point missing from the style's face is taken from the
   console's own font, then from the faces of other scripts (Arabic,
   Japanese, Chinese, Korean). Text goes through text.h first: Arabic is
   joined and every line drawn in the order it reads. */

/* The styles the screens are written with; a theme says which face draws
   each one (font_use). */
enum font_style
{
    FONT_REGULAR,
    FONT_MEDIUM,
    FONT_TITLE,
    FONT_STYLES
};

enum font_face
{
    /* The console's. */
    FACE_REGULAR,
    FACE_MEDIUM,
    FACE_ARABIC,
    FACE_ARABIC_MEDIUM, /* tried first with FACE_MEDIUM */
    FACE_JAPANESE,
    FACE_CHINESE,
    FACE_KOREAN,
    /* The package's (pkg/fonts). */
    FACE_SERIF,
    FACE_SERIF_BOLD,
    FACE_MONO,
    FACE_MONO_BOLD,
    FACE_ROUND,
    FACE_ROUND_BOLD,
    FACE_SANS_BOLD,
    FACE_NARROW_BOLD,
    /* Drawn from the table of font_pixel.h. */
    FACE_PIXEL,
    FACE_COUNT
};

/* FreeType itself: 0, or a FreeType error code. */
int font_init(void);

/* Loads face from path: 0, or a FreeType error code. Text is drawn once
   the regular face is there; a missing face is replaced by it. */
int font_add(int face, const char* path);

/* The face of each style from now on. */
void font_use(const unsigned char faces[FONT_STYLES]);

int font_width(int style, int px, const char* utf8);

/* Draws utf8 with its baseline at y; returns the width drawn. */
int font_draw(struct canvas* c, int style, int px, int x, int y, const char* utf8, color_t col);

/* Same, cut with an ellipsis to fit in max_w pixels (where the line ends:
   on the left for Arabic). */
int font_draw_fit(struct canvas* c, int style, int px, int x, int y, int max_w, const char* utf8, color_t col);

#endif
