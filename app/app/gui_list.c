#include "gui.h"

#include <stdio.h>
#include <string.h>

#include "gui_parts.h"
#include "gui_views.h"
#include "log_backup.h"

/* The network screen: how the keys move through the networks and their
   members, and what they ask for. gui_views.c draws it. */

/* ------------------------------------------------------------------ */
/* Folded networks                                                     */

/* Networks whose members are hidden (Left on the network), by id, kept
   between refreshes. None is where the members have their own side of the
   screen. */
#define MAX_FOLDED 32
static char g_folded[MAX_FOLDED][sizeof(((struct hm_network*)0)->id)];
static int g_nfolded;

static int is_folded(const struct hm_network* net)
{
    if(gui_theme->layout == LAYOUT_SPLIT)
        return 0;
    for(int i = 0; i < g_nfolded; i++)
        if(!strcmp(g_folded[i], net->id))
            return 1;
    return 0;
}

static void fold(const struct view* v, int hide)
{
    if(gui_theme->layout == LAYOUT_SPLIT)
        return;
    const char* id = v->list->nets[v->cur].id;
    int i = 0;
    while(i < g_nfolded && strcmp(g_folded[i], id))
        i++;
    if(i < g_nfolded && !hide)
    {
        g_nfolded--;
        memmove(g_folded[i], g_folded[g_nfolded], sizeof(g_folded[i]));
    }
    else if(i == g_nfolded && hide && g_nfolded < MAX_FOLDED)
        snprintf(g_folded[g_nfolded++], sizeof(g_folded[0]), "%s", id);
}

/* ------------------------------------------------------------------ */
/* Screens                                                             */

/* What is selected on the network screen, for the footer. */
enum selected
{
    SELECTED_NONE,
    SELECTED_NETWORK,
    SELECTED_NETWORK_SPLIT, /* where networks do not fold */
    SELECTED_MEMBER,
    SELECTED_ADD,
    SELECTED_COUNT
};

#define LOOK_HINTS {G_L2_R2, "Themes"}, {G_RSTICK, "Text size"}
static const hint_row kFooter[SELECTED_COUNT] = {
    [SELECTED_NONE] = {{G_CROSS, "Select"}, {G_SIDES, "Choose"}, {G_OPTIONS, "Menu"}, {G_NONE, NULL}, LOOK_HINTS},
    [SELECTED_NETWORK] = {{G_CROSS, "Members"}, {G_TRIANGLE, "Network options"}, {G_OPTIONS, "Menu"},
                          {G_SIDES, "Fold / unfold"}, LOOK_HINTS},
    [SELECTED_NETWORK_SPLIT] = {{G_CROSS, "Members"}, {G_TRIANGLE, "Network options"}, {G_OPTIONS, "Menu"},
                                {G_NONE, NULL}, LOOK_HINTS},
    [SELECTED_MEMBER] = {{G_CIRCLE, "Back"}, {G_TRIANGLE, "Network options"}, {G_OPTIONS, "Menu"},
                         {G_NONE, NULL}, LOOK_HINTS},
    [SELECTED_ADD] = {{G_CROSS, "Add"}, {G_NONE, NULL}, {G_OPTIONS, "Menu"}, {G_NONE, NULL}, LOOK_HINTS},
};

/* "Add a network", under the networks, is selected. */
static int on_add(const struct view* v)
{
    return v->cur == v->list->count;
}

/* Without networks: the button under the cursor, "Create network" or "Join
   network", kept between refreshes. */
static int g_join;

/* The networks of screen (a struct view), or what to do without any when it
   is NULL. */
static void draw_screen(struct canvas* c, const void* screen)
{
    if(screen)
        view_networks(c, screen);
    else
        view_no_network(c, g_join);
}

static void show_screen(const struct view* v)
{
    enum selected sel = SELECTED_NONE;
    if(v)
        sel = on_add(v) ? SELECTED_ADD
              : v->peer >= 0 ? SELECTED_MEMBER
              : gui_theme->layout == LAYOUT_SPLIT ? SELECTED_NETWORK_SPLIT : SELECTED_NETWORK;
    struct canvas* c = gui_begin();
    draw_screen(c, v);
    gui_hints_row(c, kFooter, SELECTED_COUNT, sel);
    gui_end();
}

/* ------------------------------------------------------------------ */
/* Menus                                                               */

/* What the menus do themselves, beside the gui_actions. */
enum menu_action
{
    MENU_SHOW_PASSWORD = -1,
    MENU_DEVELOPER = -2,
    MENU_LOGS_TO_USB = -3,
    MENU_LOGS_TO_PS4 = -4,
    MENU_TRAFFIC = -5
};

static void show_menu(const struct view* v, const struct menu_item* items, int n, int sel)
{
    static const struct hint kHints[] = {{G_CROSS, "Select"}, {G_CIRCLE, "Back"}};
    struct canvas* c = gui_begin();
    draw_screen(c, v);
    view_menu(c, items, n, sel);
    gui_hints(c, kHints, 2);
    gui_end();
}

/* The n items over screen v, the one of index *sel under the cursor. Up and
   Down choose, Cross validates, Circle or key, which opened the menu, goes
   back. Returns the chosen action, or 0 when the menu is closed. */
static int run_menu(const struct view* v, const struct menu_item* items, int n, unsigned int key, int* sel)
{
    for(;;)
    {
        show_menu(v, items, n, *sel);
        unsigned int keys = pad_wait(0);
        if(keys & ORBIS_PAD_BUTTON_UP)
            *sel -= *sel > 0;
        else if(keys & ORBIS_PAD_BUTTON_DOWN)
            *sel += *sel < n - 1;
        else if(keys & ORBIS_PAD_BUTTON_CROSS)
            return items[*sel].action;
        else if(keys & (ORBIS_PAD_BUTTON_CIRCLE | key))
            return 0;
    }
}

/* Triangle: what can be done with the selected network. */
static int network_menu(const struct view* v)
{
    const struct hm_network* net = &v->list->nets[v->cur];
    const struct menu_item items[] = {
        {.label = net->online ? "Disconnect" : "Connect", .action = GUI_TOGGLE_ONLINE, .section = net->name},
        {.label = "Show password", .action = MENU_SHOW_PASSWORD},
        {.label = "Leave network", .action = GUI_LEAVE, .tone = MENU_RED},
    };
    int sel = 0, action;
    while((action = run_menu(v, items, 3, ORBIS_PAD_BUTTON_TRIANGLE, &sel)) == MENU_SHOW_PASSWORD)
        gui_show_saved_password(net);
    return action;
}

/* Cross on "Add a network". */
static int add_menu(const struct view* v)
{
    static const struct menu_item kItems[] = {
        {.label = "Create network", .action = GUI_CREATE, .section = "Add a network",
         .detail = "Your own: friends join with its name and password"},
        {.label = "Join network", .action = GUI_JOIN, .detail = "A friend's: ask for its name and password"},
    };
    int sel = 0;
    return run_menu(v, kItems, 2, 0, &sel);
}

/* What helps to find a problem. */
static void developer_menu(const struct view* v)
{
    int sel = 0, action;
    do
    {
        const struct menu_item items[] = {
            {.label = "Save logs to USB", .action = MENU_LOGS_TO_USB, .section = "Developer options",
             .detail = "In the folder " LOGS_FOLDER " of the drive"},
            {.label = "Save logs on this PS4", .action = MENU_LOGS_TO_PS4,
             .detail = "In /data/" LOGS_FOLDER ", to get them over FTP"},
            {.label = "Record Hamachi traffic", .action = MENU_TRAFFIC, .value = traffic_recorded() ? "On" : "Off",
             .detail = "Saved with the logs. Restart Hamachi to apply"},
        };
        action = run_menu(v, items, 3, ORBIS_PAD_BUTTON_OPTIONS, &sel);
        if(action == MENU_LOGS_TO_USB || action == MENU_LOGS_TO_PS4)
            gui_save_logs(action == MENU_LOGS_TO_USB);
        else if(action == MENU_TRAFFIC)
            traffic_record(!traffic_recorded());
    } while(action);
}

/* Stopping and restarting cut the games in progress: never at the first
   press. */
static int confirm(int action)
{
    if(action == GUI_STOP_DAEMON)
        return gui_show_question("Stop Hamachi?",
                                 "This PS4 goes offline on Hamachi, and back to its normal network.\n"
                                 "The app stays open, to start Hamachi again.", "Stop");
    if(action == GUI_RESTART_DAEMON)
        return gui_show_question("Restart Hamachi?", "Your Hamachi networks are cut for a few seconds.", "Restart");
    return 1;
}

/* OPTIONS: what does not depend on the selection. v is NULL without
   networks. */
static int app_menu(const struct view* v)
{
    static const struct menu_item kItems[] = {
        {.label = "Create network", .action = GUI_CREATE, .section = "Networks"},
        {.label = "Join network", .action = GUI_JOIN},
        {.label = "Change nickname", .action = GUI_SET_NICK, .section = "This PS4"},
        {.label = "Developer options", .action = MENU_DEVELOPER, .opens = 1},
        {.label = "Restart Hamachi", .action = GUI_RESTART_DAEMON, .section = "Hamachi connection",
         .detail = "Reconnects to all your networks", .tone = MENU_RESTART},
        {.label = "Stop Hamachi", .action = GUI_STOP_DAEMON, .detail = "Disconnects: back to the PS4's normal network",
         .tone = MENU_STOP},
    };
    int sel = 0, action;
    while((action = run_menu(v, kItems, 6, ORBIS_PAD_BUTTON_OPTIONS, &sel)) != 0)
    {
        if(action == MENU_DEVELOPER)
            developer_menu(v);
        else if(confirm(action))
            break;
    }
    return action;
}

/* ------------------------------------------------------------------ */
/* Refresh                                                             */

/* The caller fetches the list when GUI_REFRESH is returned, so that the
   member states stay current and the networks show up once a restarted
   engine has re-synced its memberships. A fetch is not free: it runs the
   hamachi CLI in this process, and the daemon saves its configuration
   after each command. So the list is fetched every 3 s while the app is
   in use, every 30 s after a minute without a key press, and not at all
   while the app is in the background (a game has the focus); it is
   fetched at once when the app comes back. */
#define REFRESH_ACTIVE_MS   3000
#define REFRESH_IDLE_MS     30000
#define IDLE_AFTER_MS       60000
#define BACKGROUND_CHECK_MS 1000

/* SceSystemServiceStatus: int eventNum, then bool isSystemUiOverlaid,
   bool isInBackgroundExecution, ... */
int sceSystemServiceGetStatus(void* status);

/* A key press shows that the app has the focus: if the status said
   otherwise at that moment, it is not trusted any more. */
static int g_background_untrusted; /* read by the thread of gui_live.c too */

int gui_in_background(void)
{
    if(__atomic_load_n(&g_background_untrusted, __ATOMIC_RELAXED))
        return 0;
    unsigned char status[256];
    memset(status, 0, sizeof(status));
    return sceSystemServiceGetStatus(status) == 0 && status[5];
}

static unsigned int g_idle_ms; /* since the last key press */

/* A key press, or 0 when the list is due to be fetched again. */
static unsigned int wait_key_or_refresh(void)
{
    int was_in_background = 0;
    for(;;)
    {
        int background = gui_in_background();
        unsigned int wait = background ? BACKGROUND_CHECK_MS
                          : g_idle_ms >= IDLE_AFTER_MS ? REFRESH_IDLE_MS : REFRESH_ACTIVE_MS;
        if(was_in_background && !background)
        {
            g_idle_ms = 0; /* back in front: show the current state now */
            return 0;
        }
        was_in_background = background;
        unsigned int keys = pad_wait(wait);
        if(keys)
        {
            if(gui_in_background())
                __atomic_store_n(&g_background_untrusted, 1, __ATOMIC_RELAXED);
            g_idle_ms = 0;
            return keys;
        }
        if(g_idle_ms < IDLE_AFTER_MS)
            g_idle_ms += wait;
        if(!background && !gui_in_background())
            return 0;
    }
}

/* ------------------------------------------------------------------ */
/* Keys                                                                */

/* Selected member, kept between refreshes: its network and client id;
   empty while a network itself is selected. */
static char g_peer_net[sizeof(((struct hm_network*)0)->id)];
static char g_peer_id[sizeof(((struct hm_peer*)0)->id)];

/* "Add a network" was selected, kept between refreshes. */
static int g_adding;

static void remember_peer(const struct view* v)
{
    if(v->peer < 0)
    {
        g_peer_net[0] = g_peer_id[0] = 0;
        return;
    }
    const struct hm_network* net = &v->list->nets[v->cur];
    snprintf(g_peer_net, sizeof(g_peer_net), "%s", net->id);
    snprintf(g_peer_id, sizeof(g_peer_id), "%s", net->peers[v->peer].id);
}

/* Index of the remembered member in net, -1 if it is not there (other
   network, member gone, network folded). */
static int remembered_peer(const struct hm_network* net)
{
    if(!g_peer_id[0] || strcmp(g_peer_net, net->id) || is_folded(net))
        return -1;
    for(int i = 0; i < net->npeers; i++)
        if(!strcmp(net->peers[i].id, g_peer_id))
            return i;
    return -1;
}

/* Keys that act the same on screen v, or without networks when it is NULL.
   Returns the action, or 0 for any other key. L2 and R2 (the themes) and
   the right stick (the text size) act without leaving the screen. */
static int common_key(const struct view* v, unsigned int keys)
{
    if(keys & ORBIS_PAD_BUTTON_OPTIONS)
        return app_menu(v);
    if(keys & (ORBIS_PAD_BUTTON_L2 | ORBIS_PAD_BUTTON_R2))
    {
        gui_pick_theme(draw_screen, v);
        if(v && v->peer >= 0)
            fold(v, 0); /* the new theme may be one where networks fold */
    }
    if(keys & (PAD_RSTICK_UP | PAD_RSTICK_DOWN))
    {
        gui_zoom(keys & PAD_RSTICK_UP ? 1 : -1);
        gui_save_look();
    }
    return 0;
}

/* Up (dir -1) or Down (1): from network to network, down to "Add a
   network", or among the members, where it goes round. */
static void move(struct view* v, int dir)
{
    if(v->peer >= 0)
    {
        int npeers = v->list->nets[v->cur].npeers;
        v->peer = (v->peer + npeers + dir) % npeers;
    }
    else if(v->cur + dir >= 0 && v->cur + dir <= v->list->count)
        v->cur += dir;
}

/* To the next network, going round: to its first member, or to the network
   itself when it has none. */
static void next_network(struct view* v)
{
    if(v->list->count < 2)
        return;
    v->cur = (v->cur + 1) % v->list->count;
    v->peer = v->list->nets[v->cur].npeers ? 0 : -1;
    if(v->peer == 0)
        fold(v, 0);
}

/* As in a tree view: Right unfolds the network, then goes into its
   members, or on to the next network when it has none; Cross goes straight
   into them. */
static void enter_network(struct view* v, int straight)
{
    const struct hm_network* net = &v->list->nets[v->cur];
    int folded = is_folded(net);
    if(folded)
        fold(v, 0);
    if(net->npeers && (!folded || straight))
        v->peer = 0;
    else if(!net->npeers && !folded && !straight)
        next_network(v);
}

/* Left goes back to the network, then folds it. */
static void leave_network(struct view* v)
{
    if(v->peer >= 0)
        v->peer = -1;
    else if(!is_folded(&v->list->nets[v->cur]))
        fold(v, 1);
}

/* Returns the action asked for, or 0. The right stick pushed right acts as
   Right. */
static int list_key(struct view* v, unsigned int keys)
{
    if(!keys)
        return GUI_REFRESH;
    if(keys & ORBIS_PAD_BUTTON_UP)
        move(v, -1);
    else if(keys & ORBIS_PAD_BUTTON_DOWN)
        move(v, 1);
    else if(on_add(v))
        return keys & ORBIS_PAD_BUTTON_CROSS ? add_menu(v) : common_key(v, keys);
    else if(v->peer >= 0 && (keys & (ORBIS_PAD_BUTTON_RIGHT | PAD_RSTICK_RIGHT)))
        next_network(v);
    else if(keys & (ORBIS_PAD_BUTTON_CROSS | ORBIS_PAD_BUTTON_RIGHT | PAD_RSTICK_RIGHT))
    {
        if(v->peer < 0)
            enter_network(v, (keys & ORBIS_PAD_BUTTON_CROSS) != 0);
    }
    else if(keys & ORBIS_PAD_BUTTON_LEFT)
        leave_network(v);
    else if(keys & ORBIS_PAD_BUTTON_CIRCLE)
        v->peer = -1;
    else if(keys & ORBIS_PAD_BUTTON_TRIANGLE)
        return network_menu(v);
    else
        return common_key(v, keys);
    return 0;
}

/* The same without networks: Left and Right choose between the two
   buttons, Cross validates. */
static int no_network_key(unsigned int keys)
{
    if(!keys)
        return GUI_REFRESH;
    if(keys & (ORBIS_PAD_BUTTON_LEFT | ORBIS_PAD_BUTTON_RIGHT))
        g_join = (keys & ORBIS_PAD_BUTTON_RIGHT) != 0;
    else if(keys & ORBIS_PAD_BUTTON_CROSS)
        return g_join ? GUI_JOIN : GUI_CREATE;
    else
        return common_key(NULL, keys);
    return 0;
}

void gui_show_network_list(const struct hm_list* list, int* cur_net, int* action)
{
    *action = 0;
    if(!list->count)
    {
        while(!*action)
        {
            show_screen(NULL);
            *action = no_network_key(wait_key_or_refresh());
        }
        return;
    }
    struct view v = {.list = list, .peer = -1, .is_folded = is_folded};
    v.cur = g_adding ? list->count : *cur_net < list->count ? *cur_net : list->count - 1;
    if(!g_adding)
        v.peer = remembered_peer(&list->nets[v.cur]);
    while(!*action)
    {
        show_screen(&v);
        *action = list_key(&v, wait_key_or_refresh());
    }
    /* The caller only knows networks. */
    g_adding = on_add(&v);
    if(!g_adding)
        *cur_net = v.cur;
    remember_peer(&v);
}
