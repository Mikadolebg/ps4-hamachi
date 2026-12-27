#ifndef HAMACHI_GUI_VIEWS_H
#define HAMACHI_GUI_VIEWS_H

#include "canvas.h"
#include "netlist.h"

/* The networks as the screens draw them. gui_list.c moves in them. */

struct view
{
    const struct hm_list* list;
    int cur;  /* the selected network; list->count: "Add a network", under them */
    int peer; /* its selected member, -1 for the network itself */
    int (*is_folded)(const struct hm_network* net);
};

enum menu_tone
{
    MENU_PLAIN,
    MENU_RED,     /* takes something away */
    MENU_STOP,    /* the same, set apart from the others, with its mark */
    MENU_RESTART
};

struct menu_item
{
    const char* label;
    int action;          /* a gui_action, or one of the menu's own */
    const char* section; /* the name of the part of the menu it starts, or NULL */
    const char* detail;  /* what it does, under the label, or NULL */
    const char* value;   /* its state, on the right, or NULL */
    enum menu_tone tone;
    int opens;           /* leads to another menu */
};

/* The networks, scrolled so that the selection shows. */
void view_networks(struct canvas* c, const struct view* v);
/* Instead of them when there are none: the buttons that create and join
   one, the one of index focus under the cursor. */
void view_no_network(struct canvas* c, int focus);
/* A menu, over the screen. */
void view_menu(struct canvas* c, const struct menu_item* items, int n, int sel);

#endif
