#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <stdarg.h>
#include <stdint.h>
#include <sys/types.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <netinet/in.h>
#include <signal.h>
#include <errno.h>
#include <time.h>
#include <orbis/libkernel.h>

/* /dev/tun descriptor held for the whole life of the daemon process, -1
   until daemon_thread() opens it (and always -1 in the GUI process). The
   loader serves the engine's open("/dev/net/tun") with a dup() of it
   (ldr/glue.c impl_open64), so engine restarts keep the same interface. */
int g_tun_hold_fd = -1;

#include "../../tun/tun_ioctl.h"
/* Raw ioctl syscall (FreeBSD amd64: 54), like nmount/unmount in
   daemon_start.c. */
asm("ps4_ioctl:\nmov $54, %eax\nsyscall\nret");
int ps4_ioctl(int fd, unsigned long req, void* arg);

/* Stop protocol. stop_daemon() in the GUI creates CLEAN_STOP_FLAG, then
   sends SIGTERM: the handler arms the driver's full teardown and exits.
   Without the flag the handler exits at once. At power-off the system
   suspends the daemon, then kills it: no handler runs, and the driver only
   detaches the interface (no blocking call in the power-off sequence).

   death_trace receives one byte per handler step (S signal, F flag seen,
   I ioctl done, X exiting), to locate a stop that hangs. It is emptied at
   a daemon start once it exceeds DEATH_TRACE_MAX bytes. */
#define CLEAN_STOP_FLAG "/user/home/hamachi/.cleanstop"
#define DEATH_TRACE     "/user/home/hamachi/death_trace"
#define DEATH_TRACE_MAX 65536

static int g_death_fd = -1;

static void death_mark(char c)
{
    if(g_death_fd >= 0)
        write(g_death_fd, &c, 1);
}

static void daemon_sigterm(int sig)
{
    (void)sig;
    death_mark('S');
    if(g_tun_hold_fd >= 0 && access(CLEAN_STOP_FLAG, 0 /* F_OK */) == 0)
    {
        death_mark('F');
        int unused = 0;
        ps4_ioctl(g_tun_hold_fd, TUN_IOC_ARM_TEARDOWN, &unused);
        death_mark('I');
    }
    death_mark('X');
    _exit(0);
}

int jailbreak(void);
int my_fork(void);
void my_exit(int);
int ldr_main(int argc, const char** argv);
void trace_log(const char* fmt, ...);

void vexecute(int argc, va_list va)
{
    const char* argv[argc + 4];
    argv[0] = "./ldr";
    argv[1] = "/mnt/sandbox/BREW00179_000/app0/hamachid";
    argv[2] = "/mnt/sandbox/BREW00179_000/app0/cpp.elf";
    for(int i = 0; i < argc; i++)
        argv[i + 3] = va_arg(va, const char*);
    argv[argc + 3] = 0;
    my_exit(ldr_main(argc + 3, argv));
}

void execute(int argc, ...)
{
    va_list va;
    va_start(va, argc);
    vexecute(argc, va);
    va_end(va);
}

/* The console's clock_gettime is libkernel's, with FreeBSD's clock numbers;
   the OpenOrbis headers give CLOCK_MONOTONIC Linux's, 1, which is FreeBSD's
   CLOCK_VIRTUAL: the CPU time of the process, nearly still while it
   waits. */
#define KERNEL_CLOCK_MONOTONIC 4

static long long now_ms(void)
{
    struct timespec now = {0, 0};
    clock_gettime(KERNEL_CLOCK_MONOTONIC, &now);
    return (long long)now.tv_sec * 1000 + now.tv_nsec / 1000000;
}

void daemon_thread(void)
{
    /* The pid file comes first: start_daemon() waits for it to know that
       the launch worked. */
    int pid_file = open("/mnt/daemons/HOME00179/pid", O_WRONLY|O_CREAT, 0777);
    if(pid_file >= 0)
    {
        pid_t p = getpid();
        write(pid_file, &p, sizeof(p));
        close(pid_file);
        trace_log("daemon: pid file written (pid=%d)", (int)p);
    }
    else
        trace_log("daemon: could not write the pid file, errno=%d", errno);
    signal(SIGTERM, daemon_sigterm);
    signal(SIGINT, daemon_sigterm);
    g_death_fd = open(DEATH_TRACE, O_WRONLY | O_CREAT | O_APPEND, 0666);
    if(g_death_fd >= 0)
    {
        if(lseek(g_death_fd, 0, SEEK_END) > DEATH_TRACE_MAX)
            ftruncate(g_death_fd, 0);
        char hdr[64];
        int n = snprintf(hdr, sizeof(hdr), "\n-- daemon pid %d --\n", (int)getpid());
        write(g_death_fd, hdr, n);
    }
    /* ldr_main() also ignores SIGPIPE at every engine start; doing it here
       covers the window before the first start. */
    signal(SIGPIPE, SIG_IGN);
    /* The engine runs in a setjmp/longjmp restart loop and each exit closes
       all its descriptors. Holding /dev/tun here keeps the kernel interface
       (and its configuration) across engine restarts; the driver tears it
       down once, when this process dies. */
    int tun_hold = open("/dev/tun", O_RDWR);
    if(tun_hold < 0)
        trace_log("daemon: could not open /dev/tun, errno=%d", errno);
    else
    {
        trace_log("daemon: holding /dev/tun fd=%d", tun_hold);
        g_tun_hold_fd = tun_hold;
    }
    /* An engine that exits at once (server unreachable, bad state...) must
       not keep a CPU core busy while a game runs: wait 1 s before a
       restart, doubling up to 10 s while the engine keeps failing, back to
       1 s once it has run for a minute. */
    int backoff_us = 1000000;
    long long last_start_ms = -1;
    int respawns = 0;
    for(;;)
    {
        unlink("/user/home/hamachi/var/run/logmein-hamachi/hamachid.lock");
        long long start_ms = now_ms();
        if(last_start_ms >= 0 && start_ms - last_start_ms > 60000)
            backoff_us = 1000000;
        else if(last_start_ms >= 0)
            backoff_us *= 2;
        if(backoff_us > 10000000)
            backoff_us = 10000000;
        last_start_ms = start_ms;
        if(++respawns <= 5 || (respawns % 10) == 0)
            trace_log("daemon: engine respawn #%d (backoff=%dms)", respawns, backoff_us / 1000);
        int p = my_fork();
        if(!p)
            execute(1, "hamachid");
        sceKernelUsleep(backoff_us);
    }
}

extern int is_in_popen;
ssize_t popen_get(void**, size_t*);

void my_popen(void** ptr, size_t* sz, int argc, ...)
{
    if(*ptr || *sz)
        abort();
    va_list va;
    va_start(va, argc);
    is_in_popen = 1;
    pid_t p = my_fork();
    if(!p)
    {
        vexecute(argc, va);
    }
    va_end(va);
    popen_get(ptr, sz);
}

void redirect_console(void)
{
    int cnsl = open("/dev/console", O_RDWR);
    if(cnsl < 0)
        return;
    dup2(cnsl, 0);
    dup2(cnsl, 1);
    dup2(cnsl, 2);
    if(cnsl > 2)
        close(cnsl);
}

int init_daemon(void)
{
    if(jailbreak())
        return -1;
    redirect_console();
    return 0;
}
