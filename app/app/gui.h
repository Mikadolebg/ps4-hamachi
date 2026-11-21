#pragma once

#include "netlist.h"

#ifdef __cplusplus
extern "C" {
#endif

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

void gui_preinit(void);
void gui_init(void);
void gui_show_error_screen(const char*);
void gui_show_error_dialog(const char*);
void gui_show_notification(const char*);
void gui_show_status_message(const char*);
void gui_show_network_list(const struct hm_list*, int* cur_net, int* action);
int gui_show_question(const char*);
void gui_login(const char*, char**, char**, int* remember);
/* Shown in the title bar of the network screen. */
void gui_set_identity(const struct hm_identity*);
/* One line typed on the system keyboard, starting from initial. NULL when
   cancelled or left empty; the caller frees the text. */
char* gui_ask_text(const char* title, const char* initial, int max_len);

#ifdef __cplusplus
}
#endif
