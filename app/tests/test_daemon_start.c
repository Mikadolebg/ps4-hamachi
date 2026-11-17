/* Host tests for app/app/daemon_start.c (Linux/WSL), from the repo root:
     gcc -g -O1 -Wall -fsanitize=address,undefined -I app/tests/fake_include \
         -o /tmp/tds app/tests/test_daemon_start.c && /tmp/tds
   The real file is compiled with its system calls redirected to scripted
   fakes, so the stop/teardown/launch decisions can be replayed. */
#include <alloca.h>
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/uio.h>
#include <unistd.h>

#define asm(...)                 /* drop the raw nmount/unmount syscall stubs */
#define kill fake_kill
#define open fake_open
#define unlink fake_unlink
#define access fake_access
#define opendir fake_opendir
#define readdir fake_readdir
#define closedir fake_closedir
#define mkdir fake_mkdir
#define stat(path, st) fake_stat(path, st)
int fake_kill(pid_t pid, int sig);
int fake_open(const char* path, int flags, ...);
int fake_unlink(const char* path);
int fake_access(const char* path, int mode);
DIR* fake_opendir(const char* path);
struct dirent* fake_readdir(DIR* dir);
int fake_closedir(DIR* dir);
int fake_mkdir(const char* path, mode_t mode);
int fake_stat(const char* path, struct stat* st);

#include "../app/daemon_start.c"

#undef kill
#undef open
#undef unlink
#undef access
#undef opendir
#undef readdir
#undef closedir
#undef mkdir
#undef stat
#undef asm

/* ---- scripted world ---------------------------------------------------- */

enum { DIES_ON_TERM, DIES_ON_KILL, IMMORTAL, IMMORTAL_EPERM };
static struct
{
    int has_pid_file;
    int behaviour;
    int alive;
    int flag_open_fails;
    int overlay_up;              /* answer for access("/mnt/daemons/NPXS21000") */
    const char** cover_children; /* entries of /system/vsh/app, NULL-terminated */
    int child_rc;                /* unmount result for every cover child */
    int daemon_up_to_date;
    int tun_checks, overlay_checks, launch_calls, cover_unmounts;
    int pid_unlinked, flag_created, flag_removed;
    char pid_path[64];
} w;

static const pid_t DAEMON_PID = 4242;

static void reset_world(void)
{
    memset(&w, 0, sizeof(w));
    w.alive = 1;
    snprintf(w.pid_path, sizeof(w.pid_path), "/tmp/tds-pid-%d", (int)getpid());
    int fd = open(w.pid_path, O_WRONLY | O_CREAT | O_TRUNC, 0600);
    write(fd, &DAEMON_PID, sizeof(DAEMON_PID));
    close(fd);
}

int fake_kill(pid_t pid, int sig)
{
    if(pid != DAEMON_PID || !w.alive)
    {
        errno = ESRCH;
        return -1;
    }
    if(sig == SIGTERM && w.behaviour == DIES_ON_TERM)
        w.alive = 0;
    if(sig == SIGKILL && (w.behaviour == DIES_ON_TERM || w.behaviour == DIES_ON_KILL))
        w.alive = 0;
    if(sig == 0 && w.behaviour == IMMORTAL_EPERM)
    {
        errno = EPERM;
        return -1;
    }
    return 0;
}

int fake_open(const char* path, int flags, ...)
{
    if(!strcmp(path, "/mnt/daemons/" DAEMON_ID "/pid"))
        return w.has_pid_file ? open(w.pid_path, O_RDONLY) : (errno = ENOENT, -1);
    if(!strcmp(path, CLEAN_STOP_FLAG))
    {
        if(w.flag_open_fails)
        {
            errno = EROFS;
            return -1;
        }
        w.flag_created++;
        return open("/dev/null", O_WRONLY);
    }
    if(!strncmp(path, "/dev/", 5) || !strncmp(path, "/mnt/", 5))
    {
        errno = ENOENT;
        return -1;
    }
    if(flags & O_CREAT)
    {
        va_list ap;
        va_start(ap, flags);
        int mode = va_arg(ap, int);
        va_end(ap);
        return open(path, flags, mode);
    }
    return open(path, flags);
}

int fake_unlink(const char* path)
{
    if(!strcmp(path, "/mnt/daemons/" DAEMON_ID "/pid"))
        w.pid_unlinked++;
    else if(!strcmp(path, CLEAN_STOP_FLAG))
        w.flag_removed++;
    else if(!strncmp(path, "/tmp/", 5))
        return unlink(path);
    return 0;
}

int fake_access(const char* path, int mode)
{
    (void)mode;
    if(!strcmp(path, "/mnt/daemons/NPXS21000"))
    {
        w.overlay_checks++;
        return w.overlay_up ? 0 : -1;
    }
    return -1;
}

int fake_stat(const char* path, struct stat* st)
{
    if(w.daemon_up_to_date && !strcmp(path, "/mnt/daemons/" DAEMON_ID "/eboot.bin"))
        st->st_mtime = 2;
    else if(w.daemon_up_to_date && !strcmp(path, "/user/app/" APP_ID "/app.pkg"))
        st->st_mtime = 1;
    else
    {
        errno = ENOENT;
        return -1;
    }
    return 0;
}

static struct dirent fake_entry;
static int fake_index;

DIR* fake_opendir(const char* path)
{
    if(!strcmp(path, "/system/vsh/app") && w.cover_children)
    {
        fake_index = 0;
        return (DIR*)&fake_index;
    }
    return 0;
}

struct dirent* fake_readdir(DIR* dir)
{
    (void)dir;
    const char* name = w.cover_children[fake_index];
    if(!name)
        return 0;
    fake_index++;
    snprintf(fake_entry.d_name, sizeof(fake_entry.d_name), "%s", name);
    return &fake_entry;
}

int fake_closedir(DIR* dir) { (void)dir; return 0; }
int fake_mkdir(const char* path, mode_t mode) { (void)path; (void)mode; return 0; }
int sceKernelUsleep(unsigned int us) { (void)us; return 0; }
int maybe_load_tun(void) { w.tun_checks++; return 0; }
void trace_log(const char* fmt, ...) { (void)fmt; }
int nmount(const struct iovec* iov, unsigned int n, int flags) { (void)iov; (void)n; (void)flags; return 0; }

int unmount(const char* path, int flags)
{
    (void)flags;
    if(!strcmp(path, "/system/vsh/app"))
    {
        w.cover_unmounts++;
        return EBUSY;   /* keep the test away from the /mnt/daemons side */
    }
    if(!strncmp(path, "/system/vsh/app/", 16))
        return w.child_rc;
    return EINVAL;
}

int sceSystemServiceLaunchApp(const char* id, const char** argv, LncAppParam* p)
{
    (void)id; (void)argv; (void)p;
    w.launch_calls++;
    return 0;
}

/* ---- tests -------------------------------------------------------------- */

#define CHECK(condition) do { \
    if(!(condition)) { \
        fprintf(stderr, "FAILED line %d: %s\n", __LINE__, #condition); \
        return 1; \
    } \
} while(0)

static int run_stop(int has_pid, int behaviour, int flag_fails)
{
    reset_world();
    w.has_pid_file = has_pid;
    w.behaviour = behaviour;
    w.flag_open_fails = flag_fails;
    return stop_daemon();
}

static int test_stop_daemon(void)
{
    /* no pid file: nothing to stop, overlay torn down */
    CHECK(run_stop(0, DIES_ON_TERM, 0) == 0);
    CHECK(w.overlay_checks == 1 && w.pid_unlinked == 1 && w.flag_created == 0);

    /* clean SIGTERM exit */
    CHECK(run_stop(1, DIES_ON_TERM, 0) == 0);
    CHECK(!w.alive && w.flag_created == 1 && w.flag_removed >= 2);
    CHECK(w.overlay_checks == 1 && w.pid_unlinked == 1);

    /* needs SIGKILL */
    CHECK(run_stop(1, DIES_ON_KILL, 0) == 0);
    CHECK(!w.alive && w.overlay_checks == 1 && w.pid_unlinked == 1);

    /* survives everything: no teardown, pid file kept, flag cleaned */
    CHECK(run_stop(1, IMMORTAL, 0) == -1);
    CHECK(w.alive && w.overlay_checks == 0 && w.pid_unlinked == 0 && w.flag_removed >= 2);

    /* exists but kill(pid, 0) answers EPERM: still alive */
    CHECK(run_stop(1, IMMORTAL_EPERM, 0) == -1);
    CHECK(w.overlay_checks == 0 && w.pid_unlinked == 0);

    /* flag file cannot be created: the stop still happens */
    CHECK(run_stop(1, DIES_ON_TERM, 1) == 0);
    CHECK(!w.alive && w.flag_created == 0 && w.pid_unlinked == 1);
    return 0;
}

static const char* children[] = {"NPXS20001", "NPXS21000", "HOME00179", 0};

static int run_teardown(int child_rc)
{
    reset_world();
    w.overlay_up = 1;
    w.cover_children = children;
    w.child_rc = child_rc;
    teardown_overlay();
    return w.cover_unmounts;
}

static int test_teardown_classification(void)
{
    CHECK(umount_classify(0) == UMOUNT_DOWN);
    CHECK(umount_classify(EINVAL) == UMOUNT_DOWN);
    CHECK(umount_classify(ENOENT) == UMOUNT_DOWN);
    CHECK(umount_classify(EBUSY) == UMOUNT_BUSY);
    CHECK(umount_classify(EPERM) == UMOUNT_FAILED);
    CHECK(umount_classify(EIO) == UMOUNT_FAILED);

    /* do_unmount() retries EBUSY (the fake cover's answer) up to 20 times */
    CHECK(run_teardown(0) > 0);        /* every child down: cover attempted */
    CHECK(run_teardown(EINVAL) > 0);   /* not mountpoints anymore: same */
    CHECK(run_teardown(EBUSY) == 0);   /* busy child: cover left alone */
    CHECK(run_teardown(EPERM) == 0);   /* real failure: cover left alone */
    return 0;
}

static int test_start_refuses_over_live_daemon(void)
{
    reset_world();
    w.has_pid_file = 1;
    w.behaviour = IMMORTAL;            /* outdated (stat fails) and unkillable */
    CHECK(start_daemon() == 3);
    CHECK(w.tun_checks == 0 && w.launch_calls == 0 && w.pid_unlinked == 0);
    return 0;
}

static int test_reopen_keeps_running_daemon(void)
{
    reset_world();
    w.has_pid_file = 1;
    w.daemon_up_to_date = 1;
    CHECK(start_daemon() == -1);
    CHECK(w.alive && w.tun_checks == 0 && w.launch_calls == 0 && w.pid_unlinked == 0);
    CHECK(w.flag_created == 0 && w.overlay_checks == 0);
    return 0;
}

static int test_start_prepares_tun(void)
{
    reset_world();
    w.overlay_up = 1;
    CHECK(start_daemon() == 0);
    CHECK(w.tun_checks == 1 && w.launch_calls == 1);
    return 0;
}

static int test_copy_file(void)
{
    char src[64], dst[64];
    snprintf(src, sizeof(src), "/tmp/tds-src-%d", (int)getpid());
    snprintf(dst, sizeof(dst), "/tmp/tds-dst-%d", (int)getpid());
    int fd = open(src, O_WRONLY | O_CREAT | O_TRUNC, 0600);
    char payload[10000];
    for(size_t i = 0; i < sizeof(payload); i++)
        payload[i] = (char)i;
    CHECK(write(fd, payload, sizeof(payload)) == (ssize_t)sizeof(payload));
    close(fd);

    CHECK(copy_file(dst, src) == COPY_OK);
    char back[sizeof(payload)];
    fd = open(dst, O_RDONLY);
    CHECK(read(fd, back, sizeof(back)) == (ssize_t)sizeof(back));
    close(fd);
    CHECK(!memcmp(back, payload, sizeof(payload)));

    CHECK(copy_file(dst, "/tmp/tds-missing-source") == COPY_TARGET_UNTOUCHED);
    CHECK(copy_file(dst, "/tmp") == COPY_TARGET_CORRUPT);   /* read() fails: EISDIR */
    unlink(src);
    unlink(dst);
    return 0;
}

int main(void)
{
    int rc = test_stop_daemon() || test_teardown_classification()
          || test_start_refuses_over_live_daemon()
          || test_reopen_keeps_running_daemon()
          || test_start_prepares_tun() || test_copy_file();
    unlink(w.pid_path);
    if(rc)
        return 1;
    puts("test_daemon_start: OK");
    return 0;
}
