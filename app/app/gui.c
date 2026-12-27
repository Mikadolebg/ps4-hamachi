#include "gui.h"

#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include <orbis/Sysmodule.h>
#include <orbis/UserService.h>
#include <orbis/libkernel.h>

#include "gui_live.h"
#include "gui_parts.h"
#include "video.h"

#define SYSMODULE_FREETYPE 0x009A

void trace_log(const char* fmt, ...);
/* The name of the directory that holds the system's files in the app's
   sandbox. */
const char* sceKernelGetFsSandboxRandomWord(void);

/* ------------------------------------------------------------------ */
/* Fonts                                                               */

struct font_file
{
    int face;
    const char* file;
};

/* The console's own interface fonts: SST for Latin, Greek and Cyrillic,
   and a face for each script SST lacks, for the names of the members. */
static const struct font_file kSystemFonts[] = {
    {FACE_REGULAR, "SST-Roman.otf"},         {FACE_MEDIUM, "SST-Medium.otf"},
    {FACE_ARABIC, "SSTArabic-Roman.otf"},    {FACE_ARABIC_MEDIUM, "SSTArabic-Medium.otf"},
    {FACE_JAPANESE, "SSTJpPro-Regular.otf"}, {FACE_CHINESE, "DFHEI5-SONY.ttf"},
    {FACE_KOREAN, "SCEPS4Yoongd-Medium.otf"},
};
#define SYSTEM_FONTS ((int)(sizeof(kSystemFonts) / sizeof(kSystemFonts[0])))

/* The faces of the themes, in the package. */
static const struct font_file kThemeFonts[] = {
    {FACE_SERIF, "Caladea-Regular.ttf"},         {FACE_SERIF_BOLD, "Caladea-Bold.ttf"},
    {FACE_MONO, "DejaVuSansMono.ttf"},           {FACE_MONO_BOLD, "DejaVuSansMono-Bold.ttf"},
    {FACE_ROUND, "Rubik-Regular.ttf"},           {FACE_ROUND_BOLD, "Rubik-Bold.ttf"},
    {FACE_SANS_BOLD, "LiberationSans-Bold.ttf"}, {FACE_NARROW_BOLD, "LiberationSans-Bold.ttf"},
};
#define THEME_FONTS ((int)(sizeof(kThemeFonts) / sizeof(kThemeFonts[0])))

/* How many of the n first files of dir could not be loaded. */
static int load_fonts(const char* dir, const struct font_file* fonts, int n)
{
    int missing = 0;
    for(int i = 0; i < n; i++)
    {
        char path[128];
        snprintf(path, sizeof(path), "%s/%s", dir, fonts[i].file);
        missing += font_add(fonts[i].face, path) != 0;
    }
    return missing;
}

static int g_system_fonts, g_theme_fonts; /* loaded */

/* Before the app leaves its sandbox: the faces stay open afterwards. The
   package's own font is there in case the system's are not. */
void gui_preinit(void)
{
    sceSysmoduleLoadModule(SYSMODULE_FREETYPE);
    font_init();
    font_add(FACE_REGULAR, "/app0/font.ttf");
    char dir[64];
    const char* word = sceKernelGetFsSandboxRandomWord();
    snprintf(dir, sizeof(dir), "/%s/common/font", word ? word : "");
    g_system_fonts = SYSTEM_FONTS - load_fonts(dir, kSystemFonts, SYSTEM_FONTS);
    g_theme_fonts = THEME_FONTS - load_fonts("/app0/fonts", kThemeFonts, THEME_FONTS);
}

/* ------------------------------------------------------------------ */
/* Text size and theme                                                 */

/* The sizes the right stick goes through, in pixels. The choices are kept
   in LOOK_DIR: the size in "zoom" as an int, the theme in "theme" as its
   name. */
#define LOOK_DIR "/user/home/hamachi/"
static const int kTextSizes[] = {30, 33, 36};
#define TEXT_SIZES ((int)(sizeof(kTextSizes) / sizeof(kTextSizes[0])))

int gui_text_px = 30;
const struct theme* gui_theme = kThemes;

/* What the file holds, at most size bytes: their count. */
static size_t read_choice(const char* path, void* data, size_t size)
{
    int fd = open(path, O_RDONLY);
    if(fd < 0)
        return 0;
    ssize_t n = read(fd, data, size);
    close(fd);
    return n > 0 ? (size_t)n : 0;
}

/* Read once the app has left the sandbox, where /user/home is out of
   reach. */
static void load_look(void)
{
    int px = 0;
    if(read_choice(LOOK_DIR "zoom", &px, sizeof(px)) == sizeof(px))
        for(int i = 0; i < TEXT_SIZES; i++)
            if(kTextSizes[i] == px)
                gui_text_px = px;
    char name[32];
    size_t len = read_choice(LOOK_DIR "theme", name, sizeof(name));
    for(int i = 0; i < kThemeCount; i++)
        if(strlen(kThemes[i].name) == len && !memcmp(kThemes[i].name, name, len))
            gui_theme = &kThemes[i];
    font_use(gui_theme->faces);
}

static void write_choice(const char* path, const void* data, size_t size)
{
    int fd = open(path, O_WRONLY | O_CREAT | O_TRUNC, 0666);
    if(fd < 0 || write(fd, data, size) != (ssize_t)size)
        trace_log("gui: %s could not be saved", path);
    if(fd >= 0)
        close(fd);
}

void gui_save_look(void)
{
    write_choice(LOOK_DIR "zoom", &gui_text_px, sizeof(gui_text_px));
    write_choice(LOOK_DIR "theme", gui_theme->name, strlen(gui_theme->name));
}

void gui_zoom(int dir)
{
    int i = 0;
    while(i < TEXT_SIZES - 1 && kTextSizes[i] != gui_text_px)
        i++;
    if(i + dir >= 0 && i + dir < TEXT_SIZES)
        gui_text_px = kTextSizes[i + dir];
}

void gui_turn_theme(int dir)
{
    gui_theme = &kThemes[(gui_theme - kThemes + kThemeCount + dir) % kThemeCount];
    font_use(gui_theme->faces);
}

/* ------------------------------------------------------------------ */
/* Frame                                                               */

#define FRAME_BYTES ((size_t)SCREEN_W * SCREEN_H * sizeof(uint32_t))

/* No pixels until gui_init() has the screen: drawing then does nothing. */
static struct canvas g_canvas;

/* The background of g_kept_theme, drawn once: some take time. */
static uint32_t* g_kept;
static const struct theme* g_kept_theme;

void gui_init(void)
{
    if(g_system_fonts < SYSTEM_FONTS)
        g_system_fonts = SYSTEM_FONTS - load_fonts("/preinst/common/font", kSystemFonts, SYSTEM_FONTS);
    trace_log("gui: %d of %d system fonts, %d of %d theme fonts", g_system_fonts, SYSTEM_FONTS, g_theme_fonts, THEME_FONTS);
    int rc = video_init();
    uint32_t* px = rc < 0 ? NULL : malloc(FRAME_BYTES);
    if(px)
        g_canvas = (struct canvas){px, SCREEN_W, SCREEN_H, SCREEN_W, 0};
    else
        trace_log("gui: video init = 0x%x, nothing can be drawn", (unsigned)rc);
    g_kept = px ? malloc(FRAME_BYTES) : NULL;
    OrbisUserServiceInitializeParams param;
    param.priority = ORBIS_KERNEL_PRIO_FIFO_LOWEST;
    sceUserServiceInitialize(&param);
    int user = -1;
    sceUserServiceGetInitialUser(&user);
    pad_open(user);
    load_look();
}

struct canvas* gui_begin(void)
{
    struct canvas* c = &g_canvas;
    c->grain = gui_theme->grain;
    if(!c->px)
        return c;
    if(gui_theme->live && live_available())
    {
        memset(c->px, 0, FRAME_BYTES);
        return c;
    }
    if(g_kept && g_kept_theme == gui_theme)
    {
        memcpy(c->px, g_kept, FRAME_BYTES);
        return c;
    }
    gui_theme->backdrop(c, gui_theme);
    if(g_kept)
    {
        memcpy(g_kept, c->px, FRAME_BYTES);
        g_kept_theme = gui_theme;
    }
    return c;
}

void gui_end(void)
{
    if(!g_canvas.px)
        return;
    if(gui_theme->live && live_available())
    {
        live_show(&g_canvas);
        return;
    }
    live_hide();
    memcpy(video_buffer(), g_canvas.px, FRAME_BYTES);
    video_flip();
}

void gui_header(struct canvas* c)
{
    gui_theme->header(c, gui_theme);
}

struct area gui_body(void)
{
    int inset = Z(gui_theme->inset), y = SAFE_Y + Z(gui_theme->header_h);
    return (struct area){SAFE_X + inset, y, SAFE_W - 2 * inset, gui_footer_top() - Z(20) - y};
}

/* ------------------------------------------------------------------ */
/* Pieces                                                              */

void gui_logo(struct canvas* c, float cx, float cy, float r)
{
    /* Measured on the icon of Hamachi for Windows, for a radius of 1. */
    static const float kDots[3][2] = {{-0.280f, -0.405f}, {0.493f, 0.037f}, {-0.240f, 0.432f}};
    const struct theme* t = gui_theme;
    canvas_circle(c, cx, cy, r, t->logo_ring);
    canvas_disc(c, cx, cy, 0.949f * r, t->logo_from, t->logo_to, 0.94f, 0.342f, 0.46f);
    for(int i = 0; i < 3; i++)
        canvas_circle(c, cx + kDots[i][0] * r, cy + kDots[i][1] * r, 0.286f * r, t->logo_ring);
}

void gui_power(struct canvas* c, float cx, float cy, float r, color_t col)
{
    struct box bar = {cx - 0.1f * r, cy - 1.1f * r, 0.2f * r, 1.05f * r, 0.1f * r, CORNER_ROUND};
    canvas_arc(c, cx, cy, r, 0.2f * r, 0, -1, 0.86f, col);
    canvas_box(c, &bar, col);
}

void gui_restart(struct canvas* c, float cx, float cy, float r, color_t col)
{
    canvas_arc(c, cx, cy, r, 0.2f * r, 0.71f, -0.71f, 0.76f, col);
    gui_triangle(c, cx + 0.22f * r, cy - 0.9f * r, 0.45f * r, 1, col);
}

static struct box theme_box(int x, int y, int w, int h, int r)
{
    return (struct box){x, y, w, h, Z(r), gui_theme->corner};
}

void gui_box(struct canvas* c, int x, int y, int w, int h, int r, color_t fill, color_t line)
{
    struct box b = theme_box(x, y, w, h, r);
    canvas_box(c, &b, fill);
    canvas_box_frame(c, &b, Z(gui_theme->line_w), line);
}

void gui_dashed_box(struct canvas* c, int x, int y, int w, int h, color_t line)
{
    struct box b = theme_box(x, y, w, h, gui_theme->radius);
    canvas_box_dashes(c, &b, Z(2), Z(12), line);
}

void gui_panel(struct canvas* c, int x, int y, int w, int h)
{
    const struct theme* t = gui_theme;
    int r = t->radius * 3 / 2, d = Z(t->shadow_d);
    struct box b = theme_box(x + d, y + d, w, h, r);
    if(d)
        canvas_box(c, &b, t->shadow);
    else
        canvas_box_glow(c, &b, Z(36), t->shadow);
    gui_box(c, x, y, w, h, r, t->panel, t->panel_line);
}

void gui_focus(struct canvas* c, int x, int y, int w, int h)
{
    const struct theme* t = gui_theme;
    struct box b = theme_box(x, y, w, h, t->radius);
    canvas_box_glow(c, &b, Z(18), t->focus_glow);
    canvas_box(c, &b, t->focus);
    canvas_box_frame(c, &b, Z(t->focus_w), t->focus_line);
    if(t->focus_bar)
        canvas_rect(c, x, y, Z(6), h, t->focus_bar);
    if(t->focus_arrow)
        gui_triangle(c, x - Z(16), y + h / 2.0f, Z(14), 1, t->accent);
}

color_t gui_ink(int focused, color_t col)
{
    return focused && gui_theme->focus_text ? gui_theme->focus_text : col;
}

void gui_button(struct canvas* c, int x, int y, int w, int h, const char* label, int focused, color_t col)
{
    gui_box(c, x, y, w, h, gui_theme->radius, gui_theme->control, gui_theme->control_line);
    if(focused)
        gui_focus(c, x, y, w, h);
    int px = Z(28), text_w = gui_label_width(FONT_MEDIUM, px, label);
    gui_label(c, FONT_MEDIUM, px, x + (w - text_w) / 2, centred_baseline(y + h / 2, px), label, gui_ink(focused, col));
}

/* text, or a copy in capitals; valid until the next call. */
static const char* in_theme_case(const char* text)
{
    static char caps[GUI_LINE];
    if(!gui_theme->caps)
        return text;
    size_t n = 0;
    for(; text[n] && n < sizeof(caps) - 1; n++)
        caps[n] = text[n] >= 'a' && text[n] <= 'z' ? (char)(text[n] - 'a' + 'A') : text[n];
    caps[n] = 0;
    return caps;
}

int gui_label_width(int style, int px, const char* text)
{
    return font_width(style, px, in_theme_case(text));
}

int gui_label(struct canvas* c, int style, int px, int x, int y, const char* text, color_t col)
{
    return font_draw(c, style, px, x, y, in_theme_case(text), col);
}

void gui_centred(struct canvas* c, int style, int px, int cx, int y, const char* text, color_t col)
{
    int w = font_width(style, px, text);
    if(w > SAFE_W)
        w = SAFE_W;
    font_draw_fit(c, style, px, cx - w / 2, y, w, text, col);
}

int gui_notice(struct canvas* c, int y, const char* message, const char* line, int room)
{
    const struct theme* t = gui_theme;
    int text_w = line ? font_width(FONT_REGULAR, Z(26), line) + Z(96) : 0;
    int w = text_w > Z(1080) ? text_w : Z(1080), h = Z(line ? 400 : 356), cx = SCREEN_W / 2, top = y - (h + room) / 2;
    if(t->card)
        gui_box(c, cx - w / 2, top, w, h + room, t->radius * 3 / 2, t->card, t->card_line);
    gui_logo(c, cx, top + Z(130), Z(90));
    gui_centred(c, FONT_MEDIUM, Z(34), cx, top + Z(290), message, t->text);
    if(line)
        gui_centred(c, FONT_REGULAR, Z(26), cx, top + Z(338), line, t->text2);
    return top + h;
}

/* Copies the first n bytes of text into line; 1 when they fit in max_w. */
static int fits(char* line, const char* text, size_t n, int style, int px, int max_w)
{
    if(n >= GUI_LINE)
        return 0;
    memcpy(line, text, n);
    line[n] = 0;
    return font_width(style, px, line) <= max_w;
}

int gui_wrap(const char* text, int style, int px, int max_w, char (*lines)[GUI_LINE], int max)
{
    int n = 0;
    for(const char* p = text; *p && n < max; n++)
    {
        size_t len = strcspn(p, "\n"), end = 0;
        while(end < len)
        {
            /* One word more, with the spaces before it. */
            size_t next = end + strspn(p + end, " ");
            next += strcspn(p + next, " \n");
            if(!fits(lines[n], p, next, style, px, max_w))
                break;
            end = next;
        }
        if(!end && len)
        {
            /* The first word alone is too long: what fits of it, without
               cutting a UTF-8 character. */
            end = len < GUI_LINE ? len : GUI_LINE - 1;
            while(end > 1 && ((p[end] & 0xc0) == 0x80 || !fits(lines[n], p, end, style, px, max_w)))
                end--;
        }
        memcpy(lines[n], p, end);
        lines[n][end] = 0;
        p += end;
        p += strspn(p, " ");
        if(*p == '\n')
            p++;
    }
    return n;
}

void gui_triangle(struct canvas* c, float cx, float cy, float r, int dir, color_t col)
{
    /* The tip, then the base, along the direction (dx, dy). */
    static const float kDir[4][2] = {{0, -1}, {1, 0}, {0, 1}, {-1, 0}};
    float dx = kDir[dir][0], dy = kDir[dir][1];
    if(c->grain > 1)
    {
        /* Rows of 5, 3 and 1 squares at least, centred on one. */
        int g = c->grain, rows = (int)(r / g + 0.5f) > 3 ? (int)(r / g + 0.5f) : 3;
        int x = (int)cx / g * g, y = (int)cy / g * g;
        for(int i = 0; i < rows; i++)
        {
            int along = (i - rows / 2) * g, half = (rows - 1 - i) * g;
            int bx = x + (int)dx * along, by = y + (int)dy * along;
            canvas_rect(c, dx ? bx : bx - half, dx ? by - half : by, dx ? g : 2 * half + g, dx ? 2 * half + g : g, col);
        }
        return;
    }
    float back = 0.7f * r;
    float p[6] = {cx + dx * r, cy + dy * r, cx - dx * back + dy * r, cy - dy * back + dx * r,
                  cx - dx * back - dy * r, cy - dy * back - dx * r};
    canvas_polygon(c, p, 3, col);
}
