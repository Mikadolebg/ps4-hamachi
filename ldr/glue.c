#define fileno not_fileno
#include <sys/types.h>
#include <stdio.h>
#include <dirent.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>
#include <unistd.h>
#include <sys/stat.h>
#include <sys/ioctl.h>
#include <fcntl.h>
#include <errno.h>
#include <sys/utsname.h>
#include <time.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <net/if.h>
#include <sys/sockio.h>
#include <sys/un.h>
#include <netdb.h>
#include "linux_structs.h"
#include "../tun/tun_ioctl.h"
#include "handles.h"
#include "tun_wait.h"
#include "sock_wait.h"
#include "capture.h"
#include "linux_net.h"
#include "stdio_lock.h"
#undef fileno
int fileno(FILE*);
#undef stdout
extern FILE* stdout;
#undef stderr
extern FILE* stderr;

#ifdef DEBUG_PRINTS
#define dbg_printf(...) do { printf(__VA_ARGS__); if(log_handle) fprintf(log_handle, __VA_ARGS__); } while(0)
#else
#define dbg_printf(...)
#endif

void impl_exit(int);
void my_exit(int);
static void reset_engine_state(void);
static void reset_pipe_state(void);
void thread_diag_report(const char* when);
int thread_diag_alive(void);
void engine_loop_turn(void);
extern FILE* log_handle; /* defined below */

/* Engine thread accounting (thread_diag.c): always reported in the engine
   log, and anywhere else only when threads are left behind. */
static void report_engine_threads(const char* when)
{
    if(log_handle || thread_diag_alive() > 0)
        thread_diag_report(when);
}

extern int my_argc;
extern const char** my_argv;

struct atexit_cb
{
    void(*f)(void*);
    void* p;
};

__thread int is_main_thread;
FILE* log_handle;
/* The engine log: the engine opens and closes it around every line, the
   loader keeps it open (impl_fopen64). */
#define ENGINE_LOG "/var/lib/logmein-hamachi/h2-engine.log"

int impl___cxa_atexit(void(*f)(void*), void* o, void* d)
{
    return 0;
}

/* A `hamachi` command that the app runs (popen.c) asks the daemon and waits
   for the answer without a limit: the screen would stay frozen if the
   engine never gave it. A command ends after this long. The login, the list
   and the status can be asked again; the others change something on the
   server, and get longer: ended too early, they would show an error for
   something that is still being done. */
#define CLI_ASK_MS 20000
#define CLI_CHANGE_MS 60000
static long long cli_deadline;

static int cli_timeout_ms(void)
{
    if(my_argc < 2 || !strcmp(my_argv[1], "login") || !strcmp(my_argv[1], "list"))
        return CLI_ASK_MS;
    return CLI_CHANGE_MS;
}

/* The engine looks for a UPnP router at each start, and only goes on with
   its login once it has found one or given up: after 5000 ms, tested every
   2 s, so 6 s for everyone without UPnP. Its request asks the routers to
   answer within 1 s (MX: 1). It gives up at the first test instead. The
   constant is in `add eax, 5000` (0x4aab56). */
#define UPNP_SEARCH_LIMIT 0x4aab56
#define UPNP_SEARCH_MS 1500

static void shorten_upnp_search(void)
{
    static const unsigned char add_eax_5000[] = {0x05, 0x88, 0x13, 0x00, 0x00};
    unsigned char* code = (unsigned char*)UPNP_SEARCH_LIMIT;
    if(!memcmp(code, add_eax_5000, sizeof(add_eax_5000)))
        *(int*)(code + 1) = UPNP_SEARCH_MS;
}

void impl___libc_start_main(int(*main)(int, const char**), int _1, void* _2, void(*init)(void), void(*fini)(void), void(*rtld_fini)(void), void* stack_end)
{
    is_main_thread = 1;
    reset_pipe_state();
    report_engine_threads("engine start");
    cli_deadline = ldr_monotonic_ms() + cli_timeout_ms();
    shorten_upnp_search();
    init();
    impl_exit(main(my_argc, my_argv));
}

const char* impl_getenv(const char* name)
{
    dbg_printf("getenv(%s)\n", name);
    return 0;
}

static void res_memory(void* h){}

void* impl_malloc(size_t sz)
{
    void* ans = resource_alloc(sz, res_memory);
    //printf("malloc(%lld) = %p\n", sz, ans);
    return ans;
}

void* impl_realloc(void* ptr, size_t new_sz)
{
    void* ans = (ptr ? resource_realloc(ptr, new_sz) : resource_alloc(new_sz, res_memory));
    //printf("realloc(%p, %lld) = %p\n", ptr, new_sz);
    return ans;
}

void* lookup_data(const char* name, void* zero);

void impl_free(void* ptr)
{
    //printf("free(%p)\n", ptr);
    static void* empty_rep_storage;
    if(!empty_rep_storage)
        empty_rep_storage = lookup_data("_ZNSs4_Rep20_S_empty_rep_storageE", (void*)1);
    if(ptr != (void*)0x97c4e0 && ptr != empty_rep_storage)
        resource_free(ptr);
}

int impl_getopt(int argc, char** argv, const char* optstring)
{
    dbg_printf("getopt(%d, [", argc);
    for(int i = 0; i < argc; i++)
        dbg_printf("\"%s\", ", argv[i]);
    dbg_printf("], \"%s\")", optstring);
    int ans = getopt(argc, argv, optstring);
    dbg_printf(" = %d\n", ans);
    static char** p_optarg;
    static int* p_optind;
    static int* p_opterr;
    static int* p_optopt;
    if(!p_optarg)
        p_optarg = lookup_data("optarg", 0);
    if(!p_optind)
        p_optind = lookup_data("optind", 0);
    if(!p_opterr)
        p_opterr = lookup_data("opterr", 0);
    if(!p_optopt)
        p_optopt = lookup_data("optopt", 0);
    *p_optarg = optarg;
    *p_optind = optind;
    *p_opterr = opterr;
    *p_optopt = optopt;
    return ans; 
}

extern int is_in_popen;
/* /dev/tun descriptor held by the daemon process (app/app/daemon.c; -1 in
   the GUI process). The engine's open("/dev/net/tun") returns a dup() of
   it: the dup shares the same kernel opaque, so the interface and its
   configuration survive engine restarts, and an engine exit only closes
   the dup. The driver tears the interface down when the daemon process
   itself dies. */
extern int g_tun_hold_fd;
void popen_write(const void*, size_t);

static int popen_printf(const char* fmt, va_list vl)
{
    char* s = 0;
    int ans = vasprintf(&s, fmt, vl);
    popen_write(s, ans);
    free(s);
    return ans;
}

/* A formatted write of the engine: to the output of the CLI (popen.c), or
   to a native stream. The engine log goes to stdout too, which is the
   klog. */
static int stream_vprintf(FILE* f, const char* fmt, va_list vl)
{
    if(f == stdout && is_in_popen)
        return popen_printf(fmt, vl);
    va_list again;
    va_copy(again, vl);
    stdio_lock();
    int ans = vfprintf(f, fmt, vl);
    if(f == log_handle)
        vprintf(fmt, again);
    stdio_unlock();
    va_end(again);
    return ans;
}

int impl___printf_chk(int flag, const char* fmt, ...)
{
    va_list x;
    va_start(x, fmt);
    int ans = stream_vprintf(stdout, fmt, x);
    va_end(x);
    return ans;
}

int impl___vprintf_chk(int flag, const char* fmt, va_list vl)
{
    return stream_vprintf(stdout, fmt, vl);
}

int impl___fprintf_chk(FILE* f, int flag, const char* fmt, ...)
{
    va_list x;
    va_start(x, fmt);
    int ans = stream_vprintf(*(FILE**)f, fmt, x);
    va_end(x);
    return ans;
}

int impl___vfprintf_chk(FILE* f, int flag, const char* fmt, va_list vl)
{
    return stream_vprintf(*(FILE**)f, fmt, vl);
}

int impl___vsnprintf_chk(char* s, size_t ml, int f, size_t l, const char* fmt, va_list vl)
{
    return vsnprintf(s, ml, fmt, vl);
}

int impl___snprintf_chk(char* s, size_t ml, int f, size_t l, const char* fmt, ...)
{
    va_list v;
    va_start(v, fmt);
    int ans = vsnprintf(s, ml, fmt, v);
    va_end(v);
    return ans;
}

int impl___sprintf_chk(char* s, int flag, size_t l, const char* fmt, ...)
{
    va_list v;
    va_start(v, fmt);
    int ans = vsprintf(s, fmt, v);
    va_end(v);
    return ans;
}

void* impl___memcpy_chk(void* dest, const void* src, size_t len, size_t destlen)
{
    return memcpy(dest, src, len);
}

char* impl___strcpy_chk(char* dst, const char* src, size_t dstlen)
{
    return strcpy(dst, src);
}

void impl_exit(int code)
{
    if(!is_main_thread)
    {
        dbg_printf("FATAL: exit() not from main thread");
        abort();
    }
    dbg_printf("exit(%d)\n", code);
    /* Before resource_collect(): a non-zero count means worker threads
       will keep running on freed memory (see thread_diag.c). */
    report_engine_threads("engine exit");
    resource_collect();
    reset_engine_state();
    is_main_thread = 0;
    my_exit(code);
}

int impl_getuid(void)
{
    return 0;
}

/* Returns NULL with errno = ENOMEM when the allocation fails; every caller
   then fails with that errno instead of writing through NULL. */
static char* build_fake_path(const char* path)
{
    size_t l = strlen(path);
    char* ans = malloc(sizeof(PREFIX)+l);
    if(!ans)
    {
        errno = ENOMEM;
        return 0;
    }
    strcpy(ans, PREFIX);
    strcpy(ans + sizeof(PREFIX) - 1, path);
    return ans;
}

static void xstat64_copy(struct linux_stat64* stat_buf, struct stat* fbsd_stat_buf)
{
    stat_buf->st_dev = fbsd_stat_buf->st_dev;
    stat_buf->st_ino = fbsd_stat_buf->st_ino;
    stat_buf->st_nlink = fbsd_stat_buf->st_nlink;
    stat_buf->st_mode = fbsd_stat_buf->st_mode;
    stat_buf->st_uid = fbsd_stat_buf->st_uid;
    stat_buf->st_gid = fbsd_stat_buf->st_gid;
    stat_buf->st_rdev = fbsd_stat_buf->st_rdev;
    stat_buf->st_size = fbsd_stat_buf->st_size;
    stat_buf->st_blksize = fbsd_stat_buf->st_blksize;
    stat_buf->st_blocks = fbsd_stat_buf->st_blocks;
    stat_buf->st_atim.tv_sec = fbsd_stat_buf->st_atim.tv_sec;
    stat_buf->st_atim.tv_nsec = fbsd_stat_buf->st_atim.tv_nsec;
    stat_buf->st_mtim.tv_sec = fbsd_stat_buf->st_mtim.tv_sec;
    stat_buf->st_mtim.tv_nsec = fbsd_stat_buf->st_mtim.tv_nsec;
    stat_buf->st_ctim.tv_sec = fbsd_stat_buf->st_ctim.tv_sec;
    stat_buf->st_ctim.tv_nsec = fbsd_stat_buf->st_ctim.tv_nsec;
}

int impl___xstat64(int ver, const char* path, struct linux_stat64* stat_buf)
{
    dbg_printf("__xstat64(%d, \"%s\", %p)", ver, path, stat_buf);
    if(!strcmp(path, "/dev/net/tun"))
    {
        dbg_printf(" = FAKE\n");
        stat_buf->st_mode = 020666;
        stat_buf->st_ino = 179;
        stat_buf->st_dev = 6;
        stat_buf->st_nlink = 1;
        stat_buf->st_uid = 0;
        stat_buf->st_gid = 0;
        stat_buf->st_size = 0;
        stat_buf->st_atime = 0;
        stat_buf->st_mtime = 0;
        stat_buf->st_ctime = 0;
        return 0;
    }
    struct stat fbsd_stat_buf;
    char* pp = build_fake_path(path);
    if(!pp)
        return -1;
    int ans = stat(pp, &fbsd_stat_buf);
    dbg_printf(" = %d\n", ans);
    free(pp);
    if(!ans)
        xstat64_copy(stat_buf, &fbsd_stat_buf);
    return ans;
}

int impl___fxstat64(int ver, int fd, struct linux_stat64* stat_buf)
{
    struct stat fbsd_stat_buf;
    int ans = fstat(fd, &fbsd_stat_buf);
    if(!ans)
        xstat64_copy(stat_buf, &fbsd_stat_buf);
    return ans;
}

int impl_mkdir(const char* path, mode_t mode)
{
    dbg_printf("mkdir(\"%s\")", path);
    char* pp = build_fake_path(path);
    if(!pp)
        return -1;
    int ans = mkdir(pp, mode);
    free(pp);
    dbg_printf(" = %d\n", ans);
    return ans;
}

static void* per_fd_resources[16384];

static void res_fd(void* p)
{
    close(*(int*)p);
}

static int register_fd(int fd)
{
    if(fd < 0)
        return fd;
    if(fd >= (int)(sizeof(per_fd_resources) / sizeof(per_fd_resources[0])))
    {
        close(fd);
        errno = EMFILE;
        return -1;
    }
    void* resource = resource_alloc(sizeof(int), res_fd);
    if(!resource)
    {
        close(fd);
        errno = ENOMEM;
        return -1;
    }
    /* A stale entry can only refer to an older native lifetime of this fd.
       Drop it without closing the new descriptor. */
    resource_forget(per_fd_resources[fd]);
    *(int*)resource = fd;
    per_fd_resources[fd] = resource;
    return fd;
}

int impl_open64(const char* path, int flags, mode_t mode)
{
    dbg_printf("open64(\"%s\", %d, %d)", path, flags, mode);
    int fd;
    int flags2 = flags & 3;
    if(flags & 64)
        flags2 |= O_CREAT;
    if(flags & 2048)
        flags2 |= O_NONBLOCK;
    if(!strcmp(path, "/dev/urandom"))
        fd = open(path, flags2, mode);
    else if(!strcmp(path, "/dev/net/tun"))
    {
        capture_start();
        if(g_tun_hold_fd >= 0)
            fd = dup(g_tun_hold_fd);
        else
            fd = open("/dev/tun", flags2, mode);
    }
    else
    {
        char* pp = build_fake_path(path);
        if(pp)
        {
            fd = open(pp, flags2, mode);
            free(pp);
        }
        else
            fd = -1;
    }
    fd = register_fd(fd);
    dbg_printf(" = %d\n", fd);
    return fd;
}

int* impl___errno_location(void)
{
    return &errno;
}

int impl_uname(struct linux_utsname* u)
{
    struct utsname uu;
    strncpy(u->sysname, "PS4", 65);
    strncpy(u->nodename, "localhost", 65);
    strncpy(u->release, "", 65);
    strncpy(u->version, "", 65);
    strncpy(u->machine, "", 65);
    strncpy(u->domainname, "localdomain", 65);
    return 0;
}

int impl_signal(int sig, void* hdlr)
{
    dbg_printf("signal(%d, %p)\n", sig, hdlr);
    return 0;
}

int impl_daemon(int nochdir, int noclose)
{
    dbg_printf("daemon(%d, %d)\n", nochdir, noclose);
    return 0;
}

static void res_file(void* f) {
    FILE* fp = *(FILE**)f;
    if(fp && fp != log_handle)
        fclose(fp);
}

FILE* impl_fopen64(const char* path, const char* mode)
{
    dbg_printf("fopen64(\"%s\", \"%s\")", path, mode);
    /* hamachid's azure_check (0x4cba30) looks for DHCP option 245 in the
       dhclient lease files and, when it finds it, reports the machine to
       the LogMeIn servers as an Azure VM (client flag 0x4000). These files
       do not exist on a PS4 and must not be emulated. */
    FILE* ans;
    char* pp = build_fake_path(path);
    if(!pp)
        return 0;
    if(!strcmp(path, ENGINE_LOG))
    {
        stdio_lock();
        if(!log_handle)
        {
            log_handle = fopen(pp, "w");
            if(log_handle)
                setvbuf(log_handle, NULL, _IOLBF, 1024);
        }
        ans = log_handle;
        stdio_unlock();
    }
    else
        ans = fopen(pp, mode);
    free(pp);
    dbg_printf(" = %p\n", ans);
    if(!ans)
        return 0;
    void* handle = resource_alloc(sizeof(FILE*), res_file);
    if(!handle)
    {
        if(ans != log_handle)
            fclose(ans);
        errno = ENOMEM;
        return 0;
    }
    *(FILE**)handle = ans;
    return handle;
}

struct linux_tm* impl_localtime(const time_t* t)
{
    struct tm* x = localtime(t);
    if(!x)
        return 0;
    static struct linux_tm ans;
    ans.tm_sec = x->tm_sec;
    ans.tm_min = x->tm_min;
    ans.tm_hour = x->tm_hour;
    ans.tm_mday = x->tm_mday;
    ans.tm_mon = x->tm_mon;
    ans.tm_year = x->tm_year;
    ans.tm_wday = x->tm_wday;
    ans.tm_yday = x->tm_yday;
    ans.tm_isdst = x->tm_isdst;
    return &ans;
}

int impl_system(const char* cmd)
{
    dbg_printf("system(\"%s\")\n", cmd);
    return -1;
}

int impl_unlink(const char* path)
{
    dbg_printf("unlink(\"%s\")\n", path);
    char* pp = build_fake_path(path);
    if(!pp)
        return -1;
    int ans = unlink(pp);
    free(pp);
    return ans;
}

/* The engine log has just been renamed: the stream that the loader keeps
   open goes on in a new file at path. Without this, the engine would write
   to the old one and, at its next rotation, delete it while it grows. */
static void restart_log(const char* path)
{
    stdio_lock();
    int fd = log_handle ? open(path, O_WRONLY | O_CREAT | O_TRUNC, 0666) : -1;
    if(fd >= 0)
    {
        fflush(log_handle);
        dup2(fd, fileno(log_handle));
        close(fd);
    }
    stdio_unlock();
}

/* rename: used by hamachid's log rotation (0x4be76c: "<log>.old", once the
   log is over 4 MB, looked at every 16 lines). */
int impl_rename(const char* from, const char* to)
{
    char* pf = build_fake_path(from);
    char* pt = pf ? build_fake_path(to) : NULL;
    int ans = (pf && pt) ? rename(pf, pt) : -1;
    if(!ans && !strcmp(from, ENGINE_LOG))
        restart_log(pf);
    free(pf);
    free(pt);
    return ans;
}

static char epoll_registered[FD_SETSIZE];
static unsigned int epoll_events[FD_SETSIZE]; /* event mask of the last ADD/MOD */
static int epoll_maxfd = -1;                   /* highest fd ever registered */
static linux_epoll_data_t epoll_per_fd_data[FD_SETSIZE];

static int tun_fd = -1;

/* State of the epoll emulation (see impl_epoll_wait). */
static int pipe_peer[FD_SETSIZE];        /* other end of a pipe, -1 if none */
static char pipe_hupped[FD_SETSIZE];     /* the other end was closed (until this end is) */
static char connect_pending[FD_SETSIZE]; /* non-blocking connect in progress */
static int tun_nonblocking;              /* driver reads never block */
static int tun_may_have_data;            /* next tun read may return a packet */

static void* epoll_rs;

static void reset_pipe_state(void)
{
    for(int i = 0; i < FD_SETSIZE; i++)
        pipe_peer[i] = -1;
    memset(pipe_hupped, 0, sizeof(pipe_hupped));
}

/* Called after resource_collect(): every tracked descriptor is closed, so
   the next engine generation must not inherit any per-fd bookkeeping. */
static void reset_engine_state(void)
{
    memset(per_fd_resources, 0, sizeof(per_fd_resources));
    memset(epoll_per_fd_data, 0, sizeof(epoll_per_fd_data));
    memset(epoll_registered, 0, sizeof(epoll_registered));
    memset(epoll_events, 0, sizeof(epoll_events));
    epoll_maxfd = -1;
    memset(connect_pending, 0, sizeof(connect_pending));
    reset_pipe_state();
    tun_fd = -1;
    tun_nonblocking = 0;
    tun_may_have_data = 0;
    epoll_rs = 0;
}

int impl_close(int fd)
{
    dbg_printf("close(%d)\n", fd);
    if(fd == 65536 && epoll_rs)
    {
        resource_free(epoll_rs);
        return 0;
    }
    if(fd < 0 || fd >= (int)(sizeof(per_fd_resources) / sizeof(per_fd_resources[0])))
    {
        errno = EBADF;
        return -1;
    }
    /* Drop the loader bookkeeping before the native close. Once close()
       returns, another engine thread may already own a new descriptor with
       the same number; clearing state afterwards would wipe that new
       descriptor's bookkeeping. FreeBSD releases the descriptor even when
       close() reports an error other than EBADF, so the bookkeeping must go
       in every case. res_fd would close the number a second time: forget the
       resource instead of freeing it, and close exactly once below. */
    void* resource = per_fd_resources[fd];
    per_fd_resources[fd] = 0;
    if(fd == tun_fd)
        tun_fd = -1;
    /* Linux removes a closed descriptor from the epoll set; select() would
       otherwise fail the whole wait with EBADF. */
    if(fd < FD_SETSIZE)
    {
        epoll_registered[fd] = 0;
        epoll_events[fd] = 0;
        connect_pending[fd] = 0;
        /* Closing one end of a pipe is how hamachid's worker threads report
           completion: the PS4 never reports the surviving end as readable,
           so impl_epoll_wait synthesizes the EOF. */
        int peer = pipe_peer[fd];
        if(peer >= 0 && peer < FD_SETSIZE && pipe_peer[peer] == fd)
        {
            pipe_hupped[peer] = 1;
            pipe_peer[peer] = -1;
            ldr_wake_epoll();
        }
        pipe_peer[fd] = -1;
        pipe_hupped[fd] = 0;
    }
    resource_forget(resource);
    return close(fd);
}

static void res_epoll(void* h)
{
    epoll_rs = 0;
}

int impl_epoll_create(int sz)
{
    if(epoll_rs)
    {
        dbg_printf("FATAL: epoll_create called twice!\n");
        abort();
    }
    epoll_rs = resource_alloc(0, res_epoll);
    if(!epoll_rs)
    {
        errno = ENOMEM;
        return -1;
    }
    memset(epoll_registered, 0, sizeof(epoll_registered));
    memset(epoll_events, 0, sizeof(epoll_events));
    epoll_maxfd = -1;
    return 65536;
}

int impl_epoll_ctl(int fd, int op, int fd2, struct linux_epoll_event* e)
{
    dbg_printf("epoll_ctl(%d, %d, %d)\n", fd, op, fd2);
    if(fd != 65536 || !epoll_rs || fd2 < 0 || fd2 >= FD_SETSIZE)
    {
        errno = EBADF;
        return -1;
    }
    if(op == LINUX_EPOLL_CTL_ADD || op == LINUX_EPOLL_CTL_MOD)
    {
        if(!e)
        {
            errno = EFAULT;
            return -1;
        }
        epoll_registered[fd2] = 1;
        epoll_events[fd2] = e->events;
        epoll_per_fd_data[fd2] = e->data;
        if(fd2 > epoll_maxfd)
            epoll_maxfd = fd2;
        return 0;
    }
    if(op == LINUX_EPOLL_CTL_DEL)
    {
        epoll_registered[fd2] = 0;
        epoll_events[fd2] = 0;
        epoll_per_fd_data[fd2] = (linux_epoll_data_t){0};
        return 0;
    }
    errno = EINVAL;
    return -1;
}

int tuntap_has_fake_pkt();

/* epoll emulation.

   Observed on the console (FW 10.50): the PS4's select()/poll() block
   indefinitely, even with a zero timeout, as soon as the set contains the
   tun fd or a pipe, and a pipe whose write end was closed is never reported
   readable. A single blocking select() over every registered fd therefore
   freezes the engine (the daemon stops answering its IPC socket and the GUI
   hangs on "Launching daemon..."). Instead, the wait is a select() on the
   sockets only, plus the loader's wake-up socket (tun_wait.c), and the
   other descriptors are reported from the loader's own state:
   - sockets: the classes (EPOLLIN, EPOLLOUT) in the fd's mask, from the
     select();
   - pipes: only the EOF is reported, synthesized by impl_close() when the
     other end is closed (how hamachid's worker threads report completion);
     EPOLLOUT, if asked for, is always reported;
   - tun: the driver reads without blocking (TUN_CAP_NONBLOCKING_READ), so
     the fd is reported readable as long as reads return packets (hamachid
     reads it once per event, 0x504b80, and ignores a failed read). Once a
     read finds it empty, the waiter of tun_wait.c, when started, sleeps in
     the driver and wakes the select() at the next packet. Without it (an
     older payload still loaded has no TUN_CAP_WAIT_PACKET), the device is
     looked at again after every EPOLL_POLL_MS of sleep. The loader's fake
     ARP packets are reported at once; writes never block, so EPOLLOUT is
     always reported;
   - non-blocking connect: EPOLLERR instead of EPOLLOUT when SO_ERROR is set.
   Like Linux, only the classes in the fd's mask are reported (plus EPOLLHUP
   and EPOLLERR). hamachid sets EPOLLOUT in the mask (EPOLL_CTL_MOD) while it
   has data waiting to be sent, and waits for EPOLLOUT before sending more.
   Every wake-up source ends the sleep at once; EPOLL_SLEEP_MS only bounds
   a single select() as a safety net. The sleep itself is sock_wait.c's:
   it lasts the whole time even when select() fails or returns early. */
#define EPOLL_POLL_MS 50
#define EPOLL_SLEEP_MS 500

static int is_pipe(int fd)
{
    return pipe_peer[fd] >= 0 || pipe_hupped[fd];
}

/* Puts in r and w the sockets whose events are asked for, and the loader's
   wake-up socket. Returns the nfds argument of select(). */
static int socket_sets(fd_set* r, fd_set* w)
{
    FD_ZERO(r);
    FD_ZERO(w);
    int maxfd = -1;
    for(int fd = 0; fd <= epoll_maxfd && fd < (int)FD_SETSIZE; fd++)
    {
        unsigned int want = epoll_events[fd];
        if(!epoll_registered[fd] || fd == tun_fd || is_pipe(fd))
            continue;
        if(want & LINUX_EPOLLIN)
            FD_SET(fd, r);
        if(want & LINUX_EPOLLOUT)
            FD_SET(fd, w);
        if(want & (LINUX_EPOLLIN | LINUX_EPOLLOUT))
            maxfd = fd;
    }
    int wake = tun_wait_fd();
    if(wake >= 0 && wake < (int)FD_SETSIZE)
    {
        FD_SET(wake, r);
        if(wake > maxfd)
            maxfd = wake;
    }
    return maxfd + 1;
}

/* The events of one registered fd; r and w hold the ready sockets. */
static unsigned int fd_events(int fd, const fd_set* r, const fd_set* w)
{
    unsigned int want = epoll_events[fd];
    unsigned int got = 0;
    if(fd == tun_fd)
    {
        if((want & LINUX_EPOLLIN) && (tuntap_has_fake_pkt() || (tun_nonblocking && tun_may_have_data)))
            got |= LINUX_EPOLLIN;
        return got | (want & LINUX_EPOLLOUT);
    }
    if(is_pipe(fd))
    {
        if(pipe_hupped[fd])
            got |= LINUX_EPOLLHUP | (want & (LINUX_EPOLLIN | LINUX_EPOLLRDHUP));
        return got | (want & LINUX_EPOLLOUT);
    }
    if(FD_ISSET(fd, r))
        got |= LINUX_EPOLLIN;
    if(FD_ISSET(fd, w))
        got |= LINUX_EPOLLOUT;
    if(connect_pending[fd] && (got & LINUX_EPOLLOUT))
    {
        connect_pending[fd] = 0;
        int err = 0;
        socklen_t len = sizeof(err);
        if(getsockopt(fd, SOL_SOCKET, SO_ERROR, &err, &len) == 0 && err)
            got = (got & ~LINUX_EPOLLOUT) | LINUX_EPOLLERR;
    }
    return got;
}

/* Waits up to wait_ms (0: just looks) for one of the sockets, then reports
   the events of every registered fd. */
static int collect_events(struct linux_epoll_event* ee, int maxevents, int wait_ms)
{
    fd_set r, w;
    int nfds = socket_sets(&r, &w);
    sock_wait(nfds, &r, &w, wait_ms);
    int wake = tun_wait_fd();
    if(wake >= 0 && wake < (int)FD_SETSIZE && FD_ISSET(wake, &r))
    {
        tun_wait_drain();
        tun_may_have_data = 1; /* a packet, or another loader event */
    }
    else if(wait_ms && !tun_wait_active())
        tun_may_have_data = 1; /* older payload: look at the device again */
    int idx = 0;
    for(int fd = 0; fd <= epoll_maxfd && fd < (int)FD_SETSIZE && idx < maxevents; fd++)
    {
        if(!epoll_registered[fd])
            continue;
        unsigned int got = fd_events(fd, &r, &w);
        if(got)
            ee[idx++] = (struct linux_epoll_event){got, epoll_per_fd_data[fd]};
    }
    return idx;
}

/* Ends the command that the app runs if it is over its time. */
static void end_late_command(void)
{
    static const char message[] = "The Hamachi engine did not answer.\n";
    if(!is_in_popen || ldr_monotonic_ms() < cli_deadline)
        return;
    popen_write(message, sizeof(message) - 1);
    impl_exit(1);
}

int impl_epoll_wait(int fd, struct linux_epoll_event* ee, int maxevents, int timeout)
{
    if(fd != 65536 || !epoll_rs)
    {
        errno = EBADF;
        return -1;
    }
    if(maxevents <= 0)
    {
        errno = EINVAL;
        return -1;
    }
    engine_loop_turn();
    end_late_command();
    long long deadline = timeout > 0 ? ldr_monotonic_ms() + timeout : 0;
    int wait_ms = 0;
    for(;;)
    {
        int n = collect_events(ee, maxevents, wait_ms);
        if(n > 0 || timeout == 0)
            return n;
        wait_ms = tun_wait_active() ? EPOLL_SLEEP_MS : EPOLL_POLL_MS;
        if(timeout > 0)
        {
            long long left = deadline - ldr_monotonic_ms();
            if(left <= 0)
                return 0;
            if(left < wait_ms)
                wait_ms = (int)left;
        }
        end_late_command();
    }
}

int impl_pipe(int fds[2])
{
    int ans = pipe(fds);
    if(ans != 0)
        return ans;
    /* Track both ends so resource_collect() closes them when the engine
       exits: hamachid creates a pipe per worker thread (azure_check, DNS),
       and an untracked pipe would outlive every engine restart.
       register_fd() closes a descriptor it cannot track. */
    if(register_fd(fds[0]) < 0)
    {
        int saved = errno;
        close(fds[1]);
        errno = saved;
        return -1;
    }
    if(register_fd(fds[1]) < 0)
    {
        int saved = errno;
        impl_close(fds[0]);
        errno = saved;
        return -1;
    }
    if(fds[0] < FD_SETSIZE && fds[1] < FD_SETSIZE)
    {
        pipe_peer[fds[0]] = fds[1];
        pipe_peer[fds[1]] = fds[0];
        pipe_hupped[fds[0]] = pipe_hupped[fds[1]] = 0;
    }
    return 0;
}

/* The result of a native socket call, with errno as the engine expects
   it. */
static ssize_t linux_result(ssize_t result)
{
    if(result < 0)
        errno = linux_errno(errno);
    return result;
}

int impl_socket(int domain, int type, int protocol)
{
    if(domain == 10)
        domain = AF_INET6;
    int ans = socket(domain, type, protocol);
    return register_fd(linux_result(ans));
}

union bsd_addr
{
    struct sockaddr addr;
    struct sockaddr_in addr_in;
    struct sockaddr_in6 addr_in6;
    struct sockaddr_un addr_un;
};

union linux_addr
{
    struct linux_sockaddr addr;
    struct linux_sockaddr_in addr_in;
    struct linux_sockaddr_in6 addr_in6;
    struct linux_sockaddr_un addr_un;
};

void linux_addr_to_bsd_addr(const struct linux_sockaddr* addr, union bsd_addr* bsd_addr, socklen_t* bsd_len, const char* fn)
{
    if(addr->sa_family == AF_INET)
    {
        /* The rest zeroed: the kernel keeps an interface's address as it
           gets it, and bind() compares all 16 bytes of it with the address
           a program asks for (ifa_ifwithaddr). */
        struct linux_sockaddr_in* addr_in = (void*)addr;
        memset(&bsd_addr->addr_in, 0, sizeof(bsd_addr->addr_in));
        bsd_addr->addr_in.sin_len = sizeof(bsd_addr->addr_in);
        bsd_addr->addr_in.sin_family = AF_INET;
        bsd_addr->addr_in.sin_addr.s_addr = addr_in->sin_addr.s_addr;
        bsd_addr->addr_in.sin_port = addr_in->sin_port;
        *bsd_len = sizeof(bsd_addr->addr_in);
    }
    else if(addr->sa_family == 10)
    {
        struct linux_sockaddr_in6* addr_in6 = (void*)addr;
        memset(&bsd_addr->addr_in6, 0, sizeof(bsd_addr->addr_in6));
        bsd_addr->addr_in6.sin6_len = sizeof(bsd_addr->addr_in6);
        bsd_addr->addr_in6.sin6_family = AF_INET6;
        bsd_addr->addr_in6.sin6_port = addr_in6->sin6_port;
        memcpy(&bsd_addr->addr_in6.sin6_addr, &addr_in6->sin6_addr, 16);
        *bsd_len = sizeof(bsd_addr->addr_in6);
    }
    else if(addr->sa_family == AF_UNIX)
    {
        struct linux_sockaddr_un* addr_un = (void*)addr;
        bsd_addr->addr_un.sun_family = AF_UNIX;
        dbg_printf("%s(AF_UNIX, \"%s\")\n", fn, addr_un->sun_path);
        char* pp = build_fake_path(addr_un->sun_path);
        if(!pp)
        {
            *bsd_len = 0;   /* callers fail the call */
            return;
        }
        strncpy(bsd_addr->addr_un.sun_path, pp, sizeof(bsd_addr->addr_un.sun_path));
        bsd_addr->addr_un.sun_path[sizeof(bsd_addr->addr_un.sun_path)-1] = 0;
        *bsd_len = sizeof(bsd_addr->addr_un);
        free(pp);
    }
    else
        *bsd_len = 0;
}

void bsd_addr_to_linux_addr(const struct sockaddr* addr, union linux_addr* linux_addr, socklen_t* linux_len, const char* fn)
{
    if(addr->sa_family == AF_INET)
    {
        struct sockaddr_in* addr_in = (void*)addr;
        linux_addr->addr_in.sin_family = AF_INET;
        linux_addr->addr_in.sin_addr.s_addr = addr_in->sin_addr.s_addr;
        linux_addr->addr_in.sin_port = addr_in->sin_port;
        *linux_len = sizeof(linux_addr->addr_in);
    }
    else if(addr->sa_family == AF_INET6)
    {
        struct sockaddr_in6* addr_in6 = (void*)addr;
        linux_addr->addr_in6.sin6_family = 10;
        linux_addr->addr_in6.sin6_port = addr_in6->sin6_port;
        memcpy(&linux_addr->addr_in6.sin6_addr, &addr_in6->sin6_addr, 16);
        *linux_len = sizeof(linux_addr->addr_in6);
    }
    else if(addr->sa_family == AF_UNIX)
    {
        struct sockaddr_un* addr_un = (void*)addr;
        linux_addr->addr_un.sun_family = AF_UNIX;
        linux_addr->addr_un.sun_path[0] = 0;
        *linux_len = sizeof(linux_addr->addr_un);
    }
    else
        *linux_len = 0;
}

int impl_bind(int sockfd, const struct linux_sockaddr* addr, socklen_t l)
{
    union bsd_addr bsd_addr;
    socklen_t bsd_len;
    linux_addr_to_bsd_addr(addr, &bsd_addr, &bsd_len, "bind");
    if(!bsd_len)
    {
        errno = ENOSYS;
        return -1;
    }
    return linux_result(bind(sockfd, &bsd_addr.addr, bsd_len));
}

int impl_connect(int sockfd, const struct linux_sockaddr* addr, socklen_t l)
{
    union bsd_addr bsd_addr;
    socklen_t bsd_len;
    linux_addr_to_bsd_addr(addr, &bsd_addr, &bsd_len, "connect");
    if(!bsd_len)
    {
        errno = ENOSYS;
        return -1;
    }
    if(addr->sa_family == AF_INET)
    {
        dbg_printf("connect(AF_INET, %d, %hd)\n", ((const struct linux_sockaddr_in*)addr)->sin_addr.s_addr, ((const struct linux_sockaddr_in*)addr)->sin_port);
        if(((const struct linux_sockaddr_in*)addr)->sin_addr.s_addr == htonl(0xa9fea9fe))
        {
            errno = linux_errno(EHOSTUNREACH);
            return -1;
        }
    }
    if(is_in_popen)
    {
        /* The first exchange with the daemon is a blocking read, which the
           engine starts again when it times out: impl_recv() looks at the
           time of the command each time. */
        struct timeval limit = {1, 0};
        setsockopt(sockfd, SOL_SOCKET, SO_RCVTIMEO, &limit, sizeof(limit));
    }
    int ans = connect(sockfd, &bsd_addr.addr, bsd_len);
    /* Completion of a non-blocking connect is reported by impl_epoll_wait. */
    if(sockfd >= 0 && sockfd < FD_SETSIZE && (ans == 0 || errno == EINPROGRESS))
        connect_pending[sockfd] = 1;
    return linux_result(ans);
}

int impl_chmod(const char* path, mode_t mode)
{
    dbg_printf("chmod(\"%s\", 0%o)\n", path, mode);
    return 0;
}

void tuntap_set_hwaddr(char*);
void tuntap_set_ipaddr(in_addr_t);
void tuntap_set_brdaddr(in_addr_t);
ssize_t tuntap_read(int, char*, size_t);
ssize_t tuntap_write(int, const char*, size_t);

int impl_ioctl(int fd, int cmd, void* data)
{
    dbg_printf("ioctl(%d, %d, ...)\n", fd, cmd);
    struct linux_ifreq* r = data;
    if(cmd == 0x400454ca) // TUNSETIFF
    {
        if(tun_fd != -1)
        {
            dbg_printf("FATAL: tried to create 2 tun interfaces!\n");
            abort();
        }
        tun_fd = fd;
        /* A payload loaded by an older build (it stays until the console
           reboots) does not have the capability and blocks on reads: then
           the tun fd is only reported for the fake ARP packets. */
        int caps = 0;
        tun_nonblocking = ioctl(fd, TUN_IOC_GET_CAPS, &caps) == 0
                          && (caps & TUN_CAP_NONBLOCKING_READ);
        tun_may_have_data = 1;
        /* The waiter needs a descriptor that lives as long as the process:
           the daemon's own, of which this one is a dup(). */
        if(tun_nonblocking && g_tun_hold_fd >= 0)
            tun_wait_start(g_tun_hold_fd);
        dbg_printf("TUNSETIFF!\n");
        if(r->ifr_ifru.ifru_flags != (LINUX_IFF_TAP | LINUX_IFF_NO_PI))
        {
            dbg_printf("unknown flags value: %hd\n", r->ifr_ifru.ifru_flags);
            errno = ENOTTY;
            return -1;
        }
        dbg_printf("requested interface name: %s\n", r->ifr_ifrn.ifrn_name);
        return 0;
    }
    else if(cmd == 35108) // SIOCSIFHWADDR
    {
        dbg_printf("SIOCSIFHWADDR!\n");
        tuntap_set_hwaddr(r->ifr_ifru.ifru_hwaddr.sa_data);
        return 0;
    }
    else if(cmd == 35106) // SIOCSIFMTU
    {
        /* The engine's MTU (Hamachi's, 1404) goes to the driver. A driver
           loaded before TUN_IOC_SET_MTU existed (until the console
           reboots) keeps 512, and the engine is not told. */
        int mtu = r->ifr_ifru.ifru_mtu;
        if(g_tun_hold_fd < 0 || ioctl(g_tun_hold_fd, TUN_IOC_SET_MTU, &mtu) < 0)
        {
            int err = g_tun_hold_fd < 0 ? EBADF : errno;
            stdio_lock();
            printf("[ldr] tun MTU %d not set (errno %d)\n", mtu, err);
            stdio_unlock();
        }
        return 0;
    }
    else if(cmd == 35091) // SIOCGIFLAGS
    {
        dbg_printf("SIOCGIFLAGS! (stub)\n");
        return 0;
    }
    else if(cmd == 35092) // SIOCSIFLAGS
    {
        dbg_printf("SIOCSIFLAGS! (stub)\n");
        return 0;
    }
    else if(cmd == 35094 /*SIOCSIFADDR*/ || cmd == 35100 /*SIOCSIFNETMASK*/ || cmd == 35098 /*SIOCSIFBRDADDR*/)
    {
        /* An ifreq holds an IPv4 address; the engine's IPv6 requests have
           another layout. */
        if(r->ifr_ifru.ifru_addr.sa_family != AF_INET)
        {
            errno = linux_errno(EAFNOSUPPORT);
            return -1;
        }
        int tun_idx = 0;
        ioctl(tun_fd, TUN_IOC_GET_INDEX, &tun_idx);
        struct ifreq ifr;
        memset(&ifr, 0, sizeof(ifr));
        sprintf(ifr.ifr_name, "tun%d", tun_idx);
        //ifr.ifr_addr = r->ifr_ifru.ifru_addr;
        socklen_t l;
        if(cmd == 35094)
        {
            dbg_printf("SIOCSIFADDR!\n");
            linux_addr_to_bsd_addr(&r->ifr_ifru.ifru_addr, (union bsd_addr*)&ifr.ifr_addr, &l, "ioctl");
            cmd = SIOCSIFADDR;
            tuntap_set_ipaddr(((struct sockaddr_in*)&ifr.ifr_addr)->sin_addr.s_addr);
            ifr.ifr_addr.sa_len = l;
        }
        else if(cmd == 35100)
        {
            dbg_printf("SIOCSIFNETMASK!\n");
            linux_addr_to_bsd_addr(&r->ifr_ifru.ifru_netmask, (union bsd_addr*)&ifr.ifr_addr, &l, "ioctl");
            cmd = SIOCSIFNETMASK;
            ifr.ifr_addr.sa_len = l;
        }
        else
        {
            dbg_printf("SIOCSIFBRDADDR!\n");
            linux_addr_to_bsd_addr(&r->ifr_ifru.ifru_broadaddr, (union bsd_addr*)&ifr.ifr_broadaddr, &l, "ioctl");
            cmd = SIOCSIFBRDADDR;
            ifr.ifr_broadaddr.sa_len = l;
            tuntap_set_brdaddr(((struct sockaddr_in*)&ifr.ifr_broadaddr)->sin_addr.s_addr);
        }
        int ans = ioctl(fd, (unsigned)cmd, &ifr);
        dbg_printf("ans = %d, errno = %d\n", ans, errno);
        return linux_result(ans);
    }
    /* Bridges, routes, IPv6 addresses: the engine reports the failure and
       goes on without. */
    dbg_printf("unknown ioctl\n");
    errno = ENOTTY;
    return -1;
}

int impl_accept(int sock, struct linux_sockaddr* addr, socklen_t* l)
{
    int ans;
    if(!addr || !l)
    {
        ans = accept(sock, 0, 0);
        dbg_printf("accept(%d, NULL) = %d\n", sock, ans);
    }
    else
    {
        union bsd_addr a_b;
        union linux_addr a_l;
        socklen_t ll = sizeof(a_b);
        ans = accept(sock, &a_b.addr, &ll);
        if(ans >= 0)
        {
            bsd_addr_to_linux_addr(&a_b.addr, &a_l, &ll, "accept");
            if(ll > *l)
                ll = *l;
            memcpy(addr, &a_l, ll);
        }
        dbg_printf("accept(%d, ...) = %d\n", sock, ans);
    }
    /* Register the accepted fd as a resource so resource_collect closes
       it at impl_exit / my_exit. Without this, every accept inside the
       daemon's hamachid setjmp/longjmp loop leaks a kernel fd. */
    return register_fd(linux_result(ans));
}

ssize_t impl_send(int fd, void* data, size_t sz, int flags)
{
    dbg_printf("send(%d, %p, %llu, %d)...\n", fd, data, sz, flags);
    ssize_t ans = send(fd, data, sz, flags);
    dbg_printf("send(%d, %p, %llu, %d) = %lld\n", fd, data, sz, flags, ans);
    return linux_result(ans);
}

ssize_t impl_recv(int fd, void* data, size_t sz, int flags)
{
    dbg_printf("recv(%d, %p, %llu, %d)...\n", fd, data, sz, flags);
    ssize_t ans = recv(fd, data, sz, flags);
    if(ans < 0 && errno == EAGAIN)
        end_late_command();
    dbg_printf("recv(%d, %p, %llu, %d) = %lld\n", fd, data, sz, flags, ans);
    return linux_result(ans);
}

int impl_fcntl(int fd, int cmd, int arg)
{
    dbg_printf("fcntl(%d, %d, %d)\n", fd, cmd, arg);
    if(cmd == F_GETFL)
    {
        int q = fcntl(fd, F_GETFL);
        int ans = (q & 3);
        if(q & O_NONBLOCK)
            ans |= 2048; // O_NONBLOCK
        return ans;
    }
    else if(cmd == F_SETFL)
    {
        int q = (arg & 3);
        if(arg & 2048) // O_NONBLOCK
            q |= O_NONBLOCK;
        return fcntl(fd, F_SETFL, q);
    }
    else
    {
        dbg_printf("fcntl(fd, %d) = ?\n", cmd);
        abort();
    }
}

struct laax
{
    struct linux_addrinfo ai;
    union linux_addr sa;
};

struct host_addrinfo {
	int ai_flags;
	int ai_family;
	int ai_socktype;
	int ai_protocol;
	socklen_t ai_addrlen;
	struct sockaddr *ai_addr;
	char *ai_canonname;
	struct host_addrinfo *ai_next;
};

static void res_addrinfo(void* h)
{
    free(((struct linux_addrinfo*)h)->ai_canonname);
}

void bsd_to_linux_addrinfo(struct host_addrinfo* arg, struct linux_addrinfo** ans)
{
    while(arg)
    {
        struct laax* i = resource_alloc(sizeof(*i), res_addrinfo);
        if(!i)
            break; /* return the entries converted so far, NULL-terminated */
        i->ai.ai_flags = arg->ai_flags;
        i->ai.ai_family = (arg->ai_family==AF_INET6?10:arg->ai_family);
        i->ai.ai_socktype = arg->ai_socktype;
        i->ai.ai_protocol = arg->ai_protocol;
        bsd_addr_to_linux_addr(arg->ai_addr, &i->sa, &i->ai.ai_addrlen, "getaddrinfo");
        i->ai.ai_addr = &i->sa.addr;
        /* getaddrinfo only fills ai_canonname on the first entry, and only
           with AI_CANONNAME: strdup(NULL) would crash on every other result. */
        i->ai.ai_canonname = arg->ai_canonname ? strdup(arg->ai_canonname) : 0;
        *ans = (struct linux_addrinfo*)i;
        ans = &i->ai.ai_next;
        arg = arg->ai_next;
    }
    *ans = 0;
}

int impl_getaddrinfo(const char* node, const char* service, const struct linux_addrinfo* hints, struct linux_addrinfo** res)
{
    dbg_printf("getaddrinfo(\"%s\", \"%s\", %p, %p)\n", node, service, hints, res);
    struct host_addrinfo bsd_hints;
    bsd_hints.ai_flags = hints->ai_flags;
    bsd_hints.ai_family = (hints->ai_family==10?AF_INET6:hints->ai_family);
    bsd_hints.ai_socktype = hints->ai_socktype;
    bsd_hints.ai_protocol = hints->ai_protocol;
    struct host_addrinfo* bsd_res = 0;
    //install_signal_handler();
    //set_rflags(258);
    int ans = getaddrinfo(node, service, (struct addrinfo*)&bsd_hints, (struct addrinfo**)&bsd_res);
    //set_rflags(2);
    dbg_printf("res=%d errno=%d\n", ans, errno);
    if(bsd_res)
    {
        bsd_to_linux_addrinfo(bsd_res, res);
        freeaddrinfo((struct addrinfo*)bsd_res);
    }
    else
        *res = 0;
    return ans;
}

void impl_freeaddrinfo(struct linux_addrinfo* ai)
{
    while(ai)
    {
        struct linux_addrinfo* i = ai->ai_next;
        resource_free(ai);
        ai = i;
    }
}

int impl_getsockname(int sock, struct linux_sockaddr* addr, socklen_t* addrlen)
{
    union bsd_addr b_addr;
    socklen_t sz = sizeof(b_addr);
    int ans = getsockname(sock, &b_addr.addr, &sz);
    union linux_addr l_addr;
    if(ans < 0)
        return linux_result(ans);
    bsd_addr_to_linux_addr(&b_addr.addr, &l_addr, &sz, "getsockname");
    if(sz > *addrlen)
        sz = *addrlen;
    *addrlen = sz;
    memcpy(addr, &l_addr, sz);
    return ans;
}

int impl_getpeername(int sock, struct linux_sockaddr* addr, socklen_t* addrlen)
{
    union bsd_addr b_addr;
    socklen_t sz = sizeof(b_addr);
    int ans = getpeername(sock, &b_addr.addr, &sz);
    union linux_addr l_addr;
    if(ans < 0)
        return linux_result(ans);
    bsd_addr_to_linux_addr(&b_addr.addr, &l_addr, &sz, "getpeername");
    if(sz > *addrlen)
        sz = *addrlen;
    *addrlen = sz;
    memcpy(addr, &l_addr, sz);
    return ans;
}

/* The size of a socket buffer. The engine asks for 1.2 MB on its UDP socket;
   Linux, without failing, gives at most net.core.rmem_max, 208 KB by
   default. Close to that here: over 180 full packets, where the PS4's
   default of 42080 bytes holds 29, and a stuck engine cannot hold much of
   the console's network memory. A size that the kernel refuses is halved. */
#define SOCKET_BUFFER_MAX (256 * 1024)

static void set_buffer_size(int sockfd, int name, int asked)
{
    int size = asked < SOCKET_BUFFER_MAX ? asked : SOCKET_BUFFER_MAX;
    while(size > 0 && setsockopt(sockfd, SOL_SOCKET, name, &size, sizeof(size)))
        size /= 2;
    stdio_lock();
    printf("[ldr] socket %s buffer: %d bytes, %d asked\n", name == SO_RCVBUF ? "receive" : "send", size, asked);
    stdio_unlock();
}

/* An option that the loader does not know succeeds without effect. */
int impl_setsockopt(int sockfd, int level, int optname, const void* optval, socklen_t optlen)
{
    dbg_printf("setsockopt(%d, %d, %d, %p, %d)\n", sockfd, level, optname, optval, optlen);
    int nlevel, name;
    if(!native_sockopt(level, optname, &nlevel, &name))
        return 0;
    if(nlevel == SOL_SOCKET && (name == SO_RCVBUF || name == SO_SNDBUF) && optlen == sizeof(int))
    {
        set_buffer_size(sockfd, name, *(const int*)optval);
        return 0;
    }
    return linux_result(setsockopt(sockfd, nlevel, name, optval, optlen));
}

/* An option that the loader does not know reads as 0. */
int impl_getsockopt(int sockfd, int level, int optname, void* optval, socklen_t* optlen)
{
    dbg_printf("getsockopt(%d, %d, %d, %p, %d)\n", sockfd, level, optname, optval, *optlen);
    int nlevel, name;
    if(native_sockopt(level, optname, &nlevel, &name))
        return linux_result(getsockopt(sockfd, nlevel, name, optval, optlen));
    memset(optval, 0, *optlen);
    return 0;
}

int impl_sendto(int sockfd, const void* buf, size_t len, int flags, const struct linux_sockaddr* sa, socklen_t l)
{
    union bsd_addr a;
    linux_addr_to_bsd_addr(sa, &a, &l, "sendto");
    return linux_result(sendto(sockfd, buf, len, flags, &a.addr, l));
}

int impl_recvfrom(int sockfd, void* buf, size_t len, int flags, struct linux_sockaddr* sa, socklen_t* l)
{
    union bsd_addr a;
    socklen_t ll = sizeof(a);
    int ans = recvfrom(sockfd, buf, len, flags, &a.addr, &ll);
    if(ans < 0)
        return linux_result(ans);
    union linux_addr aa;
    bsd_addr_to_linux_addr(&a.addr, &aa, &ll, "recvfrom");
    if(ll > *l)
        ll = *l;
    *l = ll;
    memcpy(sa, &aa.addr, ll);
    return ans;
}

int impl_sigemptyset(void* p)
{
    dbg_printf("sigemptyset(%p)\n", p);
    return 0;
}

int impl_sigaction(int signum, const void* act, void* oldact)
{
    dbg_printf("sigaction(%d, %p, %p\n", signum, act, oldact);
    return 0;
}

ssize_t impl_read(int fd, void* buf, size_t cnt)
{
    if(fd == tun_fd)
    {
        /* Keep reporting the tun fd while reads return packets, so that a
           burst is drained at once (see impl_epoll_wait). */
        ssize_t ans = tuntap_read(fd, (char*)buf, cnt);
        tun_may_have_data = ans > 0;
        if(ans <= 0)
            tun_wait_arm();
        return ans;
    }
    return linux_result(read(fd, buf, cnt));
}

ssize_t impl_write(int fd, const void* buf, size_t cnt)
{
    if(fd == tun_fd)
        return tuntap_write(fd, (const char*)buf, cnt);
    else if(fd == 1 && is_in_popen)
    {
        popen_write(buf, cnt);
        return cnt;
    }
    else
        return linux_result(write(fd, buf, cnt));
}

int impl_gethostname(char* tgt, int l)
{
    if(l < 10)
    {
        errno = 36;
        return -1;
    }
    strcpy(tgt, "localhost");
    return 0;
}

int impl_fclose(FILE* f)
{
    FILE** fp = (FILE**)f;
    int ans = (*fp == log_handle) ? 0 : fclose(*fp);
    *fp = 0;
    resource_free(f);
    return ans;
}

int impl_fflush(FILE* f)
{
    stdio_lock();
    int ans = fflush(*(FILE**)f);
    stdio_unlock();
    return ans;
}

int impl_fileno(FILE* f)
{
    return fileno(*(FILE**)f);
}

ssize_t impl_fread(void* data, size_t sz, size_t nmemb, FILE* f)
{
    return fread(data, sz, nmemb, *(FILE**)f);
}

ssize_t impl_fwrite(const void* data, size_t sz, size_t nmemb, FILE* f)
{
    if(*(FILE**)f == stdout && is_in_popen)
    {
        popen_write(data, sz*nmemb);
        return nmemb;
    }
    stdio_lock();
    ssize_t ans = fwrite(data, sz, nmemb, *(FILE**)f);
    if(*(FILE**)f == log_handle)
        fwrite(data, sz, nmemb, stdout);
    stdio_unlock();
    return ans;
}

DIR* impl_opendir(const char* path)
{
    dbg_printf("opendir(%s)\n", path);
    return 0;
}

char* impl_strdup(const char* s)
{
    size_t l = strlen(s);
    char* ans = resource_alloc(l+1, res_memory);
    if(ans)
        memcpy(ans, s, l+1);
    return ans;
}

/* === libc functions imported by hamachid (an unresolved import becomes
   an abort() stub, see stub_gen.c) === */

/* pthread_cancel: called only by azure_check's destructor (0x4cc10b) to stop
   its worker thread. The worker finishes on its own within ~250 ms, so a
   no-op is safe; the native cancel would unwind glibc-built frames. */
int impl_pthread_cancel(void* t) { (void)t; return 0; }

/* popen: hamachid's only call (0x4c209d) runs
   `cat /etc/resolv.conf | grep search | sed ...` to read DNS search domains,
   and hands the result to fgets() without a NULL check. There is no shell on
   a PS4: report failure; impl_fgets() accepts the NULL stream. */
FILE* impl_popen(const char* cmd, const char* mode)
{
    (void)cmd; (void)mode;
    errno = 38; /* ENOSYS */
    return NULL;
}

/* fgets on a loader FILE handle (a pointer to the native FILE*). */
char* impl_fgets(char* s, int sz, FILE* f)
{
    if(!s || sz <= 0 || !f) return NULL;
    FILE* real = *(FILE**)f;
    int i = 0;
    while(i < sz - 1)
    {
        char c;
        size_t n = fread(&c, 1, 1, real);
        if(n != 1) break;
        s[i++] = c;
        if(c == '\n') break;
    }
    if(i == 0) return NULL;
    s[i] = 0;
    return s;
}

/* errno holds Linux numbers after a socket call (linux_net.c). */
char* impl_strerror(int number)
{
    return strerror(native_errno(number));
}

/* getnameinfo: hamachid's only call (0x50b686, reverse DNS in its resolver
   thread) just skips the result on any non-zero return. */
#define LINUX_EAI_FAIL (-4)
int impl_getnameinfo(const void* sa, socklen_t salen, char* host, socklen_t hostlen,
                     char* serv, socklen_t servlen, int flags)
{
    (void)sa; (void)salen; (void)host; (void)hostlen;
    (void)serv; (void)servlen; (void)flags;
    return LINUX_EAI_FAIL;
}

/* poll: hamachid's only call (0x658771) is OpenSSL's entropy gathering:
   poll(/dev/urandom opened O_NONBLOCK, POLLIN, 10 ms), then read() on
   POLLIN. The native poll() blocks on the PS4 (see impl_epoll_wait); a
   device that is read non-blocking may simply be reported ready, so that
   the read happens and OpenSSL gets its system entropy. */
#define LINUX_POLLIN 0x001
#define LINUX_POLLOUT 0x004
struct linux_pollfd
{
    int fd;
    short events;
    short revents;
};

int impl_poll(struct linux_pollfd* fds, unsigned long nfds, int timeout)
{
    (void)timeout;
    int ready = 0;
    for(unsigned long i = 0; i < nfds; i++)
    {
        fds[i].revents = fds[i].events & (LINUX_POLLIN | LINUX_POLLOUT);
        if(fds[i].revents)
            ready++;
    }
    return ready;
}
