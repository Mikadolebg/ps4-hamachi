#include "libjbc/utils.h"
#include <errno.h>

/* libjbc's defs.h and the toolchain's system headers define pid_t
   differently, so this file does not include unistd.h/fcntl.h/sys/stat.h:
   the functions are declared below and flags are written as literals. */
void load_tun_tsr(int);
int open(const char*, int);
int close(int);
int kill(int, int);
long read(int, void*, unsigned long);
int access(const char*, int);
void trace_log(const char* fmt, ...);

uint32_t get_fw_version(void);

static void do_maybe_load_tun(void* p_status)
{
    int* status = p_status;
    *status = 0;
    /* access() rather than open(): opening /dev/tun creates a whole tun
       interface in the driver, and closing it runs the teardown. */
    if(!access("/dev/tun", 0 /* F_OK */))
        return;
    /* First start since boot: load the kernel payload for this firmware.
       It runs in this thread: if it never returns, the trace ends on the
       first line. */
    trace_log("tun: loading the kernel payload");
    load_tun_tsr(get_fw_version() >> 16);
    trace_log("tun: kernel payload returned, /dev/tun %s",
              access("/dev/tun", 0 /* F_OK */) ? "missing" : "present");
}

int maybe_load_tun(void)
{
    int status;
    jbc_run_as_root(do_maybe_load_tun, &status, CWD_RESET);
    return status;
}

/* Safe-mode diagnostics (see main.c), read-only: whether /dev/tun exists,
   whether the overlay is mounted (same test as start_daemon: NPXS21000
   visible under /mnt/daemons), and the pid of the daemon from its pid file
   with kill(pid, 0), where EPERM also means alive (as in daemon_start.c). */
void diag_probe(int* tun, int* overlay, int* pid, int* alive)
{
    *tun = !access("/dev/tun", 0 /* F_OK */);
    *overlay = !access("/mnt/daemons/NPXS21000", 0 /* F_OK */);
    *pid = *alive = 0;
    int fd = open("/mnt/daemons/HOME00179/pid", 0 /* O_RDONLY */);
    if(fd < 0)
        return;
    int pp = 0;
    if(read(fd, &pp, 4) == 4 && pp > 0)
    {
        *pid = pp;
        *alive = kill(pp, 0) == 0 || errno == EPERM;
    }
    close(fd);
}
