/* Host test for ldr/libc_extra.c:
     gcc -g -O1 -fsanitize=address,undefined -I ldr -o /tmp/tle \
         ldr/tests/test_libc_extra.c && /tmp/tle */
#include <assert.h>
#include <errno.h>
#include <stdio.h>
#include <string.h>

FILE* log_handle;
int is_in_popen;
static char popen_buf[64];
static size_t popen_len;
void popen_write(const void* p, size_t n)
{
    memcpy(popen_buf + popen_len, p, n);
    popen_len += n;
}
int* impl___errno_location(void) { return &errno; }
void stdio_lock(void) {}
void stdio_unlock(void) {}

#include "../libc_extra.c"

int main(void)
{
    assert(impl_toupper('a') == 'A' && impl_toupper('Z') == 'Z' && impl_toupper('.') == '.');
    assert(impl_isalnum('7') && impl_isalnum('q') && !impl_isalnum('-'));
    assert(impl_towlower('Q') == 'q' && impl_towlower(0x4e2d) == 0x4e2d);

    const uint32_t w[] = {'h', 0x4e2d, 'i', 0};   /* Linux wchar_t is 4 bytes */
    const uint32_t v[] = {'h', 0x4e2d, 'j', 0};
    assert(impl_wcslen(w) == 3);
    assert(impl_wmemcmp(w, v, 2) == 0 && impl_wmemcmp(w, v, 3) < 0 && impl_wmemcmp(v, w, 3) > 0);

    char buf[16] = "ab";
    assert(impl___strcat_chk(buf, "cd", sizeof(buf)) == buf && !strcmp(buf, "abcd"));
    assert(impl___memset_chk(buf, 'x', 3, sizeof(buf)) == buf && !memcmp(buf, "xxxd", 4));
    assert(impl___strncpy_chk(buf, "yz", 3, sizeof(buf)) == buf && !strcmp(buf, "yz"));

    time_t t = 86400 * 365;                         /* 1971-01-01 00:00:00 UTC */
    struct linux_tm lt;
    assert(impl_gmtime_r(&t, &lt) == &lt);
    assert(lt.tm_year == 71 && lt.tm_mon == 0 && lt.tm_mday == 1 && lt.tm_hour == 0);
    struct linux_tm m = {.tm_year = 120, .tm_mon = 0, .tm_mday = 32, .tm_isdst = -1};
    assert(impl_mktime(&m) != (time_t)-1);
    assert(m.tm_mon == 1 && m.tm_mday == 1);          /* normalized: Feb 1st */

    FILE* real = tmpfile();
    FILE* slot = real;
    FILE* f = (FILE*)&slot;                           /* loader handle */
    assert(impl_fputs("hi", f) >= 0 && impl_fputc('!', f) == '!');
    assert(impl_ftell(f) == 3 && impl_fseek(f, 0, SEEK_SET) == 0);
    assert(!impl_feof(f) && !impl_ferror(f));
    fclose(real);

    FILE* out = stdout;
    is_in_popen = 1;                                  /* CLI output goes to the GUI */
    impl_fputs("ok", (FILE*)&out);
    impl_fputc('\n', (FILE*)&out);
    assert(popen_len == 3 && !memcmp(popen_buf, "ok\n", 3));

    assert(impl_getpwuid(0) == NULL);
    assert(impl_wait(NULL) == -1 && errno == LINUX_ECHILD);
    assert(impl_tcgetattr(0, NULL) == -1 && errno == LINUX_ENOTTY);
    assert(impl_dlopen("x", 0) == NULL && impl_dlsym(NULL, "x") == NULL && impl_dlerror());
    assert(impl_if_nametoindex("ham0") == 0 && impl_if_indextoname(1, buf) == NULL);
    assert(impl_backtrace(NULL, 0) == 0 && impl_strsignal(6));

    puts("test_libc_extra: OK");
    return 0;
}
