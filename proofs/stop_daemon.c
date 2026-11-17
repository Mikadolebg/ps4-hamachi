/* CBMC proof harness: app/app/daemon_start.c stop_daemon().
   The process table is an adversary: every kill(pid, 0) probe may answer
   "alive", "gone" (ESRCH) or "exists, not signalable" (EPERM), in any
   order; the pid file may be missing, short or valid; the flag file may
   fail to be created. For ALL those behaviours:
     - overlay teardown is attempted and the pid file removed only after the
       latest probe saw no process (or when there is no pid at all);
     - stop_daemon returns -1 exactly when the process was still visible,
       and then touched neither the overlay nor the pid file;
     - no memory error. */
#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <stdarg.h>
#include <string.h>
#include <unistd.h>

#define asm(...)
#define kill fake_kill
#define open fake_open
#define read fake_read
#define close fake_close
#define unlink fake_unlink
#define access fake_access
int fake_kill(pid_t pid, int sig);
int fake_open(const char* path, int flags, ...);
ssize_t fake_read(int fd, void* buf, size_t n);
int fake_close(int fd);
int fake_unlink(const char* path);
int fake_access(const char* path, int mode);

#include "../app/app/daemon_start.c"

#undef kill
#undef open
#undef read
#undef close
#undef unlink
#undef access

int nondet_int(void);
unsigned char nondet_uchar(void);
static int process_visible;    /* what the latest probe answered */
static int probed;             /* at least one probe happened */
static int teardowns, pid_unlinks;

int fake_kill(pid_t pid, int sig)
{
    (void)pid;
    int answer = nondet_int();
    __CPROVER_assume(answer >= 0 && answer <= 2);
    if(sig == 0)
    {
        probed = 1;
        process_visible = (answer != 1);
    }
    if(answer == 0)
        return 0;
    errno = (answer == 1) ? ESRCH : EPERM;
    return -1;
}

static int pid_fd_open;
int fake_open(const char* path, int flags, ...)
{
    (void)flags;
    if(!strcmp(path, "/mnt/daemons/" DAEMON_ID "/pid"))
    {
        if(nondet_int())
            return -1;
        pid_fd_open = 1;
        return 3;
    }
    return nondet_int() ? 4 : -1;   /* flag file */
}

ssize_t fake_read(int fd, void* buf, size_t n)
{
    __CPROVER_assert(fd == 3 && pid_fd_open, "reads only the open pid file");
    int got = nondet_int();
    __CPROVER_assume(got >= 0 && (size_t)got <= n);
    for(int i = 0; i < got; i++)
        ((unsigned char*)buf)[i] = nondet_uchar();
    return got;
}

int fake_close(int fd) { if(fd == 3) pid_fd_open = 0; return 0; }

int fake_unlink(const char* path)
{
    if(!strcmp(path, "/mnt/daemons/" DAEMON_ID "/pid"))
    {
        __CPROVER_assert(!probed || !process_visible, "pid removed only once the process is gone");
        pid_unlinks++;
    }
    return 0;
}

int fake_access(const char* path, int mode)
{
    (void)mode;
    if(!strcmp(path, "/mnt/daemons/NPXS21000"))
    {
        __CPROVER_assert(!probed || !process_visible, "overlay checked only once the process is gone");
        teardowns++;
    }
    return -1;
}
int sceKernelUsleep(unsigned int us) { (void)us; return 0; }
int maybe_load_tun(void) { return 0; }
void trace_log(const char* fmt, ...) { (void)fmt; }
int nmount(const struct iovec* iov, unsigned int n, int flags) { (void)iov; (void)n; (void)flags; return 0; }
int unmount(const char* path, int flags) { (void)path; (void)flags; return 0; }
int sceSystemServiceLaunchApp(const char* id, const char** argv, LncAppParam* p) { (void)id; (void)argv; (void)p; return 0; }

int main(void)
{
    int rc = stop_daemon();
    __CPROVER_assert(rc == 0 || rc == -1, "statut connu");
    if(rc == -1)
        __CPROVER_assert(probed && process_visible && teardowns == 0 && pid_unlinks == 0,
                         "failure => process visible, nothing unmounted, pid kept");
    else
        __CPROVER_assert(teardowns == 1 && (!probed || !process_visible),
                         "success => one overlay teardown attempt, after the process is gone");
    return 0;
}
