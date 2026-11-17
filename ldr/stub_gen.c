#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>

asm("stub_entry:\npop %rdi\njmp stub");

void stub_entry(void);

extern FILE* log_handle;

void stub(unsigned char* it)
{
    printf("FATAL: %s stub called!\n", it+19);
    if(log_handle)
        fprintf(log_handle, "FATAL: %s stub called!\n", it+19);
    abort();
}

/* Stubs of the imports the loader does not provide (about 85 between
   hamachid and cpp.elf). Both binaries are loaded again for every engine
   start and every `hamachi` command the GUI runs, so each name gets one
   stub for the life of the process, reused by every load; the stubs are
   packed into shared pages. Layout of a stub (only relative addresses, so
   it works at any 16-byte boundary):
     +0  call +5           pushes the address of +5
     +5  jmp [rip+5]       jumps to the pointer at +16
     +16 &stub_entry       which pops +5 and prints the name at +24
     +24 name, NUL-terminated */
#define STUB_PAGE 16384

static unsigned char* page;
static size_t page_used = STUB_PAGE;
static unsigned char** made;
static size_t made_count;
static size_t made_cap;

static void stub_fatal(const char* what, const char* name)
{
    printf("FATAL: %s for %s\n", what, name);
    if(log_handle)
        fprintf(log_handle, "FATAL: %s for %s\n", what, name);
    abort();
}

void* generate_stub(const char* name)
{
    for(size_t i = 0; i < made_count; i++)
        if(!strcmp((const char*)made[i] + 24, name))
            return made[i];
    size_t size = (24 + strlen(name) + 1 + 15) & ~(size_t)15;
    if(size > STUB_PAGE)
        stub_fatal("import name too long", name);
    if(page_used + size > STUB_PAGE)
    {
        page = mmap(NULL, STUB_PAGE, PROT_READ|PROT_WRITE|PROT_EXEC, MAP_PRIVATE|MAP_ANONYMOUS, -1, 0);
        if(page == MAP_FAILED)
            stub_fatal("cannot map a stub page", name);
        page_used = 0;
    }
    unsigned char* s = page + page_used;
    page_used += size;
    s[0] = 0xe8;
    s[1] = s[2] = s[3] = s[4] = 0;
    s[5] = 0xff;
    s[6] = 0x25;
    s[7] = 5;
    s[8] = s[9] = s[10] = 0;
    *(unsigned long long*)(s + 16) = (unsigned long long)&stub_entry;
    strcpy((char*)s + 24, name);
    if(made_count == made_cap)
    {
        size_t cap = made_cap ? made_cap * 2 : 128;
        unsigned char** grown = realloc(made, cap * sizeof(*made));
        if(!grown)
            return s; /* still a working stub, just not reused */
        made = grown;
        made_cap = cap;
    }
    made[made_count++] = s;
    return s;
}
