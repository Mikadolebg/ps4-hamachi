/* Host tests for ldr/stub_gen.c (Linux/WSL), from the repo root:
     gcc -g -O1 -Wall -fsanitize=address,undefined -o /tmp/tsg \
         ldr/tests/test_stub_gen.c && /tmp/tsg
   Every load of hamachid and cpp.elf asks again for the stubs of the ~85
   imports the loader lacks: one stub per name must be made, whatever the
   number of loads, packed into shared pages, and a stub placed anywhere in
   a page must still report its own name. */
#include <signal.h>
#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

FILE* log_handle;
#include "../stub_gen.c"

#define CHECK(condition) do { \
    if(!(condition)) { \
        fprintf(stderr, "FAILED line %d: %s\n", __LINE__, #condition); \
        return 1; \
    } \
} while(0)

/* Calls the stub in a child; returns what it printed. */
static int run_stub(void* s, char* out, size_t outsz)
{
    int fds[2];
    if(pipe(fds))
        return -1;
    pid_t pid = fork();
    if(!pid)
    {
        dup2(fds[1], 1);
        setvbuf(stdout, NULL, _IONBF, 0);
        ((void (*)(void))s)();
        _exit(0);
    }
    close(fds[1]);
    ssize_t n = read(fds[0], out, outsz - 1);
    out[n > 0 ? n : 0] = 0;
    close(fds[0]);
    int status;
    waitpid(pid, &status, 0);
    return WIFSIGNALED(status) && WTERMSIG(status) == SIGABRT;
}

int main(void)
{
    char names[300][40];
    void* first[300];
    for(int i = 0; i < 300; i++)
    {
        snprintf(names[i], sizeof(names[i]), "_ZNSs%d_import_name_%d", i, i * 7);
        first[i] = generate_stub(names[i]);
        CHECK(first[i] && ((uintptr_t)first[i] & 15) == 0);
    }
    for(int load = 0; load < 1000; load++)               /* reloads: no new stub */
        for(int i = 0; i < 300; i += 37)
            CHECK(generate_stub(names[i]) == first[i]);
    CHECK(made_count == 300);

    int pages = 0;                                       /* packed: few pages */
    for(int i = 0; i < 300; i++)
    {
        uintptr_t base = (uintptr_t)first[i] & ~(uintptr_t)(STUB_PAGE - 1);
        int seen = 0;
        for(int j = 0; j < i && !seen; j++)
            seen = ((uintptr_t)first[j] & ~(uintptr_t)(STUB_PAGE - 1)) == base;
        pages += !seen;
    }
    CHECK(pages <= 3);

    unsigned char* s = first[151];                       /* layout */
    CHECK(s[0] == 0xe8 && s[5] == 0xff && s[6] == 0x25 && s[7] == 5);
    CHECK(*(unsigned long long*)(s + 16) == (unsigned long long)&stub_entry);
    CHECK(!strcmp((char*)s + 24, names[151]));

    char out[256];                                       /* a stub mid-page runs */
    CHECK(run_stub(first[151], out, sizeof(out)) == 1);
    char want[128];
    snprintf(want, sizeof(want), "FATAL: %s stub called!\n", names[151]);
    CHECK(!strcmp(out, want));

    printf("test_stub_gen: %d stubs in %d page(s), reused across 1000 loads\n", (int)made_count, pages);
    puts("test_stub_gen: OK");
    return 0;
}
