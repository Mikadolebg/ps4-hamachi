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

#ifdef PS4
/* The functions of the protocol behind an IPv4 socket type, read from a
   socket made for that: so->so_proto->pr_usrreqs (Sony's struct socket has
   so_proto at +0x28, not where the headers put it). NULL if there is no
   such socket. */
static struct pr_usrreqs* usrreqs_of_socket(int type, int protocol)
{
    struct thread* td = curthread;
    struct socket* so = NULL;
    if(socreate(AF_INET, &so, type, protocol, td->td_ucred, td) || !so)
        return NULL;
    struct protosw* proto = *(struct protosw**)((char*)so + 0x28);
    struct pr_usrreqs* ans = proto ? proto->pr_usrreqs : NULL;
    soclose(so);
    return ans;
}
#endif

#if defined(PS4) && FIRMWARE < 400
/* Before 4.00 no kernel code references udp_usrreqs in a way that locates
   it, so the payload reads it from a UDP socket. The first call, from
   main() at load time, looks it up; later calls, including the unhook
   during power-off, only return the result. If the lookup fails, a table
   that nothing uses takes the hook: broadcasts are then not duplicated. */
static struct pr_usrreqs udp_usrreqs_unused;

struct pr_usrreqs* get_udp_usrreqs(void)
{
    static struct pr_usrreqs* found;
    if(!found)
    {
        found = usrreqs_of_socket(SOCK_DGRAM, IPPROTO_UDP);
        if(!found)
            found = &udp_usrreqs_unused;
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
extern volatile u_long copy_errors_reported;
int new_udp_send(struct socket*, int, struct mbuf*, struct sockaddr*, struct mbuf*, struct thread*);
/* The address hook (with the network-hook code), on the same lifecycle as
   the pru_send hook. */
static void netctl_hook(void);
static void netctl_unhook_if_last(void);
static void game_calls_hook(void);
static void game_calls_unhook_if_last(void);
static void p2p_hook(void);
static void p2p_unhook_if_last(void);
/* Multicast of games (with the game calls), for new_udp_send and
   tun_output. */
static int mcast_send(struct socket* so, int flags, struct mbuf* m, struct sockaddr_in* sin, struct mbuf* control,
                      struct thread* td);
static struct mbuf* mcast_on_output(struct mbuf* m);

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
    u_int* queue; /* limits of receiver's queue, raised; NULL if left alone */
};

#ifdef PS4
/* The packets for the engine wait in receiver, whose size is the system's
   for local datagrams (net.local.dgram.recvspace, which Sony closes to
   programs): 4096 bytes, two full packets of 1404. A third one sent before
   the engine reads is lost, and with it a whole datagram of three
   fragments. The queue is raised to about as many packets as FreeBSD's own
   tun interface has (50).

   The limits are in struct socket, in its struct sockbuf: sb_cc, sb_hiwat,
   sb_mbcnt, sb_mcnt, sb_ccnt, sb_mbmax, six ints in a row (sb_hiwat at
   +0x150 on 10.50, 13.52 and 14.00). In a socket just created, they hold 0,
   4096, 0, 0, 0 and 8 * 4096: they are changed only where exactly that is
   found, once. */
#define QUEUE_SYSTEM_BYTES 4096
#define QUEUE_BYTES 65536
#define QUEUE_MBUFS 8        /* sb_mbmax / sb_hiwat, the kernel's sb_efficiency */
#define QUEUE_SEARCH 0x280   /* the start of struct socket, with both sockbufs */
#define QUEUE_HIWAT 0        /* from the pointer that find_queue returns */
#define QUEUE_MBMAX 4

static u_int* find_queue(struct socket* so)
{
    u_int* w = (u_int*)so;
    u_int* found = NULL;
    for(int i = 0; i + 6 <= QUEUE_SEARCH / 4; i++)
    {
        if(w[i] || w[i + 1] != QUEUE_SYSTEM_BYTES || w[i + 2] || w[i + 3] || w[i + 4]
           || w[i + 5] != QUEUE_MBUFS * QUEUE_SYSTEM_BYTES)
            continue;
        if(found)
            return NULL;
        found = &w[i + 1];
    }
    return found;
}

static u_int* raise_queue(struct socket* so)
{
    u_int* queue = find_queue(so);
    if(queue)
    {
        queue[QUEUE_MBMAX] = QUEUE_MBUFS * QUEUE_BYTES;
        queue[QUEUE_HIWAT] = QUEUE_BYTES;
    }
    printf("[tun] queue of %d bytes%s\n", queue ? QUEUE_BYTES : QUEUE_SYSTEM_BYTES,
           queue ? "" : ", the system's (its place was not recognised)");
    return queue;
}

/* Before the socket is closed: the kernel takes sb_hiwat off the total of
   its user, to which it had added the system's size. */
static void restore_queue(u_int* queue)
{
    if(queue)
        queue[QUEUE_HIWAT] = QUEUE_SYSTEM_BYTES;
}
#else
static u_int* raise_queue(struct socket* so)
{
    return NULL;
}

static void restore_queue(u_int* queue)
{
}
#endif

static int family = 0x0800;

/* Threads inside tun_output. opaque_free clears if_softc, then waits for
   this count to reach zero before it frees the opaque: if_detach does not
   wait for the packets already on their way out. */
static volatile int output_refs = 0;

/* Hands the packet to the engine: the mbuf chain itself is queued on the
   socket that /dev/tun reads, without a copy. Runs in the network output
   path (also from the netisr thread), where sleeping is forbidden, and so
   it is under op->lock: sosend given an mbuf chain allocates nothing
   itself, whereas given a uio it allocates with M_WAITOK, even with
   MSG_DONTWAIT. It frees the chain if the queue is full. op->lock lets one
   thread send at a time: with MSG_DONTWAIT, sosend refuses the packet of a
   second one. */
int tun_output(struct ifnet* i, struct mbuf* m, struct sockaddr* a, struct route* r)
{
    bpf_mtap2(i->if_bpf, &family, 4, m);
    atomic_add_int(&output_refs, 1);
    struct opaque* op = (struct opaque*)i->if_softc;
    if(a->sa_family == AF_UNSPEC)
        a->sa_family = *(typeof(&a->sa_family))a->sa_data;
    if(op && a->sa_family == AF_INET)
        m = mcast_on_output(m);
    else
    {
        m_freem(m);
        m = NULL;
    }
    if(m)
    {
        mtx_lock(&op->lock);
        sosend(op->sender, NULL, NULL, m, NULL, MSG_DONTWAIT, curthread);
        mtx_unlock(&op->lock);
    }
    atomic_subtract_int(&output_refs, 1);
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
    /* Something else has hooked pru_send since, and calls new_udp_send:
       left alone. */
    if(get_udp_usrreqs()->pru_send != new_udp_send)
        return;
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

    /* tun_output drops the packet on a NULL softc. The exchange is a full
       barrier: a thread that still got the opaque is seen in output_refs.
       Same bounded wait as above. */
    atomic_readandclear_ptr((volatile u_long*)&op->iface->if_softc);
    for(volatile int spin = 0; spin < 4000000 && output_refs != 0; spin++)
        ;
    if(output_refs != 0)
    {
        printf("[tun] tun%d: %d packet(s) still going out, opaque leaked\n", idx, output_refs);
        announced = 0;
    }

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
        restore_queue(op->queue);
        soclose(op->receiver);
        tiny_unlock(&op->free_lock);
        mtx_destroy(&op->lock);
        free(op, get_M_TEMP());
        release_idx(idx);
        unhook_pru_send_if_last();
        netctl_unhook_if_last();
        game_calls_unhook_if_last();
        p2p_unhook_if_last();
        printf("[tun] tun%d: full teardown complete\n", idx);
        return;
    }

    /* Any other death, possibly inside the power-off sequence, or a packet
       still going out: remove the interface (and with it the 25.x address
       and its routes), but leak the socket pair and the opaque: soclose()
       is the call that can sleep. The interface is detached, so its name
       and slot can be reused. */
    detach_iface(op);
    release_idx(idx);
    unhook_pru_send_if_last();
    netctl_unhook_if_last();
    game_calls_unhook_if_last();
    p2p_unhook_if_last();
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
    op->queue = raise_queue(op->receiver);
    soconnect2(op->sender, op->receiver);
    soconnect2(op->receiver, op->sender);
#ifdef IFNET_CACHE
    op->iface = ifnet_cache[idx];
#else
    op->iface = if_alloc(IFT_OTHER);
    if(!op->iface)
        goto fail_iface;
    op->iface->if_flags |= IFF_BROADCAST;
    /* Games join multicast groups, and send to them, through the address
       that the netctl hook gives them, which is this interface's. */
    op->iface->if_flags |= IFF_MULTICAST;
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
    restore_queue(op->queue);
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
    copy_errors_reported = 0;
    if(hook_removed && get_udp_usrreqs()->pru_send != old_udp_send)
        printf("[tun] pru_send taken by something else, not hooked again\n");
    else if(hook_removed)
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
    netctl_hook();
    game_calls_hook();
    p2p_hook();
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
    if((unsigned int)cmd == TUN_IOC_SET_MTU)
    {
        int mtu = *(int*)data;
        if(mtu < TUN_MTU_MIN || mtu > TUN_MTU_MAX)
            return (EINVAL);
        struct opaque* o = NULL;
        devfs_get_cdevpriv((void**)&o);
        o->iface->if_mtu = mtu;
        printf("[tun] tun%d: mtu %d\n", o->idx, mtu);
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

/* /dev/tunctl answers the build of this driver without creating an
   interface. A newer driver only replaces this one at the next boot: the
   app compares the build with the one it carries. */
#include "tun_build.h"

static int tunctl_ioctl(struct cdev* dev, u_long cmd, caddr_t data, int fflag, struct thread* td)
{
    if((unsigned int)cmd != TUN_IOC_GET_BUILD)
        return (ENOTTY);
    *(unsigned int*)data = TUN_BUILD;
    return (0);
}

/* Filled by main, as tun_vtable. */
struct cdevsw tunctl_vtable = {
    .d_version = D_VERSION,
    .d_ioctl = NULL,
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

/* Errors of the copies already reported since the daemon started, a bit
   per errno: a game can broadcast dozens of times per second. */
volatile u_long copy_errors_reported;

/* Sends a copy of the datagram m to the IPv4 broadcast address of each tun
   interface, through the caller's socket and to the same port, with send,
   the kernel's function for that kind of socket. The control
   data of the original does not go with the copies: its only use here
   (IP_SENDSRCADDR) names an address of the original's network, and m_dup
   cannot copy it (an mbuf without a packet header). */
static void send_to_tun_broadcasts(int (*send)(struct socket*, int, struct mbuf*, struct sockaddr*, struct mbuf*,
                                               struct thread*),
                                   struct socket* so, int flags, struct mbuf* m, const struct sockaddr_in* sin,
                                   struct thread* td)
{
    if(!m)
        return;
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
            struct mbuf* m2 = m_dup(m, M_WAITOK);
            if(!m2)
                continue;
            int rv = send(so, flags, m2, (void*)&sin2, NULL, td);
            u_long bit = 1ul << (rv & 63);
            if(rv && !(copy_errors_reported & bit))
            {
                atomic_set_long(&copy_errors_reported, bit);
                printf("[tun] tun%d: could not sendto: %d\n", i, rv);
            }
        }
    }
}

/* Broadcast address of the console's LAN (network order), learned by the
   netctl hook from the system's answers; 0 until then. Datagrams sent to
   it are copied to the tun broadcasts like those sent to 255.255.255.255:
   a game that computed it before Hamachi started, or from the interface
   list, reaches the members too. */
static volatile uint32_t lan_broadcast;

/* A datagram for every console of the LAN: to 255.255.255.255, or to the
   LAN's own broadcast address. */
static int is_lan_broadcast(const struct sockaddr_in* sin)
{
    if(!sin || sin->sin_family != AF_INET)
        return 0;
    return sin->sin_addr.s_addr == INADDR_BROADCAST || (lan_broadcast && sin->sin_addr.s_addr == lan_broadcast);
}

int new_udp_send(struct socket* so, int flags, struct mbuf* m, struct sockaddr* addr, struct mbuf* control, struct thread* td)
{
    if(hook_passthrough)
        return old_udp_send(so, flags, m, addr, control, td);
    atomic_add_int(&hook_refs, 1);
    struct sockaddr_in* sin = (void*)addr;
    if(sin && sin->sin_family == AF_INET && IN_MULTICAST(ntohl(sin->sin_addr.s_addr)))
    {
        int rv = mcast_send(so, flags, m, sin, control, td);
        atomic_subtract_int((volatile u_int*)&hook_refs, 1);
        return rv;
    }
    if(is_lan_broadcast(sin))
        send_to_tun_broadcasts(old_udp_send, so, flags, m, sin, td);
    atomic_subtract_int(&hook_refs, 1);
    return old_udp_send(so, flags, m, addr, control, td);
}

/* Address hook. Games learn the console's IPv4 address from
   sceNetCtlGetInfo(SCE_NET_CTL_INFO_IP_ADDRESS), and some send it to the
   other consoles, which then connect to it: Black Ops II puts it in the
   hostaddr of its LAN sessions (DemonWare's local address). Over Hamachi
   it is the LAN address of another home, out of reach. While a tun
   interface has an IPv4 address, the payload answers with that address
   instead, as Windows does for games when the Hamachi adapter comes first.
   SCE_NET_CTL_INFO_NETMASK gets the tun netmask the same way: a game that
   derives its broadcast address from both then gets the tun's, the only
   one the loader sends to every member.

   sceNetCtlGetInfo is a synchronous method call (operation 0x320 of the
   ipmimgr_call system call, 0x26e) to the SceNetCtl server of SceShellCore:
   method 0x20005, one input, the info code (4 bytes), and one output,
   SceNetCtlInfo (256 bytes, which starts with the address as text). The
   sysent entry of ipmimgr_call is swapped for netctl_ipmimgr_call, which
   lets the call run, then rewrites the address in the caller's buffer.
   Route followed from libSceNetCtl through the IPMI client's vtable to
   the system call in libSceIpmi, and checked in the 10.50 kernel; the
   same on 14.00.

   Like the pru_send hook, the swap is undone when the last interface goes
   away, and done again by tun_open: once the daemon stops, games get the
   LAN address again.

   Each answer given and each reason for leaving one as it is goes to the
   klog, once per daemon start (and per change of value or caller), so a
   console test tells which step held. */
#ifdef PS4
#include "netctl_ip.h"

#define IPMIMGR_CALL 0x26e
#define IPMI_INVOKE_SYNC_METHOD 0x320
#define NETCTL_GET_INFO 0x20005
#define NETCTL_INFO_IP_ADDRESS 14
#define NETCTL_INFO_NETMASK 15

/* The system call's arguments, one 8-byte slot each. */
struct ipmimgr_call_args
{
    uint64_t op, kid, result, params, params_size, unused;
};

struct ipmi_data
{
    uint64_t ptr, size;
};

struct ipmi_invoke
{
    uint32_t method, num_in, num_out, pad0;
    uint64_t in;   /* struct ipmi_data[num_in] */
    uint64_t out;  /* struct ipmi_data[num_out] */
    uint64_t ret;  /* int: the result of the method itself */
    uint32_t flags, pad1;
};
_Static_assert(sizeof(struct ipmi_invoke) == 0x30, "operation 0x320 parameters");

/* FreeBSD 9's struct sysent: sy_narg, then sy_call. */
struct sysent_entry
{
    int narg, pad;
    int (*call)(struct thread*, void*);
    char rest[0x20];
};
_Static_assert(sizeof(struct sysent_entry) == 0x30, "struct sysent");

/* Program header of the kernel's ELF image. */
struct kelf_phdr
{
    uint32_t type, flags;
    uint64_t offset, vaddr, paddr, filesz, memsz, align;
};
#define KELF_PT_LOAD 1
#define KELF_PT_SCE_RELRO 0x61000010
#define KELF_PF_X 1
#define KELF_PF_W 2

extern uint64_t kernel_base; /* set by the crt */

/* Ends of the kernel's text and of its image in memory, set by
   find_sysent. */
static char* kernel_text_end;
static char* kernel_image_end;

static int in_kernel_text(const void* p)
{
    return (char*)p >= (char*)kernel_base && (char*)p < kernel_text_end;
}

/* The kernel's ELF header stays mapped at its base. Its program headers
   give the text, to check function pointers against, and the segments
   that can hold sysent: the writable one and SCE_RELRO, where 10.50, 13.52
   and 14.00 keep it. sysent is the one array whose first eight entries
   take the arguments of nosys, exit, fork, read, write, open, close and
   wait4, with their functions in the text (one match in each kernel from
   1.05 to 14.00). NULL if not found or not alone. */
static struct sysent_entry* find_sysent(void)
{
    static const int nargs[8] = {0, 1, 0, 3, 3, 3, 1, 4};
    char* base = (char*)kernel_base;
    if(base[0] != 0x7f || base[1] != 'E' || base[2] != 'L' || base[3] != 'F'
       || *(uint16_t*)(base + 0x36) != sizeof(struct kelf_phdr) || *(uint16_t*)(base + 0x38) > 32)
        return NULL;
    struct kelf_phdr* ph = (struct kelf_phdr*)(base + *(uint64_t*)(base + 0x20));
    int phnum = *(uint16_t*)(base + 0x38);
    struct kelf_phdr* text = NULL;
    for(int i = 0; i < phnum && !text; i++)
        if(ph[i].type == KELF_PT_LOAD && (ph[i].flags & KELF_PF_X))
            text = &ph[i];
    if(!text)
        return NULL;
    kernel_text_end = base + text->memsz;
    kernel_image_end = kernel_text_end;
    struct sysent_entry* found = NULL;
    const uint64_t span = sizeof(struct sysent_entry) * (IPMIMGR_CALL + 1);
    for(int i = 0; i < phnum; i++)
    {
        if(ph[i].type == KELF_PT_LOAD && ph[i].vaddr >= text->vaddr
           && base + (ph[i].vaddr - text->vaddr) + ph[i].memsz > kernel_image_end)
            kernel_image_end = base + (ph[i].vaddr - text->vaddr) + ph[i].memsz;
        if(!((ph[i].type == KELF_PT_LOAD && (ph[i].flags & KELF_PF_W)) || ph[i].type == KELF_PT_SCE_RELRO))
            continue;
        char* seg = base + (ph[i].vaddr - text->vaddr);
        for(uint64_t off = 0; off + span <= ph[i].filesz; off += 8)
        {
            struct sysent_entry* s = (struct sysent_entry*)(seg + off);
            int k = 0;
            while(k < 8 && s[k].narg == nargs[k] && in_kernel_text(s[k].call))
                k++;
            if(k < 8)
                continue;
            if(found)
                return NULL;
            found = s;
        }
    }
    return found;
}

/* sysent, once find_sysent has run. */
static struct sysent_entry* sysent_table;

/* sysent[0x26e] must be ipmimgr_call: 6 arguments from 3.50 on, 5 from
   2.00 to 3.15 (the wrapper reads the first 5 only); on 1.05 to 1.76 the
   entry is something else. NULL if it is not. */
static struct sysent_entry* find_ipmimgr_call(void)
{
    if(!sysent_table)
        return NULL;
    struct sysent_entry* e = sysent_table + IPMIMGR_CALL;
    return (e->narg == 5 || e->narg == 6) && in_kernel_text(e->call) ? e : NULL;
}

/* Copies len bytes to user memory of td's process (uiomove: copyout is not
   among the kernel functions the payload resolves). */
static int copy_to_user(struct thread* td, uint64_t uaddr, const void* src, size_t len)
{
    struct iovec iov = {(void*)uaddr, len};
    struct uio uio = {
        .uio_iov = &iov,
        .uio_iovcnt = 1,
        .uio_offset = 0,
        .uio_resid = len,
        .uio_segflg = UIO_USERSPACE,
        .uio_rw = UIO_READ,
        .uio_td = td,
    };
    return uiomove((void*)src, len, &uio);
}

/* Stores a pointer into memory that the kernel maps read-only once
   relocated: write protection (CR0.WP) is off for this store only, with
   interrupts disabled on this CPU. */
static void kernel_store_ptr(void* where, void* value)
{
    uint64_t flags, cr0;
    __asm__ volatile("pushfq\n\tpopq %0\n\tcli" : "=r"(flags) :: "memory");
    __asm__ volatile("movq %%cr0, %0" : "=r"(cr0));
    __asm__ volatile("movq %0, %%cr0" :: "r"(cr0 & ~(1ull << 16)) : "memory");
    *(void* volatile*)where = value;
    __asm__ volatile("movq %0, %%cr0" :: "r"(cr0) : "memory");
    __asm__ volatile("pushq %0\n\tpopfq" :: "r"(flags) : "memory", "cc");
}

/* The netmask of an IPv4 address of a tun interface (network order), 0 if
   it cannot be trusted. ifa_netmask, the third pointer of struct ifaddr,
   is only followed when it points 32 bytes past ifa_addr: there FreeBSD's
   struct in_ifaddr keeps ia_sockmask, after ia_addr and ia_broadaddr, so
   the read stays inside the address's own structure. */
static uint32_t tun_netmask(const struct ifaddr* ia, uint32_t addr)
{
    const struct sockaddr_in* sin = (const struct sockaddr_in*)ia->ifa_addr;
    const struct sockaddr_in* mask = (const struct sockaddr_in*)ia->ifa_netmask;
    const struct sockaddr_in* brd = (const struct sockaddr_in*)ia->ifa_broadaddr;
    if(mask != sin + 2 || mask->sin_family != AF_INET)
        return 0;
    uint32_t b = (brd == sin + 1 && brd->sin_family == AF_INET) ? brd->sin_addr.s_addr : 0;
    return ip4_mask_valid(addr, mask->sin_addr.s_addr, b) ? mask->sin_addr.s_addr : 0;
}

/* The IPv4 address of the first tun interface that has one (network
   order), 0 if none: no daemon, or the engine has not configured its
   interface yet; its netmask in *mask (see tun_netmask). Same walk as
   new_udp_send. */
static uint32_t tun_ipv4(uint32_t* mask)
{
    *mask = 0;
    for(int i = 0; i < 10; i++)
    {
        struct ifnet* iface = acquire_iface_reader(i);
        if(!iface)
            continue;
        uint32_t addr = 0;
        mtx_lock(&IF_ADDR_MTX(*iface));
        for(struct ifaddr* ia = TAILQ_FIRST(&iface->if_addrhead); ia && !addr; ia = IFA_NEXT(ia))
            if(ia->ifa_addr && ia->ifa_addr->sa_family == AF_INET)
            {
                addr = ((struct sockaddr_in*)ia->ifa_addr)->sin_addr.s_addr;
                *mask = tun_netmask(ia, addr);
            }
        mtx_unlock(&IF_ADDR_MTX(*iface));
        release_iface_reader(i);
        if(addr)
            return addr;
    }
    return 0;
}

/* What the klog has been told since the hook was installed: a bit per
   reason for leaving an answer as it is, and the last value given to the
   last caller, [0] for the address and [1] for the netmask. */
enum
{
    NETCTL_SKIP_SHAPE,
    NETCTL_SKIP_FAILED,
    NETCTL_SKIP_NOT_TEXT,
    NETCTL_SKIP_NO_ADDRESS,
    NETCTL_SKIP_NO_NETMASK,
    NETCTL_SKIP_WRITE,
};
static volatile u_int netctl_reported;
static uint32_t netctl_last_value[2];
static uint64_t netctl_last_authid[2];

static int netctl_first_report(int reason)
{
    if(netctl_reported & (1u << reason))
        return 0;
    atomic_set_int(&netctl_reported, 1u << reason);
    return 1;
}

/* Reads a finished ipmimgr_call back from the caller with copyin: true if
   it was sceNetCtlGetInfo(IP_ADDRESS or NETMASK) and the method answered
   an address as text, given in text with its buffer in *out. Method
   0x20005 of another shape may belong to another server; it is reported
   once all the same. */
static int netctl_read_get_info(const struct ipmimgr_call_args* a, uint32_t* code,
                                struct ipmi_data* out, char text[IP4_TEXT_SIZE])
{
    struct ipmi_invoke call;
    struct ipmi_data in = {0, 0};
    int32_t result = -1, ret = -1;
    if((uint32_t)a->op != IPMI_INVOKE_SYNC_METHOD || a->params_size < sizeof(call)
       || copyin((void*)a->params, &call, sizeof(call)) || call.method != NETCTL_GET_INFO)
        return 0;
    if(call.num_in != 1 || call.num_out != 1 || copyin((void*)call.in, &in, sizeof(in))
       || in.size != sizeof(*code) || copyin((void*)call.out, out, sizeof(*out)))
    {
        if(netctl_first_report(NETCTL_SKIP_SHAPE))
            printf("[tun] netctl: method 0x20005 with %u inputs (%llu bytes) and %u outputs left as it is\n",
                   call.num_in, (unsigned long long)in.size, call.num_out);
        return 0;
    }
    if(copyin((void*)in.ptr, code, sizeof(*code))
       || (*code != NETCTL_INFO_IP_ADDRESS && *code != NETCTL_INFO_NETMASK))
        return 0;
    if(copyin((void*)a->result, &result, sizeof(result)) || result
       || copyin((void*)call.ret, &ret, sizeof(ret)) || ret)
    {
        if(netctl_first_report(NETCTL_SKIP_FAILED))
            printf("[tun] netctl: GetInfo(%u) left as it is: call 0x%x, method 0x%x\n", *code, result, ret);
        return 0;
    }
    if(out->size < IP4_TEXT_SIZE || copyin((void*)out->ptr, text, IP4_TEXT_SIZE)
       || !ip4_text_valid(text, IP4_TEXT_SIZE))
    {
        if(netctl_first_report(NETCTL_SKIP_NOT_TEXT))
            printf("[tun] netctl: GetInfo(%u) left as it is: %llu-byte answer without an address\n", *code,
                   (unsigned long long)out->size);
        return 0;
    }
    return 1;
}

/* Learns the LAN's broadcast address (lan_broadcast) from the system's own
   answers, before they are rewritten: the console's address (code 14) and
   its netmask (code 15). Networks of fewer than four addresses (/31, /32)
   have none. */
static uint32_t lan_addr, lan_mask; /* network order */

static void netctl_learn_lan(uint32_t code, const char text[IP4_TEXT_SIZE])
{
    if(code == NETCTL_INFO_IP_ADDRESS)
        lan_addr = ip4_parse(text);
    else
        lan_mask = ip4_parse(text);
    uint32_t brd = lan_addr | ~lan_mask;
    if(!lan_addr || !ip4_mask_valid(lan_addr, lan_mask, 0) || __builtin_bswap32(~lan_mask) < 3
       || brd == lan_broadcast)
        return;
    lan_broadcast = brd;
    char shown[IP4_TEXT_SIZE];
    ip4_format(brd, shown);
    printf("[tun] netctl: LAN broadcast %s also sent to the tun broadcasts\n", shown);
}

/* After a successful ipmimgr_call: if it was sceNetCtlGetInfo(IP_ADDRESS
   or NETMASK) and the method answered, write the tun address or netmask
   over the answer. Anything unexpected leaves the answer as it is. */
static void netctl_give_tun_address(struct thread* td, const struct ipmimgr_call_args* a)
{
    uint32_t code, mask;
    struct ipmi_data out;
    char text[IP4_TEXT_SIZE];
    if(!netctl_read_get_info(a, &code, &out, text))
        return;
    netctl_learn_lan(code, text);
    int is_mask = code == NETCTL_INFO_NETMASK;
    uint32_t addr = tun_ipv4(&mask);
    uint32_t value = is_mask ? mask : addr;
    if(!value)
    {
        if(netctl_first_report(addr ? NETCTL_SKIP_NO_NETMASK : NETCTL_SKIP_NO_ADDRESS))
            printf("[tun] netctl: GetInfo(%u) left as it is: %s\n", code,
                   addr ? "tun netmask not found" : "no tun address yet");
        return;
    }
    char mine[IP4_TEXT_SIZE];
    ip4_format(value, mine);
    if(copy_to_user(td, out.ptr, mine, sizeof(mine)))
    {
        if(netctl_first_report(NETCTL_SKIP_WRITE))
            printf("[tun] netctl: GetInfo(%u) left as it is: answer not writable\n", code);
        return;
    }
    /* One line per change of value or of caller, not per call. The caller
       is named by its Sony authid (ucred + 0x58). */
    uint64_t authid = *(uint64_t*)((char*)td->td_ucred + 0x58);
    if(value != netctl_last_value[is_mask] || authid != netctl_last_authid[is_mask])
    {
        netctl_last_value[is_mask] = value;
        netctl_last_authid[is_mask] = authid;
        printf("[tun] netctl: %s given as the %s (was %s), authid 0x%llx\n", mine,
               is_mask ? "netmask" : "IP address", text, (unsigned long long)authid);
    }
}

static struct sysent_entry* netctl_entry; /* sysent[IPMIMGR_CALL], once found */
static int (*old_ipmimgr_call)(struct thread*, void*);

static int netctl_ipmimgr_call(struct thread* td, void* uap)
{
    int error = old_ipmimgr_call(td, uap);
    if(!error)
        netctl_give_tun_address(td, uap);
    return error;
}

static void netctl_hook(void)
{
    static int searched;
    if(!searched)
    {
        searched = 1;
        sysent_table = find_sysent();
        netctl_entry = find_ipmimgr_call();
        printf("[tun] netctl: ipmimgr_call %s\n",
               netctl_entry ? "found in sysent" : "not found, games keep the LAN address");
    }
    if(!netctl_entry || netctl_entry->call == netctl_ipmimgr_call)
        return;
    /* Taken over by something else that may call netctl_ipmimgr_call:
       wrapping it would make the two call each other without end. */
    if(old_ipmimgr_call && netctl_entry->call != old_ipmimgr_call)
    {
        printf("[tun] netctl: ipmimgr_call taken by something else, not hooked again\n");
        return;
    }
    netctl_reported = 0;
    netctl_last_value[0] = netctl_last_value[1] = 0;
    old_ipmimgr_call = netctl_entry->call;
    kernel_store_ptr(&netctl_entry->call, netctl_ipmimgr_call);
    printf("[tun] netctl: address hook installed\n");
}

/* Calls already inside netctl_ipmimgr_call finish there: the payload page
   is never freed, and old_ipmimgr_call keeps its value. If something else
   has taken the entry over since, it is left alone. */
static void netctl_unhook_if_last(void)
{
    if(!netctl_entry || netctl_entry->call != netctl_ipmimgr_call)
        return;
    for(int i = 0; i < 10; i++)
        if(ifaces[i])
            return;
    kernel_store_ptr(&netctl_entry->call, old_ipmimgr_call);
    printf("[tun] netctl: address hook removed\n");
}

/* Interface lists. Games can also read the console's address in the list
   of its interfaces: sceNetGetIfList and sceNetConfigGetIfaddr
   (netgetiflist, system call 125), getifaddrs, which Mono uses for Unity
   games (sysctl NET_RT_IFLIST), and the SIOCGIF ioctls (sceNetIoctl). For
   the processes of games and apps, the LAN interface's IPv4 address,
   broadcast address and netmask read there become the tun interface's
   (lan_view.h), as in sceNetCtlGetInfo's answers. Those processes run in
   a jail. System processes, SceShellCore among them, which manages the
   network, run in prison0 and see the interfaces as they are. The daemon,
   moved to prison0 by the jailbreak, gives prison0's address when the
   hooks go in: it must lie in the kernel image, where prison0 is, or
   nothing is hooked. Nothing changes until the netctl hook has learned the
   LAN's address and netmask. Each kind of list rewritten is reported once
   per daemon start, with the caller's authid. */
#include "lan_view.h"

#define SYS_IOCTL 54
#define SYS_SETSOCKOPT 105
#define SYS_NETGETIFLIST 125
#define SYS___SYSCTL 202
#define UCRED_PRISON 0x30     /* cr_prison, as libjbc reads it */
#define LISTS_MAX_IFLIST 32   /* netgetiflist entries looked at */
#define LISTS_MAX_BYTES 65536 /* larger results are left as they are */
#define LISTS_CTL_NET 4
#define LISTS_PF_ROUTE 17
#define LISTS_NET_RT_IFLIST 3

/* A system call that the payload wraps for the processes of games: its
   number and argument count, its wrapper, and once found, its sysent entry
   and the function it held. */
struct game_call
{
    int num, narg;
    const char* name;
    int (*wrapper)(struct thread*, void*);
    int (*old)(struct thread*, void*);
    struct sysent_entry* entry;
};

static int lists_netgetiflist(struct thread* td, void* uap);
static int lists_ioctl(struct thread* td, void* uap);
static int lists_sysctl(struct thread* td, void* uap);
static int mcast_setsockopt(struct thread* td, void* uap);

enum
{
    GAME_NETGETIFLIST,
    GAME_IOCTL,
    GAME_SYSCTL,
    GAME_SETSOCKOPT,
    GAME_CALLS
};
static struct game_call game_calls[GAME_CALLS];

static void game_call_set(int i, int num, int narg, const char* name, int (*wrapper)(struct thread*, void*))
{
    game_calls[i].num = num;
    game_calls[i].narg = narg;
    game_calls[i].name = name;
    game_calls[i].wrapper = wrapper;
}

/* Filled at run time, as main fills tun_vtable: tunldr copies the payload
   without relocating it, so a pointer in initialised data would keep its
   link address. */
static void game_calls_fill(void)
{
    game_call_set(GAME_NETGETIFLIST, SYS_NETGETIFLIST, 3, "netgetiflist", lists_netgetiflist);
    game_call_set(GAME_IOCTL, SYS_IOCTL, 3, "ioctl", lists_ioctl);
    game_call_set(GAME_SYSCTL, SYS___SYSCTL, 6, "sysctl", lists_sysctl);
    game_call_set(GAME_SETSOCKOPT, SYS_SETSOCKOPT, 5, "setsockopt", mcast_setsockopt);
}
static void* prison0_addr;
static volatile u_int game_calls_reported; /* bit per game_calls entry */

static void* td_prison(struct thread* td)
{
    return *(void**)((char*)td->td_ucred + UCRED_PRISON);
}

/* The swap for td, if its process is jailed and both the LAN's and the tun
   interface's identities are known. */
static int game_swap(struct thread* td, struct lan_swap* s)
{
    if(td_prison(td) == prison0_addr || !lan_addr || !lan_mask)
        return 0;
    uint32_t mask, addr = tun_ipv4(&mask);
    if(!addr || !mask)
        return 0;
    s->lan_addr = lan_addr;
    s->lan_brd = lan_addr | ~lan_mask;
    s->lan_mask = lan_mask;
    s->tun_addr = addr;
    s->tun_brd = addr | ~mask;
    s->tun_mask = mask;
    return 1;
}

/* Applies swap to the len bytes of td's memory at uaddr. */
static void swap_user(struct thread* td, int call, uint64_t uaddr, size_t len,
                      int (*swap)(unsigned char*, size_t, const struct lan_swap*), const struct lan_swap* s)
{
    if(!uaddr || !len || len > LISTS_MAX_BYTES)
        return;
    unsigned char* buf = malloc(len, get_M_TEMP(), M_WAITOK);
    if(!buf)
        return;
    if(!copyin((void*)uaddr, buf, len) && swap(buf, len, s) && !copy_to_user(td, uaddr, buf, len)
       && !(game_calls_reported & (1u << call)))
    {
        atomic_set_int(&game_calls_reported, 1u << call);
        printf("[tun] games: %s of authid 0x%llx given the tun address\n", game_calls[call].name,
               (unsigned long long)*(uint64_t*)((char*)td->td_ucred + 0x58));
    }
    free(buf, get_M_TEMP());
}

/* The system calls' arguments, one 8-byte slot each. */
struct lists_netgetiflist_args
{
    uint64_t buf, n, flags;
};

struct lists_ioctl_args
{
    uint64_t fd, cmd, data;
};

struct lists_sysctl_args
{
    uint64_t name, namelen, old, oldlenp, new, newlen;
};

struct lists_ifconf
{
    int32_t len, pad;
    uint64_t buf;
};

static int lists_netgetiflist(struct thread* td, void* uap)
{
    int error = game_calls[GAME_NETGETIFLIST].old(td, uap);
    const struct lists_netgetiflist_args* a = uap;
    struct lan_swap s;
    if(!error && a->buf && game_swap(td, &s))
        swap_user(td, GAME_NETGETIFLIST, a->buf,
                  (a->n < LISTS_MAX_IFLIST ? a->n : LISTS_MAX_IFLIST) * IFLIST_ENTRY, lan_swap_iflist, &s);
    return error;
}

/* Every ioctl of every process comes through here: the command is tested
   first. */
static int lists_ioctl(struct thread* td, void* uap)
{
    int error = game_calls[GAME_IOCTL].old(td, uap);
    const struct lists_ioctl_args* a = uap;
    uint32_t cmd = a->cmd;
    struct lan_swap s;
    if(error || (cmd != SIOCGIFADDR && cmd != SIOCGIFBRDADDR && cmd != SIOCGIFNETMASK && cmd != SIOCGIFCONF)
       || !game_swap(td, &s))
        return error;
    if(cmd == SIOCGIFCONF)
    {
        struct lists_ifconf ifc;
        if(!copyin((void*)a->data, &ifc, sizeof(ifc)) && ifc.len > 0)
            swap_user(td, GAME_IOCTL, ifc.buf, ifc.len, lan_swap_ifconf, &s);
    }
    else
        swap_user(td, GAME_IOCTL, a->data, 32,
                  cmd == SIOCGIFADDR ? lan_swap_ifr_addr : cmd == SIOCGIFBRDADDR ? lan_swap_ifr_brd : lan_swap_ifr_mask,
                  &s);
    return error;
}

/* Every sysctl comes through here too: the caller's jail is tested before
   anything is read. */
static int lists_sysctl(struct thread* td, void* uap)
{
    int error = game_calls[GAME_SYSCTL].old(td, uap);
    const struct lists_sysctl_args* a = uap;
    int32_t name[5];
    uint64_t len;
    struct lan_swap s;
    if(error || !a->old || !a->oldlenp || (uint32_t)a->namelen < 5 || td_prison(td) == prison0_addr
       || copyin((void*)a->name, name, sizeof(name)) || name[0] != LISTS_CTL_NET || name[1] != LISTS_PF_ROUTE
       || name[2] != 0 || name[4] != LISTS_NET_RT_IFLIST || copyin((void*)a->oldlenp, &len, sizeof(len))
       || !game_swap(td, &s))
        return error;
    swap_user(td, GAME_SYSCTL, a->old, len, lan_swap_rtmsgs, &s);
    return error;
}

/* Multicast. The system sends a datagram to a multicast group through the
   LAN interface, unless the socket names another (IP_MULTICAST_IF). For a
   game's datagram to a group, mcast_send also sends it through the same
   socket, so from the same port, to the relay address (mcast.h): routed
   to the tun interface, it reaches tun_output in the same thread, which
   makes it the group's again, from the tun address, and the loader sends
   it to every member as it sends broadcasts. A datagram that leaves
   through the tun interface by itself gets no copy. A socket connected to
   the group sends without an address and gets none either: udp_send
   refuses an address on a connected socket.

   The system delivers a datagram to a group only to the sockets that
   joined the group on the interface it came in on. When a game joins,
   leaves or filters a group on another interface, or on any (the system
   then takes the LAN's), mcast_setsockopt does the same on the tun
   interface, with kern_setsockopt and the value in kernel memory; the
   game gets the answer of its own call. Memberships belong to an
   interface, as on any system: a tun interface created after the game
   joined (daemon started later, or again) has none until it joins again.

   Only for the processes of games, those of the interface lists; each
   outcome is reported once per daemon start. */
#include "mcast.h"
#include <sys/syscallsubr.h>

#define MCAST_SLOTS 16 /* games' threads sending to groups at the same time */

_Static_assert(IP_ADD_MEMBERSHIP == MC_IP_ADD_MEMBERSHIP && IP_DROP_MEMBERSHIP == MC_IP_DROP_MEMBERSHIP
                   && IP_ADD_SOURCE_MEMBERSHIP == MC_IP_ADD_SOURCE_MEMBERSHIP
                   && IP_DROP_SOURCE_MEMBERSHIP == MC_IP_DROP_SOURCE_MEMBERSHIP && IP_BLOCK_SOURCE == MC_IP_BLOCK_SOURCE
                   && IP_UNBLOCK_SOURCE == MC_IP_UNBLOCK_SOURCE && IP_MSFILTER == MC_IP_MSFILTER
                   && MCAST_JOIN_GROUP == MC_MCAST_JOIN_GROUP && MCAST_LEAVE_GROUP == MC_MCAST_LEAVE_GROUP
                   && MCAST_JOIN_SOURCE_GROUP == MC_MCAST_JOIN_SOURCE_GROUP
                   && MCAST_LEAVE_SOURCE_GROUP == MC_MCAST_LEAVE_SOURCE_GROUP
                   && MCAST_BLOCK_SOURCE == MC_MCAST_BLOCK_SOURCE && MCAST_UNBLOCK_SOURCE == MC_MCAST_UNBLOCK_SOURCE,
               "membership options");
_Static_assert(sizeof(struct ip_mreq) == MC_IP_MREQ_SIZE
                   && offsetof(struct ip_mreq, imr_interface) == MC_IP_MREQ_IFACE,
               "struct ip_mreq");
_Static_assert(sizeof(struct ip_mreq_source) == MC_IP_MREQ_SOURCE_SIZE
                   && offsetof(struct ip_mreq_source, imr_interface) == MC_IP_MREQ_SOURCE_IFACE,
               "struct ip_mreq_source");
_Static_assert(sizeof(struct group_req) == MC_GROUP_REQ_SIZE && offsetof(struct group_req, gr_interface) == 0,
               "struct group_req");
_Static_assert(sizeof(struct group_source_req) == MC_GROUP_SOURCE_REQ_SIZE
                   && offsetof(struct group_source_req, gsr_interface) == 0,
               "struct group_source_req");
_Static_assert(sizeof(struct __msfilterreq) == MC_MSFILTERREQ_SIZE
                   && offsetof(struct __msfilterreq, msfr_ifindex) == 0,
               "struct __msfilterreq");
_Static_assert(offsetof(struct ifnet, if_index) == 0x70, "if_index, where Sony's ifnet has it");

/* Set by game_calls_hook: prison0_addr was found where prison0 lies. */
static int prison0_trusted;

static int game_thread(struct thread* td)
{
    return prison0_trusted && td_prison(td) != prison0_addr;
}

enum
{
    MCAST_REPORT_COPIED,
    MCAST_REPORT_ON_TUN,
    MCAST_REPORT_COPY_FAILED,
    MCAST_REPORT_NO_RELAY,
    MCAST_REPORT_BUSY,
    MCAST_REPORT_MIRRORED,
    MCAST_REPORT_MIRROR_FAILED,
};
static volatile u_int mcast_reported;

static int mcast_first_report(int what)
{
    if(mcast_reported & (1u << what))
        return 0;
    atomic_set_int(&mcast_reported, 1u << what);
    return 1;
}

static uint64_t td_authid(struct thread* td)
{
    return *(uint64_t*)((char*)td->td_ucred + 0x58);
}

/* A game's datagram to a group on its way out, as tun_output sees it in
   the sending thread. Only that thread reads or writes a slot it holds. */
enum
{
    MCAST_ORIGINAL = 1, /* the game's datagram: does it leave through tun? */
    MCAST_COPY,         /* the copy to the relay: make it the group's */
};
struct mcast_out
{
    struct thread* volatile td; /* the sending thread, NULL when free */
    uint32_t group, relay, src;
    int stage, seen;
};
static struct mcast_out mcast_outs[MCAST_SLOTS];
static volatile u_int mcast_outs_used;

static struct mcast_out* mcast_out_claim(struct thread* td)
{
    for(int i = 0; i < MCAST_SLOTS; i++)
        if(atomic_cmpset_ptr((volatile uintptr_t*)&mcast_outs[i].td, 0, (uintptr_t)td))
        {
            atomic_add_int(&mcast_outs_used, 1);
            return &mcast_outs[i];
        }
    return NULL;
}

static void mcast_out_release(struct mcast_out* o)
{
    atomic_subtract_int(&mcast_outs_used, 1);
    atomic_store_rel_ptr((volatile uintptr_t*)&o->td, 0);
}

/* Sends the copy m of a datagram to sin's group, to the relay; udp_send
   consumes it. Without control data, as send_to_tun_broadcasts. */
static void mcast_send_copy(struct socket* so, int flags, struct mbuf* m, const struct sockaddr_in* sin,
                            struct thread* td, struct mcast_out* o)
{
    struct sockaddr_in to = *sin;
    to.sin_addr.s_addr = o->relay;
    o->stage = MCAST_COPY;
    int error = old_udp_send(so, flags, m, (struct sockaddr*)&to, NULL, td);
    char group[IP4_TEXT_SIZE];
    ip4_format(o->group, group);
    if(error && mcast_first_report(MCAST_REPORT_COPY_FAILED))
        printf("[tun] games: multicast to %s not copied to the tun network: %d\n", group, error);
    if(!error && mcast_first_report(MCAST_REPORT_COPIED))
        printf("[tun] games: multicast to %s of authid 0x%llx copied to the tun network\n", group,
               (unsigned long long)td_authid(td));
}

/* new_udp_send, for a datagram to a group. Returns what the game's own
   send returned. */
static int mcast_send(struct socket* so, int flags, struct mbuf* m, struct sockaddr_in* sin, struct mbuf* control,
                      struct thread* td)
{
    uint32_t mask = 0, src = game_thread(td) ? tun_ipv4(&mask) : 0;
    uint32_t relay = src && mask ? mcast_relay_addr(src, mask) : 0;
    struct mcast_out* o = relay ? mcast_out_claim(td) : NULL;
    if(!o)
    {
        if(src && mcast_first_report(relay ? MCAST_REPORT_BUSY : MCAST_REPORT_NO_RELAY))
            printf("[tun] games: multicast not copied to the tun network: %s\n",
                   relay ? "too many senders at once" : "tun network without a relay address");
        return old_udp_send(so, flags, m, (struct sockaddr*)sin, control, td);
    }
    o->group = sin->sin_addr.s_addr;
    o->relay = relay;
    o->src = src;
    o->seen = 0;
    o->stage = MCAST_ORIGINAL;
    /* udp_send consumes the datagram: the copy is taken first. */
    struct mbuf* copy = m ? m_dup(m, M_WAITOK) : NULL;
    int rv = old_udp_send(so, flags, m, (struct sockaddr*)sin, control, td);
    if(o->seen && mcast_first_report(MCAST_REPORT_ON_TUN))
        printf("[tun] games: multicast of authid 0x%llx sent through the tun interface itself\n",
               (unsigned long long)td_authid(td));
    if(!o->seen && copy)
        mcast_send_copy(so, flags, copy, sin, td, o);
    else if(copy)
        m_freem(copy);
    mcast_out_release(o);
    return rv;
}

/* tun_output, for each packet before it goes to the loader: returns the
   packet to send, NULL if it was dropped. Only the copy that mcast_send
   made for the relay is changed, in a duplicate: a packet's mbufs can be
   shared. m_dup's first mbuf holds the IP and UDP headers whole. */
static struct mbuf* mcast_on_output(struct mbuf* m)
{
    if(!mcast_outs_used || m_length(m, NULL) < MC_IP_HEADER)
        return m;
    struct thread* td = curthread;
    struct mcast_out* o = NULL;
    for(int i = 0; i < MCAST_SLOTS && !o; i++)
        if(mcast_outs[i].td == td)
            o = &mcast_outs[i];
    if(!o)
        return m;
    unsigned char hdr[MC_IP_HEADER];
    m_copydata(m, 0, sizeof(hdr), (caddr_t)hdr);
    uint32_t dst = lv_get32(hdr + MC_IP_SRC + 4);
    if(o->stage == MCAST_ORIGINAL && dst == o->group)
        o->seen = 1;
    if(o->stage != MCAST_COPY || dst != o->relay)
        return m;
    struct mbuf* d = m_dup(m, M_NOWAIT);
    m_freem(m);
    if(d && d->m_len < d->m_pkthdr.len && d->m_len < MC_HEADERS_MAX)
    {
        m_freem(d);
        return NULL;
    }
    if(d)
        mcast_retarget((unsigned char*)d->m_data, d->m_pkthdr.len, o->src, o->group);
    return d;
}

/* The index of the tun interface that has the IPv4 address addr, 0 if
   none. Same walk as tun_ipv4. */
static uint32_t tun_index(uint32_t addr)
{
    for(int i = 0; i < 10; i++)
    {
        struct ifnet* iface = acquire_iface_reader(i);
        if(!iface)
            continue;
        uint32_t index = 0;
        mtx_lock(&IF_ADDR_MTX(*iface));
        for(struct ifaddr* ia = TAILQ_FIRST(&iface->if_addrhead); ia && !index; ia = IFA_NEXT(ia))
            if(ia->ifa_addr && ia->ifa_addr->sa_family == AF_INET
               && ((struct sockaddr_in*)ia->ifa_addr)->sin_addr.s_addr == addr)
                index = iface->if_index;
        mtx_unlock(&IF_ADDR_MTX(*iface));
        release_iface_reader(i);
        if(index)
            return index;
    }
    return 0;
}

/* The system call's arguments, one 8-byte slot each. */
struct mcast_setsockopt_args
{
    uint64_t s, level, name, val, valsize;
};

/* After a game's setsockopt that succeeded: the same on the tun
   interface. A join that tun has already (EADDRINUSE) and a leave of a
   group it never joined (EADDRNOTAVAIL) are expected. */
static void mcast_mirror(struct thread* td, const struct mcast_setsockopt_args* a, const struct mcast_opt* o)
{
    unsigned char val[MC_OPT_MAX];
    uint32_t mask, addr = tun_ipv4(&mask);
    uint32_t index = addr && o->by_index ? tun_index(addr) : 0;
    if(!addr || (o->by_index && !index) || !a->val || (uint32_t)a->valsize < o->size
       || copyin((void*)a->val, val, o->size) || !mcast_on_tun(val, o, addr, index))
        return;
    int error = kern_setsockopt(td, (int)a->s, IPPROTO_IP, (int)a->name, val, UIO_SYSSPACE, o->size);
    if(!error && mcast_first_report(MCAST_REPORT_MIRRORED))
        printf("[tun] games: multicast option %d of authid 0x%llx also set on the tun interface\n", (int)a->name,
               (unsigned long long)td_authid(td));
    if(error && error != EADDRINUSE && error != EADDRNOTAVAIL && mcast_first_report(MCAST_REPORT_MIRROR_FAILED))
        printf("[tun] games: multicast option %d not set on the tun interface: %d\n", (int)a->name, error);
}

/* Every setsockopt comes through here: level and option are tested
   first. */
static int mcast_setsockopt(struct thread* td, void* uap)
{
    int error = game_calls[GAME_SETSOCKOPT].old(td, uap);
    const struct mcast_setsockopt_args* a = uap;
    struct mcast_opt o;
    if(!error && (uint32_t)a->level == IPPROTO_IP && mcast_membership_opt((int)a->name, &o) && game_thread(td))
        mcast_mirror(td, a, &o);
    return error;
}

/* After netctl_hook, which finds sysent. */
static void game_calls_hook(void)
{
    static int searched;
    if(!searched)
    {
        searched = 1;
        game_calls_fill();
        prison0_addr = td_prison(curthread);
        int ok = sysent_table && (char*)prison0_addr >= (char*)kernel_base && (char*)prison0_addr < kernel_image_end;
        prison0_trusted = ok;
        for(int i = 0; i < GAME_CALLS; i++)
        {
            struct sysent_entry* e = ok ? sysent_table + game_calls[i].num : NULL;
            game_calls[i].entry = e && e->narg == game_calls[i].narg && in_kernel_text(e->call) ? e : NULL;
            printf("[tun] games: %s %s\n", game_calls[i].name, game_calls[i].entry ? "found in sysent" : "not hooked");
        }
    }
    int installed = 0;
    for(int i = 0; i < GAME_CALLS; i++)
    {
        struct game_call* c = &game_calls[i];
        if(!c->entry || c->entry->call == c->wrapper)
            continue;
        /* As in netctl_hook. */
        if(c->old && c->entry->call != c->old)
        {
            printf("[tun] games: %s taken by something else, not hooked again\n", c->name);
            continue;
        }
        if(!installed)
            game_calls_reported = 0;
        c->old = c->entry->call;
        kernel_store_ptr(&c->entry->call, c->wrapper);
        installed = 1;
    }
    if(installed)
        mcast_reported = 0;
    if(installed)
        printf("[tun] games: system call hooks installed\n");
}

/* Sony's P2P sockets (SOCK_DGRAM_P2P): UDP datagrams between the P2P ports
   of two consoles, 3658 as a rule, that begin with a small header with
   virtual ports. They have their own table of protocol functions, and
   udp_send never sees them: their broadcasts are copied to the tun
   interfaces here, with the virtual port, which is in the address. */
#define SOCK_DGRAM_P2P 6
static struct pr_usrreqs* p2p_usrreqs;
static int (*old_p2p_send)(struct socket*, int, struct mbuf*, struct sockaddr*, struct mbuf*, struct thread*);

static int new_p2p_send(struct socket* so, int flags, struct mbuf* m, struct sockaddr* addr, struct mbuf* control,
                        struct thread* td)
{
    const struct sockaddr_in* sin = (const struct sockaddr_in*)addr;
    if(is_lan_broadcast(sin))
        send_to_tun_broadcasts(old_p2p_send, so, flags, m, sin, td);
    return old_p2p_send(so, flags, m, addr, control, td);
}

/* After netctl_hook, which finds the kernel's text. Same rules as the
   system call hooks. */
static void p2p_hook(void)
{
    static int searched;
    if(!searched)
    {
        searched = 1;
        struct pr_usrreqs* u = usrreqs_of_socket(SOCK_DGRAM_P2P, 0);
        if(u && u != get_udp_usrreqs() && in_kernel_text(u->pru_send))
            p2p_usrreqs = u;
        printf("[tun] games: P2P sockets %s\n", p2p_usrreqs ? "found" : "not found, their broadcasts stay on the LAN");
    }
    if(!p2p_usrreqs || p2p_usrreqs->pru_send == new_p2p_send)
        return;
    if(old_p2p_send && p2p_usrreqs->pru_send != old_p2p_send)
    {
        printf("[tun] games: P2P sockets taken by something else, not hooked again\n");
        return;
    }
    old_p2p_send = p2p_usrreqs->pru_send;
    p2p_usrreqs->pru_send = new_p2p_send;
}

static void p2p_unhook_if_last(void)
{
    if(!p2p_usrreqs || p2p_usrreqs->pru_send != new_p2p_send)
        return;
    for(int i = 0; i < 10; i++)
        if(ifaces[i])
            return;
    p2p_usrreqs->pru_send = old_p2p_send;
}

/* As netctl_unhook_if_last. */
static void game_calls_unhook_if_last(void)
{
    for(int i = 0; i < 10; i++)
        if(ifaces[i])
            return;
    int removed = 0;
    for(int i = 0; i < GAME_CALLS; i++)
    {
        struct game_call* c = &game_calls[i];
        if(c->entry && c->entry->call == c->wrapper)
        {
            kernel_store_ptr(&c->entry->call, c->old);
            removed = 1;
        }
    }
    if(removed)
        printf("[tun] games: system call hooks removed\n");
}
#else
/* FreeBSD build: no SceNetCtl. */
static void netctl_hook(void)
{
}

static void netctl_unhook_if_last(void)
{
}

static void game_calls_hook(void)
{
}

static void game_calls_unhook_if_last(void)
{
}

static void p2p_hook(void)
{
}

static void p2p_unhook_if_last(void)
{
}

static int mcast_send(struct socket* so, int flags, struct mbuf* m, struct sockaddr_in* sin, struct mbuf* control,
                      struct thread* td)
{
    return old_udp_send(so, flags, m, (struct sockaddr*)sin, control, td);
}

static struct mbuf* mcast_on_output(struct mbuf* m)
{
    return m;
}
#endif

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
    struct cdev* ctl = 0;
    tunctl_vtable.d_ioctl = tunctl_ioctl;
    tunctl_vtable.d_name = "tunctl";
    int ctl_err = make_dev_p(MAKEDEV_CHECKNAME | MAKEDEV_WAITOK, &ctl, &tunctl_vtable, 0, UID_ROOT, GID_WHEEL, 0600,
                             "tunctl");
    if(ctl_err)
        printf("[tun] /dev/tunctl not created (error %d), build 0x%08x\n", ctl_err, TUN_BUILD);
    else
        printf("[tun] build 0x%08x\n", TUN_BUILD);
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
