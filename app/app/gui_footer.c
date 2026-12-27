#include "gui_parts.h"

#include <stddef.h>

/* The footer of the app's screens: the controller's buttons, drawn, each
   with what it does now. */

#define ROW_H         Z(50)
#define HINT_SIZE_MIN 24 /* the smallest size the hints shrink to, as a text size */

/* Sony's colours, for the shapes on a light and on a dark button. */
#define C_CROSS    RGB(0x4b, 0x7b, 0xec)
#define C_CIRCLE   RGB(0xe5, 0x48, 0x4d)
#define C_SQUARE   RGB(0xd8, 0x6c, 0xc4)
#define C_TRIANGLE RGB(0x2b, 0xa8, 0x84)

/* The colour of a shape: the console's, or the theme's when it wants plain
   keys. */
static color_t shape_color(color_t col)
{
    return gui_theme->key_plain ? gui_theme->key_text : col;
}

static void draw_key_box(struct canvas* c, float x, float y, float w, float h)
{
    struct box b = {x, y, w, h, h / 2, CORNER_ROUND};
    canvas_box(c, &b, gui_theme->key);
    canvas_box_frame(c, &b, h * 0.07f, gui_theme->key_line);
}

/* A length v of the 30-pixel layout at text size size: hints that do not
   fit are drawn smaller than the rest. */
static int S(int size, int v)
{
    return (v * size + 15) / 30;
}

static const char* key_name(enum glyph g)
{
    switch(g)
    {
    case G_L2: return "L2";
    case G_R2: return "R2";
    case G_R3: return "R3";
    case G_OPTIONS: return "OPTIONS";
    case G_RSTICK: return "R3";
    default: return NULL;
    }
}

static int glyph_size(int size)
{
    return S(size, 34);
}

static int glyph_width(int size, enum glyph g)
{
    int s = glyph_size(size);
    const char* name = key_name(g);
    if(g == G_SIDES)
        return 2 * s + S(size, 6);
    if(g == G_L2_R2)
        return glyph_width(size, G_L2) + S(size, 6) + glyph_width(size, G_R2);
    if(!name)
        return s;
    int w = font_width(FONT_MEDIUM, s * 46 / 100, name) + s * 6 / 10;
    if(g == G_RSTICK)
        w += s / 2; /* room for the up and down marks */
    return w < s ? s : w;
}

static void draw_named_key(struct canvas* c, enum glyph g, const char* name, int x, int cy, float s, int w)
{
    int px = (int)(s * 0.46f);
    int text_w = font_width(FONT_MEDIUM, px, name);
    int tx = g == G_RSTICK ? x + (int)(s * 0.3f) : x + (w - text_w) / 2;
    draw_key_box(c, x, cy - s / 2, w, s);
    font_draw(c, FONT_MEDIUM, px, tx, centred_baseline(cy, px), name, gui_theme->key_text);
    if(g == G_RSTICK)
    {
        float mx = x + w - s * 0.44f;
        int grain = c->grain;
        c->grain = grain / 2; /* as in draw_shape_key */
        gui_triangle(c, mx, cy - s * 0.19f, s * 0.15f, 0, gui_theme->key_text);
        gui_triangle(c, mx, cy + s * 0.19f, s * 0.15f, 2, gui_theme->key_text);
        c->grain = grain;
    }
}

static void draw_arrow_key(struct canvas* c, float cx, int cy, float s, int dir)
{
    draw_key_box(c, cx - s / 2, cy - s / 2, s, s);
    gui_triangle(c, cx + (dir == 1 ? 0.03f : -0.03f) * s, cy, s * 0.2f, dir, gui_theme->key_text);
}

static void draw_shape_key(struct canvas* c, enum glyph g, float cx, float cy, float s)
{
    int grain = c->grain;
    draw_key_box(c, cx - s / 2, cy - s / 2, s, s);
    c->grain = grain / 2; /* finer squares: the shapes are small */
    if(g == G_CROSS)
    {
        canvas_line(c, cx - s * 0.2f, cy - s * 0.2f, cx + s * 0.2f, cy + s * 0.2f, s * 0.1f, shape_color(C_CROSS));
        canvas_line(c, cx - s * 0.2f, cy + s * 0.2f, cx + s * 0.2f, cy - s * 0.2f, s * 0.1f, shape_color(C_CROSS));
    }
    else if(g == G_CIRCLE)
        canvas_ring(c, cx, cy, s * 0.25f, s * 0.09f, shape_color(C_CIRCLE));
    else if(g == G_SQUARE)
    {
        struct box b = {cx - s * 0.22f, cy - s * 0.22f, s * 0.44f, s * 0.44f, s * 0.04f, CORNER_ROUND};
        canvas_box_frame(c, &b, s * 0.085f, shape_color(C_SQUARE));
    }
    else if(g == G_TRIANGLE)
    {
        float r = s * 0.24f, t = s * 0.08f;
        float top = cy - r, base = cy + r * 0.5f, left = cx - r * 0.87f, right = cx + r * 0.87f;
        canvas_line(c, cx, top, right, base, t, shape_color(C_TRIANGLE));
        canvas_line(c, right, base, left, base, t, shape_color(C_TRIANGLE));
        canvas_line(c, left, base, cx, top, t, shape_color(C_TRIANGLE));
    }
    c->grain = grain;
}

/* Draws g with its left edge at x, centred on cy; returns its width. */
static int draw_glyph(int size, struct canvas* c, enum glyph g, int x, int cy)
{
    float s = (float)glyph_size(size);
    int w = glyph_width(size, g);
    const char* name = key_name(g);
    if(g == G_L2_R2)
        draw_glyph(size, c, G_R2, x + draw_glyph(size, c, G_L2, x, cy) + S(size, 6), cy);
    else if(name)
        draw_named_key(c, g, name, x, cy, s, w);
    else if(g == G_SIDES)
    {
        draw_arrow_key(c, x + s / 2, cy, s, 3);
        draw_arrow_key(c, x + w - s / 2, cy, s, 1);
    }
    else
        draw_shape_key(c, g, x + s / 2, cy, s);
    return w;
}

void gui_key(struct canvas* c, enum glyph g, int cx, int cy)
{
    draw_glyph(gui_text_px, c, g, cx - glyph_width(gui_text_px, g) / 2, cy);
}

static int hint_width(int size, const struct hint* h)
{
    if(h->key == G_NONE)
        return 0;
    return glyph_width(size, h->key) + S(size, 12) + gui_label_width(FONT_REGULAR, S(size, 26), h->label);
}

static void draw_hint(int size, struct canvas* c, const struct hint* h, int x, int cy)
{
    if(h->key == G_NONE)
        return;
    int px = S(size, 26);
    x += draw_glyph(size, c, h->key, x, cy) + S(size, 12);
    gui_label(c, FONT_REGULAR, px, x, centred_baseline(cy, px), h->label, gui_theme->text);
}

int gui_footer_top(void)
{
    return SAFE_Y + SAFE_H - ROW_H;
}

void gui_hints(struct canvas* c, const struct hint* h, int n)
{
    int x = SAFE_X, cy = SAFE_Y + SAFE_H - ROW_H / 2;
    for(int i = 0; i < n; i++)
    {
        draw_hint(gui_text_px, c, &h[i], x, cy);
        x += hint_width(gui_text_px, &h[i]) + Z(40);
    }
}

/* The width of each column at size; returns their sum. */
static int column_widths(const hint_row* rows, int nmodes, int size, int* col_w)
{
    int total = 0;
    for(int col = 0; col < FOOTER_COLS; col++)
    {
        col_w[col] = 0;
        for(int m = 0; m < nmodes; m++)
        {
            int w = hint_width(size, &rows[m][col]);
            if(w > col_w[col])
                col_w[col] = w;
        }
        total += col_w[col];
    }
    return total;
}

void gui_hints_row(struct canvas* c, const hint_row* rows, int nmodes, int mode)
{
    int col_w[FOOTER_COLS], size = gui_text_px, total;
    while((total = column_widths(rows, nmodes, size, col_w)) + (FOOTER_COLS - 1) * S(size, 40) > SAFE_W
          && size > HINT_SIZE_MIN)
        size--;
    int gap = (SAFE_W - total) / (FOOTER_COLS - 1);
    for(int col = 0, x = SAFE_X; col < FOOTER_COLS; x += col_w[col] + gap, col++)
        draw_hint(size, c, &rows[mode][col], x, gui_footer_top() + ROW_H / 2);
}
