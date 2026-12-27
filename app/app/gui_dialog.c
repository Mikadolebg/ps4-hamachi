#include "gui.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "gui_parts.h"
#include "log_backup.h"

/* The screens that hold a message: status, errors, questions, results. */

char* netpass_get(const char* net);

enum icon
{
    ICON_NONE,
    ICON_ERROR,
    ICON_DONE,
    ICON_POWER
};

struct dialog
{
    enum icon icon;
    const char* title;      /* may be NULL */
    const char* text;       /* may be NULL */
    const char* buttons[2]; /* side by side; NULL: no button there */
    int focus;              /* the button under the cursor */
    int danger;             /* the last button takes something away */
};

#define PANEL_W     Z(1060)
#define PANEL_PAD   Z(44)
#define ICON_R      Z(44)
#define TITLE_PX    Z(34)
#define TITLE_LINE  Z(46)
#define BUTTON_H    Z(62)
#define TEXT_PX_MIN 14
#define TITLE_LINES 4
#define TEXT_LINES  48
#define CENTRED_MAX 6 /* lines: a longer text is aligned on the left */

static char g_title[TITLE_LINES][GUI_LINE];
static char g_text[TEXT_LINES][GUI_LINE];

/* col as a light tint behind an icon. */
static color_t tint(color_t col)
{
    return (col & 0xffffffu) | 0x30000000u;
}

static void draw_error_icon(struct canvas* c, float cx, float cy, float r)
{
    color_t col = gui_theme->error;
    struct box bar = {cx - 0.08f * r, cy - 0.50f * r, 0.16f * r, 0.60f * r, 0.08f * r, CORNER_ROUND};
    canvas_circle(c, cx, cy, r, tint(col));
    canvas_box(c, &bar, col);
    canvas_circle(c, cx, cy + 0.38f * r, 0.11f * r, col);
}

static void draw_done_icon(struct canvas* c, float cx, float cy, float r)
{
    color_t col = gui_theme->good;
    canvas_circle(c, cx, cy, r, tint(col));
    canvas_line(c, cx - 0.38f * r, cy + 0.03f * r, cx - 0.10f * r, cy + 0.31f * r, 0.14f * r, col);
    canvas_line(c, cx - 0.10f * r, cy + 0.31f * r, cx + 0.40f * r, cy - 0.27f * r, 0.14f * r, col);
}

static void draw_icon(struct canvas* c, enum icon icon, float cx, float cy, float r)
{
    switch(icon)
    {
    case ICON_ERROR: draw_error_icon(c, cx, cy, r); break;
    case ICON_DONE: draw_done_icon(c, cx, cy, r); break;
    case ICON_POWER: gui_power(c, cx, cy + 0.05f * r, 0.62f * r, gui_theme->accent); break;
    case ICON_NONE: break;
    }
}

static void draw_buttons(struct canvas* c, const struct dialog* d, int x, int y, int w)
{
    int n = d->buttons[1] ? 2 : 1, gap = Z(20);
    int bw = n == 2 ? (w - gap) / 2 : Z(420);
    for(int i = 0; i < n; i++)
    {
        int bx = n == 2 ? x + i * (bw + gap) : x + (w - bw) / 2;
        gui_button(c, bx, y, bw, BUTTON_H, d->buttons[i], i == d->focus, d->danger && i == n - 1 ? gui_theme->error : gui_theme->text);
    }
}

/* The dialog in a panel between the title and the footer, as high as what
   it holds. A text too long for the largest panel is drawn smaller. */
static void draw_dialog(struct canvas* c, const struct dialog* d)
{
    int w = PANEL_W, inner = w - 2 * PANEL_PAD;
    int top = gui_body().y, room = gui_body().h;
    int ntitle = d->title ? gui_wrap(d->title, FONT_MEDIUM, TITLE_PX, inner, g_title, TITLE_LINES) : 0;
    int fixed = 2 * PANEL_PAD + (d->icon ? 2 * ICON_R + Z(24) : 0) + ntitle * TITLE_LINE
                + (d->buttons[0] ? Z(36) + BUTTON_H : 0);
    int px = Z(26), ntext, line_h, h;
    for(;; px--)
    {
        ntext = d->text ? gui_wrap(d->text, FONT_REGULAR, px, inner, g_text, TEXT_LINES) : 0;
        line_h = px * 3 / 2;
        h = fixed + (ntitle && ntext ? Z(12) : 0) + ntext * line_h;
        if(h <= room || px <= TEXT_PX_MIN)
            break;
    }
    int x = (SCREEN_W - w) / 2, y = top + (h < room ? (room - h) / 2 : 0);
    gui_panel(c, x, y, w, h);
    y += PANEL_PAD;
    if(d->icon)
    {
        draw_icon(c, d->icon, SCREEN_W / 2, y + ICON_R, ICON_R);
        y += 2 * ICON_R + Z(24);
    }
    for(int i = 0; i < ntitle; i++, y += TITLE_LINE)
        gui_centred(c, FONT_MEDIUM, TITLE_PX, SCREEN_W / 2, centred_baseline(y + TITLE_LINE / 2, TITLE_PX), g_title[i],
                    gui_theme->text);
    if(ntitle && ntext)
        y += Z(12);
    color_t text_col = ntitle ? gui_theme->text2 : gui_theme->text;
    for(int i = 0; i < ntext; i++, y += line_h)
    {
        int base = centred_baseline(y + line_h / 2, px);
        if(ntext <= CENTRED_MAX)
            gui_centred(c, FONT_REGULAR, px, SCREEN_W / 2, base, g_text[i], text_col);
        else
            font_draw_fit(c, FONT_REGULAR, px, x + PANEL_PAD, base, inner, g_text[i], text_col);
    }
    if(d->buttons[0])
        draw_buttons(c, d, x + PANEL_PAD, y + Z(36), inner);
}

static void show_dialog(const struct dialog* d, const struct hint* hints, int nhints)
{
    struct canvas* c = gui_begin();
    gui_header(c);
    draw_dialog(c, d);
    gui_hints(c, hints, nhints);
    gui_end();
}

/* message as the title and the text of d: a first paragraph and the rest,
   or an answer of the hamachi commands ("Joining X .. failed, not found").
   Returns the copy that holds them, to free; NULL without memory (the
   whole message is then the text). */
static char* split_message(const char* message, struct dialog* d)
{
    static const char kFailed[] = " .. failed, ", kAnswer[] = " .. ", kParagraph[] = "\n\n";
    d->text = message;
    char* copy = malloc(strlen(message) + 1);
    if(!copy)
        return NULL;
    strcpy(copy, message);
    d->text = copy;
    char* end;
    if((end = strstr(copy, kParagraph)))
        d->text = end + strlen(kParagraph);
    else if((end = strstr(copy, kFailed)))
    {
        d->text = end + strlen(kFailed);
        memmove(end, " failed", sizeof(" failed"));
        end += strlen(" failed");
    }
    else if((end = strstr(copy, kAnswer)))
        d->text = end + strlen(kAnswer);
    else
        return copy;
    *end = 0;
    d->title = copy;
    char* first = copy + (d->text - copy);
    if(*first >= 'a' && *first <= 'z')
        *first += 'A' - 'a';
    return copy;
}

/* Returns at the first press of Cross. */
static void show_until_cross(const struct dialog* d, const char* label)
{
    const struct hint hint = {G_CROSS, label};
    do
        show_dialog(d, &hint, 1);
    while(!(pad_wait(0) & ORBIS_PAD_BUTTON_CROSS));
}

void gui_save_logs(int on_usb)
{
    const char* err = save_logs(on_usb ? LOGS_ON_USB : LOGS_ON_PS4);
    struct dialog d = {.icon = err ? ICON_ERROR : ICON_DONE, .buttons = {"OK"}};
    d.title = err ? "The logs were not saved" : "Logs saved";
    d.text = err ? err
             : on_usb ? "They are on the USB drive, in the folder " LOGS_FOLDER "."
                      : "They are on this PS4, in /data/" LOGS_FOLDER ".\nGet them with an FTP client, from a PC or a phone.";
    show_until_cross(&d, "OK");
}

void gui_show_error_screen(const char* message)
{
    static const struct hint kHints[] = {{G_R3, "Save logs to USB"}};
    struct dialog d = {.icon = ICON_ERROR};
    split_message(message, &d);
    for(;;)
    {
        show_dialog(&d, kHints, 1);
        if(pad_wait(0) & ORBIS_PAD_BUTTON_R3)
            gui_save_logs(1);
    }
}

void gui_show_error_dialog(const char* message)
{
    static const struct hint kHints[] = {{G_CROSS, "OK"}, {G_R3, "Save logs to USB"}};
    struct dialog d = {.icon = ICON_ERROR, .buttons = {"OK"}};
    char* copy = split_message(message, &d);
    for(;;)
    {
        show_dialog(&d, kHints, 2);
        unsigned int keys = pad_wait(0);
        if(keys & ORBIS_PAD_BUTTON_R3)
            gui_save_logs(1);
        if(keys & ORBIS_PAD_BUTTON_CROSS)
            break;
    }
    free(copy);
}

void gui_show_status_message(const char* message)
{
    struct canvas* c = gui_begin();
    gui_notice(c, SCREEN_H / 2, message, NULL, 0);
    gui_end();
}

void gui_show_stopped(void)
{
    static const struct dialog kStopped = {
        .icon = ICON_POWER,
        .title = "Hamachi is stopped",
        .text = "This PS4 is back on its normal network.\nIt is offline on your Hamachi networks.\n\n"
                "Close the app if you are done, or start Hamachi again.",
        .buttons = {"Start Hamachi"},
    };
    static const struct hm_identity kNone;
    gui_set_identity(&kNone); /* not on the network any more */
    show_until_cross(&kStopped, "Start Hamachi");
}

int gui_show_question(const char* question, const char* detail, const char* action)
{
    const struct hint hints[] = {{G_SIDES, "Choose"}, {G_CROSS, "OK"}, {G_CIRCLE, "Cancel"}};
    struct dialog d = {.title = question, .text = detail, .buttons = {"Cancel", action}, .danger = 1};
    for(;;)
    {
        show_dialog(&d, hints, 3);
        unsigned int keys = pad_wait(0);
        if(keys & ORBIS_PAD_BUTTON_RIGHT)
            d.focus = 1;
        else if(keys & ORBIS_PAD_BUTTON_LEFT)
            d.focus = 0;
        else if(keys & ORBIS_PAD_BUTTON_CIRCLE)
            return 0;
        else if(keys & ORBIS_PAD_BUTTON_CROSS)
            return d.focus;
    }
}

void gui_show_saved_password(const struct hm_network* net)
{
    char* pass = netpass_get(net->id);
    struct dialog d = {.title = net->name, .buttons = {"OK"}};
    size_t len = strlen("Password: ") + (pass ? strlen(pass) : 0) + 1;
    char* text = pass ? malloc(len) : NULL;
    if(text)
        snprintf(text, len, "Password: %s", pass);
    d.text = text ? text
                  : "No password is saved for this network.\n"
                    "Passwords are remembered when a network is created or joined from this app.";
    show_until_cross(&d, "OK");
    free(text);
    free(pass);
}
