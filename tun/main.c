#define m_free not_m_free
#include <sys/types.h>
#include <sys/conf.h>
#include <sys/socket.h>
#include <sys/socketvar.h>
#include <sys/malloc.h>
#include <sys/proc.h>
#include <sys/uio.h>
#include <sys/param.h>
#include <sys/lock.h>
#include <sys/mutex.h>
#include <sys/syscall.h>
#include <sys/sockio.h>
#include <sys/queue.h>
#include <sys/protosw.h>
#include <machine/atomic.h>
#include <net/if.h>
#include <net/if_types.h>
#include <net/if_var.h>
#include <sys/systm.h>
#include <sys/mbuf.h>
#include <net/netisr.h>
#include <netinet/in.h>
#include <stddef.h>
#include "tun_ioctl.h"

#ifdef PS4
#define bpfattach(...)
#define bpfdetach(...)
#define bpf_mtap2(...)
#else
#include <net/bpf.h>
#endif

#ifdef PS4
#define IF_OUTPUT(x) (*((typeof((x).if_output)*)&(x).if_ioctl))
#define IF_ADDR_MTX(x) (*((typeof((x).if_addr_mtx)*)(((unsigned long long)&x)+0x4c0)))
#else
#define IF_OUTPUT(x) ((x).if_output)
#define IF_ADDR_MTX(x) ((x).if_addr_mtx)
#endif

struct malloc_type* get_M_TEMP(void);
struct pr_usrreqs* get_udp_usrreqs(void);

#if defined(PS4) && FIRMWARE < 400
/* Before 4.00 no kernel code references udp_usrreqs in a way that locates
   it, so the payload reads it from a UDP socket of its own:
   so->so_proto->pr_usrreqs (Sony's struct socket has so_proto at +0x28,
   not where the headers put it). The first call, from main() at load
   time, looks it up; later calls, including the unhook during power-off,
   only return the result. If the lookup fails, a table that nothing uses
   takes the hook: broadcasts are then not duplicated. */
static struct pr_usrreqs udp_usrreqs_unused;

struct pr_usrreqs* get_udp_usrreqs(void)
{
    static struct pr_usrreqs* found;
    if(!found)
    {
        struct thread* td = curthread;
        struct socket* so = NULL;
        found = &udp_usrreqs_unused;
        if(socreate(AF_INET, &so, SOCK_DGRAM, IPPROTO_UDP, td->td_ucred, td) == 0 && so)
        {
            struct protosw* proto = *(struct protosw**)((char*)so + 0x28);
            if(proto && proto->pr_usrreqs)
                found = proto->pr_usrreqs;
            soclose(so);
        }
        printf("[tun] udp_usrreqs %s\n", found == &udp_usrreqs_unused ? "not found" : "found");
    }
    return found;
}
#endif

/* The cdev is created once per console boot (first payload load) and is
   never destroyed. Destroying it from the cdevpriv
   destructor self-deadlocks, and a re-loaded payload page would restart its
   slot tables at zero and collide with interfaces of the previous page.

   Death protocol:
   - announced stop: the process that holds /dev/tun arms teardown_intent
     with TUN_IOC_ARM_TEARDOWN just before it exits. The last close then
     runs the full teardown in opaque_free.
   - any other death (crash, kill, power-off, where the system kills the
     process without a signal it can handle): no ioctl, so opaque_free only
     detaches the interface and deliberately leaks the socket pair and the
     opaque instead of calling soclose(), which can sleep, in the middle of
     the power-off sequence. */
volatile int teardown_intent = 0;

/* Forward declarations of state used by opaque_free's unhook path. The
   actual definitions live further down with the network-hook code. */
extern int(*old_udp_send)(struct socket*, int, struct mbuf*, struct sockaddr*, struct mbuf*, struct thread*);
extern volatile int udp_hooked;
extern volatile int hook_passthrough;
extern volatile int hook_refs;
extern volatile int hook_removed;
int new_udp_send(struct socket*, int, struct mbuf*, struct sockaddr*, struct mbuf*, struct thread*);

asm("uma_zfree_arg:\nret");
asm("m_free_ext:\nret");

#undef m_free
void m_free(struct mbuf*);

static volatile int used[10] = {0};
static struct ifnet* volatile ifaces[10] = {0};
/* Number of new_udp_send walks currently using each iface slot.
   opaque_free waits for it to drop to zero before freeing the ifnet:
   FreeBSD 9's if_detach does not wait for callers already inside the
   interface, it only replaces if_output/if_input with stubs. */
static volatile int iface_refs[10] = {0};

int acquire_idx(void)
{
    for(int i = 0; i < 10; i++)
        if(atomic_cmpset_int(used+i, 0, 1))
            return i;
    return -1;
}

void release_idx(int i)
{
    atomic_cmpset_int(used+i, 1, 0);
}

#define IFACE_ACQUIRED ((struct ifnet*)1)

struct ifnet* acquire_iface(int i)
{
    for(;;)
    {
        struct ifnet* ans = ifaces[i];
        if(ans == 0)
            return 0;
        if(ans != IFACE_ACQUIRED && atomic_cmpset_ptr((volatile intptr_t*)(ifaces+i), (intptr_t)ans, (intptr_t)IFACE_ACQUIRED))
            return ans;
    }
}

struct ifnet* release_iface(int i, struct ifnet* iface)
{
    atomic_store_rel_ptr((volatile intptr_t*)(ifaces+i), (intptr_t)iface);
}

/* Reader-friendly access for the new_udp_send walk. Multiple readers can
   hold the iface concurrently; opaque_free spins on iface_refs before
   freeing. Returns NULL if the slot is empty OR the destructor is in
   progress (slot == IFACE_ACQUIRED). */
struct ifnet* acquire_iface_reader(int i)
{
    for(;;)
    {
        struct ifnet* ans = ifaces[i];
        if(ans == 0 || ans == IFACE_ACQUIRED)
            return 0;
        /* Count ourselves first, then check the slot again: either
           opaque_free sees the count and waits, or the slot has changed
           and we give up. */
        atomic_add_int(&iface_refs[i], 1);
        if(ifaces[i] == ans)
            return ans;
        atomic_subtract_int(&iface_refs[i], 1);
        return 0;
    }
}

void release_iface_reader(int i)
{
    atomic_subtract_int(&iface_refs[i], 1);
}

typedef volatile int tinylock;

static inline void tiny_lock(tinylock* x)
{
    while(!atomic_cmpset_int(x, 0, 1));
}

static inline void tiny_unlock(tinylock* x)
{
    atomic_cmpset_int(x, 1, 0);
}

struct opaque
{
    struct socket* sender;
    struct socket* receiver;
    struct ifnet* iface;
    int idx;
    struct mtx lock;
    tinylock free_lock;
};

static int family = 0x0800;

int tun_output(struct ifnet* i, struct mbuf* m, struct sockaddr* a, struct route* r)
{
    bpf_mtap2(i->if_bpf, &family, 4, m);
    struct opaque* op = (struct opaque*)i->if_softc;
    if(!op)
        return 0;
    mtx_lock(&op->lock);
    if(a->sa_family == AF_UNSPEC)
        a->sa_family = *(typeof(&a->sa_family))a->sa_data;
    size_t sz = m_length(m, NULL);
    /* Runs in the network output path (also from the netisr thread, with
       op->lock held): never sleep, drop the packet if memory is short. */
    unsigned char* data = NULL;
    if(a->sa_family == AF_INET && sz <= 65536)
        data = malloc(sz, get_M_TEMP(), M_NOWAIT);
    if(data)
    {
        m_copydata(m, 0, sz, data);
        struct iovec iov = {data, sz};
        struct uio uio = {
            .uio_iov = &iov,
            .uio_iovcnt = 1,
            .uio_offset = 0,
            .uio_resid = sz,
            .uio_segflg = UIO_SYSSPACE,
            .uio_rw = UIO_WRITE,
            .uio_td = NULL
        };
        sosend(op->sender, NULL, &uio, NULL, NULL, MSG_DONTWAIT, curthread);
        free(data, get_M_TEMP());
    }
    mtx_unlock(&op->lock);
    m_freem(m);
    return 0;
}

/* Removes the pru_send hook once no interface is left (protocol described
   above new_udp_send). It never sleeps, so it is also safe during the
   power-off sequence. Called by both exits of opaque_free; tun_open
   installs the hook again. */
static void unhook_pru_send_if_last(void)
{
    if(!udp_hooked || hook_removed)
        return;
    for(int i = 0; i < 10; i++)
        if(ifaces[i])
            return; /* a live iface still needs broadcast duplication */
    hook_passthrough = 1;
    for(volatile int spin = 0; spin < 8000000 && hook_refs != 0; spin++)
        ;
    get_udp_usrreqs()->pru_send = old_udp_send;
    hook_removed = 1;
    printf("[tun] pru_send unhooked (residual refs=%d)\n", hook_refs);
}

/* Frees the ifnet only when no new_udp_send walk still references it; with
   readers left after the bounded drain, the detached ifnet is leaked rather
   than freed under them (the drain is bounded so that a death inside the
   power-off sequence can never spin forever). */
static void detach_iface(struct opaque* op)
{
    bpfdetach(op->iface);
    if_detach(op->iface);
    if(iface_refs[op->idx] == 0)
        if_free(op->iface);
    else
        printf("[tun] tun%d: %d reader(s) left, detached ifnet leaked\n",
               op->idx, iface_refs[op->idx]);
}

void opaque_free(void* o)
{
    struct opaque* op = (struct opaque*)o;
    int idx = op->idx;

    /* The intent belongs to this death only (see the header comment). */
    int announced = __atomic_exchange_n(&teardown_intent, 0, __ATOMIC_ACQ_REL);
    printf("[tun] close: slot %d - %s\n", idx,
           announced ? "announced stop" : "unannounced death");

    /* Empty the slot so no new broadcast walk can pick this iface up, then
       wait (bounded, without sleeping) for walks already in progress. */
    acquire_iface(idx);
    atomic_store_rel_ptr((intptr_t*)(ifaces+idx), 0);
    for(volatile int spin = 0; spin < 4000000 && iface_refs[idx] != 0; spin++)
        ;

    /* tun_output bails out on a NULL softc. Plain store: op->lock may be
       held by the thread being torn down. */
    op->iface->if_softc = 0;

    if(announced)
    {
        /* Daemon stopped from the GUI while the system is fully up: full
           teardown. Both AF_UNIX ends are shut down first, otherwise soclose
           on the connected datagram pair can sleep forever. */
        soshutdown(op->receiver, SHUT_RDWR); /* wakes a blocked tun_read */
        soshutdown(op->sender, SHUT_RDWR);
        tiny_lock(&op->free_lock);
        detach_iface(op);
        soclose(op->sender);
        soclose(op->receiver);
        tiny_unlock(&op->free_lock);
        mtx_destroy(&op->lock);
        free(op, get_M_TEMP());
        release_idx(idx);
        unhook_pru_send_if_last();
        printf("[tun] tun%d: full teardown complete\n", idx);
        return;
    }

    /* Any other death, possibly inside the power-off sequence: remove the
       interface (and with it the 25.x address and its routes), but leak the
       socket pair and the opaque: soclose() is the call that can sleep.
       The interface is detached, so its name and slot can be reused. */
    detach_iface(op);
    release_idx(idx);
    unhook_pru_send_if_last();
    printf("[tun] tun%d: interface detached, sockets and opaque leaked\n", idx);
}

#ifdef IFNET_CACHE
struct ifnet* ifnet_cache[10] = {0};
#endif

struct opaque* opaque_alloc(struct thread* td, int idx)
{
    struct opaque* op = malloc(sizeof(struct opaque), get_M_TEMP(), M_ZERO|M_WAIT);
    printf("[tun] opaque = 0x%llx\n", op);
    if(!op)
        return 0;
    mtx_init(&op->lock, "tun op->lock", NULL, MTX_DEF);
    op->free_lock = 0;
    mtx_lock(&op->lock);
    tiny_lock(&op->free_lock);
    op->idx = idx;
    printf("[tun] .idx = %d\n", idx);
    /* A failed socreate leaves a NULL socket that soconnect2 would
       dereference (kernel panic). Release what is held instead and let
       open() fail. */
    if(socreate(AF_UNIX, &op->sender, SOCK_DGRAM, 0, td->td_ucred, td))
        goto fail;
    printf("[tun] .sender = 0x%llx\n", op->sender);
    if(socreate(AF_UNIX, &op->receiver, SOCK_DGRAM, 0, td->td_ucred, td))
        goto fail_receiver;
    printf("[tun] .receiver = 0x%llx\n", op->receiver);
    soconnect2(op->sender, op->receiver);
    soconnect2(op->receiver, op->sender);
#ifdef IFNET_CACHE
    op->iface = ifnet_cache[idx];
#else
    op->iface = if_alloc(IFT_OTHER);
    if(!op->iface)
        goto fail_iface;
    op->iface->if_flags |= IFF_BROADCAST;
    if_initname(op->iface, "tun", idx);
    op->iface->if_softc = NULL;
    op->iface->if_mtu = 512;
    IF_OUTPUT(*op->iface) = tun_output;
    if_attach(op->iface);
    bpfattach(op->iface, DLT_NULL, 4);
#endif
    printf("[tun] .iface = 0x%llx\n", op->iface);
    op->iface->if_softc = op;
    printf("[tun] tun%d attached!\n", idx);
    tiny_unlock(&op->free_lock);
    release_iface(idx, op->iface);
    mtx_unlock(&op->lock);
    return op;
fail_iface:
    soclose(op->receiver);
fail_receiver:
    soclose(op->sender);
fail:
    tiny_unlock(&op->free_lock);
    mtx_unlock(&op->lock);
    mtx_destroy(&op->lock);
    free(op, get_M_TEMP());
    printf("[tun] opaque_alloc failed, open() fails\n");
    return 0;
}

int tun_open(struct cdev* cdev, int oflags, int devtype, struct thread* td)
{
    /* The previous daemon's death removed the broadcast hook: install it
       again. hook_passthrough is cleared after the store, so a packet sent
       in between is only forwarded, not duplicated. */
    if(hook_removed)
    {
        get_udp_usrreqs()->pru_send = new_udp_send;
        hook_passthrough = 0;
        hook_removed = 0;
        printf("[tun] pru_send hooked again\n");
    }
    /* A new daemon never inherits the teardown request of an earlier one. */
    __atomic_store_n(&teardown_intent, 0, __ATOMIC_RELEASE);
    int i = acquire_idx();
    if(i < 0)
        return (ENOMEM);
    struct opaque* op = opaque_alloc(td, i);
    if(!op)
    {
        release_idx(i);
        return (ENOMEM);
    }
    return devfs_set_cdevpriv(op, opaque_free);
}

int tun_read(struct cdev* cdev, struct uio* uio, int ioflag)
{
    struct opaque* o = NULL;
    devfs_get_cdevpriv((void**)&o);
    /* Never blocks (TUN_CAP_NONBLOCKING_READ): select() on the device blocks
       on the PS4, so the loader reads it until it is empty, then waits in
       TUN_IOC_WAIT_PACKET. This also means free_lock is never held across a
       sleep. */
    int flags = MSG_DONTWAIT;
    tiny_lock(&o->free_lock);
    int ans = soreceive(o->receiver, NULL, uio, NULL, NULL, &flags);
    tiny_unlock(&o->free_lock);
    return ans;
}

#ifdef PS4
/* m_uiotombuf builds the mbuf chain straight from the caller's uio: one copy
   instead of malloc + uiomove + m_devget. The copy happens before o->lock is
   taken, because reading user memory can fault and sleep. The generic
   FreeBSD build (crt.asm) keeps the m_devget path below.
   Sony's m_uiotombuf takes a sixth argument, the socket the data is for or
   NULL, and passes it to m_getm2, which reads its type and protocol when
   it is not NULL (1.05 to 14.00). A device write has no socket. The
   declaration has a name of its own, bound to the crt's m_uiotombuf:
   sys/mbuf.h declares FreeBSD's five arguments under that name. */
struct mbuf* sony_m_uiotombuf(struct uio* uio, int how, int len, int align, int flags, struct socket* so)
    __asm__("m_uiotombuf");

int tun_write(struct cdev* cdev, struct uio* uio, int ioflag)
{
    struct opaque* o = NULL;
    devfs_get_cdevpriv((void**)&o);
    size_t sz = uio->uio_resid;
    if(sz >= 65536 /* max allowed ip packet size */)
        return (ENOMEM);
    struct mbuf* m = sony_m_uiotombuf(uio, M_NOWAIT, sz, 0, M_PKTHDR, NULL);
    if(!m)
        return (ENOMEM);
    mtx_lock(&o->lock);
    m->m_pkthdr.rcvif = o->iface;
    bpf_mtap2(o->iface->if_bpf, &family, 4, m);
    netisr_queue(NETISR_IP, m);
    mtx_unlock(&o->lock);
    return (0);
}
#else
int tun_write(struct cdev* cdev, struct uio* uio, int ioflag)
{
    struct opaque* o = NULL;
    devfs_get_cdevpriv((void**)&o);
    size_t sz = uio->uio_resid;
    if(sz >= 65536 /* max allowed ip packet size */)
        return (ENOMEM);
    unsigned char* buf = malloc(sz, get_M_TEMP(), M_NOWAIT);
    if(!buf)
        return (ENOMEM);
    int error = uiomove(buf, uio->uio_resid, uio);
    if(error)
    {
        free(buf, get_M_TEMP());
        return error;
    }
    mtx_lock(&o->lock);
    struct mbuf* m = m_devget(buf, sz, 0, o->iface, NULL);
    if(!m)
    {
        free(buf, get_M_TEMP());
        mtx_unlock(&o->lock);
        return (ENOMEM);
    }
    bpf_mtap2(o->iface->if_bpf, &family, 4, m);
    netisr_queue(NETISR_IP, m);
    free(buf, get_M_TEMP());
    mtx_unlock(&o->lock);
    return (0);
}
#endif

int tun_ioctl(struct cdev* dev, u_long cmd, caddr_t data, int fflag, struct thread* td)
{
    if((unsigned int)cmd == TUN_IOC_GET_CAPS)
    {
        *(int*)data = TUN_CAP_NONBLOCKING_READ | TUN_CAP_WAIT_PACKET;
        return (0);
    }
    if((unsigned int)cmd == TUN_IOC_WAIT_PACKET)
    {
        /* The loader's waiter thread sleeps here, then wakes the engine's
           event loop, which reads the packets without blocking (tun_read).
           A peek of one byte leaves the datagram queued. No free_lock: the
           ioctl holds a reference on the file, so opaque_free cannot run
           before it returns. */
        struct opaque* o = NULL;
        devfs_get_cdevpriv((void**)&o);
        char byte;
        struct iovec iov = {&byte, 1};
        struct uio uio = {
            .uio_iov = &iov,
            .uio_iovcnt = 1,
            .uio_offset = 0,
            .uio_resid = 1,
            .uio_segflg = UIO_SYSSPACE,
            .uio_rw = UIO_READ,
            .uio_td = td
        };
        int flags = MSG_PEEK;
        *(int*)data = 0;
        int error = soreceive(o->receiver, NULL, &uio, NULL, NULL, &flags);
        /* Nothing peeked: the socket can receive no more. Reported as an
           error, so that the waiter pauses instead of calling again at once. */
        if(!error && uio.uio_resid)
            error = EPIPE;
        return error;
    }
    if((unsigned int)cmd == TUN_IOC_ARM_TEARDOWN)
    {
        /* The next opaque_free does the full teardown instead of only
           detaching the interface. Handled before devfs_get_cdevpriv: it
           only touches a global. */
        teardown_intent = 1;
        printf("[tun] full teardown armed\n");
        return (0);
    }
    if((unsigned int)cmd == TUN_IOC_GET_INDEX)
    {
        struct opaque* o = NULL;
        devfs_get_cdevpriv((void**)&o);
        *(int*)data = o->idx;
        return (0);
    }
    return (ENOTTY);
}

int tun_poll(struct cdev* dev, int events, struct thread* td)
{
    struct opaque* o = NULL;
    devfs_get_cdevpriv((void**)&o);
    tiny_lock(&o->free_lock);
    int ans = sopoll(o->receiver, events, td->td_ucred, td);
    tiny_unlock(&o->free_lock);
    return ans;
}

struct cdevsw tun_vtable = {
    .d_version = D_VERSION,
    .d_open = NULL,
    .d_close = NULL,
    .d_read = NULL,
    .d_write = NULL,
    .d_ioctl = NULL,
    .d_poll = NULL,
    .d_name = NULL,
};

int(*old_udp_send)(struct socket*, int, struct mbuf*, struct sockaddr*, struct mbuf*, struct thread*);

/* UDP send hook: a broadcast to 255.255.255.255 is also sent to the
   broadcast address of every tun interface, so that LAN game discovery
   reaches the Hamachi network.

   The hook is removed when the last interface goes away, so that no
   kernel change is left installed at power-off. Removal never sleeps:
   1. hook_passthrough = 1: callers go straight to the original function.
   2. Wait, bounded and without sleeping, for hook_refs (calls already
      inside the hook) to reach zero.
   3. Store the original pointer back into udp_usrreqs->pru_send. The
      8-byte store is atomic on x86-64, and both pointers stay valid since
      the payload page is never freed.
   tun_open installs the hook again for the next daemon. */
volatile int udp_hooked = 0;
volatile int hook_passthrough = 0;
volatile int hook_refs = 0;
volatile int hook_removed = 0;

#ifdef PS4
/* Sony's struct ifaddr has 0x18 more bytes than FreeBSD 9's before ifa_ifp,
   so the list link ifa_link is at +208 instead of where the headers put it
   (on 10.50, if_detach unlinks an address at +208 and ip_output reads
   ia_ifp at +0xc8). ifa_addr and ifa_broadaddr come first and keep their
   offsets. */
#define IFA_NEXT(ia) (*(struct ifaddr**)((char*)(ia) + 208))
#else
#define IFA_NEXT(ia) TAILQ_NEXT((ia), ifa_link)
#endif
#define MAX_BROADCASTS 4

/* Sends a copy of the datagram (m, control) to the IPv4 broadcast address
   of each tun interface, through the caller's socket and to the same
   port. */
static void send_to_tun_broadcasts(struct socket* so, int flags, struct mbuf* m, const struct sockaddr_in* sin,
                                   struct mbuf* control, struct thread* td)
{
    for(int i = 0; i < 10; i++)
    {
        /* acquire_iface_reader bumps iface_refs[i], so opaque_free
           does not free this ifnet while it is in use here. */
        struct ifnet* iface = acquire_iface_reader(i);
        if(!iface)
            continue;
        /* Collect the IPv4 broadcast addresses under the address lock,
           then send without it: sending runs the whole output path
           (ip_output, tun_output) and m_dup(M_WAITOK) may sleep. */
        struct in_addr bcast[MAX_BROADCASTS];
        int nbcast = 0;
        mtx_lock(&IF_ADDR_MTX(*iface));
        for(struct ifaddr* ia = TAILQ_FIRST(&iface->if_addrhead); ia && nbcast < MAX_BROADCASTS; ia = IFA_NEXT(ia))
            if(ia->ifa_broadaddr && ia->ifa_broadaddr->sa_family == AF_INET)
                bcast[nbcast++] = ((struct sockaddr_in*)ia->ifa_broadaddr)->sin_addr;
        mtx_unlock(&IF_ADDR_MTX(*iface));
        release_iface_reader(i);
        for(int k = 0; k < nbcast; k++)
        {
            struct sockaddr_in sin2 = *sin;
            sin2.sin_addr = bcast[k];
            /* No printf per packet: games can broadcast dozens of
               packets per second and would flood the klog. Only errors
               are logged. */
            struct mbuf* m2 = (m ? m_dup(m, M_WAITOK) : 0);
            struct mbuf* c2 = (control ? m_dup(control, M_WAITOK) : 0);
            int rv;
            if((rv = old_udp_send(so, flags, m2, (void*)&sin2, c2, td)))
                printf("[tun] tun%d: could not sendto: %d\n", i, rv);
        }
    }
}

int new_udp_send(struct socket* so, int flags, struct mbuf* m, struct sockaddr* addr, struct mbuf* control, struct thread* td)
{
    if(hook_passthrough)
        return old_udp_send(so, flags, m, addr, control, td);
    atomic_add_int(&hook_refs, 1);
    struct sockaddr_in* sin = (void*)addr;
    if(sin && sin->sin_family == AF_INET && sin->sin_addr.s_addr == INADDR_BROADCAST)
        send_to_tun_broadcasts(so, flags, m, sin, control, td);
    atomic_subtract_int(&hook_refs, 1);
    return old_udp_send(so, flags, m, addr, control, td);
}

int main(struct thread* td)
{
    printf("[tun] Hello, kernel world!\n");
#ifdef IFNET_CACHE
    for(int i = 0; i < 10; i++)
    {
        ifnet_cache[i] = if_alloc(IFT_OTHER);
        if_initname(ifnet_cache[i], "tun", i);
        ifnet_cache[i]->if_softc = NULL;
        ifnet_cache[i]->if_mtu = 1500;
        IF_OUTPUT(*ifnet_cache[i]) = tun_output;
        if_attach(ifnet_cache[i]);
        bpfattach(ifnet_cache[i], DLT_NULL, 4);
        printf("[tun] tun%d preallocated\n", i);
    }
#endif
    struct cdev* tun = 0;
    tun_vtable.d_open = tun_open;
    tun_vtable.d_read = tun_read;
    tun_vtable.d_write = tun_write;
    tun_vtable.d_ioctl = tun_ioctl;
    tun_vtable.d_poll = tun_poll;
    tun_vtable.d_name = "tun";
    /* The payload can be loaded several times in one boot: each load is a
       fresh copy with zeroed globals, while the previous copy stays mapped
       and keeps working. The cdev is created first and the hook installed
       only if this copy owns it. Otherwise old_udp_send would be set to
       the previous copy's new_udp_send, and the first broadcast would
       recurse until the kernel stack overflows. */
    int md_err = make_dev_p(MAKEDEV_CHECKNAME | MAKEDEV_WAITOK, &tun, &tun_vtable, 0, UID_ROOT, GID_WHEEL, 0600, "tun");
    if(md_err)
    {
        /* EEXIST: /dev/tun belongs to an earlier copy, whose cdev and hook
           use that copy's tables. This copy does nothing, and in particular
           leaves pru_send alone: a hook here would walk tables that the
           live cdev never fills. */
        printf("[tun] make_dev_p error %d, an earlier payload owns /dev/tun\n", md_err);
        return 0;
    }
    /* This copy owns the cdev: hook pru_send. */
    struct pr_usrreqs* ur = get_udp_usrreqs();
    if(ur->pru_send != new_udp_send)
    {
        /* The cdev is never destroyed, so make_dev_p() only succeeds on the
           first load of the boot: nothing has hooked pru_send before us and
           the current value IS the kernel's original udp_send. */
        old_udp_send = ur->pru_send;
        ur->pru_send = new_udp_send;
        printf("[tun] pru_send hooked\n");
    }
    udp_hooked = 1;
    printf("[tun] Goodbye, kernel world!\n");
    return 0;
}
