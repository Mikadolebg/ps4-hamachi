#include "gui.h"

#include <stdio.h>
#include <string.h>

#include "gui_parts.h"

/* The top of the screen, in the ways the themes draw it: the app's name,
   that it is unofficial, and this console on the Hamachi network. */

#define APP_NAME  "Hamachi"
#define APP_ABOUT "Unofficial client for the PS4"

static struct hm_identity g_identity;

void gui_set_identity(const struct hm_identity* me)
{
    g_identity = *me;
}

/* The VPN address and the client id. */
static const char* identity_line(void)
{
    static char line[64];
    snprintf(line, sizeof(line), "%s  ·  %s", g_identity.address, g_identity.id);
    return line;
}

static void draw_right(struct canvas* c, int style, int px, int right, int base, const char* text, color_t col)
{
    font_draw(c, style, px, right - font_width(style, px, text), base, text, col);
}

/* This console at the top right, at the right of left: its nickname, with
   the mark of a connected one, over the rest. */
static void draw_identity(struct canvas* c, const struct theme* t, int left, int right, int base, int base2)
{
    if(!g_identity.id[0])
        return;
    int px = Z(28), max = right - left - Z(80);
    int w = font_width(FONT_MEDIUM, px, g_identity.nick);
    if(w > max)
        w = max;
    font_draw_fit(c, FONT_MEDIUM, px, right - w, base, w, g_identity.nick, t->text);
    int cx = right - w - Z(20), cy = base - px * 35 / 100;
    if(t->square_marks)
        canvas_rect(c, cx - Z(7), cy - Z(7), 2 * Z(7), 2 * Z(7), t->good);
    else
        canvas_circle(c, cx, cy, Z(7), t->good);
    draw_right(c, FONT_REGULAR, Z(24), right, base2, identity_line(), t->text2);
}

/* The app's name, over its own shadow when the theme has one. */
static int draw_title(struct canvas* c, const struct theme* t, int px, int x, int base, color_t col)
{
    int d = t->grain ? t->grain : Z(3);
    if(t->title_shadow)
        gui_label(c, FONT_TITLE, px, x + d, base + d, APP_NAME, t->title_shadow);
    return gui_label(c, FONT_TITLE, px, x, base, APP_NAME, col);
}

void header_plain(struct canvas* c, const struct theme* t)
{
    int base = SAFE_Y + Z(42), base2 = SAFE_Y + Z(78);
    int w = draw_title(c, t, Z(46), SAFE_X, base, t->text);
    int w2 = gui_label(c, FONT_REGULAR, Z(24), SAFE_X, base2, APP_ABOUT, t->text2);
    draw_identity(c, t, SAFE_X + (w > w2 ? w : w2), SAFE_X + SAFE_W, base, base2);
}

/* The same between two lines, as the console's settings. */
void header_ruled(struct canvas* c, const struct theme* t)
{
    header_plain(c, t);
    canvas_rect(c, SAFE_X, SAFE_Y + Z(102), SAFE_W, 2, t->line);
    canvas_rect(c, SAFE_X, gui_footer_top() - Z(10), SAFE_W, 2, t->line);
}

/* The first page of a newspaper. */
void header_masthead(struct canvas* c, const struct theme* t)
{
    int px = Z(72), base = SAFE_Y + Z(58), right = SAFE_X + SAFE_W;
    int w = gui_label_width(FONT_TITLE, px, APP_NAME);
    draw_title(c, t, px, SCREEN_W / 2 - w / 2, base, t->text);
    int y = SAFE_Y + Z(84);
    canvas_rect(c, SAFE_X, y, SAFE_W, Z(4), t->text);
    canvas_rect(c, SAFE_X, y + Z(7), SAFE_W, 1, t->text);
    canvas_rect(c, SAFE_X, y + Z(52), SAFE_W, 1, t->text);
    int line = centred_baseline(y + Z(30), Z(24));
    int left = SAFE_X + gui_label(c, FONT_REGULAR, Z(24), SAFE_X, line, APP_ABOUT, t->text2);
    if(!g_identity.id[0])
        return;
    int x = right - font_width(FONT_REGULAR, Z(24), identity_line());
    font_draw(c, FONT_REGULAR, Z(24), x, line, identity_line(), t->text2);
    int max = x - left - Z(80), nick = font_width(FONT_MEDIUM, Z(24), g_identity.nick);
    if(nick > max)
        nick = max;
    font_draw_fit(c, FONT_MEDIUM, Z(24), x - Z(24) - nick, line, nick, g_identity.nick, t->text);
}

/* The logo in a square of colour, a large name, and a thick line. */
void header_poster(struct canvas* c, const struct theme* t)
{
    int s = Z(92), base = SAFE_Y + Z(50), base2 = SAFE_Y + Z(86);
    canvas_rect(c, SAFE_X, SAFE_Y, s, s, t->accent);
    gui_logo(c, SAFE_X + s / 2.0f, SAFE_Y + s / 2.0f, s * 0.36f);
    int x = SAFE_X + s + Z(24);
    int w = draw_title(c, t, Z(62), x, base, t->text);
    int w2 = gui_label(c, FONT_REGULAR, Z(24), x, base2, APP_ABOUT, t->text2);
    draw_identity(c, t, x + (w > w2 ? w : w2), SAFE_X + SAFE_W, base, base2);
    canvas_rect(c, SAFE_X, SAFE_Y + Z(108), SAFE_W, Z(6), t->text);
}

/* A shell. */
void header_prompt(struct canvas* c, const struct theme* t)
{
    int base = SAFE_Y + Z(42), base2 = SAFE_Y + Z(78), px = Z(32);
    int x = SAFE_X + font_draw(c, FONT_MEDIUM, px, SAFE_X, base, "root@ps4:~# ", t->text2);
    x += font_draw(c, FONT_MEDIUM, px, x, base, "hamachi", t->text) + Z(12);
    canvas_rect(c, x, base - Z(25), Z(16), Z(31), t->text);
    font_draw(c, FONT_REGULAR, Z(24), SAFE_X, base2, "# " APP_ABOUT, t->text2);
    draw_identity(c, t, x + Z(16), SAFE_X + SAFE_W, base, base2);
}

/* A window that holds the networks: its title bar, then this console, as
   Hamachi shows it on a PC. */
void header_window(struct canvas* c, const struct theme* t)
{
    struct area b = gui_body();
    int x = b.x - Z(16), w = b.w + 2 * Z(16), bar = Z(48), y = SAFE_Y;
    gui_panel(c, x, y, w, b.y + b.h + Z(14) - y);
    gui_logo(c, x + Z(30), y + bar / 2.0f, Z(15));
    int tx = x + Z(56), base = centred_baseline(y + bar / 2, Z(24));
    tx += gui_label(c, FONT_MEDIUM, Z(24), tx, base, APP_NAME, t->text) + Z(12);
    gui_label(c, FONT_REGULAR, Z(24), tx, base, APP_ABOUT, t->text2);
    y += bar;
    int h = b.y - Z(14) - y, cy = y + h / 2;
    canvas_rect(c, x + t->line_w, y, w - 2 * t->line_w, h, t->accent);
    gui_power(c, x + Z(58), cy, Z(24), RGB(0xff, 0xff, 0xff));
    if(!g_identity.id[0])
        return;
    tx = x + Z(108);
    int max = w - Z(132);
    font_draw_fit(c, FONT_MEDIUM, Z(34), tx, centred_baseline(cy - Z(19), Z(34)), max, g_identity.address, RGB(0xff, 0xff, 0xff));
    int nick_base = centred_baseline(cy + Z(21), Z(24));
    int id_w = font_width(FONT_REGULAR, Z(24), g_identity.id) + Z(24);
    tx += font_draw_fit(c, FONT_REGULAR, Z(24), tx, nick_base, max - id_w, g_identity.nick, RGB(0xff, 0xff, 0xff)) + Z(24);
    font_draw(c, FONT_REGULAR, Z(24), tx, nick_base, g_identity.id, RGB(0xd6, 0xec, 0xfb));
}

/* The name on a tag, and a line with marks from it to the other side. */
void header_tag(struct canvas* c, const struct theme* t)
{
    int px = Z(44), w = gui_label_width(FONT_TITLE, px, APP_NAME) + Z(56), h = Z(58);
    gui_box(c, SAFE_X, SAFE_Y, w, h, 14, t->accent, 0);
    gui_label(c, FONT_TITLE, px, SAFE_X + Z(28), centred_baseline(SAFE_Y + h / 2, px), APP_NAME, t->focus_text);
    int base2 = SAFE_Y + Z(92), y = SAFE_Y + Z(108);
    int w2 = gui_label(c, FONT_REGULAR, Z(22), SAFE_X, base2, APP_ABOUT, t->text2);
    draw_identity(c, t, SAFE_X + (w > w2 ? w : w2), SAFE_X + SAFE_W, SAFE_Y + Z(42), SAFE_Y + Z(80));
    canvas_rect(c, SAFE_X, y, SAFE_W, 2, t->line);
    canvas_rect(c, SAFE_X, y - 1, Z(120), 4, t->accent);
    for(int i = 1; i <= 12; i++)
        canvas_rect(c, SAFE_X + SAFE_W - i * Z(14), y, 2, Z(8), t->line);
}
