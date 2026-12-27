#ifndef HAMACHI_GUI_PARTS_H
#define HAMACHI_GUI_PARTS_H

#include "canvas.h"
#include "font.h"
#include "gui_theme.h"
#include "pad.h"

/* What the app's screens share. gui.c: the frame, the text size and the
   pieces drawn on several screens; gui_header.c and gui_footer.c: the top
   and the hints; gui_views.c: the networks as drawn; gui_picker.c: the
   choice of the theme; gui_dialog.c, gui_list.c and gui_form.c: the
   screens. */

/* Title-safe area: 90 % of the 1920 x 1080 screen, for televisions that
   crop the edges. The other sizes are written for 30-pixel text and scale
   with the size the viewer picks (Z). */
#define SCREEN_W 1920
#define SCREEN_H 1080
#define SAFE_X   96
#define SAFE_Y   54
#define SAFE_W   (SCREEN_W - 2 * SAFE_X)
#define SAFE_H   (SCREEN_H - 2 * SAFE_Y)

extern int gui_text_px;

static inline int Z(int v)
{
    return (v * gui_text_px + 15) / 30;
}

/* Baseline that centres capital letters of size px on y. */
static inline int centred_baseline(int y, int px)
{
    return y + px * 35 / 100;
}

/* The next frame, its background drawn; gui_end() shows it. */
struct canvas* gui_begin(void);
void gui_end(void);

struct area
{
    int x, y, w, h;
};

/* The top of the screen: the app's name, then this console. */
void gui_header(struct canvas* c);
/* Between the header and the footer. */
struct area gui_body(void);

/* 1 while another app or the home screen is in front. */
int gui_in_background(void);

/* One text size up (dir 1) or down (-1); one theme further. gui_save_look
   keeps both across launches. */
void gui_zoom(int dir);
void gui_turn_theme(int dir);
void gui_save_look(void);

/* The logo of Hamachi: three white dots on a blue disc, in a thin white
   circle of radius r. The icon of the home screen is the same drawing
   (pkg/make_icon.py). */
void gui_logo(struct canvas* c, float cx, float cy, float r);

/* Two marks of radius r: the power button, an open ring and a bar in its
   opening; and an arrow that goes round. */
void gui_power(struct canvas* c, float cx, float cy, float r, color_t col);
void gui_restart(struct canvas* c, float cx, float cy, float r, color_t col);

/* A box in the theme's shape, whose corners have radius r (for 30-pixel
   text); lines thinner than a pixel are not drawn. */
void gui_box(struct canvas* c, int x, int y, int w, int h, int r, color_t fill, color_t line);
/* Its outline alone, in dashes: a place for something to add. */
void gui_dashed_box(struct canvas* c, int x, int y, int w, int h, color_t line);
/* The same over the theme's shadow: dialogs, forms, menus. */
void gui_panel(struct canvas* c, int x, int y, int w, int h);

/* The mark of the item under the cursor, and the colour of what is
   written on it. */
void gui_focus(struct canvas* c, int x, int y, int w, int h);
color_t gui_ink(int focused, color_t col);

/* The logo over a message, and a line under it (may be NULL), centred on
   the screen at y, on a card where the theme has some. room: a height to
   leave under them; returns its top. */
int gui_notice(struct canvas* c, int y, const char* message, const char* line, int room);

/* A button holding label, centred, in the colour col. */
void gui_button(struct canvas* c, int x, int y, int w, int h, const char* label, int focused, color_t col);

/* One of the app's own texts, in capitals where the theme wants it. */
int gui_label_width(int style, int px, const char* text);
int gui_label(struct canvas* c, int style, int px, int x, int y, const char* text, color_t col);

/* A text that may hold a name, as it is, centred on cx. */
void gui_centred(struct canvas* c, int style, int px, int cx, int y, const char* text, color_t col);

/* Breaks text into lines of max_w pixels at most, at spaces, or inside a
   word too long for a line; '\n' ends a line. Returns their count, max at
   most. */
#define GUI_LINE 256
int gui_wrap(const char* text, int style, int px, int max_w, char (*lines)[GUI_LINE], int max);

/* A triangle centred on (cx, cy) pointing dir: 0 up, 1 right, 2 down,
   3 left. */
void gui_triangle(struct canvas* c, float cx, float cy, float r, int dir, color_t col);

/* The keys of the footer. */
enum glyph
{
    G_NONE,
    G_CROSS,
    G_CIRCLE,
    G_SQUARE,
    G_TRIANGLE,
    G_SIDES, /* the d-pad's Left and Right */
    G_L2,
    G_L2_R2, /* both, side by side */
    G_R2,
    G_R3,
    G_OPTIONS,
    G_RSTICK /* the right stick pushed up and down, not pressed (G_R3) */
};

/* What a key does now; G_NONE leaves the place empty. */
struct hint
{
    enum glyph key;
    const char* label;
};

/* The footer: hints that follow each other, or a row of columns that span
   the safe area. The columns are as wide as their widest hint in any of
   the nmodes rows, so that nothing moves from one mode to another. */
#define FOOTER_COLS 6
typedef struct hint hint_row[FOOTER_COLS];
void gui_hints(struct canvas* c, const struct hint* h, int n);
void gui_hints_row(struct canvas* c, const hint_row* rows, int nmodes, int mode);
int gui_footer_top(void);
/* A key alone, centred on (cx, cy). */
void gui_key(struct canvas* c, enum glyph g, int cx, int cy);

/* The choice of the theme and of the text size, over a screen that draw
   draws without its hints. */
void gui_pick_theme(void (*draw)(struct canvas* c, const void* screen), const void* screen);

/* gui_dialog.c, for the list: the logs saved to USB or on this PS4, with
   the outcome shown; the password saved for a network. */
struct hm_network;
void gui_save_logs(int on_usb);
void gui_show_saved_password(const struct hm_network* net);

#endif
