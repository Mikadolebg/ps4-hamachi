/* The screens' logic (gui_list.c, gui_dialog.c, gui_picker.c) with the
   drawing and the pad replaced: how the keys move through the networks and
   their members, with the members under the networks or beside them, how a
   theme is chosen, and how a message is split into a title and a text.
     gcc -g -O1 -Wall -Wextra -fsanitize=address,undefined \
         -I app/tests/fake_include -I app/app -o /tmp/tg app/tests/test_gui.c && setarch -R /tmp/tg
   (setarch -R: on WSL's kernel, ASan loops on DEADLYSIGNAL when the
   address space is randomised.) */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int sceKernelUsleep(unsigned int us);

#include "../app/gui_dialog.c"
#undef PANEL_W
#include "../app/gui_list.c"
#include "../app/gui_picker.c"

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
int gui_text_px = 30;
const struct theme kThemes[] = {{.name = "tree", .layout = LAYOUT_TREE}, {.name = "split", .layout = LAYOUT_SPLIT},
                                {.name = "third", .layout = LAYOUT_TREE}};
const int kThemeCount = 3;
const struct theme* gui_theme = kThemes;
static int g_saved; /* calls of gui_save_look */
static struct canvas g_none;
struct canvas* gui_begin(void) { return &g_none; }
void gui_end(void) {}
void gui_header(struct canvas* c) { (void)c; }
struct area gui_body(void) { return (struct area){96, 150, 1728, 800}; }
int gui_footer_top(void) { return 926; }
void gui_zoom(int dir) { gui_text_px += dir; }
void gui_turn_theme(int dir) { gui_theme = &kThemes[(gui_theme - kThemes + 3 + dir) % 3]; }
void gui_save_look(void) { g_saved++; }
void gui_set_identity(const struct hm_identity* me) { (void)me; }
int gui_notice(struct canvas* c, int y, const char* m, const char* l, int room)
{
    (void)c; (void)y; (void)m; (void)l; (void)room;
    return 0;
}
void gui_panel(struct canvas* c, int x, int y, int w, int h) { (void)c; (void)x; (void)y; (void)w; (void)h; }
void gui_button(struct canvas* c, int x, int y, int w, int h, const char* l, int f, color_t col)
{
    (void)c; (void)x; (void)y; (void)w; (void)h; (void)l; (void)f; (void)col;
}
void gui_centred(struct canvas* c, int s, int px, int x, int y, const char* t, color_t col)
{
    (void)c; (void)s; (void)px; (void)x; (void)y; (void)t; (void)col;
}
int gui_wrap(const char* t, int s, int px, int w, char (*l)[GUI_LINE], int max)
{
    (void)t; (void)s; (void)px; (void)w; (void)l; (void)max;
    return 0;
}
void gui_triangle(struct canvas* c, float x, float y, float r, int d, color_t col)
{
    (void)c; (void)x; (void)y; (void)r; (void)d; (void)col;
}
void gui_hints(struct canvas* c, const struct hint* h, int n) { (void)c; (void)h; (void)n; }
void gui_key(struct canvas* c, enum glyph g, int x, int y) { (void)c; (void)g; (void)x; (void)y; }
void gui_hints_row(struct canvas* c, const hint_row* r, int n, int m) { (void)c; (void)r; (void)n; (void)m; }
/* Every network and member the screen would show exists. */
void view_networks(struct canvas* c, const struct view* v)
{
    (void)c;
    CHECK(v->cur >= 0 && v->cur <= v->list->count); /* the last one: "Add a network" */
    CHECK(v->peer == -1 || (v->peer >= 0 && v->peer < v->list->nets[v->cur].npeers));
}
void view_no_network(struct canvas* c, int focus)
{
    (void)c;
    CHECK(focus == 0 || focus == 1);
}
void view_menu(struct canvas* c, const struct menu_item* items, int n, int sel)
{
    (void)c;
    CHECK(sel >= 0 && sel < n && items[0].section);
}
int font_draw_fit(struct canvas* c, int s, int px, int x, int y, int w, const char* t, color_t col)
{
    (void)c; (void)s; (void)px; (void)x; (void)y; (void)w; (void)t; (void)col;
    return 0;
}
void canvas_rect(struct canvas* c, int x, int y, int w, int h, color_t col)
{
    (void)c; (void)x; (void)y; (void)w; (void)h; (void)col;
}
void canvas_box(struct canvas* c, const struct box* b, color_t col) { (void)c; (void)b; (void)col; }
void canvas_circle(struct canvas* c, float x, float y, float r, color_t col) { (void)c; (void)x; (void)y; (void)r; (void)col; }
void canvas_ring(struct canvas* c, float x, float y, float r, float t, color_t col)
{
    (void)c; (void)x; (void)y; (void)r; (void)t; (void)col;
}
void gui_power(struct canvas* c, float x, float y, float r, color_t col) { canvas_circle(c, x, y, r, col); }
void canvas_line(struct canvas* c, float a, float b, float x, float y, float t, color_t col)
{
    (void)c; (void)a; (void)b; (void)x; (void)y; (void)t; (void)col;
}
static int g_logs_on_usb, g_logs_on_ps4, g_traffic;
const char* save_logs(enum log_place place)
{
    (*(place == LOGS_ON_USB ? &g_logs_on_usb : &g_logs_on_ps4))++;
    return NULL;
}
int traffic_recorded(void) { return g_traffic; }
void traffic_record(int on) { g_traffic = on; }
char* netpass_get(const char* net) { (void)net; return NULL; }
int sceKernelUsleep(unsigned int us) { (void)us; return 0; }
int sceSystemServiceGetStatus(void* status) { (void)status; return -1; }

static const unsigned int* g_keys;
unsigned int pad_wait(unsigned int timeout_ms) { (void)timeout_ms; return *g_keys++; }

/* ---- the list ---- */
#define UP    ORBIS_PAD_BUTTON_UP
#define DOWN  ORBIS_PAD_BUTTON_DOWN
#define LEFT  ORBIS_PAD_BUTTON_LEFT
#define RIGHT ORBIS_PAD_BUTTON_RIGHT
#define CROSS ORBIS_PAD_BUTTON_CROSS
#define BACK  ORBIS_PAD_BUTTON_CIRCLE
#define MENU  ORBIS_PAD_BUTTON_OPTIONS
#define NET   ORBIS_PAD_BUTTON_TRIANGLE
#define THEMES ORBIS_PAD_BUTTON_L2

/* Three networks: two members, none, three. */
static struct hm_peer g_peers[] = {{.id = "a1"}, {.id = "a2"}, {.id = "c1"}, {.id = "c2"}, {.id = "c3"}};
static struct hm_network g_nets[] = {{"A", "A", 1, 2, g_peers}, {"B", "B", 1, 0, g_peers + 2}, {"C", "C", 0, 3, g_peers + 2}};
static const struct hm_list g_list = {3, g_nets, g_peers};

/* Presses keys (the last one is 0: the refresh) from the network at cur.
   Returns the action; the selection is then in *cur and g_peer_id. */
static int press(int* cur, const unsigned int* keys)
{
    int action;
    g_keys = keys;
    gui_show_network_list(&g_list, cur, &action);
    return action;
}
#define PRESS(cur, ...) press(cur, (const unsigned int[]){__VA_ARGS__, 0})

/* Presses keys without any network. */
static int press_none(const unsigned int* keys)
{
    static const struct hm_list none;
    int cur = 0, action;
    g_keys = keys;
    gui_show_network_list(&none, &cur, &action);
    return action;
}
#define PRESS_NONE(...) press_none((const unsigned int[]){__VA_ARGS__, 0})

static void test_navigation(void)
{
    int cur = 0;
    CHECK(PRESS(&cur, UP) == GUI_REFRESH && cur == 0); /* the networks do not go round */
    CHECK(PRESS(&cur, DOWN, DOWN) == GUI_REFRESH && cur == 2);
    CHECK(PRESS(&cur, CROSS) == GUI_REFRESH && !strcmp(g_peer_id, "c1"));
    CHECK(PRESS(&cur, UP) == GUI_REFRESH && !strcmp(g_peer_id, "c3")); /* the members do */
    CHECK(PRESS(&cur, DOWN) == GUI_REFRESH && !strcmp(g_peer_id, "c1"));
    CHECK(PRESS(&cur, RIGHT) == GUI_REFRESH && cur == 0 && !strcmp(g_peer_id, "a1"));
    CHECK(PRESS(&cur, RIGHT) == GUI_REFRESH && cur == 1 && !g_peer_id[0]); /* B has none */
    CHECK(PRESS(&cur, RIGHT) == GUI_REFRESH && cur == 2 && !strcmp(g_peer_id, "c1")); /* and on to C */
    CHECK(PRESS(&cur, BACK) == GUI_REFRESH && cur == 2 && !g_peer_id[0]);
    cur = 1;
    CHECK(PRESS(&cur, CROSS) == GUI_REFRESH && cur == 1 && !g_peer_id[0]);
}

/* Presses keys on a list of one network, A or B. */
static int press_one(int net, const unsigned int* keys)
{
    const struct hm_list one = {1, &g_nets[net], g_peers};
    int cur = 0, action;
    g_keys = keys;
    gui_show_network_list(&one, &cur, &action);
    CHECK(cur == 0);
    return action;
}

static void test_one_network(void)
{
    /* There is no next one: Right stays where it is. */
    CHECK(press_one(0, (const unsigned int[]){CROSS, DOWN, RIGHT, 0}) == GUI_REFRESH && !strcmp(g_peer_id, "a2"));
    CHECK(press_one(0, (const unsigned int[]){BACK, 0}) == GUI_REFRESH);
    CHECK(press_one(1, (const unsigned int[]){RIGHT, 0}) == GUI_REFRESH && !g_peer_id[0]);
}

/* "Add a network", under the last one. */
static void test_add(void)
{
    int cur = 2;
    CHECK(PRESS(&cur, DOWN, DOWN, DOWN) == GUI_REFRESH && g_adding);
    CHECK(cur == 2); /* the caller only knows networks */
    CHECK(PRESS(&cur, LEFT, RIGHT, BACK, NET) == GUI_REFRESH && g_adding && cur == 2); /* nothing there */
    CHECK(PRESS(&cur, CROSS, CROSS) == GUI_CREATE && g_adding);
    CHECK(PRESS(&cur, CROSS, DOWN, CROSS) == GUI_JOIN);
    CHECK(PRESS(&cur, CROSS, BACK) == GUI_REFRESH);
    CHECK(PRESS(&cur, MENU, DOWN, CROSS) == GUI_JOIN);
    CHECK(PRESS(&cur, THEMES, RIGHT, CROSS, THEMES, LEFT, CROSS) == GUI_REFRESH && g_adding);
    CHECK(PRESS_NONE(0) == GUI_REFRESH && press_one(0, (const unsigned int[]){0}) == GUI_REFRESH); /* the list changed */
    CHECK(PRESS(&cur, UP) == GUI_REFRESH && !g_adding && cur == 2);
    CHECK(PRESS(&cur, CROSS, DOWN, DOWN, DOWN) == GUI_REFRESH && !strcmp(g_peer_id, "c1")); /* not among the members */
    CHECK(PRESS(&cur, BACK) == GUI_REFRESH);
}

static void test_folding(void)
{
    int cur = 0;
    CHECK(PRESS(&cur, RIGHT, LEFT) == GUI_REFRESH && !g_peer_id[0] && !is_folded(&g_nets[0]));
    CHECK(PRESS(&cur, LEFT, LEFT) == GUI_REFRESH && is_folded(&g_nets[0]) && g_nfolded == 1);
    CHECK(PRESS(&cur, DOWN, DOWN, LEFT) == GUI_REFRESH && is_folded(&g_nets[2]) && g_nfolded == 2);
    cur = 0;
    CHECK(PRESS(&cur, RIGHT) == GUI_REFRESH && !is_folded(&g_nets[0]) && !g_peer_id[0]);
    CHECK(PRESS(&cur, RIGHT, RIGHT, RIGHT) == GUI_REFRESH && cur == 2 && !is_folded(&g_nets[2]) && g_nfolded == 0);
    CHECK(PRESS(&cur, LEFT, LEFT, CROSS) == GUI_REFRESH && !strcmp(g_peer_id, "c1")); /* straight in */
    CHECK(PRESS(&cur, BACK) == GUI_REFRESH);
}

/* The members beside the networks: nothing folds, Right and Cross both go
   to the members, Left comes back. */
static void test_split(void)
{
    int cur = 0;
    gui_theme = &kThemes[1];
    CHECK(PRESS(&cur, LEFT, LEFT) == GUI_REFRESH && g_nfolded == 0 && !g_peer_id[0]);
    CHECK(PRESS(&cur, RIGHT, DOWN) == GUI_REFRESH && !strcmp(g_peer_id, "a2"));
    CHECK(PRESS(&cur, LEFT) == GUI_REFRESH && cur == 0 && !g_peer_id[0]);
    CHECK(PRESS(&cur, CROSS, RIGHT) == GUI_REFRESH && cur == 1 && !g_peer_id[0]); /* B has no members */
    CHECK(PRESS(&cur, RIGHT) == GUI_REFRESH && cur == 2 && !strcmp(g_peer_id, "c1"));
    CHECK(PRESS(&cur, BACK) == GUI_REFRESH && cur == 2 && !g_peer_id[0]);
    gui_theme = kThemes;
}

static void test_themes(void)
{
    int cur = 0;
    gui_text_px = 30;
    g_saved = 0;
    CHECK(PRESS(&cur, THEMES, RIGHT, PAD_RSTICK_UP, BACK) == GUI_REFRESH); /* cancelled */
    CHECK(gui_theme == kThemes && gui_text_px == 30 && g_saved == 0);
    CHECK(PRESS(&cur, THEMES, LEFT, PAD_RSTICK_UP, CROSS) == GUI_REFRESH); /* goes round, kept */
    CHECK(gui_theme == &kThemes[2] && gui_text_px == 31 && g_saved == 1);
    CHECK(PRESS(&cur, THEMES, ORBIS_PAD_BUTTON_L2, CROSS) == GUI_REFRESH && gui_theme == &kThemes[1]); /* back */
    CHECK(PRESS(&cur, THEMES, ORBIS_PAD_BUTTON_R2, CROSS) == GUI_REFRESH && gui_theme == &kThemes[2]); /* on */
    CHECK(PRESS(&cur, THEMES, CROSS) == GUI_REFRESH && gui_theme == &kThemes[2]); /* opening it changes nothing */
    CHECK(PRESS(&cur, ORBIS_PAD_BUTTON_R2, CROSS) == GUI_REFRESH && gui_theme == &kThemes[2]);
    CHECK(cur == 0 && !g_peer_id[0]); /* its keys did not move the list */
    /* A member selected here, then a theme where its network was folded. */
    gui_theme = kThemes;
    CHECK(PRESS(&cur, LEFT) == GUI_REFRESH && is_folded(&g_nets[0]));
    gui_theme = &kThemes[1];
    CHECK(PRESS(&cur, RIGHT, THEMES, LEFT, CROSS) == GUI_REFRESH);
    CHECK(gui_theme == kThemes && !is_folded(&g_nets[0]) && !strcmp(g_peer_id, "a1"));
    CHECK(PRESS(&cur, BACK) == GUI_REFRESH && g_nfolded == 0);
}

static void test_actions(void)
{
    int cur = 0;
    CHECK(PRESS(&cur, NET, CROSS) == GUI_TOGGLE_ONLINE);
    CHECK(PRESS(&cur, NET, DOWN, DOWN, DOWN, CROSS) == GUI_LEAVE); /* the last one */
    CHECK(PRESS(&cur, NET, DOWN, UP, UP, CROSS) == GUI_TOGGLE_ONLINE);
    CHECK(PRESS(&cur, NET, NET) == GUI_REFRESH); /* closes what it opened */
    CHECK(PRESS(&cur, CROSS, NET, CROSS) == GUI_TOGGLE_ONLINE); /* on a member too */
    CHECK(PRESS(&cur, BACK) == GUI_REFRESH);
    CHECK(PRESS(&cur, MENU, CROSS) == GUI_CREATE);
    CHECK(PRESS(&cur, MENU, DOWN, CROSS) == GUI_JOIN);
    CHECK(PRESS(&cur, MENU, DOWN, DOWN, CROSS) == GUI_SET_NICK);
    /* Restart and Stop ask first, with Cancel chosen: then back to the menu. */
    CHECK(PRESS(&cur, MENU, DOWN, DOWN, DOWN, DOWN, CROSS, RIGHT, CROSS) == GUI_RESTART_DAEMON);
    CHECK(PRESS(&cur, MENU, DOWN, DOWN, DOWN, DOWN, DOWN, CROSS, RIGHT, CROSS) == GUI_STOP_DAEMON);
    CHECK(PRESS(&cur, MENU, DOWN, DOWN, DOWN, DOWN, DOWN, CROSS, CROSS, BACK) == GUI_REFRESH);
    CHECK(PRESS(&cur, MENU, DOWN, DOWN, DOWN, DOWN, CROSS, BACK, UP, UP, CROSS) == GUI_SET_NICK);
    CHECK(PRESS(&cur, MENU, MENU) == GUI_REFRESH);
    /* None of these does anything on the list by itself any more. */
    CHECK(PRESS(&cur, ORBIS_PAD_BUTTON_SQUARE, ORBIS_PAD_BUTTON_L1, ORBIS_PAD_BUTTON_R1, ORBIS_PAD_BUTTON_R3) == GUI_REFRESH);
    CHECK(!g_logs_on_usb);
    CHECK(PRESS(&cur, NET, DOWN, CROSS, CROSS, BACK) == GUI_REFRESH); /* the password, then the menu */
    gui_text_px = 30;
    g_saved = 0;
    CHECK(PRESS(&cur, PAD_RSTICK_UP) == GUI_REFRESH && gui_text_px == 31 && g_saved == 1);
    cur = 7; /* networks left since */
    CHECK(PRESS(&cur, 0) == GUI_REFRESH && cur == 2);
}

static void test_no_network(void)
{
    CHECK(PRESS_NONE(0) == GUI_REFRESH);
    CHECK(PRESS_NONE(CROSS) == GUI_CREATE);
    CHECK(PRESS_NONE(RIGHT, UP, RIGHT) == GUI_REFRESH && PRESS_NONE(CROSS) == GUI_JOIN); /* kept by a refresh */
    CHECK(PRESS_NONE(LEFT, CROSS) == GUI_CREATE);
    CHECK(PRESS_NONE(MENU, CROSS) == GUI_CREATE);
    CHECK(PRESS_NONE(MENU, DOWN, CROSS) == GUI_JOIN);
    CHECK(PRESS_NONE(MENU, DOWN, DOWN, CROSS) == GUI_SET_NICK);
    CHECK(PRESS_NONE(MENU, BACK) == GUI_REFRESH && PRESS_NONE(NET) == GUI_REFRESH);
    gui_theme = kThemes;
    CHECK(PRESS_NONE(THEMES, RIGHT, LEFT, BACK) == GUI_REFRESH && gui_theme == kThemes);
}

#define DEVELOPER MENU, DOWN, DOWN, DOWN, CROSS
static void test_developer(void)
{
    int cur = 0;
    /* Each result is closed with Cross; the menus stay open until Circle. */
    CHECK(PRESS(&cur, DEVELOPER, CROSS, CROSS, DOWN, CROSS, CROSS, BACK, BACK) == GUI_REFRESH);
    CHECK(g_logs_on_usb == 1 && g_logs_on_ps4 == 1 && !g_traffic);
    CHECK(PRESS(&cur, DEVELOPER, DOWN, DOWN, CROSS, BACK, BACK) == GUI_REFRESH && g_traffic);
    CHECK(PRESS_NONE(DEVELOPER, DOWN, DOWN, CROSS, MENU, UP, CROSS) == GUI_SET_NICK && !g_traffic); /* back where it was */
}

static void test_question(void)
{
    g_keys = (const unsigned int[]){CROSS};
    CHECK(gui_show_question("Leave?", NULL, "Leave") == 0); /* Cancel is chosen first */
    g_keys = (const unsigned int[]){RIGHT, CROSS};
    CHECK(gui_show_question("Leave?", NULL, "Leave") == 1);
    g_keys = (const unsigned int[]){RIGHT, BACK};
    CHECK(gui_show_question("Leave?", NULL, "Leave") == 0);
}

static void check_split(const char* message, const char* title, const char* text)
{
    struct dialog d = {.icon = ICON_ERROR};
    char* copy = split_message(message, &d);
    CHECK(!title == !d.title);
    CHECK(!title || !strcmp(d.title, title));
    CHECK(!strcmp(d.text, text));
    free(copy);
}

static void test_messages(void)
{
    check_split("Could not log in\n\nCheck the network.", "Could not log in", "Check the network.");
    check_split("Joining X .. failed, not found\n", "Joining X failed", "Not found\n");
    check_split("Joining X .. The Hamachi engine did not answer.\n", "Joining X", "The Hamachi engine did not answer.\n");
    check_split("out of memory", NULL, "out of memory");
    check_split("", NULL, "");
}

int main(void)
{
    test_navigation();
    test_folding();
    test_one_network();
    test_add();
    test_split();
    test_themes();
    test_actions();
    test_no_network();
    test_developer();
    test_question();
    test_messages();
    puts("test_gui: OK");
    return 0;
}
