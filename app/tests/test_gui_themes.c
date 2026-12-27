/* The themes (gui_themes.c): each has a name of its own that fits in the
   file that keeps the choice, and its texts stand out from what they are
   written on. The contrast is the one of WCAG 2: 4.5 at least for what is
   read, 4 for the few words on a tint (a pill, a button, the cursor), 3
   for the cursor itself, 2.5 for the marks of what is offline.
     gcc -g -O1 -Wall -Wextra -fsanitize=address,undefined \
         -I app/app -o /tmp/tgt app/tests/test_gui_themes.c -lm && setarch -R /tmp/tgt */
#include <math.h>
#include <stdio.h>
#include <string.h>

#include "../app/gui_themes.c"

#define TEXT    4.5
#define TINTED  4.0
#define CURSOR  3.0
#define OFFLINE 2.5

#define NOTHING(name) void name(struct canvas* c, const struct theme* t) { (void)c; (void)t; }
NOTHING(backdrop_plain)
NOTHING(backdrop_waves)
NOTHING(backdrop_paper)
NOTHING(backdrop_scanlines)
NOTHING(backdrop_stars)
NOTHING(backdrop_sunset)
NOTHING(backdrop_aurora)
NOTHING(backdrop_halftone)
NOTHING(backdrop_hatch)
NOTHING(backdrop_seigaiha)
NOTHING(header_plain)
NOTHING(header_ruled)
NOTHING(header_masthead)
NOTHING(header_poster)
NOTHING(header_prompt)
NOTHING(header_window)
NOTHING(header_tag)

static int g_failures;

static double channel(color_t col, int shift)
{
    double v = ((col >> shift) & 255) / 255.0;
    return v <= 0.04045 ? v / 12.92 : pow((v + 0.055) / 1.055, 2.4);
}

static double luminance(color_t col)
{
    return 0.2126 * channel(col, 16) + 0.7152 * channel(col, 8) + 0.0722 * channel(col, 0);
}

static double contrast(color_t a, color_t b)
{
    double x = luminance(a), y = luminance(b);
    return x > y ? (x + 0.05) / (y + 0.05) : (y + 0.05) / (x + 0.05);
}

/* top over under, which is opaque. */
static color_t over(color_t top, color_t under)
{
    unsigned a = top >> 24;
    color_t out = 0xff000000u;
    for(int s = 0; s <= 16; s += 8)
        out |= ((((top >> s) & 255) * a + ((under >> s) & 255) * (255 - a)) / 255) << s;
    return out;
}

static void check(const struct theme* t, const char* what, color_t ink, color_t under, double least)
{
    double c = contrast(over(ink, under), under);
    if(c >= least)
        return;
    printf("FAILED %s: %s has a contrast of %.2f, %.1f needed\n", t->name, what, c, least);
    g_failures++;
}

/* Everything written on under, when it is not under the cursor. */
static void check_surface(const struct theme* t, const char* what, color_t under)
{
    const struct { const char* name; color_t col; double least; } inks[] = {
        {"text", t->text, TEXT}, {"text2", t->text2, TEXT}, {"good", t->good, TEXT}, {"relay", t->relay, TEXT},
        {"warn", t->warn, TEXT}, {"error", t->error, TEXT}, {"off", t->off, OFFLINE},
    };
    for(size_t i = 0; i < sizeof(inks) / sizeof(inks[0]); i++)
    {
        char name[64];
        snprintf(name, sizeof(name), "%s on %s", inks[i].name, what);
        check(t, name, inks[i].col, under, inks[i].least);
        if(t->status == STATUS_PILL && inks[i].col != t->off) /* on its own tint */
        {
            snprintf(name, sizeof(name), "%s pill on %s", inks[i].name, what);
            check(t, name, inks[i].col, over((inks[i].col & 0xffffffu) | 0x30000000u, under), TINTED);
        }
    }
}

static void check_focus(const struct theme* t, const char* what, color_t under)
{
    char name[64];
    color_t focus = over(t->focus, under);
    snprintf(name, sizeof(name), "text on the cursor on %s", what);
    check(t, name, t->focus_text ? t->focus_text : t->text, focus, TEXT);
    snprintf(name, sizeof(name), "text2 on the cursor on %s", what);
    check(t, name, t->focus_text ? t->focus_text : t->text2, focus, TINTED);
    /* The cursor itself: by its fill, its frame or its bar. */
    double best = contrast(focus, under);
    if(t->focus_line && contrast(over(t->focus_line, under), under) > best)
        best = contrast(over(t->focus_line, under), under);
    if(t->focus_bar && contrast(t->focus_bar, under) > best)
        best = contrast(t->focus_bar, under);
    if(best < CURSOR && !t->focus_arrow)
    {
        printf("FAILED %s: the cursor has a contrast of %.2f on %s\n", t->name, best, what);
        g_failures++;
    }
}

int main(void)
{
    for(int i = 0; i < kThemeCount; i++)
    {
        const struct theme* t = &kThemes[i];
        for(int j = 0; j < i; j++)
            if(!strcmp(t->name, kThemes[j].name))
            {
                printf("FAILED: two themes are named %s\n", t->name);
                g_failures++;
            }
        if(!t->name[0] || strlen(t->name) >= 32 || !t->about || !t->backdrop || !t->header || !t->header_h)
        {
            printf("FAILED: theme %d is not complete\n", i);
            g_failures++;
        }
        color_t list_top = t->inset && t->header == header_window ? t->panel : over(t->card, t->bg_top);
        color_t list_bottom = t->inset && t->header == header_window ? t->panel : over(t->card, t->bg_bottom);
        check_surface(t, "the list (top)", list_top);
        check_surface(t, "the list (bottom)", list_bottom);
        check_focus(t, "the list", list_top);
        color_t panel = over(t->panel, t->bg_bottom), control = over(t->control, panel);
        check(t, "text on a panel", t->text, panel, TEXT);
        check(t, "text2 on a panel", t->text2, panel, TEXT);
        check(t, "text on a button", t->text, control, TEXT);
        check(t, "error on a button", t->error, control, TINTED);
        check(t, "text in a field", t->text, over(t->field, panel), TEXT);
        check_focus(t, "a panel", panel);
        for(int b = 0; b < 4 && t->bands[b]; b++)
            check(t, "text on a band", t->text, t->bands[b], TEXT);
        check(t, "text on the background", t->text, t->bg_top, TEXT);
        check(t, "text on the background", t->text, t->bg_bottom, TEXT);
        if(t->key)
            check(t, "a key", t->key_text, over(t->key, t->bg_bottom), TEXT);
    }
    printf(g_failures ? "test_gui_themes: %d FAILURES\n" : "test_gui_themes: OK\n", g_failures);
    return g_failures != 0;
}
