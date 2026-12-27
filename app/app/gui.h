#pragma once

#include "netlist.h"

/* What gui_show_network_list asks the caller to do. */
enum gui_action
{
    GUI_CREATE = 1,
    GUI_JOIN,
    GUI_LEAVE,          /* selected network */
    GUI_RESTART_DAEMON,
    GUI_STOP_DAEMON,
    GUI_REFRESH,        /* fetch the list again (also on a timer) */
    GUI_TOGGLE_ONLINE,  /* selected network: go online, or offline */
    GUI_SET_NICK,       /* change this console's nickname */
};

/* The fonts, opened before the app leaves its sandbox; then the screen, the
   controller, the theme and the text size. */
void gui_preinit(void);
void gui_init(void);

/* In an error, a first paragraph ended by an empty line is the title of
   what follows. */
void gui_show_error_screen(const char*); /* does not return */
void gui_show_error_dialog(const char*);
void gui_show_status_message(const char*);
/* Hamachi stopped: returns when the user asks to start it again. */
void gui_show_stopped(void);
/* "Cancel", chosen first, or action ("Leave"): 1 for action. detail: what
   action does, NULL when the question says it. */
int gui_show_question(const char* question, const char* detail, const char* action);

/* cur_net: the index of the selected network; action: a gui_action. */
void gui_show_network_list(const struct hm_list*, int* cur_net, int* action);
/* Shown at the top of the screens, until gui_show_stopped. */
void gui_set_identity(const struct hm_identity*);

/* The form that creates or joins a network, both texts NULL when it is
   cancelled; the caller frees them. */
void gui_login(const char* title, char** login, char** password, int* remember);
/* One line typed on the system keyboard, starting from initial. NULL when
   cancelled or left empty; the caller frees the text. */
char* gui_ask_text(const char* title, const char* initial, int max_len);
