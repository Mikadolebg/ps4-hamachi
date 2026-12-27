#ifndef HAMACHI_GUI_THEME_H
#define HAMACHI_GUI_THEME_H

#include "canvas.h"
#include "font.h"

/* What makes a theme: its background, its header, how it lays out the
   networks, its fonts, its colours and its shapes. The screens draw from
   this and never name a theme. gui_themes.c holds them all. */

enum layout
{
    LAYOUT_TREE, /* each network, then its members under it */
    LAYOUT_SPLIT /* the networks on the left, the members of one on the right */
};

enum status_style
{
    STATUS_TEXT,
    STATUS_PILL,
    STATUS_BRACKETS
};

struct theme
{
    const char* name; /* also written in the file that keeps the choice */
    const char* about;

    void (*backdrop)(struct canvas* c, const struct theme* t);
    int live;                   /* the background moves (gui_live.h): the waves */
    void (*header)(struct canvas* c, const struct theme* t);
    int header_h;               /* like every length here: for 30-pixel text */
    enum layout layout;
    int inset;                  /* of the networks, from the safe area's sides */
    unsigned char faces[FONT_STYLES];
    int caps;                   /* the app's own words in capitals */
    int grain;                  /* pixel art (canvas.h) */

    /* Colours; what has none (0) is not drawn. */
    color_t bg_top, bg_bottom;
    color_t mark, mark2;        /* the background's pattern */
    color_t text, text2, accent;
    color_t title_shadow;       /* the name of the app, drawn again under it */
    color_t panel, panel_line;  /* dialogs, forms, menus */
    color_t control, control_line, field;
    color_t dim;                /* over the screen, under a menu */
    color_t line;               /* scroll bar, empty checkbox, separators */
    color_t card, card_line;    /* behind a network and its members */
    color_t bands[4];           /* behind the networks' names, in turn */
    color_t rule;               /* above each network, each member of a split */
    color_t good, relay, warn, error, off;
    color_t focus, focus_line, focus_glow, focus_bar;
    color_t focus_text;         /* on focus; 0 keeps each text's colour */
    int focus_arrow;            /* an arrow points at the row under the cursor */
    color_t key, key_line, key_text;
    int key_plain;              /* shapes in key_text, not in Sony's colours */
    color_t logo_from, logo_to, logo_ring;

    /* Shapes. */
    enum corner corner;
    int radius;
    int line_w;                 /* of the frames of cards, panels and buttons */
    int focus_w;                /* of the frame of focus */
    color_t shadow;
    int shadow_d;               /* offset of a hard shadow; 0: a soft one */
    int square_marks;           /* the marks of the states */
    int branches;               /* lines from a network to its members */
    enum status_style status;
};

extern const struct theme kThemes[];
extern const int kThemeCount;

/* The theme the screens are drawn with. */
extern const struct theme* gui_theme;

/* gui_backdrop.c */
void backdrop_plain(struct canvas* c, const struct theme* t);
void backdrop_waves(struct canvas* c, const struct theme* t);
void backdrop_paper(struct canvas* c, const struct theme* t);
void backdrop_scanlines(struct canvas* c, const struct theme* t);
void backdrop_stars(struct canvas* c, const struct theme* t);
void backdrop_sunset(struct canvas* c, const struct theme* t);
void backdrop_aurora(struct canvas* c, const struct theme* t);
void backdrop_halftone(struct canvas* c, const struct theme* t);
void backdrop_hatch(struct canvas* c, const struct theme* t);
void backdrop_seigaiha(struct canvas* c, const struct theme* t);

/* gui_header.c */
void header_plain(struct canvas* c, const struct theme* t);
void header_ruled(struct canvas* c, const struct theme* t);
void header_masthead(struct canvas* c, const struct theme* t);
void header_poster(struct canvas* c, const struct theme* t);
void header_prompt(struct canvas* c, const struct theme* t);
void header_window(struct canvas* c, const struct theme* t);
void header_tag(struct canvas* c, const struct theme* t);

#endif
