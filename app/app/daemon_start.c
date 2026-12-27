#include <stdio.h>
#include <stdarg.h>
#include <string.h>
#include <dirent.h>
#include <unistd.h>
#include <fcntl.h>
#include <sys/uio.h>
#include <sys/stat.h>
#include <alloca.h>
#include <errno.h>
#include <signal.h>
#include <orbis/libkernel.h>

void trace_log(const char* fmt, ...);
int maybe_load_tun(void);

#define APP_ID "BREW00179"
#define DAEMON_ID "HOME00179"
/* Created by stop_daemon() just before its SIGTERM: tells the daemon's
   signal handler (daemon.c) that the stop comes from the GUI. */
#define CLEAN_STOP_FLAG "/user/home/hamachi/.cleanstop"

asm("nmount:\nmov $378, %eax\nsyscall\nret");
asm("unmount:\nmov $22, %eax\nsyscall\nret");

int nmount(const struct iovec*, unsigned int n, int flags);
int unmount(const char* path, int flags);
enum { MNT_FORCE = 0x80000, MNT_RDONLY = 1 };

/* Unmounts PATH, retrying for up to 2 s while it is busy (the app manager
   releases its references shortly after a daemon exit). Never forces: a
   forced unmount under a still-attached child leaves an orphaned mount that
   blocks the console's power-off. Returns 0 or a positive errno. */
int do_unmount(const char* path)
{
    int x = unmount(path, 0);
    for(int i = 0; i < 20 && x == EBUSY; i++)
    {
        sceKernelUsleep(100000); //100 ms
        x = unmount(path, 0);
    }
    return x;
}

/* Result of an unmount for the overlay teardown: 0, EINVAL (not, or no
   longer, a mount point) and ENOENT mean "down"; EBUSY means something
   still uses the mount; anything else (EPERM, EIO...) is a failure. */
enum { UMOUNT_DOWN = 0, UMOUNT_BUSY = 1, UMOUNT_FAILED = 2 };

static int umount_classify(int rc)
{
    if(rc == 0 || rc == EINVAL || rc == ENOENT)
        return UMOUNT_DOWN;
    if(rc == EBUSY)
        return UMOUNT_BUSY;
    return UMOUNT_FAILED;
}

#define ASPRINTF(p, ...) \
{\
    char ASPRINTF_CH;\
    size_t ASPRINTF_SZ = 1 + snprintf(&ASPRINTF_CH, 1, __VA_ARGS__);\
    p = alloca(ASPRINTF_SZ);\
    snprintf(p, ASPRINTF_SZ, __VA_ARGS__);\
}

/* Results of copy_file(). The distinction matters to the caller: when the
   target could not even be opened it is untouched (a previous copy may
   still be launchable); once it was opened with O_TRUNC, a failure leaves
   it truncated, and launching it would start a corrupt executable. */
enum { COPY_OK = 0, COPY_TARGET_UNTOUCHED = -1, COPY_TARGET_CORRUPT = -2 };

int copy_file(const char* tgt, const char* src)
{
    int fd1 = open(src, O_RDONLY);
    if(fd1 < 0)
        return COPY_TARGET_UNTOUCHED;
    int fd2 = open(tgt, O_WRONLY|O_CREAT|O_TRUNC, 0777);
    if(fd2 < 0)
    {
        close(fd1);
        return COPY_TARGET_UNTOUCHED;
    }
    char buf[4096];
    ssize_t chk;
    while((chk = read(fd1, buf, sizeof(buf))) > 0)
    {
        char* p = buf;
        size_t sz = chk;
        while((chk = write(fd2, p, sz)) > 0)
        {
            p += chk;
            sz -= chk;
        }
        if(sz)
        {
            chk = -1;
            break;
        }
    }
    /* Only a read()/write() error proves the target incomplete; ftruncate
       and fsync are best effort. */
    ftruncate(fd2, lseek(fd2, 0, SEEK_CUR));
    fsync(fd2);
    close(fd1);
    close(fd2);
    return chk == 0 ? COPY_OK : COPY_TARGET_CORRUPT;
}

int mount_nullfs(const char* mnt, const char* tgt)
{
    struct iovec data[] = {
        {"fstype", 7}, {"nullfs", 7},
        {"fspath", 7}, {(char*)mnt, strlen(mnt)+1},
        {"target", 7}, {(char*)tgt, strlen(tgt)+1},
    };
    return nmount(data, 6, MNT_RDONLY);
}

int mount_tmpfs(const char* tgt)
{
    struct iovec data[] = {
        {"fstype", 7}, {"tmpfs", 6},
        {"fspath", 7}, {(char*)tgt, strlen(tgt)+1},
        {"size", 5}, {"1073741824", 11},
        {"rw", 3}, {"", 1},
    };
    return nmount(data, 8, MNT_RDONLY);
}

int mount_nullfs_in(const char* mnt, const char* tgt, const char* name)
{
    char* p1;
    char* p2;
    ASPRINTF(p1, "%s/%s", mnt, name);
    ASPRINTF(p2, "%s/%s", tgt, name);
    mkdir(p1, 0777);
    return mount_nullfs(p1, p2);
}

/* Mounts every entry of tgt_dir under mnt_dir. Returns the number of
   failed nmount calls, or -1 when tgt_dir cannot be listed. EBUSY (already
   mounted) is not a failure: mounting again is harmless. */
int mount_all(const char* mnt_dir, const char* tgt_dir)
{
    DIR* d = opendir(tgt_dir);
    if(!d)
        return -1;
    int failed = 0;
    struct dirent* de;
    while((de = readdir(d)))
    {
        if(!strcmp(de->d_name, ".") || !strcmp(de->d_name, ".."))
            continue;
        int rc = mount_nullfs_in(mnt_dir, tgt_dir, de->d_name);
        if(rc != 0 && rc != EBUSY)
            failed++;
    }
    closedir(d);
    return failed;
}

int umount_in(const char* a, const char* b)
{
    char* p;
    ASPRINTF(p, "%s/%s", a, b);
    return do_unmount(p);
}

void umount_all(const char* mnt_dir)
{
    DIR* d = opendir(mnt_dir);
    if(!d)
        return;
    struct dirent* de;
    while((de = readdir(d)))
    {
        if(!strcmp(de->d_name, ".") || !strcmp(de->d_name, ".."))
            continue;
        umount_in(mnt_dir, de->d_name);
    }
    closedir(d);
}

/* Unmounts the overlay that start_daemon() mounts to launch the daemon as a
   system app: a tmpfs at /mnt/daemons holding one nullfs mount per system
   app, and a nullfs over /system/vsh/app itself. Leaving that cover over
   the system's app directory mounted made power-off hang. start_daemon()
   mounts everything again on the next launch.

   Only after the daemon process is gone: its eboot.bin and pid file live
   inside the overlay. Order: the per-app mounts over the cover, the cover,
   the /mnt/daemons entries, the tmpfs. If anything over the cover stays
   busy, the /mnt/daemons side is kept, otherwise the stock app
   directories would look empty through the cover. */
static void teardown_overlay(void)
{
    if(access("/mnt/daemons/NPXS21000", 0 /* F_OK */) != 0)
    {
        trace_log("overlay: already down");
        return;
    }
    int busy = 0, done = 0, failed = 0;
    DIR* d = opendir("/system/vsh/app");
    if(d)
    {
        struct dirent* de;
        while((de = readdir(d)))
        {
            if(!strcmp(de->d_name, ".") || !strcmp(de->d_name, ".."))
                continue;
            char* p;
            ASPRINTF(p, "/system/vsh/app/%s", de->d_name);
            int rc = do_unmount(p);
            int state = umount_classify(rc);
            if(state == UMOUNT_DOWN)
                done++;
            else if(state == UMOUNT_BUSY)
                busy++; /* left mounted (see do_unmount) */
            else
            {
                failed++;
                trace_log("overlay: unmount %s failed rc=%d", p, rc);
            }
        }
        closedir(d);
    }
    else
        failed++;
    int cover = -1, mnt_done = 0, mnt_busy = 0, tmpfs = -1;
    if(!busy && !failed)
    {
        cover = do_unmount("/system/vsh/app");
        if(cover == 0)
        {
            DIR* m = opendir("/mnt/daemons");
            if(m)
            {
                struct dirent* de;
                while((de = readdir(m)))
                {
                    if(!strcmp(de->d_name, ".") || !strcmp(de->d_name, ".."))
                        continue;
                    char* p;
                    ASPRINTF(p, "/mnt/daemons/%s", de->d_name);
                    /* Plain directories (e.g. HOME00179, created after the
                       mount pass) answer EINVAL: they count as down. */
                    if(umount_classify(do_unmount(p)) == UMOUNT_DOWN)
                        mnt_done++;
                    else
                        mnt_busy++;
                }
                closedir(m);
            }
            tmpfs = do_unmount("/mnt/daemons");
        }
    }
    trace_log("overlay: teardown cover_children=%d busy=%d failed=%d cover=%d mnt_children=%d busy=%d tmpfs=%d",
              done, busy, failed, cover, mnt_done, mnt_busy, tmpfs);
}

typedef struct LncAppParam
{
    uint32_t sz;
    uint32_t user_id;
    uint32_t app_opt;
    uint64_t crash_report;
    int check_flag;
} LncAppParam;

int sceSystemServiceLaunchApp(const char* titleid, const char** argv, LncAppParam*);

int is_daemon_outdated(void)
{
    struct stat st1, st2;
    if(stat("/mnt/daemons/" DAEMON_ID "/eboot.bin", &st1)
    || stat("/user/app/" APP_ID "/app.pkg", &st2))
        return 1; //assume the worst
    return st2.st_mtime >= st1.st_mtime;
}

/* Read the daemon pid from its pid file. Returns the pid, or -1 if the file
   is missing/unreadable/corrupt. */
pid_t read_daemon_pid(void)
{
    int fd = open("/mnt/daemons/" DAEMON_ID "/pid", O_RDONLY);
    if(fd < 0)
        return -1;
    pid_t p = 0;
    int n = read(fd, &p, sizeof(p));
    close(fd);
    if(n != (int)sizeof(p) || p <= 0)
        return -1;
    return p;
}

/* kill(pid, 0) succeeds for a live process and fails with EPERM for a live
   process we may not signal: both mean "still exists". */
static int pid_alive(pid_t p)
{
    return kill(p, 0) == 0 || errno == EPERM;
}

/* Waits up to `steps` x 100 ms for p to disappear. Returns 1 once gone. */
static int wait_pid_gone(pid_t p, int steps)
{
    for(int i = 0; i < steps; i++)
    {
        if(!pid_alive(p))
            return 1;
        sceKernelUsleep(100000);
    }
    return !pid_alive(p);
}

/* Stops the daemon, then unmounts the overlay.

   SIGTERM first, with CLEAN_STOP_FLAG created just before it: the daemon's
   handler then asks the kernel driver for the full teardown (daemon.c,
   tun/main.c). SIGKILL only as a last resort: the app manager treats a killed app as
   crashed and refuses to relaunch it for a while (0x8094000c).

   Returns 0 when no daemon process is left (pid file removed, overlay
   unmounted), -1 when it survived SIGKILL: then nothing is unmounted (the
   cover would stay over empty app directories) and the caller must not
   relaunch. */
int stop_daemon(void)
{
    pid_t p = read_daemon_pid();
    if(p > 0 && pid_alive(p))
    {
        unlink(CLEAN_STOP_FLAG);
        int fd = open(CLEAN_STOP_FLAG, O_WRONLY | O_CREAT | O_TRUNC, 0666);
        if(fd >= 0)
        {
            close(fd);
            trace_log("stop_daemon: pid %d alive, sending SIGTERM (flag file set)", (int)p);
        }
        else /* the daemon then exits without the full teardown */
            trace_log("stop_daemon: pid %d alive, flag file not created (errno=%d), sending SIGTERM", (int)p, errno);
        if(kill(p, SIGTERM) != 0)
            trace_log("stop_daemon: SIGTERM failed errno=%d", errno);
        if(wait_pid_gone(p, 30)) //3s max for a clean SIGTERM exit
            trace_log("stop_daemon: exited on SIGTERM");
        else
        {
            trace_log("stop_daemon: SIGTERM ignored after 3s, sending SIGKILL");
            if(kill(p, SIGKILL) != 0)
                trace_log("stop_daemon: SIGKILL failed errno=%d", errno);
            int gone = wait_pid_gone(p, 20); //2s max for SIGKILL
            trace_log("stop_daemon: SIGKILL sent, alive=%d", !gone);
            if(!gone)
            {
                unlink(CLEAN_STOP_FLAG);
                trace_log("stop_daemon: pid %d survived SIGKILL, overlay and pid file kept", (int)p);
                return -1;
            }
        }
        unlink(CLEAN_STOP_FLAG);
    }
    else if(p > 0)
        trace_log("stop_daemon: pid %d already dead (stale pid file)", (int)p);
    unlink("/mnt/daemons/" DAEMON_ID "/pid");
    teardown_overlay();
    return 0;
}

/* The caller has already left the sandbox (jailbreak()). */
int start_daemon(void)
{
    int outd = is_daemon_outdated();
    pid_t p = read_daemon_pid();
    trace_log("start_daemon: outdated=%d pid=%d", outd, (int)p);
    if(p > 0)
    {
        /* The pid file outlives a daemon that crashed or was killed: check
           that the process exists before relying on it. */
        int alive = pid_alive(p);
        if(alive && !outd)
        {
            trace_log("start_daemon: daemon alive and up to date, keeping it");
            return -1;
        }
        if(alive)
        {
            /* Never replace the files of a daemon that refuses to stop. */
            if(stop_daemon() != 0)
            {
                trace_log("start_daemon: outdated daemon pid %d could not be stopped, not relaunching", (int)p);
                return 3;
            }
        }
        else
            unlink("/mnt/daemons/" DAEMON_ID "/pid");
    }
    maybe_load_tun();
    /* The overlay is up when a stock system app (NPXS21000) is visible in
       /mnt/daemons. (The /mnt/daemons directory itself stays after a
       teardown, so it does not tell.) Mounting again over a mounted
       overlay only returns EBUSY. Traced in two steps: the tmpfs with the
       system apps mounted in it, then the cover over /system/vsh/app,
       which the system itself reads. */
    if(access("/mnt/daemons/NPXS21000", 0 /* F_OK */) != 0)
    {
        printf("mounting nullfs\n");
        trace_log("start_daemon: mounting the overlay");
        mkdir("/mnt/daemons", 0777);
        int tmpfs_rc = mount_tmpfs("/mnt/daemons");
        int children_failed = mount_all("/mnt/daemons", "/system/vsh/app");
        trace_log("start_daemon: tmpfs=%d children_failed=%d, covering /system/vsh/app",
                  tmpfs_rc, children_failed);
        int cover_rc = mount_nullfs("/system/vsh/app", "/mnt/daemons");
        int cover_children_failed = mount_all("/system/vsh/app", "/mnt/daemons");
        trace_log("start_daemon: overlay mounted cover=%d cover_children_failed=%d",
                  cover_rc, cover_children_failed);
    }
    mkdir("/mnt/daemons/" DAEMON_ID, 0777);
    printf("copying daemon\n");
    if(outd)
    {
        unlink("/mnt/daemons/" DAEMON_ID "/eboot.bin");
        int cp = copy_file("/mnt/daemons/" DAEMON_ID "/eboot.bin", "/mnt/sandbox/" APP_ID "_000/app0/eboot.bin");
        trace_log("start_daemon: eboot copy = %d", cp);
        if(cp == COPY_TARGET_CORRUPT)
        {
            trace_log("start_daemon: daemon eboot copy incomplete, not launching");
            return 4;
        }
    }
    mkdir("/mnt/daemons/" DAEMON_ID "/sce_sys", 0777);
    int cps = copy_file("/mnt/daemons/" DAEMON_ID "/sce_sys/param.sfo", "/mnt/sandbox/" APP_ID "_000/app0/daemon.sfo");
    trace_log("start_daemon: param.sfo copy = %d", cps);
    if(cps == COPY_TARGET_CORRUPT)
    {
        trace_log("start_daemon: daemon param.sfo copy incomplete, not launching");
        return 4;
    }
    printf("launching daemon\n");
    LncAppParam param = { .sz = sizeof(param) };
    const char* new_argv[] = {"--daemon", 0};
    /* 0x8094000c: the previous daemon is still being reaped. Retry every
       500 ms for up to 15 s, then let the caller report the error. */
    int rc = 0x8094000c;
    int last_logged = -1;
    for(int attempt = 0; attempt < 30 && rc == 0x8094000c; attempt++)
    {
        rc = sceSystemServiceLaunchApp(DAEMON_ID, new_argv, &param);
        if(rc != last_logged && (attempt < 5 || rc != 0x8094000c))
        {
            trace_log("start_daemon: launchApp attempt %d rc=0x%x", attempt, rc);
            last_logged = rc;
        }
        if(rc == 0x8094000c)
            sceKernelUsleep(500000);
    }
    if(rc)
    {
        /* launchApp can report an error (0x6000100d was observed) for a
           daemon that does start: success is the daemon's pid file and a
           live process, checked for up to 10 s. */
        trace_log("start_daemon: launchApp rc=0x%x, checking the daemon", rc);
        for(int i = 0; i < 100; i++)
        {
            sceKernelUsleep(100000);
            pid_t np = read_daemon_pid();
            if(np > 0 && pid_alive(np))
            {
                trace_log("start_daemon: daemon running (pid %d)", (int)np);
                return 0;
            }
        }
        printf("launchApp failed: 0x%x\n", rc);
        trace_log("start_daemon: daemon never came up (rc=0x%x)", rc);
        return 2;
    }
    trace_log("start_daemon: launched");
    return 0;
}
