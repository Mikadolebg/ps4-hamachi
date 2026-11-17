#include <stdio.h>
#include <stdarg.h>
#include <unistd.h>
#include <fcntl.h>
#include <time.h>

/* Diagnostic trace in /user/home/hamachi/daemon.log (readable over FTP),
   written by both the GUI and the daemon process. One line per call,
   appended with O_APPEND and flushed to disk: the last lines before a
   crash of the console are the ones that tell where it stopped. Past
   TRACE_MAX bytes the file becomes daemon.log.old and a new one starts.
   Failures (full disk, missing directory) are ignored: tracing must never
   break the app. */
#define TRACE_FILE "/user/home/hamachi/daemon.log"
#define TRACE_MAX  (512 * 1024)

void trace_log(const char* fmt, ...)
{
    char buf[512];
    struct timespec ts;
    clock_gettime(CLOCK_REALTIME, &ts);
    int n = snprintf(buf, sizeof(buf), "%lld.%03ld ",
                     (long long)ts.tv_sec, ts.tv_nsec / 1000000);
    if(n < 0 || n >= (int)sizeof(buf))
        return;
    va_list ap;
    va_start(ap, fmt);
    int m = vsnprintf(buf + n, sizeof(buf) - n - 1, fmt, ap);
    va_end(ap);
    if(m < 0)
        return;
    n += m;
    if(n >= (int)sizeof(buf) - 2)
        n = sizeof(buf) - 2;
    buf[n++] = '\n';
    int fd = open(TRACE_FILE, O_WRONLY | O_CREAT | O_APPEND, 0666);
    if(fd < 0)
        return;
    if(lseek(fd, 0, SEEK_END) > TRACE_MAX)
    {
        close(fd);
        rename(TRACE_FILE, TRACE_FILE ".old");
        fd = open(TRACE_FILE, O_WRONLY | O_CREAT | O_APPEND, 0666);
        if(fd < 0)
            return;
    }
    write(fd, buf, n);
    fsync(fd);
    close(fd);
}
