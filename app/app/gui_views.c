#include "gui_views.h"

#include <stdio.h>
#include <string.h>

#include "gui_parts.h"

#define ROW_H   Z(56)
#define ROW_GAP Z(6) /* under a row: between two cards */
#define BAR_W   Z(8)

/* ------------------------------------------------------------------ */
/* Pieces                                                              */

struct look
{
    color_t col;
    int online;
    const char* label;
};

/* The meanings of Hamachi on a PC: direct, relayed, the tunnel being set
   up, error, offline. In a network this console is disconnected from,
   there is no tunnel to anyone: members only show whether they are
   online. */
static struct look peer_look(const struct hm_peer* p, int net_online)
{
    const struct theme* t = gui_theme;
    int online = p->status != PEER_UNKNOWN && p->status != PEER_OFFLINE;
    if(!net_online && online)
        return (struct look){t->off, 0, "Online"};
    switch(p->status)
    {
    case PEER_CONNECTED:
        if(!strncmp(p->link, "via ", 4))
            return (struct look){t->relay, 1, "Relayed"};
        return (struct look){t->good, 1, p->link[0] ? "Direct" : "Online"};
    case PEER_NO_TUNNEL: return (struct look){t->warn, 1, "Connecting..."};
    case PEER_ERROR: return (struct look){t->error, 1, "Error"};
    case PEER_UNKNOWN: return (struct look){t->off, 0, "Unknown"};
    default: return (struct look){t->off, 0, "Offline"};
    }
}

/* Filled when online, hollow when offline. */
static void draw_mark(struct canvas* c, int cx, int cy, color_t col, int filled)
{
    int r = Z(8);
    if(gui_theme->square_marks)
    {
        struct box b = {cx - r, cy - r, 2 * r, 2 * r, 0, CORNER_ROUND};
        canvas_box_frame(c, &b, filled ? r : Z(3), col);
    }
    else if(filled)
        canvas_circle(c, cx, cy, r, col);
    else
        canvas_ring(c, cx, cy, r, Z(3), col);
}

/* label ending at right, in the theme's style; returns its left edge. */
static int draw_status(struct canvas* c, int right, int cy, const char* label, color_t col, int focused)
{
    const struct theme* t = gui_theme;
    int px = Z(26), w = gui_label_width(FONT_REGULAR, px, label);
    color_t ink = gui_ink(focused, col);
    if(t->status == STATUS_PILL)
    {
        int h = Z(36), pad = Z(16);
        struct box b = {right - w - 2 * pad, cy - h / 2, w + 2 * pad, h, h / 2.0f, t->corner};
        canvas_box(c, &b, (ink & 0xffffffu) | 0x30000000u);
        gui_label(c, FONT_REGULAR, px, right - w - pad, centred_baseline(cy, px), label, ink);
        return right - w - 2 * pad;
    }
    if(t->status == STATUS_BRACKETS)
    {
        int edge = font_width(FONT_REGULAR, px, "[");
        font_draw(c, FONT_REGULAR, px, right - edge, centred_baseline(cy, px), "]", ink);
        font_draw(c, FONT_REGULAR, px, right - w - 2 * edge, centred_baseline(cy, px), "[", ink);
        gui_label(c, FONT_REGULAR, px, right - w - edge, centred_baseline(cy, px), label, ink);
        return right - w - 2 * edge;
    }
    gui_label(c, FONT_REGULAR, px, right - w, centred_baseline(cy, px), label, ink);
    return right - w;
}

static const char* network_state(const struct hm_network* net)
{
    static char state[48];
    if(!net->online)
        return "Disconnected";
    if(!net->npeers)
        return "Online";
    snprintf(state, sizeof(state), "%d of %d online", hm_online_peers(net), net->npeers);
    return state;
}

/* A member in row r, its mark at indent. */
static void draw_member(struct canvas* c, struct area r, int indent, const struct hm_peer* p, int net_online, int focused)
{
    const struct theme* t = gui_theme;
    struct look look = peer_look(p, net_online);
    int cy = r.y + r.h / 2, x = r.x + indent + Z(26), ip_x = r.x + r.w * 51 / 100;
    draw_mark(c, r.x + indent, cy, gui_ink(focused, look.col), look.online);
    font_draw_fit(c, FONT_REGULAR, Z(28), x, centred_baseline(cy, Z(28)), ip_x - x - Z(24),
                  p->nick[0] ? p->nick : p->id, gui_ink(focused, look.online ? t->text : t->text2));
    font_draw(c, FONT_REGULAR, Z(26), ip_x, centred_baseline(cy, Z(26)), p->ip, gui_ink(focused, t->text2));
    draw_status(c, r.x + r.w - Z(24), cy, look.label, look.online ? look.col : t->text2, focused);
}

/* Rows from top on, visible of them in area a. */
static void draw_scroll_bar(struct canvas* c, struct area a, int top, int visible, int count)
{
    if(count <= visible)
        return;
    int x = a.x + a.w - BAR_W;
    struct box track = {x, a.y, BAR_W, a.h, BAR_W / 2.0f, gui_theme->corner};
    struct box thumb = {x, a.y + (float)a.h * top / count, BAR_W, (float)a.h * visible / count, BAR_W / 2.0f,
                        gui_theme->corner};
    canvas_box(c, &track, gui_theme->line);
    canvas_box(c, &thumb, gui_theme->text2);
}

/* Moves *top so that rows first to last (or first alone, when they do not
   all fit) are among the visible ones. */
static void scroll_to(int* top, int first, int last, int visible, int count)
{
    if(first < *top)
        *top = first;
    else if(last >= *top + visible)
        *top = last - visible + 1 < first ? last - visible + 1 : first;
    if(*top > count - visible)
        *top = count > visible ? count - visible : 0;
}

static int on_add(const struct view* v)
{
    return v->cur == v->list->count;
}

/* The place of the next network, under the others: it stays on screen when
   they scroll. */
static void draw_add(struct canvas* c, struct area r, int focused)
{
    static const char kLabel[] = "Add a network";
    const struct theme* t = gui_theme;
    int px = Z(28), text_w = gui_label_width(FONT_REGULAR, px, kLabel), arm = Z(9), gap = Z(16);
    int x = r.x + (r.w - text_w - 2 * arm - gap) / 2 + arm, cy = r.y + r.h / 2;
    color_t ink = gui_ink(focused, focused ? t->text : t->text2);
    if(focused)
        gui_focus(c, r.x, r.y, r.w, r.h);
    else
        gui_dashed_box(c, r.x, r.y, r.w, r.h, t->text2);
    canvas_rect(c, x - arm, cy - Z(3) / 2, 2 * arm, Z(3), ink);
    canvas_rect(c, x - Z(3) / 2, cy - arm, Z(3), 2 * arm, ink);
    gui_label(c, FONT_REGULAR, px, x + arm + gap, centred_baseline(cy, px), kLabel, ink);
}

/* ------------------------------------------------------------------ */
/* Tree                                                                */

/* A column of rows of the same height: each network, then its members (or
   a "no members" line). */
#define ROW_NETWORK   (-1)
#define ROW_NO_MEMBER (-2)

struct row
{
    int net;
    int peer; /* a member, ROW_NETWORK or ROW_NO_MEMBER */
};

/* A network whose member is selected always shows its members. */
static int folded(const struct view* v, int i)
{
    return v->is_folded(&v->list->nets[i]) && !(i == v->cur && v->peer >= 0);
}

/* How many rows network i takes. */
static int rows_of(const struct view* v, int i)
{
    const struct hm_network* net = &v->list->nets[i];
    if(folded(v, i))
        return 1;
    return 1 + (net->npeers ? net->npeers : 1);
}

/* The row that is n rows below the network at its start. */
static struct row row_at(const struct view* v, int n)
{
    int i = 0;
    while(n >= rows_of(v, i))
        n -= rows_of(v, i++);
    if(!n)
        return (struct row){i, ROW_NETWORK};
    return (struct row){i, v->list->nets[i].npeers ? n - 1 : ROW_NO_MEMBER};
}

/* The lines that tie a member to its network. */
static void draw_branch(struct canvas* c, struct area r, int is_last)
{
    int x = r.x + Z(62), cy = r.y + r.h / 2, w = Z(2);
    canvas_rect(c, x, r.y - ROW_GAP - Z(8), w, is_last ? cy + w - (r.y - ROW_GAP - Z(8)) : ROW_H + Z(8), gui_theme->text2);
    canvas_rect(c, x, cy, Z(26), w, gui_theme->text2);
}

static void draw_tree_network(struct canvas* c, struct area r, const struct hm_network* net, int closed, int focused)
{
    const struct theme* t = gui_theme;
    int cy = r.y + r.h / 2;
    color_t faint = gui_ink(focused, t->text2);
    if(t->branches)
        font_draw(c, FONT_REGULAR, Z(22), r.x + Z(8), centred_baseline(cy, Z(22)), closed ? "[+]" : "[-]", faint);
    else
        gui_triangle(c, r.x + Z(28), cy, Z(8), closed ? 1 : 2, faint);
    draw_mark(c, r.x + Z(62), cy, gui_ink(focused, net->online ? t->good : t->off), net->online);
    int right = draw_status(c, r.x + r.w - Z(24), cy, network_state(net), net->online ? t->text : t->text2, focused);
    /* Name, then the id when it differs, in what is left of the row. */
    int x = r.x + Z(88), room = right - Z(40) - x, base = centred_baseline(cy, Z(30));
    int used = font_draw_fit(c, FONT_MEDIUM, Z(30), x, base, room, net->name, gui_ink(focused, t->text)) + Z(16);
    if(strcmp(net->name, net->id) && used + Z(100) < room)
        font_draw_fit(c, FONT_REGULAR, Z(24), x + used, base, room - used, net->id, faint);
}

/* Behind the rows on screen: each network's card, the band under its name
   and the line above it. */
static void draw_tree_cards(struct canvas* c, const struct view* v, struct area a, int top, int end)
{
    const struct theme* t = gui_theme;
    int bands = 0;
    while(bands < 4 && t->bands[bands])
        bands++;
    for(int r = top, next; r < end; r = next)
    {
        struct row row = row_at(v, r);
        for(next = r + 1; next < end && row_at(v, next).net == row.net;)
            next++;
        int y = a.y + (r - top) * ROW_H, h = (next - r) * ROW_H - ROW_GAP, d = Z(t->shadow_d);
        struct box shadow = {a.x + d, y + d, a.w, h, Z(t->radius), t->corner};
        if(d && t->card)
            canvas_box(c, &shadow, t->shadow);
        gui_box(c, a.x, y, a.w, h, t->radius, t->card, 0);
        if(bands && row.peer == ROW_NETWORK)
            gui_box(c, a.x, y, a.w, ROW_H - ROW_GAP, t->radius, t->bands[row.net % bands], t->card_line);
        gui_box(c, a.x, y, a.w, h, t->radius, 0, t->card_line);
        if(row.peer == ROW_NETWORK)
            canvas_rect(c, a.x, y - ROW_GAP / 2 - 1, a.w, 2, t->rule);
    }
}

static int g_top; /* first row on screen, kept between refreshes */

static void draw_tree(struct canvas* c, const struct view* v)
{
    struct area a = gui_body(), list = a;
    int visible = a.h / ROW_H - 1, count = 0, head = 0; /* the last row is "Add a network" */
    for(int i = 0; i < v->list->count; i++)
    {
        if(i == v->cur)
            head = count;
        count += rows_of(v, i);
    }
    /* The selected network and, if they fit, all its members; or, inside
       the members, the selected one. */
    if(on_add(v))
        scroll_to(&g_top, count - 1, count - 1, visible, count);
    else if(v->peer >= 0)
        scroll_to(&g_top, head + 1 + v->peer, head + 1 + v->peer, visible, count);
    else
        scroll_to(&g_top, head, head + rows_of(v, v->cur) - 1, visible, count);
    int selected = on_add(v) ? -1 : head + 1 + v->peer, end = g_top + visible < count ? g_top + visible : count;
    a.h = visible * ROW_H - ROW_GAP;
    draw_scroll_bar(c, a, g_top, visible, count);
    list.w -= Z(28);
    draw_tree_cards(c, v, list, g_top, end);
    draw_add(c, (struct area){list.x, list.y + (end - g_top) * ROW_H, list.w, ROW_H - ROW_GAP}, on_add(v));
    for(int n = g_top; n < end && gui_theme->branches; n++) /* all under the cursor */
    {
        struct row row = row_at(v, n);
        if(row.peer != ROW_NETWORK)
            draw_branch(c, (struct area){list.x, list.y + (n - g_top) * ROW_H, list.w, ROW_H - ROW_GAP},
                        row.peer == ROW_NO_MEMBER || row.peer == v->list->nets[row.net].npeers - 1);
    }
    for(int n = g_top; n < end; n++)
    {
        struct row row = row_at(v, n);
        struct area r = {list.x, list.y + (n - g_top) * ROW_H, list.w, ROW_H - ROW_GAP};
        const struct hm_network* net = &v->list->nets[row.net];
        int focused = n == selected;
        if(focused)
            gui_focus(c, r.x, r.y, r.w, r.h);
        if(row.peer == ROW_NETWORK)
            draw_tree_network(c, r, net, folded(v, row.net), focused);
        else if(row.peer == ROW_NO_MEMBER)
            gui_label(c, FONT_REGULAR, Z(26), r.x + Z(130), centred_baseline(r.y + r.h / 2, Z(26)), "No other members",
                      gui_theme->text2);
        else
            draw_member(c, r, Z(104), &net->peers[row.peer], net->online, focused);
    }
}

/* ------------------------------------------------------------------ */
/* Split                                                               */

#define NET_H Z(92) /* a network: its name over its state */

static int g_net_top, g_peer_top; /* first network and member on screen */

/* The selected network is marked for the keys, or less so while they are
   on its members. */
static void draw_split_network(struct canvas* c, struct area r, const struct hm_network* net, int selected, int focused)
{
    const struct theme* t = gui_theme;
    int px = Z(30), small = Z(24), x = r.x + Z(58), room = r.w - Z(58) - Z(20);
    if(focused)
        gui_focus(c, r.x, r.y, r.w, r.h);
    else if(selected)
        gui_box(c, r.x, r.y, r.w, r.h, t->radius, (t->accent & 0xffffffu) | 0x30000000u, 0);
    draw_mark(c, r.x + Z(30), r.y + Z(29), gui_ink(focused, net->online ? t->good : t->off), net->online);
    font_draw_fit(c, FONT_MEDIUM, px, x, centred_baseline(r.y + Z(29), px), room, net->name, gui_ink(focused, t->text));
    gui_label(c, FONT_REGULAR, small, x, centred_baseline(r.y + Z(62), small), network_state(net), gui_ink(focused, t->text2));
}

static void draw_split_networks(struct canvas* c, const struct view* v, struct area a)
{
    int count = v->list->count, visible = a.h / NET_H - 1; /* the last place is "Add a network" */
    int cur = on_add(v) ? count - 1 : v->cur, end = count;
    scroll_to(&g_net_top, cur, cur, visible, count);
    if(end > g_net_top + visible)
        end = g_net_top + visible;
    a.h = visible * NET_H - ROW_GAP;
    draw_scroll_bar(c, (struct area){a.x, a.y, a.w + Z(18), a.h}, g_net_top, visible, count);
    draw_add(c, (struct area){a.x, a.y + (end - g_net_top) * NET_H, a.w, NET_H - ROW_GAP}, on_add(v));
    for(int i = g_net_top; i < end; i++)
    {
        struct area r = {a.x, a.y + (i - g_net_top) * NET_H, a.w, NET_H - ROW_GAP};
        if(i > g_net_top)
            canvas_rect(c, r.x, r.y - ROW_GAP / 2 - 1, r.w, 2, gui_theme->rule);
        if(gui_theme->card)
            gui_box(c, r.x, r.y, r.w, r.h, gui_theme->radius, gui_theme->card, gui_theme->card_line);
        draw_split_network(c, r, &v->list->nets[i], i == v->cur, i == v->cur && v->peer < 0);
    }
}

/* The name of the network, its id when it differs, and its state; then the
   names of the columns. Returns the height. */
static int draw_split_head(struct canvas* c, struct area a, const struct hm_network* net)
{
    const struct theme* t = gui_theme;
    int base = a.y + Z(44), right = a.x + a.w - Z(24), x = a.x + Z(24);
    const char* state = network_state(net);
    int state_x = right - gui_label_width(FONT_REGULAR, Z(26), state);
    gui_label(c, FONT_REGULAR, Z(26), state_x, base, state, net->online ? t->text : t->text2);
    int room = state_x - Z(30) - x;
    int used = font_draw_fit(c, FONT_TITLE, Z(38), x, base, room, net->name, t->text) + Z(16);
    if(strcmp(net->name, net->id) && used + Z(100) < room)
        font_draw_fit(c, FONT_REGULAR, Z(24), x + used, base, room - used, net->id, t->text2);
    if(net->npeers)
    {
        base = a.y + Z(88);
        gui_label(c, FONT_REGULAR, Z(22), x, base, "Member", t->text2);
        gui_label(c, FONT_REGULAR, Z(22), a.x + a.w * 51 / 100, base, "Address", t->text2);
        gui_label(c, FONT_REGULAR, Z(22), right - gui_label_width(FONT_REGULAR, Z(22), "Link"), base, "Link", t->text2);
    }
    return Z(104);
}

static void draw_split_members(struct canvas* c, const struct view* v, struct area a)
{
    const struct theme* t = gui_theme;
    const struct hm_network* net = &v->list->nets[v->cur];
    int count = net->npeers, head = draw_split_head(c, a, net);
    a = (struct area){a.x, a.y + head, a.w, a.h - head - Z(10)};
    canvas_rect(c, a.x + Z(24), a.y - ROW_GAP / 2 - 1, a.w - Z(48), 2, t->line);
    if(!count)
    {
        gui_label(c, FONT_REGULAR, Z(26), a.x + Z(24), a.y + Z(48), "No other members", t->text2);
        return;
    }
    int visible = a.h / ROW_H, first = v->peer >= 0 ? v->peer : 0;
    scroll_to(&g_peer_top, first, first, visible, count);
    a.h = visible * ROW_H - ROW_GAP;
    draw_scroll_bar(c, a, g_peer_top, visible, count);
    for(int i = g_peer_top; i < count && i < g_peer_top + visible; i++)
    {
        struct area r = {a.x + Z(10), a.y + (i - g_peer_top) * ROW_H, a.w - Z(20), ROW_H - ROW_GAP};
        if(count > visible)
            r.w -= Z(10);
        if(i > g_peer_top)
            canvas_rect(c, r.x + Z(14), r.y - ROW_GAP / 2 - 1, r.w - Z(28), 2, t->rule);
        if(i == v->peer)
            gui_focus(c, r.x, r.y, r.w, r.h);
        draw_member(c, r, Z(26), &net->peers[i], net->online, i == v->peer);
    }
}

/* The right side while "Add a network" is selected. */
static void draw_split_add(struct canvas* c, struct area a)
{
    static const char* const kLines[] = {"Create a network for your friends,", "or join one of theirs."};
    int y = a.y + a.h / 2;
    for(int i = 0; i < 2; i++)
        gui_label(c, FONT_REGULAR, Z(28), a.x + (a.w - gui_label_width(FONT_REGULAR, Z(28), kLines[i])) / 2,
                  y - Z(10) + i * Z(42), kLines[i], gui_theme->text2);
}

static void draw_split(struct canvas* c, const struct view* v)
{
    const struct theme* t = gui_theme;
    struct area a = gui_body(), left = a, right = a;
    left.w = a.w * 34 / 100;
    right.x += left.w + Z(40);
    right.w -= left.w + Z(40);
    draw_split_networks(c, v, left);
    if(t->card)
        gui_box(c, right.x, right.y, right.w, right.h, t->radius, t->card, t->card_line);
    else
        canvas_rect(c, right.x - Z(8), right.y, 2, right.h, t->line);
    if(on_add(v))
        draw_split_add(c, right);
    else
        draw_split_members(c, v, right);
}

/* ------------------------------------------------------------------ */
/* Screens                                                             */

void view_networks(struct canvas* c, const struct view* v)
{
    gui_header(c);
    if(gui_theme->layout == LAYOUT_SPLIT)
        draw_split(c, v);
    else
        draw_tree(c, v);
}

void view_no_network(struct canvas* c, int focus)
{
    static const char* const kButtons[] = {"Create network", "Join network"};
    struct area a = gui_body();
    int w = Z(360), h = Z(62), gap = Z(24);
    gui_header(c);
    int y = gui_notice(c, a.y + a.h / 2, "You are not in any network",
                       "Create one, or join a friend's network with its name and its password.", h + Z(36));
    for(int i = 0; i < 2; i++)
        gui_button(c, SCREEN_W / 2 - w - gap / 2 + i * (w + gap), y, w, h, kButtons[i], i == focus, gui_theme->text);
}

#define MENU_W       Z(820)
#define MENU_PAD     Z(28)
#define MENU_GAP     Z(10)
#define MENU_SECTION Z(54) /* the name of a part, over its first item */

static int item_height(const struct menu_item* item)
{
    return Z(item->detail ? 82 : 60);
}

/* Stop and Restart are not like the others: an outline in the colour of
   what is wrong or in waiting, over a light tint of it, and a mark. */
static void draw_menu_item(struct canvas* c, struct area r, const struct menu_item* item, int focused)
{
    const struct theme* t = gui_theme;
    int apart = item->tone == MENU_STOP || item->tone == MENU_RESTART;
    int x = r.x + Z(24), right = r.x + r.w - Z(24), cy = r.y + r.h / 2;
    int label_y = item->detail ? r.y + Z(28) : cy;
    color_t col = item->tone == MENU_PLAIN ? t->text : item->tone == MENU_RESTART ? t->warn : t->error;
    if(apart)
        gui_box(c, r.x, r.y, r.w, r.h, t->radius, (col & 0xffffffu) | 0x1c000000u, col);
    else
        gui_box(c, r.x, r.y, r.w, r.h, t->radius, t->control, t->control_line);
    if(focused)
        gui_focus(c, r.x, r.y, r.w, r.h);
    if(apart)
    {
        (item->tone == MENU_STOP ? gui_power : gui_restart)(c, x + Z(16), cy + Z(1), Z(16), gui_ink(focused, col));
        x += Z(54);
    }
    gui_label(c, apart ? FONT_MEDIUM : FONT_REGULAR, Z(28), x, centred_baseline(label_y, Z(28)), item->label,
              gui_ink(focused, col));
    if(item->detail) /* as it is: it may hold a path */
        font_draw(c, FONT_REGULAR, Z(22), x, centred_baseline(r.y + Z(58), Z(22)), item->detail, gui_ink(focused, t->text2));
    if(item->value)
        gui_label(c, FONT_MEDIUM, Z(28), right - gui_label_width(FONT_MEDIUM, Z(28), item->value), centred_baseline(cy, Z(28)),
                  item->value, gui_ink(focused, t->text));
    if(item->opens)
        gui_triangle(c, right - Z(8), cy, Z(10), 1, gui_ink(focused, t->text2));
}

void view_menu(struct canvas* c, const struct menu_item* items, int n, int sel)
{
    const struct theme* t = gui_theme;
    canvas_rect(c, 0, 0, SCREEN_W, SCREEN_H, t->dim);
    int h = MENU_PAD + Z(10) - MENU_GAP;
    for(int i = 0; i < n; i++)
        h += item_height(&items[i]) + MENU_GAP + (items[i].section ? MENU_SECTION : 0);
    int x = (SCREEN_W - MENU_W) / 2, y = (SCREEN_H - h) / 2, w = MENU_W - 2 * MENU_PAD;
    gui_panel(c, x, y, MENU_W, h);
    x += MENU_PAD;
    y += Z(10);
    for(int i = 0; i < n; i++)
    {
        if(items[i].section)
        {
            /* As it is: it may be the name of a network. */
            font_draw_fit(c, FONT_MEDIUM, Z(28), x + Z(4), y + Z(37), w - Z(8), items[i].section, t->text);
            y += MENU_SECTION;
        }
        struct area r = {x, y, w, item_height(&items[i])};
        draw_menu_item(c, r, &items[i], i == sel);
        y += r.h + MENU_GAP;
    }
}
