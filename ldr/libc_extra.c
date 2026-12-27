/*
libc functions imported by hamachid 2.1.0.203 that the loader did not
translate. An untranslated import becomes an abort() stub (stub_gen.c): the
daemon dies the first time the engine calls it. Console-observed on 10.50:
"FATAL: toupper stub called!" a few seconds after login, the peer turning
into a phantom on the other members and then going offline.

Call sites were located in the binary (blobs/hamachid); the ones below are
reachable in normal operation:
  toupper .......... host names (".LOCAL")
  wcslen, wmemcmp,
  towlower ......... wide strings packed into network messages (netbuf.h)
  rename, getpwuid,
  wait ............. log rotation (".old")
  mktime, fseek,
  ftell, perror .... chat (IM) log, date parsing
  gmtime_r, sscanf,
  strtoul,
  __*_chk .......... OpenSSL (X.509 / TLS)
  feof, ferror,
  fputs, fputc ..... file and tty I/O
The others (dl*, if_*, tc*, backtrace, strsignal) are given harmless
failures instead of an abort, so that an unexpected path degrades instead
of killing the daemon.

Conventions: a FILE* seen by the engine points to a slot holding the native
FILE* (glue.c); wchar_t is 4 bytes on Linux; error numbers are Linux ones.
*/

#include <ctype.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <sys/socket.h>
#include "linux_structs.h"
#include "stdio_lock.h"
/* The FreeBSD headers turn these into macros over FreeBSD libc internals
   (__isthreaded, __stdoutp) that the PS4 libc does not have: use the
   functions and the plain symbol, as glue.c does. */
#undef feof
#undef ferror
#undef stdout
extern FILE* stdout;
int feof(FILE*);
int ferror(FILE*);

#define LINUX_ECHILD 10
#define LINUX_ENOTTY 25
#define LINUX_ENOSYS 38
#define LINUX_ENODEV 19

extern FILE* log_handle;
extern int is_in_popen;
void popen_write(const void*, size_t);
int* impl___errno_location(void);

static void set_errno(int linux_errno)
{
    *impl___errno_location() = linux_errno;
}

static FILE* native_file(FILE* f)
{
    return f ? *(FILE**)f : NULL;
}

/* ---- characters and wide strings (Linux wchar_t / wint_t: 32 bits) ---- */

int impl_toupper(int c)
{
    return (c >= 'a' && c <= 'z') ? c - 'a' + 'A' : c;
}

int impl_isalnum(int c)
{
    return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z');
}

uint32_t impl_towlower(uint32_t c)
{
    return (c >= 'A' && c <= 'Z') ? c - 'A' + 'a' : c;
}

size_t impl_wcslen(const uint32_t* s)
{
    size_t n = 0;
    while(s[n])
        n++;
    return n;
}

int impl_wmemcmp(const uint32_t* a, const uint32_t* b, size_t n)
{
    for(size_t i = 0; i < n; i++)
        if(a[i] != b[i])
            return a[i] < b[i] ? -1 : 1;
    return 0;
}

/* ---- fortified string functions (glibc _FORTIFY_SOURCE) ---- */

void* impl___memset_chk(void* dst, int c, size_t len, size_t dstlen)
{
    if(len > dstlen)
        abort();
    return memset(dst, c, len);
}

char* impl___strcat_chk(char* dst, const char* src, size_t dstlen)
{
    if(strlen(dst) + strlen(src) + 1 > dstlen)
        abort();
    return strcat(dst, src);
}

char* impl___strncpy_chk(char* dst, const char* src, size_t n, size_t dstlen)
{
    if(n > dstlen)
        abort();
    return strncpy(dst, src, n);
}

/* ---- time: struct tm differs (Linux has tm_gmtoff / tm_zone) ---- */

static void to_linux_tm(const struct tm* x, struct linux_tm* t)
{
    t->tm_sec = x->tm_sec;
    t->tm_min = x->tm_min;
    t->tm_hour = x->tm_hour;
    t->tm_mday = x->tm_mday;
    t->tm_mon = x->tm_mon;
    t->tm_year = x->tm_year;
    t->tm_wday = x->tm_wday;
    t->tm_yday = x->tm_yday;
    t->tm_isdst = x->tm_isdst;
    t->tm_gmtoff = 0;
    t->tm_zone = "UTC";
}

static void from_linux_tm(const struct linux_tm* t, struct tm* x)
{
    memset(x, 0, sizeof(*x));
    x->tm_sec = t->tm_sec;
    x->tm_min = t->tm_min;
    x->tm_hour = t->tm_hour;
    x->tm_mday = t->tm_mday;
    x->tm_mon = t->tm_mon;
    x->tm_year = t->tm_year;
    x->tm_isdst = t->tm_isdst;
}

struct linux_tm* impl_gmtime_r(const time_t* t, struct linux_tm* out)
{
    struct tm x;
    if(!gmtime_r(t, &x))
        return NULL;
    to_linux_tm(&x, out);
    return out;
}

time_t impl_mktime(struct linux_tm* t)
{
    struct tm x;
    from_linux_tm(t, &x);
    time_t ans = mktime(&x);
    if(ans != (time_t)-1)
    {
        /* mktime normalizes its argument: hand the result back. */
        long gmtoff = t->tm_gmtoff;
        const char* zone = t->tm_zone;
        to_linux_tm(&x, t);
        t->tm_gmtoff = gmtoff;
        t->tm_zone = zone;
    }
    return ans;
}

/* ---- FILE functions on loader handles ---- */

int impl_feof(FILE* f)
{
    return feof(native_file(f));
}

int impl_ferror(FILE* f)
{
    return ferror(native_file(f));
}

int impl_fseek(FILE* f, long off, int whence)
{
    return fseek(native_file(f), off, whence); /* SEEK_* are the same */
}

long impl_ftell(FILE* f)
{
    return ftell(native_file(f));
}

int impl_fputs(const char* s, FILE* f)
{
    FILE* fp = native_file(f);
    if(fp == stdout && is_in_popen)
    {
        popen_write(s, strlen(s));
        return 1;
    }
    stdio_lock();
    int ans = fputs(s, fp);
    stdio_unlock();
    return ans;
}

int impl_fputc(int c, FILE* f)
{
    FILE* fp = native_file(f);
    if(fp == stdout && is_in_popen)
    {
        char ch = (char)c;
        popen_write(&ch, 1);
        return (unsigned char)c;
    }
    stdio_lock();
    int ans = fputc(c, fp);
    stdio_unlock();
    return ans;
}

void impl_perror(const char* s)
{
    if(log_handle)
    {
        stdio_lock();
        fprintf(log_handle, "%s: error %d\n", s ? s : "", *impl___errno_location());
        fflush(log_handle);
        stdio_unlock();
    }
}

/* ---- processes and users: none on the PS4 ---- */

void* impl_getpwuid(unsigned int uid)
{
    (void)uid;
    return NULL;
}

int impl_wait(int* status)
{
    (void)status;
    set_errno(LINUX_ECHILD);
    return -1;
}

/* ---- terminal: the daemon has none ---- */

int impl_tcgetattr(int fd, void* t)
{
    (void)fd; (void)t;
    set_errno(LINUX_ENOTTY);
    return -1;
}

int impl_tcsetattr(int fd, int act, const void* t)
{
    (void)fd; (void)act; (void)t;
    set_errno(LINUX_ENOTTY);
    return -1;
}

/* ---- dynamic loading (OpenSSL DSO): not available ---- */

void* impl_dlopen(const char* name, int flags)
{
    (void)name; (void)flags;
    return NULL;
}

void* impl_dlsym(void* h, const char* name)
{
    (void)h; (void)name;
    return NULL;
}

char* impl_dlerror(void)
{
    return (char*)"dynamic loading is not supported";
}

int impl_dlclose(void* h)
{
    (void)h;
    return 0;
}

/* ---- network interface names (Linux bridge / netlink code) ---- */

unsigned int impl_if_nametoindex(const char* name)
{
    (void)name;
    set_errno(LINUX_ENODEV);
    return 0;
}

char* impl_if_indextoname(unsigned int idx, char* name)
{
    (void)idx; (void)name;
    set_errno(LINUX_ENODEV);
    return NULL;
}

void* impl_if_nameindex(void)
{
    set_errno(LINUX_ENOSYS);
    return NULL;
}

void impl_if_freenameindex(void* p)
{
    (void)p;
}

/* ---- crash handler ---- */

int impl_backtrace(void** buf, int size)
{
    (void)buf; (void)size;
    return 0;
}

char** impl_backtrace_symbols(void* const* buf, int size)
{
    (void)buf; (void)size;
    return NULL;
}

char* impl_strsignal(int sig)
{
    (void)sig;
    return (char*)"signal";
}
