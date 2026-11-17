/*
C++ runtime threading support for cpp.elf.

cpp.elf is a static libstdc++ built against glibc >= 2.32. It reads the glibc
data symbol __libc_single_threaded through a GLOB_DAT GOT entry (373 sites)
and, when that byte is non-zero, uses non-atomic reference counting for COW
std::string, std::wstring and std::locale, plus unsynchronized guard
variables. hamachid is multi-threaded, and its own inline string code uses
`lock xadd` on the same counters (_ZNSs4_Rep10_M_disposeERKSaIcE and
_ZNSsD1Ev test the byte). Resolved as a function, the GOT entry would point
at a stub whose first byte (0xe8) is non-zero, and the mix of atomic and
non-atomic counts corrupts the strings (SIGBUS in the COW copy constructor
_ZNSsC1ERKSs).

lookup_glob_dat() exposes a zero byte, which selects the multi-threaded
paths. Those paths need two imports that cpp.elf leaves unresolved:
  - pthread_once, from std::locale::_S_initialize;
  - syscall(SYS_futex), from __cxa_guard_acquire/__cxa_guard_release, only
    when two threads race on the first initialization of the same static.
Both are emulated below with Linux ABI semantics. Nothing here is a Linux
syscall passthrough: any other syscall number fails with ENOSYS.
*/

#include <unistd.h>

/* Linux errno values: the engine reads errno through __errno_location and
   compares it with Linux constants. */
#define LINUX_EAGAIN 11
#define LINUX_ENOSYS 38

#define LINUX_SYS_futex 202
#define LINUX_FUTEX_WAIT 0
#define LINUX_FUTEX_WAKE 1
#define LINUX_FUTEX_PRIVATE_FLAG 128
#define LINUX_FUTEX_CLOCK_REALTIME 256

/* Bounded polling interval used instead of a real kernel wait queue. */
#define COMPAT_WAIT_US 1000

int* impl___errno_location(void);

/* glibc's __libc_single_threaded: 0 means "other threads may exist". */
char linux_libc_single_threaded = 0;

enum
{
    ONCE_NEW = 0,     /* Linux PTHREAD_ONCE_INIT */
    ONCE_RUNNING = 1,
    ONCE_DONE = 2,
};

/* Linux pthread_once_t is a 4-byte int initialised to 0. The native
   FreeBSD pthread_once_t is larger, so the native function must not be
   handed cpp.elf's storage. */
int impl_pthread_once(int* once, void (*init_routine)(void))
{
    for(;;)
    {
        int state = __atomic_load_n(once, __ATOMIC_ACQUIRE);
        if(state == ONCE_DONE)
            return 0;
        if(state == ONCE_NEW)
        {
            int expected = ONCE_NEW;
            if(__atomic_compare_exchange_n(once, &expected, ONCE_RUNNING, 0,
                                           __ATOMIC_ACQ_REL, __ATOMIC_ACQUIRE))
            {
                init_routine();
                __atomic_store_n(once, ONCE_DONE, __ATOMIC_RELEASE);
                return 0;
            }
            continue;
        }
        usleep(COMPAT_WAIT_US);
    }
}

static long compat_futex(int* address, int operation, int value)
{
    operation &= ~(LINUX_FUTEX_PRIVATE_FLAG | LINUX_FUTEX_CLOCK_REALTIME);
    if(operation == LINUX_FUTEX_WAIT)
    {
        if(__atomic_load_n(address, __ATOMIC_ACQUIRE) != value)
        {
            *impl___errno_location() = LINUX_EAGAIN;
            return -1;
        }
        /* A futex wait may return spuriously; every libstdc++ caller
           re-checks the word and waits again if needed. */
        usleep(COMPAT_WAIT_US);
        return 0;
    }
    if(operation == LINUX_FUTEX_WAKE)
        return 0; /* waiters poll, nobody to wake explicitly */
    *impl___errno_location() = LINUX_ENOSYS;
    return -1;
}

long impl_syscall(long number, long arg1, long arg2, long arg3, long arg4, long arg5)
{
    (void)arg4;
    (void)arg5;
    if(number == LINUX_SYS_futex)
        return compat_futex((int*)arg1, (int)arg2, (int)arg3);
    *impl___errno_location() = LINUX_ENOSYS;
    return -1;
}
