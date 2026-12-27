#include "gui.h"

#include <stdbool.h> /* orbis/CommonDialog.h uses bool without it */
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include <orbis/CommonDialog.h>
#include <orbis/ImeDialog.h>
#include <orbis/UserService.h>
#include <orbis/libkernel.h>

#include "gui_parts.h"
#include "utf8.h"

/* The texts typed on the system keyboard: the form that creates or joins a
   network, and the nickname. */

void trace_log(const char* fmt, ...);

/* ------------------------------------------------------------------ */
/* System keyboard                                                     */

#define TEXT_MAX_UNITS 2048 /* UTF-16 units, the final NUL included */
#define KEYBOARD_POLL_US 100000
#define KEYBOARD_FINISHED 2 /* sceImeDialogGetStatus */

/* The keyboard reads and writes UTF-16. */
static void to_utf16(const char* s, uint16_t* out, size_t cap)
{
    size_t len = strlen(s), n = 0;
    for(size_t i = 0; i < len && n + 2 < cap;)
    {
        uint32_t c;
        i += utf8_decode((const unsigned char*)s + i, len - i, &c);
        if(c >= 0x10000)
        {
            out[n++] = (uint16_t)(0xd800 | (c - 0x10000) >> 10);
            c = 0xdc00 | ((c - 0x10000) & 0x3ff);
        }
        out[n++] = (uint16_t)c;
    }
    out[n] = 0;
}

/* s as UTF-8, malloc'd: 3 bytes per unit at most. */
static char* to_utf8(const uint16_t* s)
{
    size_t units = 0;
    while(s[units])
        units++;
    char* out = malloc(3 * units + 1);
    if(!out)
        return NULL;
    size_t n = 0;
    for(size_t i = 0; i < units; i++)
    {
        uint32_t c = s[i];
        if(c >= 0xd800 && c < 0xdc00 && s[i + 1] >= 0xdc00 && s[i + 1] < 0xe000)
            c = 0x10000 + ((c - 0xd800) << 10) + (s[++i] - 0xdc00);
        n += utf8_encode(c, out + n);
    }
    out[n] = 0;
    return out;
}

/* Edits *text (malloc'd) on the system keyboard, shown at posy. Returns 0
   and leaves the text as it was when the keyboard is cancelled or does not
   open, or without memory. */
static int edit_text(char** text, uint32_t max_len, float posy)
{
    static uint16_t buf[TEXT_MAX_UNITS];
    to_utf16(*text, buf, TEXT_MAX_UNITS);
    int32_t user = 0;
    sceUserServiceGetInitialUser(&user);
    OrbisImeDialogSetting p;
    memset(&p, 0, sizeof(p));
    p.userId = (uint32_t)user;
    p.type = ORBIS_TYPE_BASIC_LATIN;
    p.maxTextLength = max_len < TEXT_MAX_UNITS ? max_len : TEXT_MAX_UNITS - 1;
    p.inputTextBuffer = (void*)buf;
    p.posy = posy;
    int rc = sceImeDialogInit(&p, NULL);
    if(rc < 0)
    {
        /* Its status would never become "finished". */
        trace_log("gui: sceImeDialogInit = 0x%x", rc);
        return 0;
    }
    while(sceImeDialogGetStatus() != KEYBOARD_FINISHED)
        sceKernelUsleep(KEYBOARD_POLL_US);
    OrbisDialogResult res;
    memset(&res, 0, sizeof(res));
    sceImeDialogGetResult(&res);
    sceImeDialogForceClose();
    char* typed = res.endstatus == ORBIS_DIALOG_OK ? to_utf8(buf) : NULL;
    if(!typed)
        return 0;
    free(*text);
    *text = typed;
    return 1;
}

/* ------------------------------------------------------------------ */
/* Form                                                                */

enum field
{
    FIELD_NAME,
    FIELD_PASSWORD,
    FIELD_REMEMBER,
    FIELD_SUBMIT,
    FIELD_COUNT
};

struct form
{
    const char* title;
    char* text[2]; /* FIELD_NAME, FIELD_PASSWORD */
    int remember;
    int focus;     /* an enum field */
};

#define FORM_W     Z(1060)
#define FORM_X     ((SCREEN_W - FORM_W) / 2)
#define FORM_PAD   Z(44)
#define FORM_H     Z(570)
#define FORM_Y     (gui_body().y + (gui_body().h - FORM_H) / 2)
#define FIELD_X    (FORM_X + FORM_PAD)
#define FIELD_W    (FORM_W - 2 * FORM_PAD)
#define FIELD_H    Z(62)
#define TEXT_LIMIT 2047

/* The top of a field's box. */
static int field_y(int field)
{
    static const int kTop[FIELD_COUNT] = {144, 264, 354, 464};
    return FORM_Y + Z(kTop[field]);
}

static void draw_text_field(struct canvas* c, int y, const char* label, const char* text, int focused)
{
    const struct theme* t = gui_theme;
    gui_label(c, FONT_REGULAR, Z(24), FIELD_X, y - Z(14), label, t->text2);
    gui_box(c, FIELD_X, y, FIELD_W, FIELD_H, t->radius, t->field, t->control_line ? t->control_line : t->line);
    if(focused)
        gui_focus(c, FIELD_X, y, FIELD_W, FIELD_H);
    font_draw_fit(c, FONT_REGULAR, Z(28), FIELD_X + Z(24), centred_baseline(y + FIELD_H / 2, Z(28)),
                  FIELD_W - Z(48), text, gui_ink(focused, t->text));
}

static void draw_checkbox(struct canvas* c, int y, int checked, int focused)
{
    const struct theme* t = gui_theme;
    int s = Z(34), x = FIELD_X + Z(20), cy = y + Z(40), top = cy - s / 2, tx = x + s + Z(20);
    if(focused)
        gui_focus(c, FIELD_X, y, FIELD_W, Z(80));
    color_t ink = gui_ink(focused, t->text);
    struct box b = {x, top, s, s, t->radius ? Z(6) : 0, t->corner};
    canvas_box_frame(c, &b, Z(3), checked ? ink : gui_ink(focused, t->text2));
    if(checked)
    {
        canvas_line(c, x + 0.24f * s, top + 0.52f * s, x + 0.43f * s, top + 0.71f * s, 0.13f * s, ink);
        canvas_line(c, x + 0.43f * s, top + 0.71f * s, x + 0.77f * s, top + 0.31f * s, 0.13f * s, ink);
    }
    gui_label(c, FONT_REGULAR, Z(28), tx, cy - Z(4), "Remember password", ink);
    gui_label(c, FONT_REGULAR, Z(22), tx, cy + Z(24), "Stored in plain text, can be shown again", gui_ink(focused, t->text2));
}

static void show_form(const struct form* f)
{
    static const char* const kConfirm[FIELD_COUNT] = {"Edit", "Edit", "Change", "OK"};
    const struct hint hints[] = {{G_CROSS, kConfirm[f->focus]}, {G_CIRCLE, "Cancel"}};
    struct canvas* c = gui_begin();
    gui_header(c);
    gui_panel(c, FORM_X, FORM_Y, FORM_W, FORM_H);
    gui_label(c, FONT_TITLE, Z(36), FIELD_X, FORM_Y + Z(66), f->title, gui_theme->text);
    draw_text_field(c, field_y(FIELD_NAME), "Network name", f->text[FIELD_NAME], f->focus == FIELD_NAME);
    draw_text_field(c, field_y(FIELD_PASSWORD), "Password", f->text[FIELD_PASSWORD], f->focus == FIELD_PASSWORD);
    draw_checkbox(c, field_y(FIELD_REMEMBER), f->remember, f->focus == FIELD_REMEMBER);
    gui_button(c, FIELD_X, field_y(FIELD_SUBMIT), FIELD_W, FIELD_H, f->title, f->focus == FIELD_SUBMIT,
               gui_theme->text);
    gui_hints(c, hints, 2);
    gui_end();
}

/* The keyboard on the text field under the cursor, then on the next one
   once the text is validated, until the checkbox is reached. */
static void edit_fields(struct form* f)
{
    while(f->focus <= FIELD_PASSWORD && edit_text(&f->text[f->focus], TEXT_LIMIT, (float)field_y(f->focus)))
    {
        f->focus++;
        show_form(f);
    }
}

/* 1 once the form is sent, 0 when it is cancelled. */
static int run_form(struct form* f)
{
    for(;;)
    {
        show_form(f);
        unsigned int keys = pad_wait(0);
        if(keys & ORBIS_PAD_BUTTON_UP)
            f->focus -= f->focus > 0;
        else if(keys & ORBIS_PAD_BUTTON_DOWN)
            f->focus += f->focus < FIELD_COUNT - 1;
        else if(keys & ORBIS_PAD_BUTTON_CIRCLE)
            return 0;
        else if(keys & ORBIS_PAD_BUTTON_CROSS)
        {
            if(f->focus == FIELD_SUBMIT)
                return 1;
            if(f->focus == FIELD_REMEMBER)
                f->remember = !f->remember;
            else
                edit_fields(f);
        }
    }
}

void gui_login(const char* title, char** login, char** password, int* remember)
{
    struct form f = {.title = title, .text = {strdup(""), strdup("")}};
    int sent = f.text[FIELD_NAME] && f.text[FIELD_PASSWORD] && run_form(&f);
    if(!sent)
    {
        free(f.text[FIELD_NAME]);
        free(f.text[FIELD_PASSWORD]);
    }
    *login = sent ? f.text[FIELD_NAME] : NULL;
    *password = sent ? f.text[FIELD_PASSWORD] : NULL;
    *remember = sent && f.remember;
}

char* gui_ask_text(const char* title, const char* initial, int max_len)
{
    char* text = strdup(initial ? initial : "");
    if(!text)
        return NULL;
    struct canvas* c = gui_begin();
    gui_header(c);
    gui_panel(c, FORM_X, FORM_Y, FORM_W, Z(250));
    gui_label(c, FONT_TITLE, Z(36), FIELD_X, FORM_Y + Z(66), title, gui_theme->text);
    int y = FORM_Y + Z(144);
    draw_text_field(c, y, "Nickname", text, 1);
    gui_end();
    if(!edit_text(&text, (uint32_t)max_len, (float)y) || !text[0])
    {
        free(text);
        return NULL;
    }
    return text;
}
