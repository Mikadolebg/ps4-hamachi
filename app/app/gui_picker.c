#include "gui_parts.h"

/* The choice of the theme: the screen the viewer comes from, drawn in each
   theme in turn, under a strip that names it. L2 or R2 opened it; then L2
   goes back and R2 goes on, and so do Left and Right. Cross keeps what
   shows, Circle goes back to what there was before. */

static void draw_strip(struct canvas* c)
{
    const struct theme* t = gui_theme;
    int w = Z(940), h = Z(132), x = (SCREEN_W - w) / 2, y = gui_footer_top() - Z(24) - h, cx = SCREEN_W / 2;
    int step = Z(26), first = cx - (kThemeCount - 1) * step / 2;
    gui_panel(c, x, y, w, h);
    gui_triangle(c, x + Z(44), y + h / 2.0f, Z(18), 3, t->accent);
    gui_key(c, G_L2, x + Z(96), y + h / 2);
    gui_triangle(c, x + w - Z(44), y + h / 2.0f, Z(18), 1, t->accent);
    gui_key(c, G_R2, x + w - Z(96), y + h / 2);
    gui_centred(c, FONT_TITLE, Z(38), cx, y + Z(50), t->name, t->text);
    gui_centred(c, FONT_REGULAR, Z(24), cx, y + Z(86), t->about, t->text2);
    for(int i = 0; i < kThemeCount; i++)
        canvas_circle(c, first + i * step, y + Z(110), Z(i == t - kThemes ? 7 : 4), i == t - kThemes ? t->accent : t->text2);
}

void gui_pick_theme(void (*draw)(struct canvas* c, const void* screen), const void* screen)
{
    static const struct hint kHints[] = {
        {G_L2, "Previous"}, {G_R2, "Next"}, {G_RSTICK, "Text size"}, {G_CROSS, "Keep"}, {G_CIRCLE, "Cancel"}};
    const struct theme* theme = gui_theme;
    int text_px = gui_text_px;
    for(;;)
    {
        struct canvas* c = gui_begin();
        draw(c, screen);
        draw_strip(c);
        gui_hints(c, kHints, 5);
        gui_end();
        unsigned int keys = pad_wait(0);
        if(keys & (PAD_RSTICK_UP | PAD_RSTICK_DOWN))
            gui_zoom(keys & PAD_RSTICK_UP ? 1 : -1);
        else if(keys & (ORBIS_PAD_BUTTON_LEFT | ORBIS_PAD_BUTTON_L2))
            gui_turn_theme(-1);
        else if(keys & (ORBIS_PAD_BUTTON_RIGHT | ORBIS_PAD_BUTTON_R2))
            gui_turn_theme(1);
        else if(keys & ORBIS_PAD_BUTTON_CROSS)
        {
            gui_save_look();
            return;
        }
        else if(keys & ORBIS_PAD_BUTTON_CIRCLE)
        {
            while(gui_theme != theme)
                gui_turn_theme(1);
            gui_text_px = text_px;
            return;
        }
    }
}
