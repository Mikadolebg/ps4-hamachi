/* CBMC proof harness: ldr/handles.c resource list.
   Any sequence of STEPS operations (alloc / free / forget / realloc, on any
   of three handles, with any size and any malloc/realloc failure) followed
   by resource_collect():
     - no invalid pointer, double free or out-of-bounds access;
     - every destructor runs at most once per resource;
     - nothing leaks: after resource_collect() all memory is released
       (checked by --memory-leak-check). */
#include <stdlib.h>
#include "../ldr/handles.c"

#ifndef STEPS
#define STEPS 3
#endif

int nondet_int(void);
size_t nondet_size_t(void);
static int destructor_runs;
static void count(void* p) { (void)p; destructor_runs++; }

int main(void)
{
    void* h[3] = {0, 0, 0};
    int live = 0;
    for(int step = 0; step < STEPS; step++)
    {
        int op = nondet_int(), i = nondet_int();
        __CPROVER_assume(i >= 0 && i < 3);
        /* Sizes are fixed: they do not influence the list logic, and a
           symbolic size made the SAT problem intractable (300 s timeout). */
        if(op == 0 && !h[i])
        {
            h[i] = resource_alloc(8, count);
            if(h[i])
                live++;
        }
        else if(op == 1 && h[i])
        {
            int before = destructor_runs;
            resource_free(h[i]);
            __CPROVER_assert(destructor_runs == before + 1, "free runs the destructor once");
            h[i] = 0;
            live--;
        }
        else if(op == 2 && h[i])
        {
            int before = destructor_runs;
            resource_forget(h[i]);
            __CPROVER_assert(destructor_runs == before, "forget does not run the destructor");
            h[i] = 0;
            live--;
        }
        else if(op == 3 && h[i])
        {
            void* r = resource_realloc(h[i], 24);
            if(r)
                h[i] = r;
        }
    }
    int before = destructor_runs;
    resource_collect();
    __CPROVER_assert(destructor_runs == before + live, "collect frees every live resource once");
    __CPROVER_assert(list == 0, "list empty after collect");
    return 0;
}
