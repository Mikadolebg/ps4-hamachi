/* gui_wrap (gui.c): a text broken into lines, every character 10 pixels
   wide.
     gcc -g -O1 -Wall -Wextra -fsanitize=address,undefined \
         -I app/tests/fake_include -I app/app -o /tmp/tgw app/tests/test_gui_wrap.c && setarch -R /tmp/tgw
   (setarch -R: on WSL's kernel, ASan loops on DEADLYSIGNAL when the
   address space is randomised.) */
#include "../app/gui.c"

#define CHECK(c) \
    do \
    { \
        if(!(c)) \
        { \
            printf("FAILED line %d: %s\n", __LINE__, #c); \
            exit(1); \
        } \
    } while(0)

/* ---- drawing and system, replaced ---- */
int font_width(int style, int px, const char* s)
{
    (void)style;
    (void)px;
    int n = 0;
    for(; *s; s++)
        n += (*s & 0xc0) != 0x80;
    return 10 * n;
}
int font_init(void) { return 0; }
int font_add(int face, const char* path) { (void)face; (void)path; return 0; }
void font_use(const unsigned char faces[FONT_STYLES]) { (void)faces; }
int font_draw(struct canvas* c, int s, int px, int x, int y, const char* t, color_t col)
{
    (void)c; (void)s; (void)px; (void)x; (void)y; (void)t; (void)col;
    return 0;
}
int font_draw_fit(struct canvas* c, int s, int px, int x, int y, int w, const char* t, color_t col)
{
    (void)w;
    return font_draw(c, s, px, x, y, t, col);
}
void canvas_rect(struct canvas* c, int x, int y, int w, int h, color_t col)
{
    (void)c; (void)x; (void)y; (void)w; (void)h; (void)col;
}
void canvas_box(struct canvas* c, const struct box* b, color_t col) { (void)c; (void)b; (void)col; }
void canvas_box_frame(struct canvas* c, const struct box* b, float t, color_t col) { (void)t; canvas_box(c, b, col); }
void canvas_box_dashes(struct canvas* c, const struct box* b, float t, float d, color_t col) { (void)t; (void)d; canvas_box(c, b, col); }
void canvas_box_glow(struct canvas* c, const struct box* b, float s, color_t col) { (void)s; canvas_box(c, b, col); }
void canvas_circle(struct canvas* c, float x, float y, float r, color_t col) { (void)c; (void)x; (void)y; (void)r; (void)col; }
void canvas_arc(struct canvas* c, float x, float y, float r, float t, float dx, float dy, float open, color_t col)
{
    (void)t; (void)dx; (void)dy; (void)open;
    canvas_circle(c, x, y, r, col);
}
void canvas_disc(struct canvas* c, float x, float y, float r, color_t a, color_t b, float dx, float dy, float e)
{
    (void)a; (void)dx; (void)dy; (void)e;
    canvas_circle(c, x, y, r, b);
}
void canvas_polygon(struct canvas* c, const float* xy, int n, color_t col) { (void)c; (void)xy; (void)n; (void)col; }
const struct theme kThemes[] = {{.name = "plain"}};
const int kThemeCount = 1;
int live_available(void) { return 0; }
void live_show(struct canvas* c) { (void)c; }
void live_hide(void) {}
int gui_footer_top(void) { return 926; }
int video_init(void) { return -1; }
uint32_t* video_buffer(void)
{
    static uint32_t pixels[SCREEN_W * SCREEN_H];
    return pixels;
}
int video_flip(void) { return 1; }
void pad_open(int user) { (void)user; }
void trace_log(const char* fmt, ...) { (void)fmt; }
const char* sceKernelGetFsSandboxRandomWord(void) { return NULL; }
int sceSysmoduleLoadModule(unsigned int id) { (void)id; return 0; }
int sceUserServiceInitialize(OrbisUserServiceInitializeParams* params) { (void)params; return 0; }
int sceUserServiceGetInitialUser(int* user) { *user = 1; return 0; }

#define MAX_LINES 8
static char g_lines[MAX_LINES][GUI_LINE];

static int wrap(const char* text, int chars)
{
    return gui_wrap(text, 0, 30, 10 * chars, g_lines, MAX_LINES);
}
#define LINE(i, s) (!strcmp(g_lines[i], s))

static void test_words(void)
{
    CHECK(wrap("", 10) == 0);
    CHECK(wrap("one two", 10) == 1 && LINE(0, "one two"));
    CHECK(wrap("one two three", 7) == 2 && LINE(0, "one two") && LINE(1, "three"));
    CHECK(wrap("one\n\ntwo\n", 10) == 3 && LINE(0, "one") && LINE(1, "") && LINE(2, "two"));
    CHECK(wrap("one two\nthree", 7) == 2 && LINE(1, "three")); /* a full line, then its end */
    CHECK(wrap("a b c d e f g h i j", 1) == MAX_LINES && LINE(7, "h"));
}

static void test_long_words(void)
{
    CHECK(wrap("abcdefghij", 4) == 3 && LINE(0, "abcd") && LINE(1, "efgh") && LINE(2, "ij"));
    CHECK(wrap("in abcdefghij", 4) == 4 && LINE(0, "in") && LINE(1, "abcd") && LINE(3, "ij"));
    CHECK(wrap("\xc3\xa9\xc3\xa9\xc3\xa9", 2) == 2 && LINE(0, "\xc3\xa9\xc3\xa9") && LINE(1, "\xc3\xa9"));
    char text[2 * GUI_LINE];
    memset(text, 'x', sizeof(text) - 1);
    text[sizeof(text) - 1] = 0;
    CHECK(wrap(text, 10000) == 3 && strlen(g_lines[0]) == GUI_LINE - 1 && strlen(g_lines[2]) == 1);
}

int main(void)
{
    test_words();
    test_long_words();
    puts("test_gui_wrap: OK");
    return 0;
}
