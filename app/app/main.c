#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <sys/ioctl.h>
#include <sys/stat.h>
#include <orbis/libkernel.h>
#include <orbis/Sysmodule.h>
#include <orbis/SystemService.h>
#include <signal.h>
#include "gui.h"

int maybe_load_tun(void);
int tun_driver_current(void);
int init_daemon(void);
void redirect_console(void);
int start_daemon(void);
int jailbreak(void);
int stop_daemon(void); /* 0 = no daemon left, -1 = process still present */
void daemon_thread(void);
int my_popen(void** buf, size_t* sz, int argc, ...);
void trace_log(const char* fmt, ...);
void diag_probe(int* tun, int* overlay, int* pid, int* alive);
void netctl_check(const char* hamachi_address);
static int session_probe_ok(void);
static int wait_logged_in(void);

int ldr_main(int argc, const char** argv);
void heap_lock_init(void); /* heap_lock.c */

char* error_string(void*, size_t);
int errcmp(const char*, const char*);

/* Index of the selected network, saved so that reopening the app puts the
   cursor back on the same network. */
#define NETID_FILE "/user/home/hamachi/last_netid"

static int load_saved_netid(void)
{
    int fd = open(NETID_FILE, O_RDONLY);
    if(fd < 0)
        return 0;
    int v = 0;
    if(read(fd, &v, sizeof(v)) != (ssize_t)sizeof(v) || v < 0)
        v = 0;
    close(fd);
    return v;
}

static void save_netid(int v)
{
    if(v < 0)
        return;
    int fd = open(NETID_FILE, O_WRONLY | O_CREAT | O_TRUNC, 0666);
    if(fd < 0)
        return;
    write(fd, &v, sizeof(v));
    close(fd);
}

void netpass_set(const char* net, const char* pass);
void netpass_remove(const char* net);

/* "Remember password" ticked: save it; not ticked: forget any password
   saved earlier for this network. */
static void store_password_choice(const char* net, const char* pass, int remember)
{
    if(remember)
        netpass_set(net, pass);
    else
        netpass_remove(net);
}

char* concat3(const char* s1, const char* s2, const char* s3)
{
    size_t sz1 = strlen(s1);
    size_t sz2 = strlen(s2);
    size_t sz3 = strlen(s3);
    char* buf = malloc(sz1 + sz2 + sz3 + 1);
    strcpy(buf, s1);
    strcpy(buf + sz1, s2);
    strcpy(buf + sz1 + sz2, s3);
    return buf;
}

/* start_daemon() result when an older daemon process survived SIGKILL (it is
   stuck in the kernel): only a console restart removes it. */
#define DAEMON_STUCK 3
static const char daemon_stuck_msg[] =
    "Hamachi is stuck and cannot be stopped\n\n"
    "Restart the PS4, then open Hamachi again.";

/* The kernel driver of an update only replaces the running one at the next
   boot: until then the driver of the previous version runs, and its daemon
   may still be running in the background. */
static const char driver_outdated_msg[] =
    "Restart the PS4 to finish the update\n\n"
    "Hamachi was updated, but the PS4 runs the previous version until it restarts.";

static const char login_failed_msg[] =
    "Could not log in\n\n"
    "Hamachi could not reach its servers. Check the network, then open the app again.";

static const char start_failed_msg[] =
    "Hamachi could not start\n\n"
    "Press the PS button and close the app, then open it again.";

/* Daemon start for Restart, and for Stop then Start, same sequence as
   at app startup: load the tun driver, launch the daemon, wait for its
   session. Returns NULL on success, or the message to show. The GUI must
   be initialized. */
static const char* bringup_daemon(void)
{
    int d_st = start_daemon();
    if(d_st == DAEMON_STUCK)
        return daemon_stuck_msg;
    if(d_st > 0)
        return start_failed_msg;
    if(wait_logged_in())
        return NULL;
    return login_failed_msg;
}

/* Restart the daemon; or stop it, then start it again once X is
   pressed: the app does not exit by itself, since the system reports an
   exit() as "an error has occurred". */
static void restart_daemon(int wait_for_x)
{
    gui_show_status_message(wait_for_x ? "Stopping Hamachi..." : "Restarting Hamachi...");
    if(stop_daemon() != 0)
    {
        /* The process survived SIGTERM and SIGKILL. Its overlay is still
           mounted, so nothing may be launched over it. */
        trace_log("gui: daemon stop failed, process still present");
        gui_show_error_dialog("Hamachi did not stop\n\nPress the PS button and close the app, then try again. Restart the PS4 if it happens again.");
        return;
    }
    sceKernelUsleep(500000);
    if(wait_for_x)
    {
        gui_show_stopped();
        gui_show_status_message("Starting Hamachi...");
    }
    const char* err = bringup_daemon();
    if(err)
        gui_show_error_dialog(err);
}

/* The keyboard, starting from the current nickname, then
   `hamachi set-nick`. Once it answers ok, the new nickname is shown at
   once: the server confirms it a moment later, and until then the status
   still gives the old one. */
static void change_nickname(struct hm_identity* me)
{
    char* nick = gui_ask_text("Change nickname", me->nick, sizeof(me->nick) - 1);
    if(!nick)
        return;
    if(strcmp(nick, me->nick))
    {
        char* msg = concat3("Changing nickname to ", nick, "...");
        gui_show_status_message(msg);
        free(msg);
        void* out = 0;
        size_t sz = 0;
        my_popen(&out, &sz, 3, "hamachi", "set-nick", nick);
        char* errs = error_string(out, sz);
        if(errs)
        {
            gui_show_error_dialog(errs);
            free(errs);
        }
        else
        {
            snprintf(me->nick, sizeof(me->nick), "%s", nick);
            gui_set_identity(me);
        }
    }
    free(nick);
}

uint32_t get_fw_version(void);

/* Copies the end of daemon.log into dst (at most dstsz - 2 bytes). */
static void read_log_tail(char* dst, size_t dstsz)
{
    dst[0] = 0;
    int fd = open("/user/home/hamachi/daemon.log", O_RDONLY);
    if(fd < 0)
        return;
    off_t sz = lseek(fd, 0, SEEK_END);
    if(sz > 0)
    {
        size_t want = ((size_t)sz > dstsz - 2) ? dstsz - 2 : (size_t)sz;
        lseek(fd, sz - (off_t)want, SEEK_SET);
        ssize_t got = read(fd, dst, want);
        if(got <= 0)
        {
            close(fd);
            dst[0] = 0;
            return;
        }
        dst[got] = 0;
        /* Drop a possible partial first line. */
        char* nl = strchr(dst, '\n');
        if(nl && nl != dst)
            memmove(dst, nl + 1, strlen(nl + 1) + 1);
    }
    close(fd);
}

/* Safe mode, enabled by creating /user/home/hamachi/safemode over FTP.
   Nothing is loaded or started: the screen shows the firmware, the state
   of /dev/tun, the overlay and the daemon, and the end of daemon.log. Used
   to diagnose a build that no longer starts. */
static void run_safe_mode(void)
{
    int tun = 0, ovl = 0, dpid = 0, alive = 0;
    diag_probe(&tun, &ovl, &dpid, &alive);
    char logtail[450]; /* the last lines, in letters that stay readable */
    read_log_tail(logtail, sizeof(logtail));
    static char buf[2048 + sizeof(logtail)];
    int ver = get_fw_version() >> 16;
    snprintf(buf, sizeof(buf),
             "Safe mode: nothing is loaded or started\n\n"
             "To exit: delete /user/home/hamachi/safemode via FTP.\n"
             "Firmware: %x.%02x\n"
             "/dev/tun: %s\n"
             "Overlay: %s\n"
             "Daemon pid: %d (%s)\n\n"
             "--- daemon.log (tail) ---\n%s",
             ver >> 8, ver & 255,
             tun ? "present" : "absent (kernel payload not loaded)",
             ovl ? "mounted (left by a daemon that did not stop)" : "down",
             dpid, dpid ? (alive ? "alive" : "dead (stale pid file)") : "no pid file",
             logtail[0] ? logtail : "(empty)");
    gui_init();
    gui_show_error_screen(buf); //noreturn
}

/* Firmwares with a kernel payload in tun/tunldr.c. */
static const int supported_fw[] = {
    0x105, 0x106, 0x107, 0x150, 0x151, 0x152, 0x160, 0x161, 0x162, 0x170,
    0x171, 0x172, 0x174, 0x175, 0x176, 0x200, 0x201, 0x202, 0x203, 0x204,
    0x250, 0x251, 0x255, 0x257, 0x300, 0x310, 0x311, 0x315, 0x350, 0x355,
    0x370, 0x400, 0x401, 0x405, 0x406, 0x407, 0x450, 0x455, 0x470, 0x471,
    0x472, 0x474, 0x500, 0x501, 0x503, 0x505, 0x550, 0x553, 0x555, 0x556,
    0x600, 0x602, 0x620, 0x650, 0x651, 0x670, 0x671, 0x672, 0x700, 0x701,
    0x702, 0x750, 0x751, 0x755, 0x800, 0x801, 0x803, 0x850, 0x852, 0x900,
    0x903, 0x904, 0x950, 0x951, 0x960, 0x1000, 0x1001, 0x1050, 0x1070, 0x1071,
    0x1100, 0x1102, 0x1150, 0x1152, 0x1200, 0x1202, 0x1250, 0x1252, 0x1300, 0x1302,
    0x1304, 0x1350, 0x1352, 0x1400, 0x1402, 0x1404,
};

void check_is_sw_version_supported(void)
{
    int ver = get_fw_version() >> 16;
    size_t n = sizeof(supported_fw) / sizeof(supported_fw[0]);
    for(size_t i = 0; i < n; i++)
        if(supported_fw[i] == ver)
            return;
    char errormsg[1024];
    int len = snprintf(errormsg, sizeof(errormsg),
                       "Your firmware version (%x.%02x) is not supported\n\nSupported versions:", ver >> 8, ver & 255);
    for(size_t i = 0; i < n && len > 0 && len < (int)sizeof(errormsg); i++)
        len += snprintf(errormsg + len, sizeof(errormsg) - len, "%s%x.%02x", i % 12 ? ", " : "\n",
                        supported_fw[i] >> 8, supported_fw[i] & 255);
    gui_init();
    gui_show_error_screen(errormsg);
}

/* Runs `hamachi login`: "Already logged in" or a final ". ok" means the
   session is up. If the engine is offline, the same command asks it to
   log in again. */
static int session_probe_ok(void)
{
    void* buf = 0;
    size_t sz = 0;
    my_popen(&buf, &sz, 2, "hamachi", "login");
    int ok = 0;
    if(buf && sz)
    {
        char* s = (char*)malloc(sz + 1);
        if(s)
        {
            memcpy(s, buf, sz);
            s[sz] = 0;
            ok = (strstr(s, "Already logged in") != NULL)
                 || (sz >= 5 && !strcmp(s + sz - 5, ". ok\n"));
            if(!ok)
            {
                /* First line of the answer, printable characters only. */
                char brief[64];
                int i;
                for(i = 0; i < 62 && s[i] && s[i] != '\n'; i++)
                    brief[i] = (s[i] >= ' ' && s[i] < 127) ? s[i] : '.';
                brief[i] = 0;
                trace_log("gui: probe not ok, login said: '%s'", brief);
            }
            free(s);
        }
    }
    free(buf);
    return ok;
}

/* Asks for the session until it is up, for up to 5 minutes: the engine
   waits about 90 s between its own reconnection attempts. `hamachi login`
   waits for the session itself (up to 20 s, ldr/glue.c), so the pause only
   counts when it fails at once. It is short at first, since a daemon just
   launched takes a moment to listen, then long: without a network, every
   login fails at once. */
#define LOGIN_LIMIT_S 300
#define LOGIN_START_S 10
#define LOGIN_START_PAUSE_US 500000
#define LOGIN_PAUSE_US 5000000

static int wait_logged_in(void)
{
    uint64_t start = sceKernelGetProcessTime();
    gui_show_status_message("Logging in...");
    for(;;)
    {
        int ok = session_probe_ok();
        double seconds = (sceKernelGetProcessTime() - start) / 1e6;
        if(ok || seconds > LOGIN_LIMIT_S)
        {
            trace_log("gui: %s after %.1f s", ok ? "session up" : "no session", seconds);
            return ok;
        }
        sceKernelUsleep(seconds < LOGIN_START_S ? LOGIN_START_PAUSE_US : LOGIN_PAUSE_US);
    }
}

int main(int argc, const char** argv)
{
    heap_lock_init();
    if(argc >= 2 && !strcmp(argv[1], "--daemon"))
    {
        /* Daemon process. Nothing is traced and no signal handler is set
           before libSceNet is loaded and init_daemon() has escaped the
           sandbox: before that, the trace file cannot be written. */
        int net_rc = sceSysmoduleLoadModuleInternal(0x8000001c); //libSceNet.sprx
        /* A failure here is only traced. Exiting would leave the HOME00179
           slot held as a crashed app: the next launchApp then fails with
           0x8094000c and the GUI cannot start the daemon any more. */
        int jb = init_daemon();
        trace_log("daemon: eboot entered, libSceNet rc=0x%x", net_rc);
        trace_log("daemon: init_daemon = %d", jb);
        maybe_load_tun();
        trace_log("daemon: maybe_load_tun done");
        daemon_thread();
        return 0;
    }
    /* GUI process. A `hamachi` command run by my_popen writes to the
       daemon's socket; if the daemon dies meanwhile, SIGPIPE must not kill
       the GUI. */
    signal(SIGPIPE, SIG_IGN);
    sceSysmoduleLoadModule(0x96); //libSceImeDialog.sprx
    gui_preinit();
    check_is_sw_version_supported();
    /* The safemode flag and daemon.log are outside the app sandbox. */
    if(jailbreak())
    {
        gui_init();
        gui_show_error_screen("Privilege escalation failed\n\nRun the jailbreak again, then open Hamachi."); //noreturn
    }
    struct stat safe_st;
    if(!stat("/user/home/hamachi/safemode", &safe_st))
        run_safe_mode(); //noreturn
    redirect_console();
    /* start_daemon() loads the kernel payload and mounts the overlay: the
       screen says that the app is starting instead of staying black. */
    gui_init();
    gui_show_status_message("Starting...");
    if(!tun_driver_current())
    {
        /* Nothing of the previous version keeps running: its daemon is
           stopped, and none is started over its driver. */
        int stopped = stop_daemon();
        trace_log("gui: the kernel driver is not this version's, daemon stop = %d", stopped);
        gui_show_error_screen(driver_outdated_msg); //noreturn
    }
    int d_st = start_daemon();
    trace_log("gui: start_daemon = %d", d_st);
    if(d_st > 0)
    {
        trace_log("gui: could not start the daemon");
        gui_show_error_screen(d_st == DAEMON_STUCK ? daemon_stuck_msg : start_failed_msg); //noreturn
    }
    void* buf = 0;
    size_t sz = 0;
    char* errs;
    if(!wait_logged_in())
        gui_show_error_screen(login_failed_msg); //noreturn
    buf = 0;
    sz = 0;
    int action, netid = load_saved_netid(), saved_netid = netid;
    /* Shown when the list cannot be allocated. */
    static const struct hm_list no_networks;
    struct hm_identity me;
    memset(&me, 0, sizeof(me));
    for(;;)
    {
        /* Read until the engine has logged in: before that, the status has
           no client id. */
        if(!me.id[0])
        {
            hm_identity_fetch(&me);
            gui_set_identity(&me);
        }
        netctl_check(me.address);
        /* Fetched again after every action, and on a timer while the
           list is shown (GUI_REFRESH, see gui_list.c): right after a daemon
           start it can stay empty until the engine has synchronised its
           networks, and the member states change. */
        struct hm_list* list = hm_list_fetch();
        const struct hm_list* shown = list ? list : &no_networks;
        if(netid >= shown->count)
            netid = (shown->count > 0 ? shown->count - 1 : 0);
        gui_show_network_list(shown, &netid, &action);
        if(netid != saved_netid)
        {
            save_netid(netid);
            saved_netid = netid;
        }
        /* The actions on a network are only offered when there is one. */
        const struct hm_network* net = shown->count ? &shown->nets[netid] : NULL;
        if(action == GUI_CREATE)
        {
            char* login;
            char* password;
            int remember;
            gui_login("Create network", &login, &password, &remember);
            if(login && password)
            {
                char* msg = concat3("Creating ", login, "...");
                gui_show_status_message(msg);
                free(msg);
                my_popen(&buf, &sz, 4, "hamachi", "create", login, password);
                errs = error_string(buf, sz);
                buf = 0;
                sz = 0;
                if(!errs)
                    store_password_choice(login, password, remember);
                free(login);
                free(password);
                if(errs)
                {
                    gui_show_error_dialog(errs);
                    free(errs);
                    goto action_fail;
                }
                sceKernelUsleep(1000000);
            }
        }
        else if(action == GUI_JOIN)
        {
            char* login;
            char* password;
            int remember;
            gui_login("Join network", &login, &password, &remember);
            if(login && password)
            {
                char* msg = concat3("Joining ", login, "...");
                gui_show_status_message(msg);
                free(msg);
                my_popen(&buf, &sz, 4, "hamachi", "join", login, password);
                errs = error_string(buf, sz);
                buf = 0;
                sz = 0;
                if(!errs)
                    store_password_choice(login, password, remember);
                free(login);
                free(password);
                if(errs)
                {
                    gui_show_error_dialog(errs);
                    free(errs);
                    goto action_fail;
                }
                sceKernelUsleep(1000000);
            }
        }
        else if(action == GUI_STOP_DAEMON) // start it again on X
        {
            restart_daemon(1);
            gui_set_identity(&me); // hidden while it was stopped
        }
        else if(action == GUI_RESTART_DAEMON)
            restart_daemon(0);
        else if(action == GUI_SET_NICK)
            change_nickname(&me);
        else if(action == GUI_TOGGLE_ONLINE && net)
        {
            /* Disconnecting keeps the membership: the network stays in the
               list and can be connected again. */
            char* msg = concat3(net->online ? "Disconnecting from " : "Connecting to ", net->name, "...");
            gui_show_status_message(msg);
            free(msg);
            my_popen(&buf, &sz, 3, "hamachi", net->online ? "go-offline" : "go-online", net->id);
            errs = error_string(buf, sz);
            buf = 0;
            sz = 0;
            if(errs)
            {
                gui_show_error_dialog(errs);
                free(errs);
                goto action_fail;
            }
            sceKernelUsleep(1000000);
        }
        else if(action == GUI_LEAVE && net)
        {
            char* msg;
            msg = concat3("Do you want to leave ", net->name, "?");
            int ans = gui_show_question(msg, NULL, "Leave");
            free(msg);
            if(!ans)
                goto action_fail;
            msg = concat3("Leaving ", net->name, "...");
            gui_show_status_message(msg);
            free(msg);
            my_popen(&buf, &sz, 3, "hamachi", "leave", net->id);
            errs = error_string(buf, sz);
            buf = 0;
            sz = 0;
            if(errs && !errcmp(errs, ". failed, denied\n"))
            {
                free(errs);
                msg = concat3("You are the owner of ", net->name, ". Delete network?");
                int ans = gui_show_question(msg, NULL, "Delete");
                free(msg);
                if(!ans)
                    goto action_fail;
                msg = concat3("Deleting ", net->name, "...");
                gui_show_status_message(msg);
                free(msg);
                my_popen(&buf, &sz, 3, "hamachi", "delete", net->id);
                errs = error_string(buf, sz);
                buf = 0;
                sz = 0;
            }
            if(errs)
            {
                gui_show_error_dialog(errs);
                free(errs);
                goto action_fail;
            }
            netpass_remove(net->id);
            sceKernelUsleep(1000000);
        }
    action_fail:
        hm_list_free(list);
    }
}
